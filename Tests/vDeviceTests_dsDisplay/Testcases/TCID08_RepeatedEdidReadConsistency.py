"""
/**
 * @file TCID08_RepeatedEdidReadConsistency.py
 * @testcase TCID08_RepeatedEdidReadConsistency
 * @brief Verify stable repeated reads use the same cached sink EDID.
 * @json_rpc_plugins `org.rdk.DisplaySettings`: four READ_EDID calls and one REPEATER call.
 * @precondition Deliver A once; do not change HPD or resend EDID during the read loop.
 * @details
 *   1. Send READ_EDID three times and compare decoded bytes.
 *   2. Send REPEATER, then a final READ_EDID.
 *   3. Check no new discovery or sink-EDID callback is required between reads.
 * @api_mapping `GetDisplayEdidBytes` and `GetDisplayEdid` consume the cache created by `onEDID`.
 * @expected_result Every read:
 *   `{"jsonrpc":"2.0","id":1,"result":{"EDID":"<base64(A)>","success":true}}`. REPEATER:
 *   `{"jsonrpc":"2.0","id":1,"result":{"HdcpRepeater":false,"success":true}}`.
 * @pass_criteria All EDID results decode to identical A; repeater result is
 *   `{"HdcpRepeater":false,"success":true}` and parsing succeeds without new EDID delivery.
 * @failure_criteria GLOBAL_RESPONSE_FAILURE; EDID_UNKNOWN, REJECT, different decoded bytes between
 *   reads, or incorrect repeater fields. Parser failure or cache refill undermining the intended
 *   warm-cache test also fails.
 * @cleanup None beyond common teardown.
 * @dependencies DSDisplay_Curl.py, DSDisplay_Helpers.py, utils.py, SuiteManager.py
 */
"""

import time
from utils import (
    SKIPPED, StimulusUnavailable, log_error, log_info,
    log_success, log_warning, log_with_timing,
)
from DSDisplay_Helpers import (
    CaseFailure, Unavailable, capture_edid_baseline, read_edid, repeater,
)


def run_test():
    start_time = time.perf_counter()
    log_info("Running TCID08_RepeatedEdidReadConsistency")
    try:
        baseline = capture_edid_baseline()
        for _ in range(3):
            read_edid(baseline)
        repeater()
        read_edid(baseline)
    except (Unavailable, StimulusUnavailable) as exc:
        log_warning(f"TCID08_RepeatedEdidReadConsistency Skipped: {exc}")
        return SKIPPED
    except CaseFailure as exc:
        log_error(f"TCID08_RepeatedEdidReadConsistency Failed: {exc}")
        return False
    elapsed_time = time.perf_counter() - start_time
    log_success(log_with_timing("TCID08_RepeatedEdidReadConsistency Passed", elapsed_time))
    return True
