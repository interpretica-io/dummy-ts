/** @file
 * @brief Mobile Group
 *
 * Drive a fake Appium server through tsf-appium: the server is a
 * stand-in started on the agent with one screen.
 *
 * Copyright (C) 2026 Interpretica, Unipessoal Lda. All rights reserved.
 *
 * @author Maxim Menshikov <maxim.menshikov@interpretica.io>
 */

#define TE_TEST_NAME    "mobile/appium_test"

#include <string.h>

#include "te_config.h"
#include "tapi_test.h"
#include "tapi_file.h"
#include "tapi_cfg_process.h"
#include "rcf_api.h"
#include "rcf_rpc.h"
#include "tapi_appium.h"

/** Agent that hosts the fake server, see conf/rcf.conf. */
#define TA          "Agt_A"

/** Port of the fake server on the agent. */
#define PORT        "14723"

/** Process name of the server under /agent/process. */
#define PS_NAME     "fake_appium"

/** The fake server, installed with tapi_appium. */
#define FIXTURE     "default/share/tsf-appium/fake_appium_server.py"

#define ACC         TAPI_APPIUM_ACCESSIBILITY_ID

int
main(int argc, char **argv)
{
    rcf_rpc_server *rpcs = NULL;
    tapi_appium *ap = NULL;
    te_string local = TE_STRING_INIT;
    te_string script = TE_STRING_INIT;
    te_string id = TE_STRING_INIT;
    te_string element = TE_STRING_INIT;
    te_string source = TE_STRING_INIT;
    te_string events = TE_STRING_INIT;
    te_string shot = TE_STRING_INIT;

    TEST_START;

    TEST_STEP("Start the fake Appium server on the agent");
    te_string_append(&local, "%s/" FIXTURE, getenv("TE_INSTALL"));
    tapi_file_make_custom_pathname(&script, "/tmp",
                                   "_fake_appium_server.py");
    CHECK_RC(rcf_ta_put_file(TA, 0, local.ptr, script.ptr));
    /* The Configurator rollback stops and removes the process */
    CHECK_RC(tapi_cfg_ps_add(TA, PS_NAME, "python3", false));
    CHECK_RC(tapi_cfg_ps_add_arg(TA, PS_NAME, 1, script.ptr));
    CHECK_RC(tapi_cfg_ps_add_arg(TA, PS_NAME, 2, "--port=" PORT));
    CHECK_RC(tapi_cfg_ps_start(TA, PS_NAME));
    CHECK_RC(tapi_appium_server_set(TA, "http://127.0.0.1:" PORT));
    CHECK_RC(tapi_appium_server_wait(TA, 10000));

    TEST_STEP("Create a session");
    CHECK_RC(rcf_rpc_server_create(TA, "pco_appium", &rpcs));
    CHECK_RC(tapi_appium_session_create(rpcs, "fake",
                                        "{\"platformName\": \"Android\"}",
                                        &ap));
    tapi_appium_session_id(ap, &id);
    RING("Session id: %s", id.ptr);

    TEST_STEP("Sign in on the fake screen");
    CHECK_RC(tapi_appium_wait_for(ap, ACC, "name", 5000, &element));
    CHECK_RC(tapi_appium_type(ap, ACC, "name", "te"));
    CHECK_RC(tapi_appium_tap(ap, ACC, "sign_in"));
    CHECK_RC(tapi_appium_expect_text(ap, ACC, "out", "Hello, te"));

    TEST_STEP("A missing element is reported as such");
    te_string_reset(&element);
    rc = tapi_appium_find(ap, ACC, "nope", &element);
    if (TE_RC_GET_ERROR(rc) != TE_ENOENT)
        TEST_VERDICT("Finding a missing element gave %r, expected ENOENT", rc);

    TEST_STEP("Source, script, apps, navigation, gesture, screenshot");
    CHECK_RC(tapi_appium_source(ap, &source));
    if (strstr(source.ptr, "<hierarchy>") == NULL)
        TEST_VERDICT("The page source has no hierarchy element");
    CHECK_RC(tapi_appium_app_activate(ap, "com.example.demo"));
    CHECK_RC(tapi_appium_back(ap));
    CHECK_RC(tapi_appium_swipe(ap, 100, 500, 100, 100, 300));
    CHECK_RC(tapi_appium_app_terminate(ap, "com.example.demo"));
    CHECK_RC(tapi_appium_execute(ap, "mobile: events", NULL, &events));
    RING("Events: %s", events.ptr);
    if (strstr(events.ptr, "click sign_in") == NULL ||
        strstr(events.ptr, "activate com.example.demo") == NULL ||
        strstr(events.ptr, "actions 1") == NULL)
        TEST_VERDICT("The server did not record the steps");
    CHECK_RC(tapi_appium_screenshot(ap, "appium", &shot));
    RING("Screenshot copied to %s", shot.ptr);

    TEST_STEP("End the session");
    tapi_appium_session_destroy(ap);
    ap = NULL;

    TEST_SUCCESS;

cleanup:
    tapi_appium_session_destroy(ap);
    if (rpcs != NULL)
        CLEANUP_CHECK_RC(rcf_rpc_server_destroy(rpcs));
    if (script.ptr != NULL)
        tapi_file_ta_unlink_fmt(TA, "%s", script.ptr);
    te_string_free(&local);
    te_string_free(&script);
    te_string_free(&id);
    te_string_free(&element);
    te_string_free(&source);
    te_string_free(&events);
    te_string_free(&shot);

    TEST_END;
}
