/** @file
 * @brief Browser Group
 *
 * Drive a static page in Chromium on the local agent with tsf-playwright.
 *
 * Copyright (C) 2026 Interpretica, Unipessoal Lda. All rights reserved.
 *
 * @author Maxim Menshikov <maxim.menshikov@interpretica.io>
 */

#define TE_TEST_NAME    "browser/page_test"

#include <string.h>

#include "te_config.h"
#include "tapi_test.h"
#include "tapi_file.h"
#include "rcf_rpc.h"
#include "tapi_job_factory_rpc.h"
#include "tapi_playwright.h"

/** Agent that runs the browser, see conf/rcf.conf. */
#define BROWSER_TA      "Agt_A"

/** Where the container keeps node_modules/playwright. */
#define PLAYWRIGHT_DIR  "/opt/playwright"

/** Where the container keeps the browsers Playwright downloaded. */
#define BROWSERS_PATH   "/opt/playwright/browsers"

static const char page_html[] =
    "<!DOCTYPE html>\n"
    "<html>\n"
    "<head><title>tsf-playwright page</title></head>\n"
    "<body>\n"
    "  <h1 id=\"title\">Hello from the agent</h1>\n"
    "  <input id=\"name\" type=\"text\">\n"
    "  <select id=\"choice\">\n"
    "    <option value=\"a\">A</option>\n"
    "    <option value=\"b\">B</option>\n"
    "  </select>\n"
    "  <button id=\"go\" onclick=\"document.getElementById('out').innerText =\n"
    "      'Name: ' + document.getElementById('name').value +\n"
    "      ', choice: ' + document.getElementById('choice').value\">Go</button>\n"
    "  <p id=\"out\"></p>\n"
    "  <ul><li>one</li><li>two</li><li>three</li></ul>\n"
    "</body>\n"
    "</html>\n";

int
main(int argc, char **argv)
{
    rcf_rpc_server *rpcs = NULL;
    tapi_job_factory_t *factory = NULL;
    tapi_playwright *pw = NULL;
    tapi_playwright_opts opts = tapi_playwright_default_opts;
    te_string page = TE_STRING_INIT;
    te_string url = TE_STRING_INIT;
    te_string title = TE_STRING_INIT;
    te_string shot = TE_STRING_INIT;
    unsigned int items = 0;

    TEST_START;

    TEST_STEP("Write the page to a file on the agent");
    tapi_file_make_custom_pathname(&page, "/tmp", "_page.html");
    CHECK_RC(tapi_file_create_ta(BROWSER_TA, page.ptr, "%s", page_html));
    te_string_append(&url, "file://%s", page.ptr);

    TEST_STEP("Start the Playwright runner and Chromium on the agent");
    CHECK_RC(rcf_rpc_server_create(BROWSER_TA, "pco_browser", &rpcs));
    CHECK_RC(tapi_job_factory_rpc_create(rpcs, &factory));
    opts.playwright_dir = PLAYWRIGHT_DIR;
    opts.browsers_path = BROWSERS_PATH;
    CHECK_RC(tapi_playwright_create(factory, &opts, &pw));
    CHECK_RC(tapi_playwright_start(pw));

    TEST_STEP("Open the page and check its title and heading");
    CHECK_RC(tapi_playwright_goto(pw, url.ptr));
    CHECK_RC(tapi_playwright_get_title(pw, &title));
    if (strcmp(title.ptr, "tsf-playwright page") != 0)
        TEST_VERDICT("Unexpected page title '%s'", title.ptr);
    CHECK_RC(tapi_playwright_expect_text(pw, "#title", "Hello from the agent"));

    TEST_STEP("Fill the form and click the button");
    CHECK_RC(tapi_playwright_fill(pw, "#name", "TE"));
    CHECK_RC(tapi_playwright_select(pw, "#choice", "b"));
    CHECK_RC(tapi_playwright_click(pw, "#go"));

    TEST_STEP("Check what the page produced");
    CHECK_RC(tapi_playwright_expect_text(pw, "#out", "Name: TE, choice: b"));
    CHECK_RC(tapi_playwright_count(pw, "li", &items));
    if (items != 3)
        TEST_VERDICT("The list has %u items, expected 3", items);

    TEST_STEP("Take a screenshot");
    CHECK_RC(tapi_playwright_screenshot(pw, "page", &shot));
    RING("Screenshot copied to %s", shot.ptr);

    TEST_STEP("Close the browser");
    CHECK_RC(tapi_playwright_stop(pw));

    TEST_SUCCESS;

cleanup:
    tapi_playwright_destroy(pw);
    tapi_job_factory_destroy(factory);
    if (rpcs != NULL)
        CLEANUP_CHECK_RC(rcf_rpc_server_destroy(rpcs));
    if (page.ptr != NULL)
        tapi_file_ta_unlink_fmt(BROWSER_TA, "%s", page.ptr);
    te_string_free(&page);
    te_string_free(&url);
    te_string_free(&title);
    te_string_free(&shot);

    TEST_END;
}
