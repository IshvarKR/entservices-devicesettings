DS Display L3 vDevice test suite
===============================

Run from this directory:
  python SuiteManager.py devicesettings
  python SuiteManager.py devicesettings --test TCID02_ReadDisplayEdid
  python SuiteManager.py -t devicesettings
  python SuiteManager.py devicesettings --test TCID07_DefaultDisplaySelection --test TCID08_RepeatedEdidReadConsistency --timing

The runner uses all 28 TCID modules from ../../../DS_DISPLAY_L3_TEST_SCENARIOS.md
as an explicit manifest. Missing cases fail explicitly; the suite does not
import the HDMI Input test harness. Cases return True, False, or SKIPPED.
The SUITES configuration, normalize/resolve/load helpers, per-test lifecycle,
captured output, summary lists and CLI follow the HDMI Input SuiteManager and
the Suite Manager Uniformity Analysis. All selected testcase entrypoints are
imported and validated before any plugin activation or initialization.

Every case activates org.rdk.DeviceSettings, then org.rdk.DisplaySettings,
probes readEDID, runs the test, and deactivates both in reverse order even
after a failure. Cleanup failures fail the case. Set AUTO_ACTIVATE_PLUGINS=0
only when an external manager controls both plugins.
Controller activation/deactivation helpers use the common 40-second retry
window. There is a configurable initialization wait after each activation.

Configuration: TARGET_HOST (default 127.0.0.1), JSONRPC_PORT (9998),
WPEFRAMEWORK_JSONRPC_URL (full endpoint override), DSDISPLAY_PLUGIN_INIT_WAIT
(seconds, default 6), DSDISPLAY_TRANSPORT_TIMEOUT (seconds, default 15).
JSON-RPC helpers build curl argv lists and expect the caller to invoke
utils.send_curl_command. Response helpers reject malformed envelopes and
unexpected request IDs (default 42). For custom request IDs pass expected_id.
Testcase assertion helpers explicitly use request ID 1 and validate its echo.
utils.JsonRpcEventListener provides a persistent WebSocket receiver.
DSDISPLAY_TIMING_ENABLED enables optional per-test timing; -t/--timing sets it
without overriding caller-selected endpoint, wait or lifecycle settings.

Uniform layout:
  SuiteManager.py              SUITES manifest and common execution contract
  DSDisplay_Curl.py            JSON-RPC curl request builders
  DSDisplay_Helpers.py         Response assertions and shared Display operations
  DSDisplay_Fixtures.py        Deterministic checksum-valid EDID fixtures
  Init_DSDisplay_Populate.py   Per-test reachability initialization
  utils.py                    Logging, timing, transport, lifecycle and events
  Testcases/TCID*.py           Scenario bodies directly in run_test(), with
                              preconditions, plugin/response criteria and cleanup
  vcomponent_configurations/commands/  HDMI Output command YAML files

Unlike the earlier implementation, there are no scenario-routing modules,
thin TCID forwarding wrappers or separate OutputStimulus transport layer.

Authoritative JSON-RPC / notification mapping
-------------------------------------------
Reference: ../../../DSDisplay API mapping.xlsx, Sheet1.
Testcases retain their TCID names, but use the workbook's three DisplaySettings
query methods and connectedVideoDisplaysUpdated subscription. No standalone
AVI setter JSON-RPC is invented. The former SystemMode requestState and
getCurrentResolution/setCurrentResolution testcase calls have been removed.

Workbook row | Mapped client operation                 | Testcases
  2          | Controller activation / Display init    | 01 and common setup
  3          | Controller deactivation / destruction   | 26 and common cleanup
  4          | readEDID -> GetDisplayEdidBytes          | 02, 08-14
  5          | getDisplayAspectRatio                   | 04, 07 and health checks
  6          | readEDID / isConnectedDeviceRepeater     | 01, 03, 08, 09, 14
  7          | isConnectedDeviceRepeater               | 03, 08, 09, 14
  8/9        | connectedVideoDisplaysUpdated -> AVI    | 05, 06, 15, 16, 27
 12/13       | connectedVideoDisplaysUpdated events    | 17-19, 22, 25, 28
 14          | onHDCPStatusChanged / protocol callback | 17, 20

Notification registration uses:
  org.rdk.DisplaySettings.1.register
  {"event":"connectedVideoDisplaysUpdated","id":"ID_<TCID>_display"}
Matching notification:
  {"jsonrpc":"2.0","method":"ID_<TCID>_display.connectedVideoDisplaysUpdated",
   "params":{"connectedVideoDisplays":["HDMI0"]}}
STOPPING uses an empty connectedVideoDisplays array. Notifications must not
contain a request ID and must match the registered listener/event route.

Source-qualified details for interpreting the workbook:
  - GetDisplay selects a cached output ID. getHDMIOutputIds/getHDMIOutput occur
    during backend initialization, not on every readEDID/repeater query.
    No unprovided RAFT "query IDs" command is introduced.
  - getDisplayAspectRatio reads the current VIC. Case 04 is read-only and
    accepts either the consistent ("4x3",0) or ("16x9",1) pair without changing
    resolution or requiring external VIC injection.
  - connectedVideoDisplaysUpdated dispatch calls Request(currentState) when
    the environment's DEVICE_OPTIMIZE currentstate is GAME or VIDEO. That
    indirect route invokes both AVI setters, matching rows 8/9.
    The notification contains connectedVideoDisplays ONLY, not scan/content
    values. It is emitted before Request finishes, so receiving it does not
    establish setter completion or successful property application.
  - AVI property reads are on the output; writes are through its controller.
    Cases 05/06/15/16/27 exercise the mapped registration and close the listener,
    then report SKIPPED until state/mode controls, trace and readback exist.
    Existing GAME/VIDEO environment state is a prerequisite, not an extra
    JSON-RPC call issued by the test suite.
  - Row 14 identifies onHDCPStatusChanged for dsDISPLAY_HDCPPROTOCOL_CHANGE,
    but provides no JSON notification name. The inspected DisplaySettings
    delegate does not forward Display HDCP to JSON. Case 20 remains explicitly
    blocked; connectedVideoDisplaysUpdated is not HDCP evidence.
  - Frame-rate callback case 21 is supplemental AIDL coverage: the workbook
    does not specify a JSON frame-rate notification, and none is invented.

HDMI Output vComponent:
  HDMIOUT_VCOMPONENT_API_URL (default http://TARGET_HOST:8083/api/postKVP)
  HDMIOUT_VCOMPONENT_PORT (default 8083)
  DSDISPLAY_OUTPUT_PORT (default 0)
  HDMIOUT_CMD_BASE (default local vcomponent_configurations/commands directory)
RAFT dispatch uses the existing vComponent HTTP /api/postKVP endpoint confirmed
for this environment. Set HDMIOUT_VCOMPONENT_API_URL to the RAFT/vComponent
endpoint; WPEFRAMEWORK_JSONRPC_URL remains the separate plugin endpoint.
The verified Milestone4 command names are hotplug_state, edid_read,
hdcp_status, and frame_rate_changed. utils.send_vcomponent_command posts YAML;
utils.send_vcomponent_payload posts dynamic JSON (valid YAML) under hdmioutput
to this endpoint. Both return (http_status, response_body); transport failure
returns status 0 with a logged reason, never synthetic HTTP success.
The supplied EDID YAML contains the Milestone4 example, not testcase fixture A.
Deterministic testcase EDIDs use their own bytes in an inline payload with
the same command/schema; the supplied YAML is preserved. HDMI Input commands on port 8082 are NOT
used. A successful POST is not proof of callback delivery.

Default port-0 hotplug, HDCP and frame-rate commands use the supplied YAML
files through send_vcomponent_command. Testcase EDIDs, different ports,
disconnected HPD and HDCP variants use send_vcomponent_payload with the same HDMI Output schema
and RAFT endpoint. Command dispatch logs the configuration/variant, endpoint
and HTTP acknowledgement. Missing YAMLs and rejected/failed POSTs fail explicitly.

EDID-dependent cases 01, 02, 03, 08, 09, 13 and 14 automatically send their required
configuration, rather than skipping behind DSDISPLAY_EDID_INJECTION_VERIFIED.
That old flag is no longer used. After each EDID POST (including restoration),
the suite polls readEDID until the exact expected decoded bytes are returned.
The response wait uses DSDISPLAY_EVENT_TIMEOUT (default 8 seconds); transport,
JSON-RPC or malformed-response errors fail immediately. An accepted POST with
no matching readback before the deadline also fails, never passes or skips.

These cases and case 21 send connected=true before their stimuli. If the
initial EDID is unavailable, they establish a designated allocated-vDevice
baseline of connected HDMI with EDID A and explicitly log that choice.
Otherwise EDID cases capture and restore the original 256-byte EDID.
The captured baseline is also re-sent and verified after connected=true,
so automatic EDID delivery cannot silently change the expected baseline.

DSDISPLAY_DELAYED_EDID_VERIFIED=1 is still required for cases 11/12 because
holding/suppressing automatic EDID delivery is not supplied by edid_read alone.
DSDISPLAY_HPD_DISCONNECT_VERIFIED=1 does not unblock case 10 without the
missing output-state controls. Do not set these merely to turn skips into passes.

Command-to-scenario mapping:
  edid_read          01, 02, 03, 08-14, 17 (plus baseline for 21)
  hotplug_state      baseline for 01/02/03/08/09/13/14/21; scenarios 10, 11, 12, 17
  hdcp_status        scenarios 17, 20
  frame_rate_changed scenario 21 (and combined scenario 17)
This is a dependency mapping, not a claim that blocked scenarios dispatch:
10/17 need output-state controls; 17/20 also need callback/readback/restoration
evidence. They remain skipped before unsupported or unsafe mutations.
Case 21 posts its frame-rate YAML and checks JSON health, but still skips the
full listener assertion without Display-attributed callback evidence.

The supplied Output commands do not expose output stop/start, VIC injection,
AVI property readback, setter-failure injection, or per-listener AIDL tracing.
Cases depending on these report SKIPPED with a reason; they cannot be claimed
as complete L3 AIDL coverage yet. Notification-driven AVI assertions likewise
need the mapped indirect route, setter trace and property readback.
The runner exits nonzero on test, setup or cleanup failure. Skips are counted
and listed separately and do not change the exit status, matching HDMI Input
and the uniformity contract. Exit 0 does NOT certify complete AIDL coverage:
automation must inspect skipped counts/lists when complete coverage is required.
Mode cases skip before mutation when initial mode/property readback and
restoration are unavailable; the runner does not assume VIDEO was the baseline.

Common initialization still probes reachability only; fixture configuration
is sent within the testcase so query-only cases do not acquire a new RAFT dependency.
The suite must run on an allocated device because HDMI Output and plugin
lifecycle commands can affect other clients. A full live run has not been
performed in this workspace; syntax/import and offline helper checks do not
establish vendor behavior.

