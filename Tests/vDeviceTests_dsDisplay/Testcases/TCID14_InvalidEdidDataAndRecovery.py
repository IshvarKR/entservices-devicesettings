"""
/**
 * @file TCID14_InvalidEdidDataAndRecovery.py
 * @testcase TCID14_InvalidEdidDataAndRecovery
 * @brief Malformed EDID and recovery.
 * @json_rpc_plugins Intended checks use org.rdk.DisplaySettings readEDID,
 *   isConnectedDeviceRepeater and/or getDisplayAspectRatio as applicable.
 * @precondition RAFT must provide the required approved scenario configuration.
 * @details The supplied four YAMLs do not implement this scenario. Do not generate
 *   new YAMLs, modify approved payloads, or substitute inline EDID/HPD variants.
 * @expected_result SKIPPED with the missing capability logged before target mutation.
 * @pass_criteria No API/AIDL coverage is claimed for this unavailable scenario.
 * @failure_criteria Unsupported payloads must never be dispatched.
 * @cleanup None; no stimulus or request is sent.
 * @dependencies utils.py, SuiteManager.py
 */
"""

import time
from utils import SKIPPED, log_info, log_warning, log_with_timing


def run_test():
    start_time = time.perf_counter()
    log_info("Running TCID14_InvalidEdidDataAndRecovery")
    log_warning(log_with_timing(
        "TCID14_InvalidEdidDataAndRecovery Skipped: requires "
        "short/invalid-header EDIDs; arbitrary EDID data is not supported by RAFT",
        time.perf_counter() - start_time,
    ))
    return SKIPPED
