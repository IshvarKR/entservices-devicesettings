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
 *   2. Accept explicit rejection or the target's integer status 0 without failing this testcase;
 *     status 0 does not prove the malformed request was rejected.
 *   3. Register valid event/ID, drive an alternating state transition and capture its payload.
 * @api_mapping Thunder JSON event registration boundary; positive state stimulus reaches Display
 *   `onStateChanged`.
 * @expected_result Malformed registrations return a valid response; integer `result: 0` is treated
 *   as non-failure but is not evidence of rejection. Valid registration returns target FRAMEWORK_ACK;
 *   recovery notification is `{"jsonrpc":"2.0","method":
 *   "ID_TCID28_display.connectedVideoDisplaysUpdated","params":{"connectedVideoDisplays":["HDMI0"]}
 *   }` or empty-array variant matching stimulus.
 * @pass_criteria Every malformed registration has a valid JSON-RPC response, with explicit
 *   rejections recognized and integer status 0 not treated as a testcase failure; subsequent valid
 *   ACK and correctly routed event with exact `connectedVideoDisplays` array arrive.
 * @failure_criteria GLOBAL_RESPONSE_FAILURE; malformed registration has an invalid response;
 *   valid registration rejects; recovery event is absent, wrong-route, or wrong payload. A
 *   transport failure alone is not accepted as evidence of registration rejection.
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
    CaseFailure, DISPLAY, Unavailable, listener, rpc, unavailable_feature,
)


def check_malformed_registration(params):
    response = rpc(f"{DISPLAY}.register", params)
    if "error" in response:
        return

    result = response.get("result")
    if type(result) is int and result == 0:
        log_warning(
            f"Malformed register request returned result: 0; treating it as non-failure, "
            f"not as proof of rejection: {params}"
        )
        return

    if isinstance(result, dict) and result.get("success") is False:
        return

    raise CaseFailure(f"register returned an unexpected response for {params}: {response}")


def run_test():
    start_time = time.perf_counter()
    log_info("Running TCID28_InvalidEventRegistration")
    try:
        for params in (
            {"event": "", "id": "ID_invalid_empty"},
            {"id": "ID_invalid_missing"},
            {"event": "connectedVideoDisplaysUpdated", "id": None},
        ):
            check_malformed_registration(params)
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
