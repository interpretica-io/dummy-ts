/** @file
 * @brief Mobile Group
 *
 * Check tsf-apple on an agent that has no device and no simulator:
 * the subtree lists nothing and the TAPI refuses an unknown UDID.
 *
 * Copyright (C) 2026 Interpretica, Unipessoal Lda. All rights reserved.
 *
 * @author Maxim Menshikov <maxim.menshikov@interpretica.io>
 */

#define TE_TEST_NAME    "mobile/apple_test"

#include <string.h>

#include "te_config.h"
#include "tapi_test.h"
#include "rcf_rpc.h"
#include "tapi_apple.h"

/** Agent to ask, see conf/rcf.conf. */
#define TA  "Agt_A"

int
main(int argc, char **argv)
{
    rcf_rpc_server *rpcs = NULL;
    tapi_apple *dev = NULL;
    te_string devices = TE_STRING_INIT;
    te_string sims = TE_STRING_INIT;

    TEST_START;

    TEST_STEP("List the devices and the simulators the agent sees");
    CHECK_RC(tapi_apple_list(TA, false, &devices));
    CHECK_RC(tapi_apple_list(TA, true, &sims));
    RING("Devices: [%s], simulators: [%s]",
         devices.ptr != NULL ? devices.ptr : "",
         sims.ptr != NULL ? sims.ptr : "");

    TEST_STEP("A handle for an unknown device is refused");
    CHECK_RC(rcf_rpc_server_create(TA, "pco_apple", &rpcs));
    rc = tapi_apple_create(rpcs, "00000000-000000000000000A", false, &dev);
    if (TE_RC_GET_ERROR(rc) != TE_ENOENT)
        TEST_VERDICT("Creating a handle for an unknown UDID gave %r", rc);

    TEST_SUCCESS;

cleanup:
    tapi_apple_destroy(dev);
    if (rpcs != NULL)
        CLEANUP_CHECK_RC(rcf_rpc_server_destroy(rpcs));
    te_string_free(&devices);
    te_string_free(&sims);

    TEST_END;
}
