/** @file
 * @brief Mobile Group
 *
 * Drive a fake Android device through tsf-android: the adb server is
 * a stand-in started on the agent, the device is FAKE0001.
 *
 * Copyright (C) 2026 Interpretica, Unipessoal Lda. All rights reserved.
 *
 * @author Maxim Menshikov <maxim.menshikov@interpretica.io>
 */

#define TE_TEST_NAME    "mobile/android_test"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "te_config.h"
#include "tapi_test.h"
#include "tapi_file.h"
#include "tapi_cfg_process.h"
#include "te_sleep.h"
#include "rcf_api.h"
#include "rcf_rpc.h"
#include "tapi_android.h"

/** Agent that hosts the fake adb server, see conf/rcf.conf. */
#define TA          "Agt_A"

/** Port of the fake adb server on the agent. */
#define PORT        "15037"

/** Process name of the server under /agent/process. */
#define PS_NAME     "fake_adb"

/** Package of the fake APK; the fake device reads it from the file. */
#define PKG         "com.example.demo"

/** The fake server, installed with tapi_android. */
#define FIXTURE     "default/share/tsf-android/fake_adb_server.py"

int
main(int argc, char **argv)
{
    rcf_rpc_server *rpcs = NULL;
    tapi_android *dev = NULL;
    tapi_android_logcat *lc = NULL;
    te_string local = TE_STRING_INIT;
    te_string script = TE_STRING_INIT;
    te_string state = TE_STRING_INIT;
    te_string apk = TE_STRING_INIT;
    te_string list = TE_STRING_INIT;
    te_string model = TE_STRING_INIT;
    te_string version = TE_STRING_INIT;
    te_string sdk = TE_STRING_INIT;
    te_string line = TE_STRING_INIT;
    te_string shot = TE_STRING_INIT;
    bool installed = false;
    bool running = false;
    unsigned int i;
    FILE *f;

    TEST_START;

    TEST_STEP("Start the fake adb server on the agent");
    te_string_append(&local, "%s/" FIXTURE, getenv("TE_INSTALL"));
    tapi_file_make_custom_pathname(&script, "/tmp", "_fake_adb_server.py");
    te_string_append(&state, "--state=%s.state", script.ptr);
    CHECK_RC(rcf_ta_put_file(TA, 0, local.ptr, script.ptr));
    /* The Configurator rollback stops and removes the process */
    CHECK_RC(tapi_cfg_ps_add(TA, PS_NAME, "python3", false));
    CHECK_RC(tapi_cfg_ps_add_arg(TA, PS_NAME, 1, script.ptr));
    CHECK_RC(tapi_cfg_ps_add_arg(TA, PS_NAME, 2, "--port=" PORT));
    CHECK_RC(tapi_cfg_ps_add_arg(TA, PS_NAME, 3, state.ptr));
    CHECK_RC(tapi_cfg_ps_start(TA, PS_NAME));
    CHECK_RC(tapi_android_set_server(TA, "127.0.0.1:" PORT));

    for (i = 0; i < 20; i++)
    {
        te_string_reset(&list);
        if (tapi_android_devices(TA, &list) == 0 && list.ptr != NULL &&
            strstr(list.ptr, "FAKE0001") != NULL)
            break;
        te_msleep(500);
    }
    if (i == 20)
        TEST_VERDICT("The agent does not list the fake device");

    TEST_STEP("Open the device and read its properties");
    CHECK_RC(rcf_rpc_server_create(TA, "pco_android", &rpcs));
    CHECK_RC(tapi_android_create(rpcs, "FAKE0001", &dev));
    CHECK_RC(tapi_android_wait_for_device(dev, 10000));
    CHECK_RC(tapi_android_info(dev, &model, &version, &sdk));
    RING("Device: %s, Android %s, SDK %s", model.ptr, version.ptr, sdk.ptr);
    if (strcmp(version.ptr, "14") != 0 || strcmp(sdk.ptr, "34") != 0)
        TEST_VERDICT("Unexpected version %s / SDK %s", version.ptr, sdk.ptr);

    TEST_STEP("Install the app from the engine and start it");
    te_string_append(&apk, "%s/demo.apk", getenv("TE_TMP"));
    f = fopen(apk.ptr, "w");
    if (f == NULL)
        TEST_FAIL("Cannot create %s", apk.ptr);
    fputs("package: " PKG "\n", f);
    fclose(f);
    CHECK_RC(tapi_android_install_from_engine(dev, PKG, apk.ptr));
    CHECK_RC(tapi_android_is_installed(dev, PKG, &installed));
    if (!installed)
        TEST_VERDICT(PKG " is not listed after the installation");

    CHECK_RC(tapi_android_logcat_start(dev, NULL, &lc));
    CHECK_RC(tapi_android_start_app(dev, PKG));
    CHECK_RC(tapi_android_logcat_expect(lc, "started " PKG, 10000, &line));
    CHECK_RC(tapi_android_is_running(dev, PKG, &running));
    if (!running)
        TEST_VERDICT(PKG " is not running after the start");

    TEST_STEP("Drive the UI: tap the name field, type, tap Sign in");
    CHECK_RC(tapi_android_ui_tap(dev, NULL, "com.example.fake:id/name"));
    CHECK_RC(tapi_android_text(dev, "te tester"));
    CHECK_RC(tapi_android_ui_tap(dev, "Sign in", NULL));
    CHECK_RC(tapi_android_logcat_expect(lc, "input tap 540 860", 5000, NULL));
    CHECK_RC(tapi_android_screenshot(dev, "android", &shot));
    RING("Screenshot copied to %s", shot.ptr);

    TEST_STEP("Stop and uninstall the app");
    CHECK_RC(tapi_android_force_stop(dev, PKG));
    CHECK_RC(tapi_android_is_running(dev, PKG, &running));
    if (running)
        TEST_VERDICT(PKG " is running after force-stop");
    CHECK_RC(tapi_android_uninstall(dev, PKG));
    CHECK_RC(tapi_android_is_installed(dev, PKG, &installed));
    if (installed)
        TEST_VERDICT(PKG " is listed after the uninstallation");
    CHECK_RC(tapi_android_logcat_stop(lc));
    lc = NULL;

    TEST_SUCCESS;

cleanup:
    if (lc != NULL)
        tapi_android_logcat_stop(lc);
    tapi_android_destroy(dev);
    if (rpcs != NULL)
        CLEANUP_CHECK_RC(rcf_rpc_server_destroy(rpcs));
    if (script.ptr != NULL)
        tapi_file_ta_unlink_fmt(TA, "%s", script.ptr);
    if (apk.ptr != NULL)
        unlink(apk.ptr);
    te_string_free(&local);
    te_string_free(&script);
    te_string_free(&state);
    te_string_free(&apk);
    te_string_free(&list);
    te_string_free(&model);
    te_string_free(&version);
    te_string_free(&sdk);
    te_string_free(&line);
    te_string_free(&shot);

    TEST_END;
}
