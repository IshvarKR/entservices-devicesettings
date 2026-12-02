/*
 * If not stated otherwise in this file or this component's LICENSE file the
 * following copyright and licenses apply:
 *
 * Copyright 2025 RDK Management
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include "dHostAIDLImpl.h"
#include "DeviceSettingsLogger.h"
#include "DeviceSettingsTypes.h"

using namespace std;
using namespace WPEFramework;

// Static global variables
static int host_isInitialized = 0;
static int host_isPlatInitialized = 0;

dHostAIDLImpl::dHostAIDLImpl()
{
    DSLOG_INFO("Constructor");
    getInstance() = this;
    InitialiseHAL();
}

dHostAIDLImpl::~dHostAIDLImpl()
{
    DSLOG_INFO("Destructor");
    DeInitialiseHAL();
    getInstance() = nullptr;
}

dHostAIDLImpl*& dHostAIDLImpl::getInstance()
{
    static dHostAIDLImpl* instance = nullptr;
    return instance;
}

void dHostAIDLImpl::InitialiseHAL()
{
    if (!host_isPlatInitialized) {
        DSLOG_INFO("<dsHost AIDL>");
        if (initializeAidlService()) {
            host_isPlatInitialized = 1;
            DSLOG_INFO(" AIDL HDMIInput service initialized successfully");
        } else {
            DSLOG_WARN(" Failed to initialize AIDL HDMIInput service, falling back to DS HAL");
        }
        getPersistenceValue();
    }
}

void dHostAIDLImpl::DeInitialiseHAL()
{
    if (host_isPlatInitialized) {
        host_isPlatInitialized = 0;
        DSLOG_INFO(" dsHost HAL de-initialized successfully");
    }
}

uint32_t dHostAIDLImpl::GetEDID(uint8_t edId[], const uint16_t edIdLength)
{
    uint32_t retCode = WPEFramework::Core::ERROR_GENERAL;
    DSLOG_INFO(" edIdLength=%u", edIdLength);

    if (m_aidlHdmiInput != nullptr) {
        std::vector<uint8_t> edidVector;
        bool success = false;
        android::binder::Status status = m_aidlHdmiInput->getEDID(&edidVector, &success);
        
        if (status.isOk() && success && edidVector.size() <= edIdLength) {
            memcpy(edId, edidVector.data(), edidVector.size());
            retCode = WPEFramework::Core::ERROR_NONE;
            DSLOG_INFO(" SUCCESS - copied %zu bytes from AIDL", edidVector.size());
        } else if (status.isOk() && success && edidVector.size() > edIdLength) {
            DSLOG_ERR(" Buffer too small - required %zu bytes, provided %u", edidVector.size(), edIdLength);
            retCode = WPEFramework::Core::ERROR_BAD_REQUEST;
        } else {
            DSLOG_WARN(" AIDL getEDID failed, falling back to DS HAL");
        }
    }

    return retCode;
}

uint32_t dHostAIDLImpl::GetMS12ConfigType(string &ms12Config)
{
    uint32_t retCode = WPEFramework::Core::ERROR_GENERAL;
    
    try {
        ms12Config = device::HostPersistence::getInstance().getDefaultProperty("MS12.Config.Type");
        DSLOG_INFO(" SUCCESS - ms12Config='%s'", ms12Config.c_str());
        retCode = WPEFramework::Core::ERROR_NONE;
    } catch (const std::exception& e) {
        DSLOG_WARN(" Failed to retrieve config from default persistence: %s", e.what());
        ms12Config = "CONFIG_NONE";
        retCode = WPEFramework::Core::ERROR_NONE;
    } catch (...) {
        DSLOG_WARN(" Unknown error retrieving config from default persistence");
        ms12Config = "CONFIG_NONE";
        retCode = WPEFramework::Core::ERROR_NONE;
    }
    
    return retCode;
}

void dHostAIDLImpl::setAllCallbacks(const CallbackBundle& bundle)
{
    ENTRY_LOG;
    if (host_isPlatInitialized && !host_isInitialized) {
        host_isInitialized = 1;
        DSLOG_INFO("Host platform callback Initialization done");
    }
    EXIT_LOG;
}

void dHostAIDLImpl::getPersistenceValue()
{
    ENTRY_LOG;
    EXIT_LOG;
}


bool dHostAIDLImpl::initializeAidlService()
{
    std::lock_guard<std::mutex> lock(m_aidlMutex);
    
    try {
        android::ProcessState::initWithDriver("/dev/binder");
        android::sp<android::IServiceManager> sm = android::defaultServiceManager();
        
        if (sm == nullptr) {
            DSLOG_ERR("Failed to get service manager");
            return false;
        }

        android::String16 hdmiInputName("com.rdk.hal.hdmiinput.IHDMIInput");
        m_aidlHdmiInput = interface_cast<IHDMIInput>(sm->getService(hdmiInputName));
        
        if (m_aidlHdmiInput == nullptr) {
            DSLOG_WARN("AIDL HDMIInput service not available");
            return false;
        }

        m_controllerListener = new AidlControllerListener(this);
        m_serviceDeathRecipient = new AidlServiceDeathRecipient(this);
        
        if (m_aidlHdmiInput->asBinder() != nullptr) {
            m_aidlHdmiInput->asBinder()->linkToDeath(m_serviceDeathRecipient);
        }

        m_aidlInitialized = true;
        DSLOG_INFO("AIDL HDMIInput service initialized successfully");
        return true;
    } catch (const std::exception& e) {
        DSLOG_ERR("Exception initializing AIDL service: %s", e.what());
        return false;
    } catch (...) {
        DSLOG_ERR("Unknown exception initializing AIDL service");
        return false;
    }
}

void dHostAIDLImpl::onAidlServiceDied()
{
    std::lock_guard<std::mutex> lock(m_aidlMutex);
    DSLOG_WARN("AIDL HDMIInput service died");
    m_aidlHdmiInput = nullptr;
    m_aidlInitialized = false;
}

android::binder::Status dHostAIDLImpl::AidlControllerListener::onHotPlugDetectStateChanged(bool state)
{
    DSLOG_INFO("HDMIInput hot plug detect state changed: %s", state ? "connected" : "disconnected");
    return android::binder::Status::ok();
}

android::binder::Status dHostAIDLImpl::AidlControllerListener::onFrameRateChanged()
{
    DSLOG_INFO("HDMIInput frame rate changed");
    return android::binder::Status::ok();
}

android::binder::Status dHostAIDLImpl::AidlControllerListener::onHDCPStatusChanged(
    HDCPStatus hdcpStatus, HDCPProtocolVersion hdcpProtocolVersion)
{
    DSLOG_INFO("HDMIInput HDCP status changed");
    return android::binder::Status::ok();
}

android::binder::Status dHostAIDLImpl::AidlControllerListener::onEDID(const std::vector<uint8_t>& edid)
{
    DSLOG_INFO("HDMIInput EDID received, size: %zu bytes", edid.size());
    return android::binder::Status::ok();
}

void dHostAIDLImpl::AidlServiceDeathRecipient::binderDied(const android::wp<android::IBinder>&)
{
    if (m_impl != nullptr) {
        m_impl->onAidlServiceDied();
    }
}

