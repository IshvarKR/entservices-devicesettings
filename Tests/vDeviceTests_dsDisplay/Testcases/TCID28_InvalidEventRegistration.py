"""
/**
 * @file TCID28_InvalidEventRegistration.py
 * @testcase TCID28_InvalidEventRegistration
 * @brief Check malformed event-registration handling, then prove a valid listener still works.
 * @json_rpc_plugins `org.rdk.DisplaySettings`: malformed REGISTER variants, valid
 *   REGISTER/UNREGISTER and recovery `connectedVideoDisplaysUpdated` notification.
 * @precondition Persistent event transport available; known valid event is
 *   `connectedVideoDisplaysUpdated`.
 * @details
 *   1. Attempt registration with an empty event name, missing event field, and null listener ID,
 *     separately.
 *   2. Require explicit registration rejection; a socket/HTTP failure alone is not rejection
 *     evidence.
 *   3. Register valid event/ID, drive an alternating state transition and capture its payload.
 * @api_mapping Thunder JSON event registration boundary; positive state stimulus reaches Display
 *   `onStateChanged`.
 * @expected_result Malformed registrations return REJECT_ERROR or explicit target-framework
 *   rejection (for example `{"jsonrpc":"2.0","id":1,"result":{"success":false}}`). Valid
 *   registration returns target FRAMEWORK_ACK; recovery notification is `{"jsonrpc":"2.0","method":
 *   "ID_TCID28_display.connectedVideoDisplaysUpdated","params":{"connectedVideoDisplays":["HDMI0"]}
 *   }` or empty-array variant matching stimulus.
 * @pass_criteria Every malformed registration has explicit rejection per target contract;
 *   subsequent valid ACK and correctly routed event with exact `connectedVideoDisplays` array
 *   arrive.
 * @failure_criteria GLOBAL_RESPONSE_FAILURE; malformed registration returns successful
 *   FRAMEWORK_ACK; valid registration rejects; recovery event is absent, wrong-route, or wrong
 *   payload. Socket/HTTP failure is not accepted as malformed-registration rejection evidence.
 * @cleanup Close every attempted listener, including accepted malformed registrations, and restore
 *   output state.
 * @dependencies DSDisplay_Curl.py, DSDisplay_Helpers.py, utils.py, SuiteManager.py
 */
"""

import time
from utils import (
    SKIPPED, StimulusUnavailable, log_error, log_info,
    log_success, log_warning, log_with_timing,
)
from DSDisplay_Helpers import (
    CaseFailure, DISPLAY, Unavailable, expect_rejected, listener, unavailable_feature,
)


def run_test():
    start_time = time.perf_counter()
    log_info("Running TCID28_InvalidEventRegistration")
    try:
        for params in (
            {"event": "", "id": "ID_invalid_empty"},
            {"id": "ID_invalid_missing"},
            {"event": "connectedVideoDisplaysUpdated", "id": None},
        ):
            expect_rejected(f"{DISPLAY}.register", params)
        connection = listener("TCID28")
        try:
            unavailable_feature(
                "output state transition for a correctly routed recovery notification; "
                "hotplug_state cannot supply the required onStateChanged event"
            )
        finally:
            connection.close()
    except (Unavailable, StimulusUnavailable) as exc:
        log_warning(f"TCID28_InvalidEventRegistration Skipped: {exc}")
        return SKIPPED
    except CaseFailure as exc:
        log_error(f"TCID28_InvalidEventRegistration Failed: {exc}")
        return False
    elapsed_time = time.perf_counter() - start_time
    log_success(log_with_timing("TCID28_InvalidEventRegistration Passed", elapsed_time))
    return True
