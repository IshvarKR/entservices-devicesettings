# DS-Display Architecture

## Purpose

DS-Display is a DeviceSettings component that exposes HDMI output display information, configuration, and notifications through `Exchange::IDeviceSettingsDisplay`. It is aggregated by the DeviceSettings Thunder plugin rather than deployed as an independent plugin.

The component supports two hardware backends:

- **AIDL HAL:** Uses the Polaris HDMI Output and Panel Control Binder services.
- **Legacy DS HAL:** Uses dynamically resolved `dsDisplay*` and `dsVideoPort*` APIs from `RDK_DSHAL_NAME`.

The backend is selected at runtime. If `IHDMIOutputManager` is published, `Display::Create()` constructs `dDisplayAIDLImpl`; otherwise it constructs `dDisplayImpl`.

## System Architecture

```mermaid
flowchart TB
    Client[Client application]
    Thunder[Thunder Core]
    Display_Service[Display Service]

    subgraph Plugin[DeviceSettings plugin process]
        DS[DeviceSettings/Display]
        Factory{isAIDLServiceAvailable?}
        AIDL[dDisplayAIDLImpl]
        Legacy[dDisplayImpl]
    end

    subgraph Polaris[Polaris AIDL services]
        Output[IHDMIOutput]
        Panel[IPanelOutput]
    end

    subgraph RDKV[Legacy RDK-V HAL]
        DSHAL[dsDisplay APIs]
    end

    Client <-->|COM-RPC / generated JSON-RPC| Thunder
    Thunder <--> Display_Service
    Display_Service <--> DS
    DS <--> Factory
    Factory -->|yes| AIDL
    Factory -->|no| Legacy
    AIDL <--> Output
    AIDL <--> Panel
    Legacy <--> DSHAL
```

## Component Responsibilities

| Component | Responsibility |
| --- | --- |
| `DeviceSettings` | Manages Thunder lifecycle, aggregates `IDeviceSettingsDisplay`, and registers its notification sinks. |
| `DeviceSettingsImp` | Implements the public Exchange interface and delegates Display operations to the component implementation. |
| `DeviceSettingsDisplayImpl` | Owns the `Display` facade, manages client notification registrations, and dispatches HAL events. |
| `Display` | Provides a backend-independent API, installs callback functions, and selects the AIDL or legacy backend. |
| `hal::dDisplay::IPlatform` | Defines the common lifecycle, query, and configuration contract. |
| `dDisplayAIDLImpl` | Maps the common contract to HDMI Output, Panel Control, and related AIDL services. |
| `dDisplayImpl` | Maps the common contract to legacy `dsDisplay*` and `dsVideoPort*` functions loaded from the DS HAL library. |

## Public Operations

| Exchange operation | Facade operation | AIDL mapping | Legacy mapping |
| --- | --- | --- | --- |
| Get display handle | `GetDisplay(type, index)` | `IHDMIOutputManager::getHDMIOutputIds()` / `getHDMIOutput()` | `dsGetDisplay()` |
| Get display EDID | `GetDisplayEdid(handle)` | `IHDMIOutputControllerListener::onEDID()` (cached) | `dsGetEDID()` |
| Get display EDID bytes | `GetDisplayEdidBytes(handle)` | Cached EDID from listener | `dsGetEDIDBytes()` |
| Get aspect ratio | `GetDisplayAspectRatio(handle)` | `IHDMIOutput::getProperty(VIC)` mapped to aspect ratio | `dsGetDisplayAspectRatio()` |
| Set ALLM (Auto Low Latency Mode) | `SetAllmEnabled(handle, enabled)` | Not defined in AIDL HAL (rdk-halif-aidl #625) | `dsSetAllmEnabled()` |
| Set AVI content type | `SetAVIContentType(handle, type)` | `IHDMIOutputController::setProperty(CONTENT_TYPE)` | `dsSetAVIContentType()` |
| Set AVI scan information | `SetAVIScanInformation(handle, info)` | `IHDMIOutputController::setProperty(SCAN_INFORMATION)` | `dsSetAVIScanInformation()` |

## Event Mapping

| Exchange notification | AIDL source | Legacy source |
| --- | --- | --- |
| `OnDisplayRxSense` | `IHDMIOutputControllerListener::onHotPlugDetectStateChanged()` | `dsRegisterDisplayEventCallback()` → `dsDISPLAY_EVENT_RXSENSE_ON/OFF` |
| `OnDisplayHDCPStatus` | `IHDMIOutputControllerListener::onHDCPStatusChanged()` | `dsRegisterDisplayEventCallback()` → `dsDISPLAY_EVENT_HDCP_*` |
| `OnDisplayHDMIHotPlug` | `IHDMIOutputControllerListener::onHotPlugDetectStateChanged()` | `dsRegisterDisplayEventCallback()` → `dsDISPLAY_EVENT_CONNECTED/DISCONNECTED` |

## Class Diagram

```mermaid
classDiagram
    class DeviceSettings {
        -IDeviceSettingsDisplay* _mDeviceSettingsDisplay
        +Initialize(IShell*) string
        +Deinitialize(IShell*) void
    }

    class IDeviceSettingsDisplay {
        <<Exchange interface>>
        +Register(clientName, notification) hresult
        +Unregister(notification) hresult
        +GetDisplay(portType, index, handle) hresult
        +GetDisplayEdid(handle, edId) hresult
        +GetDisplayEdidBytes(handle, edIdBytes, length) hresult
        +GetDisplayAspectRatio(handle, aspectRatio) hresult
        +SetAllmEnabled(handle, enabled) hresult
        +SetAVIContentType(handle, type) hresult
        +SetAVIScanInformation(handle, info) hresult
    }

    class DeviceSettingsImp {
        -DeviceSettingsDisplayImpl* _displaySettings
    }

    class DeviceSettingsDisplayImpl {
        -Display _display
        -notificationList _DisplayNotifications
        -notificationList _DisplayHDMIHotPlugNotifications
        +Register(clientName, notification) hresult
        +Unregister(notification) hresult
        +dispatchDisplayEvent()
        +dispatchDisplayHDMIHotPlugEvent()
    }

    class Display {
        -shared_ptr~IPlatform~ _platform
        -INotification& _parent
        +Create(parent)$ Display
        +Platform_init() void
        +GetDisplay(type, index, handle) uint32
        +GetDisplayEdid(handle, edId) uint32
        +GetDisplayEdidBytes(handle, edIdBytes) uint32
        +GetDisplayAspectRatio(handle, aspectRatio) uint32
        +SetAllmEnabled(handle, enabled) uint32
        +SetAVIContentType(handle, type) uint32
        +SetAVIScanInformation(handle, info) uint32
    }

    class DisplayNotification {
        <<Display::INotification>>
        +OnDisplayRxSense(displayEvent) void
        +OnDisplayHDCPStatus(hdcpStatus) void
        +OnDisplayHDMIHotPlug(displayEvent) void
    }

    class IPlatform {
        <<interface>>
        +InitialiseHAL() void
        +DeInitialiseHAL() void
        +setAllCallbacks(bundle) void
        +getPersistenceValue() void
        +GetDisplay(type, index, handle)* uint32
        +GetDisplayEdid(handle, edId)* uint32
        +GetDisplayEdidBytes(handle, edIdBytes)* uint32
        +GetDisplayAspectRatio(handle, aspectRatio)* uint32
        +SetAllmEnabled(handle, enabled)* uint32
        +SetAVIContentType(handle, type)* uint32
        +SetAVIScanInformation(handle, info)* uint32
    }

    class dDisplayAIDLImpl {
        -sp~Manager~ _manager
        -sp~PanelOutput~ _panel
        -vector~Device~ _devices
        -map~handle, edid~ _edidCache
        +IsAvailable()$ bool
        -OpenDevice(id) Device
        -CloseDevice(device) void
        -FindDevice(handle) Device
        -GetEdid(device) vector~uint8~
    }

    class ControllerListener {
        +onHotPlugDetectStateChanged(connected) Status
        +onHDCPStatusChanged(status, version) Status
        +onEDID(edid) Status
    }

    class EventListener {
        +onStateChanged(oldState, newState) Status
    }

    class dDisplayImpl {
        +resolve(library, symbol)$ void*
        -registerDisplayEventCallbacks() void
        -static callbacks for HAL events
    }

    class Device {
        Output::Id id
        sp~Output~ output
        sp~Controller~ controller
        sp~ControllerListener~ controllerListener
        sp~EventListener~ eventListener
        bool startedByUs
    }

    DeviceSettings o-- IDeviceSettingsDisplay : aggregates
    DeviceSettingsImp ..|> IDeviceSettingsDisplay
    DeviceSettingsImp *-- DeviceSettingsDisplayImpl
    DeviceSettingsDisplayImpl *-- Display
    DeviceSettingsDisplayImpl ..|> DisplayNotification
    Display --> DisplayNotification : callbacks
    Display o-- IPlatform
    dDisplayAIDLImpl ..|> IPlatform
    dDisplayImpl ..|> IPlatform
    dDisplayAIDLImpl *-- ControllerListener
    dDisplayAIDLImpl *-- EventListener
    dDisplayAIDLImpl *-- Device
```

## Initialization And Backend Selection

```mermaid
sequenceDiagram
    participant TC as ThunderCore
    participant Display_Service as Display Service
    participant DS as DeviceSettings plugin
    participant SM as Binder ServiceManager
    participant AIDL as dDisplayAIDLImpl
    participant Legacy as dDisplayImpl

    TC->>DS: Load and initialize plugin
    Display_Service->>DS: Connect to DeviceSettings
    DS->>SM: checkService(IHDMIOutputManager::serviceName)
    alt AIDL manager is available
        SM-->>DS: manager binder
        DS->>AIDL: construct and initialize
        AIDL->>SM: acquire manager and panel
        AIDL->>AIDL: start Binder thread pool
    else AIDL manager is unavailable
        SM-->>DS: null
        DS->>Legacy: construct and initialize
        Legacy->>Legacy: resolve and call dsDisplayInit
    end
    DS->>DS: DeviceSettingsImp::Configure() calls InitialiseHAL()
```

## Query Call Flow

The following flow applies to handle retrieval, EDID queries, and property reads. The facade does not expose backend-specific types to upper layers.

```mermaid
sequenceDiagram
    actor Client
    participant TC as ThunderCore
    participant Display_Service as Display Service
    participant DS as DeviceSettings plugin
    participant Adapter as AIDL or legacy adapter
    participant HAL as AIDL service or DS HAL

    Client->>TC: Display query (GetDisplay, GetDisplayEdid, etc.)
    TC->>Display_Service: Route request
    Display_Service->>DS: IDeviceSettingsDisplay query
    DS->>Adapter: Query display handle, EDID, or property
    Adapter->>HAL: Backend-specific API calls
    HAL-->>Adapter: Handles, EDID bytes, or property values
    Adapter-->>DS: Result and Core error code
    DS-->>Display_Service: hresult
    Display_Service-->>TC: Response
    TC-->>Client: Query result
```

## Configuration Call Flow

AIDL and legacy backends support setting AVI content type and scan information. ALLM is not supported on AIDL.

```mermaid
sequenceDiagram
    participant TC as ThunderCore
    participant Display_Service as Display Service
    participant DS as DeviceSettings plugin
    participant Adapter as dDisplayAIDLImpl or dDisplayImpl
    participant Controller as IHDMIOutputController or DS HAL

    TC->>Display_Service: SetAVIContentType or SetAVIScanInformation
    Display_Service->>DS: Configuration request
    DS->>Adapter: SetAVIContentType(handle, type) or SetAVIScanInformation(handle, info)
    Adapter->>Controller: Backend-specific setter
    Controller-->>Adapter: Applied or failure
    Adapter-->>DS: Core error code
    DS-->>Display_Service: hresult
    Display_Service-->>TC: Response
    TC-->>Client: Result
```

## Asynchronous Event Flow

Events from the HDMI Output HAL are translated to Display notification types and dispatched to registered clients.

```mermaid
sequenceDiagram
    participant HAL as AIDL listener or DS callback
    participant Adapter as HAL adapter
    participant DS as DeviceSettings plugin
    participant Display_Service as Display Service
    participant TC as ThunderCore
    participant Sink as Registered INotification clients

    HAL-->>Adapter: connection, HDCP, EDID, or state event
    Adapter->>Adapter: convert HAL types to Exchange types
    Adapter-->>DS: Display event (OnDisplayRxSense, OnDisplayHDCPStatus, OnDisplayHDMIHotPlug)
    DS->>DS: Dispatch to registered notification clients
    loop each registered client
        DS-->>Display_Service: corresponding OnDisplay notification
        Display_Service-->>TC: Forward notification
        TC-->>Sink: Deliver notification
    end
```

## Threading And Ownership

- `DeviceSettingsDisplayImpl` protects notification registration with `_callbackLock` and holds an Exchange reference for each registered client.
- Event dispatch copies and `AddRef`s the client list before invoking callbacks, avoiding callbacks while the registration lock is held.
- `dDisplayAIDLImpl` protects device open/close, EDID caching, and property access with `_adminLock`.
- EDID arrival is signaled via `_edidCv` condition variable; `GetEdid()` waits with a timeout when a sink is connected but the EDID has not arrived yet.
- AIDL Binder callbacks run on the Binder thread pool started during adapter initialization.
- The AIDL adapter retains open `IHDMIOutput` devices and controllers while Display is active, releasing them in reverse order at cleanup.
- The legacy adapter serializes DS HAL operations with `dsDisplayLock` and stores callback functions in its callback bundle bridge.

## Failure And Fallback Behavior

- AIDL selection occurs only when `IHDMIOutputManager` is available during factory execution.
- If it is unavailable, construction falls back to the legacy DS HAL implementation.
- AIDL method failures are translated to `Core::ERROR_UNAVAILABLE`, `Core::ERROR_BAD_REQUEST`, or `Core::ERROR_GENERAL` as appropriate.
- Property setters may fail if the device is not open or if the platform does not support the property.
- EDID queries wait briefly for arrival (1 second timeout) when a sink is connected but the EDID callback has not been received.
- Runtime loss of an AIDL service is reported by subsequent method failures; backend selection is not changed for an already constructed facade.

## EDID Caching And Persistence

- **Legacy backend:** EDID is cached in `dDisplayImpl` after the first successful `dsGetEDID()` call, and cleared on `dsDISPLAY_EVENT_DISCONNECTED`.
- **AIDL backend:** EDID is delivered asynchronously by the `IHDMIOutputControllerListener::onEDID()` callback and cached in `dDisplayAIDLImpl::_edidCache` per device handle.
- Queries check the cache first; if not cached and a sink is connected, the AIDL backend waits briefly for the callback before returning an error.

## Build Integration

AIDL support is compiled only when CMake finds all required generated interfaces and libraries:

- HDMI Output 0.2 headers and library
- Panel Control 0.2 headers and library
- Common AIDL property types
- Android Binder headers, `libbinder`, and `libutils`

When found, the implementation target defines `ENABLE_DISPLAY_AIDL`, adds `dDisplayAIDLImpl.cpp`, and uses C++17 for generated `std::optional` and `std::variant` types. If any artifact is absent, the target remains legacy-only.
