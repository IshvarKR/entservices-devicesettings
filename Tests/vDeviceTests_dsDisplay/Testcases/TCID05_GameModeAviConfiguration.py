"""
/**
 * @file TCID05_GameModeAviConfiguration.py
 * @testcase TCID05_GameModeAviConfiguration
 * @brief Validate GAME AVI application through the mapped connection notification.
 * @json_rpc_plugins org.rdk.DisplaySettings: register for connectedVideoDisplaysUpdated.
 * @precondition Existing DEVICE_OPTIMIZE state is GAME; AVI properties differ from GAME values.
 * @details
 *   1. Register a persistent listener for connectedVideoDisplaysUpdated.
 *   2. When supported, drive a real output STARTED transition via RAFT.
 *   3. Observe the mapped notification and Request(currentState) setter trace.
 *   4. Verify AVI properties separately; the notification has no AVI value fields.
 * @api_mapping DSDisplay API mapping.xlsx, rows 8/9:
 *   connectedVideoDisplaysUpdated -> Request(currentState) ->
 *   SetAVIContentType / SetAVIScanInformation -> output getProperty / controller setProperty.
 * @expected_result Notification method: ID_TCID05_display.connectedVideoDisplaysUpdated.
 *   params={"connectedVideoDisplays":["HDMI0"]}; no request ID.
 *   Expected non-JSON CONTENT_TYPE=3 and SCAN_INFORMATION=2.
 * @pass_criteria Matching notification plus actual setter trace and property readback.
 * @failure_criteria Registration failure, malformed/missing event or wrong setter/readback.
 * @availability Registration is exercised; the full case remains SKIPPED because
 *   the supplied four RAFT commands do not provide the necessary state/readback controls.
 * @cleanup Close the persistent listener; no mode/property mutation is attempted.
 * @dependencies DSDisplay_Curl.py, DSDisplay_Helpers.py, utils.py, SuiteManager.py
 */
"""

import time
from utils import (
    SKIPPED, StimulusUnavailable, log_error, log_info,
    log_warning, log_with_timing,
)
from DSDisplay_Helpers import CaseFailure, Unavailable, listener


def run_test():
    start_time = time.perf_counter()
    log_info("Step 1: register for connectedVideoDisplaysUpdated (TCID05)")
    try:
        connection = listener("TCID05")
        try:
            elapsed_time = time.perf_counter() - start_time
            log_warning(log_with_timing(
                "TCID05_GameModeAviConfiguration Skipped: registration verified, but RAFT has no verified "
                "output STARTED transition with existing GAME state and AVI setter/readback evidence; "
                "connectedVideoDisplaysUpdated alone cannot prove AVI application",
                elapsed_time,
            ))
            return SKIPPED
        finally:
            connection.close()
    except (Unavailable, StimulusUnavailable) as exc:
        log_warning(f"TCID05_GameModeAviConfiguration Skipped: {exc}")
        return SKIPPED
    except CaseFailure as exc:
        log_error(f"TCID05_GameModeAviConfiguration Failed: {exc}")
        return False
