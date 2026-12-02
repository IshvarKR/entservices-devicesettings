"""
/**
 * @file TCID02_ReadDisplayEdid.py
 * @testcase TCID02_ReadDisplayEdid
 * @brief Read a known virtual sink EDID through JSON-RPC.
 * @json_rpc_plugins `org.rdk.DisplaySettings`: READ_EDID.
 * @precondition Connected HDMI0; valid 256-byte EDID A delivered to Display.
 * @details
 *   1. Inject EDID A and wait for Display's `onEDID`.
 *   2. Send READ_EDID; parse the response and decode its base64.
 *   3. Compare all 256 decoded bytes with A.
 * @api_mapping READ_EDID -> `GetDisplay -> GetDisplayEdidBytes` -> cache populated by controller
 *   listener `onEDID`.
 * @expected_result `{"jsonrpc":"2.0","id":1,"result":{"EDID":"<base64(A)>","success":true}}`.
 * @pass_criteria `result` matches `{"EDID":"<base64(A)>","success":true}`; EDID decodes to exactly
 *   256-byte A. Display `onEDID` receipt is additionally proven.
 * @failure_criteria GLOBAL_RESPONSE_FAILURE; `{"success":false}`, error envelope,
 *   `{"EDID":"dW5rbm93bg","success":true}`, invalid base64, or bytes/length differing from A.
 *   Missing Display callback also fails.
 * @cleanup Restore baseline EDID.
 * @dependencies DSDisplay_Curl.py, DSDisplay_Helpers.py, utils.py, SuiteManager.py
 */
"""

import time
from utils import (
    SKIPPED, StimulusUnavailable, log_error, log_info,
    log_success, log_warning, log_with_timing,
)
from DSDisplay_Helpers import (
    CaseFailure, Unavailable, capture_edid_baseline, edid, inject_fixture_edid, read_edid,
)
from DSDisplay_Fixtures import EDID_A


def run_test():
    start_time = time.perf_counter()
    log_info("Running TCID02_ReadDisplayEdid")
    try:
        original = capture_edid_baseline()
        try:
            inject_fixture_edid(EDID_A)
            read_edid(EDID_A)
        finally:
            edid(original)
            read_edid(original)
    except (Unavailable, StimulusUnavailable) as exc:
        log_warning(f"TCID02_ReadDisplayEdid Skipped: {exc}")
        return SKIPPED
    except CaseFailure as exc:
        log_error(f"TCID02_ReadDisplayEdid Failed: {exc}")
        return False
    elapsed_time = time.perf_counter() - start_time
    log_success(log_with_timing("TCID02_ReadDisplayEdid Passed", elapsed_time))
    return True
