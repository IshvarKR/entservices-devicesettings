"""
/**
 * @file TCID26_DisplayDeinitializationAndReinitialization.py
 * @testcase TCID26_DisplayDeinitializationAndReinitialization
 * @brief Verify actual backend cleanup and a fresh usable session.
 * @json_rpc_plugins Thunder Controller: DEACTIVATE/ACTIVATE targeting `org.rdk.DisplaySettings` and
 *   `org.rdk.DeviceSettings` in the stated order; `org.rdk.DisplaySettings`: READ_EDID and ASPECT.
 * @precondition Trace proves Display owns and started its session; allocated vDevice permits
 *   backend lifecycle control.
 * @details
 *   1. Read A successfully; release client subscriptions.
 *   2. Deactivate DisplaySettings then DeviceSettings; confirm the DS Display backend is destroyed.
 *   3. Capture normal cleanup calls.
 *   4. Reactivate DeviceSettings then DisplaySettings; deliver baseline A again and repeat
 *     READ_EDID/ASPECT.
 * @api_mapping Backend destruction -> `DeInitialiseHAL/CloseDevice` -> `getState`, owned controller
 *   `stop`, output `close`, `unregisterEventListener`; recreation repeats TCID01 calls.
 * @expected_result Controller operations return successful target FRAMEWORK_ACK; post-restart read
 *   is `{"jsonrpc":"2.0","id":1,"result":{"EDID":"<base64(A)>","success":true}}`, and ASPECT is
 *   ASPECT_16X9. Non-JSON trace proves cleanup and a fresh session.
 * @pass_criteria All lifecycle ACKs succeed; EDID_A and ASPECT_16X9 after recreation;
 *   destruction/cleanup/reopen evidence also required.
 * @failure_criteria GLOBAL_RESPONSE_FAILURE, any Controller error/rejection, post-restart
 *   EDID_UNKNOWN/REJECT/wrong values. Successful ACKs and reads with persisted old backend, leaked
 *   resources, or missing cleanup cannot pass lifecycle coverage.
 * @cleanup Leave plugins in the state required by SuiteManager, avoiding duplicate unmanaged
 *   teardown.
 * @dependencies DSDisplay_Curl.py, DSDisplay_Helpers.py, utils.py, SuiteManager.py
 */
"""

import time
from utils import (
    SKIPPED, StimulusUnavailable, log_error, log_info,
    log_success, log_warning, log_with_timing,
)
from DSDisplay_Helpers import (
    CaseFailure, Unavailable,
)


def run_test():
    start_time = time.perf_counter()
    log_info("Running TCID26_DisplayDeinitializationAndReinitialization")
    try:
        raise Unavailable(
            "DS Display backend destruction and AIDL stop/close/unregister are not observable "
            "through the supplied HDMI Output commands; need owner-lifecycle trace"
        )
    except (Unavailable, StimulusUnavailable) as exc:
        log_warning(f"TCID26_DisplayDeinitializationAndReinitialization Skipped: {exc}")
        return SKIPPED
    except CaseFailure as exc:
        log_error(f"TCID26_DisplayDeinitializationAndReinitialization Failed: {exc}")
        return False
    elapsed_time = time.perf_counter() - start_time
    log_success(log_with_timing("TCID26_DisplayDeinitializationAndReinitialization Passed", elapsed_time))
    return True
