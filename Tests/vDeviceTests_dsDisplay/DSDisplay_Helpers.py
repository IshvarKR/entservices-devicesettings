"""Strict DS Display JSON-RPC response parsing helpers."""

import base64
import binascii
import json
import math
import os
from pathlib import Path
import time

import DSDisplay_Curl as DSDisplayApis
from DSDisplay_Fixtures import EDID_A
from utils import (
    HDMIOUT_CMD_BASE, HDMIOUT_OUTPUT_PORT, JsonRpcEventListener, StimulusUnavailable,
    log_info, log_success, log_warning, send_curl_command,
    send_vcomponent_command, send_vcomponent_payload,
)


def envelope(response, expected_id=42):
    """Return a valid response envelope, or None for transport/protocol failures."""
    if not isinstance(response, str):
        return None
    try:
        body = json.loads(response)
    except (ValueError, TypeError):
        return None
    if not isinstance(body, dict) or body.get("jsonrpc") != "2.0":
        return None
    response_id = body.get("id")
    if (type(response_id) is not type(expected_id) or response_id != expected_id
            or ("result" in body) == ("error" in body)):
        return None
    if "error" in body:
        error = body["error"]
        if (not isinstance(error, dict) or type(error.get("code")) is not int
                or not isinstance(error.get("message"), str)):
            return None
    return body


def result_success(response, expected_id=42):
    body = envelope(response, expected_id)
    result = body.get("result") if body else None
    return isinstance(result, dict) and result.get("success") is True


def result_rejected(response, expected_id=42):
    """Only explicit protocol-valid rejection counts; timeouts never do."""
    body = envelope(response, expected_id)
    if body is None:
        return False
    if "error" in body:
        return True
    result = body["result"]
    return isinstance(result, dict) and result.get("success") is False


def edid_bytes(response, expected_id=42):
    body = envelope(response, expected_id)
    result = body.get("result") if body else None
    if not isinstance(result, dict) or result.get("success") is not True:
        return None
    encoded = result.get("EDID")
    if not isinstance(encoded, str):
        return None
    try:
        return base64.b64decode(encoded + "=" * (-len(encoded) % 4), validate=True)
    except (binascii.Error, ValueError):
        return None


def aspect_result(response, expected_id=42):
    """Return (aspectRatio, aspectRatioValue) only for a consistent typed pair."""
    body = envelope(response, expected_id)
    result = body.get("result") if body else None
    if not isinstance(result, dict) or result.get("success") is not True:
        return None
    name, value = result.get("aspectRatio"), result.get("aspectRatioValue")
    if type(value) is not int or (name, value) not in (("4x3", 0), ("16x9", 1)):
        return None
    return name, value


def repeater_result(response, expected_id=42):
    body = envelope(response, expected_id)
    result = body.get("result") if body else None
    if not isinstance(result, dict) or result.get("success") is not True:
        return None
    value = result.get("HdcpRepeater")
    return value if type(value) is bool else None


def _post(command, params, yaml_name=None):
    if yaml_name is not None and HDMIOUT_OUTPUT_PORT == 0:
        path = Path(HDMIOUT_CMD_BASE) / yaml_name
        log_info(f"Sending RAFT HDMI Output configuration: {path}")
        status, body = send_vcomponent_command(path)
    else:
        log_info(f"Sending RAFT HDMI Output variant: {command}")
        status, body = send_vcomponent_payload(
            command, {"port": HDMIOUT_OUTPUT_PORT, **params},
        )
    log_warning(f"RAFT {command} acknowledgement: HTTP {status}: {body}")
    if not 200 <= status < 300:
        raise CaseFailure(f"RAFT HDMI Output {command} failed: HTTP {status}: {body}")
    return body


def hotplug(connected):
    yaml_name = "hdmioutput_hotplug_state.yaml" if connected else None
    return _post("hotplug_state", {"connected": bool(connected)}, yaml_name)


def edid(data):
    body = _post("edid_read", {"data": list(data)})
    expected = data.ljust(256, b"\x00") if len(data) <= 256 else UNKNOWN
    wait_for_edid(expected)
    return body


def hdcp(status, version):
    yaml_name = (
        "hdmioutput_hdcp_status.yaml"
        if (status, version) == ("AUTHENTICATED", "VERSION_2_X") else None
    )
    return _post("hdcp_status", {"status": status, "version": version}, yaml_name)


def frame_rate_changed():
    return _post("frame_rate_changed", {}, "hdmioutput_frame_rate_changed.yaml")


def require_verified(feature):
    raise StimulusUnavailable(
        f"HDMI Output vComponent has no verified {feature} command/readback; "
        "cannot execute this scenario as an L3 test"
    )


DISPLAY = DSDisplayApis.DISPLAY

EVENT = "connectedVideoDisplaysUpdated"

EVENT_TIMEOUT = float(os.environ.get("DSDISPLAY_EVENT_TIMEOUT", "8"))

UNKNOWN = b"unknown"


class CaseFailure(AssertionError):
    pass


class Unavailable(RuntimeError):
    pass


def check(condition, message):
    if not condition:
        raise CaseFailure(message)


def rpc(method, params=None, timeout=5):
    log_info(f"JSON-RPC request: {method}, params={params!r}")
    response = send_curl_command(DSDisplayApis.raw_display(
        method, params, timeout=timeout, request_id=1,
    ))
    log_warning(f"JSON-RPC response: {response}")
    body = envelope(response, expected_id=1)
    check(body is not None, f"{method}: invalid JSON-RPC response: {response!r}")
    return body


def result(method, params=None, timeout=5):
    response = rpc(method, params, timeout)
    check("error" not in response, f"{method}: {response}")
    value = response["result"]
    check(isinstance(value, dict) and value.get("success") is True,
          f"{method}: expected result.success=true, got {response}")
    return value


def expect_rejected(method, params=None):
    response = rpc(method, params)
    if "error" not in response:
        value = response["result"]
        check(isinstance(value, dict) and value.get("success") is False,
              f"{method}: expected explicit rejection, got {response}")
    return response


def decode_edid(value):
    check(isinstance(value, str), f"EDID must be a base64 string: {value!r}")
    try:
        return base64.b64decode(value + "=" * (-len(value) % 4), validate=True)
    except (ValueError, binascii.Error) as exc:
        raise CaseFailure(f"invalid EDID base64: {exc}") from exc


def read_edid(expected, timeout=5):
    response = result(f"{DISPLAY}.readEDID", timeout=timeout)
    actual = decode_edid(response.get("EDID"))
    check(actual == expected, f"EDID mismatch: expected {len(expected)} bytes, got {len(actual)}: {actual[:24].hex()}")
    return actual


def wait_for_edid(expected, timeout=EVENT_TIMEOUT):
    check(math.isfinite(timeout) and timeout > 0,
          "EDID response timeout must be finite and positive")
    deadline = time.monotonic() + timeout
    actual = None
    while True:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            break
        response = result(f"{DISPLAY}.readEDID", timeout=min(5, remaining))
        actual = decode_edid(response.get("EDID"))
        if actual == expected and time.monotonic() <= deadline:
            log_success(f"RAFT EDID response verified: {len(actual)} decoded bytes")
            return actual
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            break
        time.sleep(min(0.1, remaining))
    raise CaseFailure(
        f"RAFT accepted EDID configuration but DisplaySettings did not return "
        f"the expected {len(expected)} bytes within {timeout}s; "
        f"last decoded response: {actual!r}"
    )


def capture_edid_baseline():
    response = result(f"{DISPLAY}.readEDID")
    original = decode_edid(response.get("EDID"))
    check(original == UNKNOWN or len(original) == 256,
          f"unexpected baseline EDID length: {len(original)}")
    hotplug(True)
    if original == UNKNOWN:
        log_warning(
            "No initial sink EDID: establishing the allocated vDevice suite baseline "
            "as connected HDMI with EDID A; cleanup will restore that baseline"
        )
        edid(EDID_A)
        return EDID_A
    edid(original)
    return original


def current_edid():
    response = result(f"{DISPLAY}.readEDID")
    data = decode_edid(response.get("EDID"))
    if data == UNKNOWN:
        raise Unavailable("connected sink did not provide EDID; readEDID returned 'unknown'")
    check(len(data) == 256, f"unexpected DisplaySettings EDID buffer length: {len(data)}")
    return data


def repeater():
    response = result(f"{DISPLAY}.isConnectedDeviceRepeater")
    check(response.get("HdcpRepeater") is False, f"unexpected repeater result: {response}")
    return response


def aspect(expected="16x9", video_display="HDMI0", omit_params=False):
    params = None if omit_params else ({} if video_display is None else {"videoDisplay": video_display})
    response = result(f"{DISPLAY}.getDisplayAspectRatio", params)
    pair = (response.get("aspectRatio"), response.get("aspectRatioValue"))
    check(type(pair[1]) is int and pair in (("4x3", 0), ("16x9", 1)),
          f"aspect mismatch: {response}")
    if expected is not None:
        check(pair[0] == expected, f"expected aspect {expected}, got {response}")
    return response


def listener(case_id):
    connection = JsonRpcEventListener(DISPLAY.rsplit(".", 1)[0], EVENT,
                                      f"ID_{case_id}_display", timeout=EVENT_TIMEOUT)
    check(connection.connect(), f"{case_id}: event subscription failed")
    return connection


def expect_event(connection, connected):
    desired = ["HDMI0"] if connected else []
    value = connection.wait_for_event(
        lambda params: params.get("connectedVideoDisplays") == desired,
        timeout=EVENT_TIMEOUT,
    )
    check(isinstance(value, dict) and value.get("connectedVideoDisplays") == desired,
          f"missing connectedVideoDisplaysUpdated {desired}")
    return value


def expect_quiet(connection, seconds=1):
    value = connection.wait_for_event(timeout=seconds)
    check(value is None, f"unexpected Display event: {value}")


def wait_until(predicate, timeout=3, interval=0.1):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return True
        time.sleep(interval)
    return False


def inject_fixture_edid(data):
    return edid(data)


def unavailable_feature(feature):
    try:
        require_verified(feature)
    except StimulusUnavailable as exc:
        raise Unavailable(str(exc)) from exc
