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
#include <dlfcn.h>

using namespace std;
using namespace WPEFramework;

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
            host_isPlatInitialized = true;
            DSLOG_INFO(" AIDL service initialized successfully");
        } else {
            DSLOG_WARN(" Failed to initialize AIDL service.");
        }
        getPersistenceValue();
    }
}

void dHostAIDLImpl::DeInitialiseHAL()
{
    if (host_isPlatInitialized) {
        host_isPlatInitialized = false;
        DSLOG_INFO(" dsHost HAL de-initialized successfully");
    }
}

uint32_t dHostAIDLImpl::GetEDID(uint8_t edId[], const uint16_t edIdLength)
{
    uint32_t retCode = WPEFramework::Core::ERROR_GENERAL;
    DSLOG_INFO(" edIdLength=%u, profileType=%d (TV=%d, STB=%d)", edIdLength, profileType, TV, STB);

    if (m_aidlHdmiInput != nullptr) {
        try {
            if (profileType == TV) {
                // TV Profile: Fetch EDID directly from IHDMIInput.getEDID()
                DSLOG_INFO(" Using TV profile - fetching EDID directly from IHDMIInput");
                std::vector<uint8_t> edidVector;
                bool success = false;
                android::binder::Status status = m_aidlHdmiInput->getEDID(&edidVector, &success);
                
                if (status.isOk() && success && edidVector.size() <= edIdLength) {
                    memcpy(edId, edidVector.data(), edidVector.size());
                    retCode = WPEFramework::Core::ERROR_NONE;
                    DSLOG_INFO(" SUCCESS - copied %zu bytes from AIDL TV getEDID()", edidVector.size());
                } else if (status.isOk() && success && edidVector.size() > edIdLength) {
                    DSLOG_ERR(" Buffer too small - required %zu bytes, provided %u", edidVector.size(), edIdLength);
                    retCode = WPEFramework::Core::ERROR_BAD_REQUEST;
                } else {
                    DSLOG_WARN(" AIDL getEDID failed for TV profile, falling back to DS HAL");
                }
            } else if (profileType == STB) {
                // STB Profile: EDID received through onEDID() callback notification
                DSLOG_INFO(" Using STB profile - waiting for EDID from onEDID() notification");
                {
                    std::lock_guard<std::mutex> edidLock(m_edidMutex);
                    if (m_edidReceived && m_cachedEdid.size() <= edIdLength) {
                        memcpy(edId, m_cachedEdid.data(), m_cachedEdid.size());
                        retCode = WPEFramework::Core::ERROR_NONE;
                        DSLOG_INFO(" SUCCESS - copied %zu bytes from cached EDID notification", m_cachedEdid.size());
                    } else if (m_edidReceived && m_cachedEdid.size() > edIdLength) {
                        DSLOG_ERR(" Buffer too small - required %zu bytes, provided %u", m_cachedEdid.size(), edIdLength);
                        retCode = WPEFramework::Core::ERROR_BAD_REQUEST;
                    } else {
                        DSLOG_WARN(" EDID not yet received from notification on STB profile");
                    }
                }
            } else {
                DSLOG_WARN(" Unknown profile type: %d, trying TV path as default", profileType);
                std::vector<uint8_t> edidVector;
                bool success = false;
                android::binder::Status status = m_aidlHdmiInput->getEDID(&edidVector, &success);
                
                if (status.isOk() && success && edidVector.size() <= edIdLength) {
                    memcpy(edId, edidVector.data(), edidVector.size());
                    retCode = WPEFramework::Core::ERROR_NONE;
                    DSLOG_INFO(" SUCCESS - copied %zu bytes from AIDL default getEDID()", edidVector.size());
                } else if (status.isOk() && success && edidVector.size() > edIdLength) {
                    DSLOG_ERR(" Buffer too small - required %zu bytes, provided %u", edidVector.size(), edIdLength);
                    retCode = WPEFramework::Core::ERROR_BAD_REQUEST;
                }
            }
        } catch (const std::exception& e) {
            DSLOG_ERR(" Exception in AIDL GetEDID: %s", e.what());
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
        android::sp<android::IServiceManager> sm = android::defaultServiceManager();
        
        if (sm == nullptr) {
            DSLOG_ERR("Failed to get service manager");
            return false;
        }

        // Get HDMIInput service for direct EDID retrieval (TV profile)
        m_aidlHdmiInput = sm->checkService(android::String16(IHDMIInput::serviceName().c_str()));
        
        if (m_aidlHdmiInput == nullptr) {
            DSLOG_WARN("AIDL HDMIInput service not available");
            return false;
        }

        // For STB profile: Register listener for EDID notifications from output controller
        m_outputControllerListener = new AidlOutputControllerListener(this);
        
        // Note: The output controller registration would typically happen
        // through a different mechanism or via system integration.
        // This listener is ready to receive onEDID() callbacks.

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

android::binder::Status dHostAIDLImpl::AidlOutputControllerListener::onHotPlugDetectStateChanged(bool state)
{
    DSLOG_INFO("HDMIOutput hot plug detect state changed: %s", state ? "connected" : "disconnected");
    return android::binder::Status::ok();
}

android::binder::Status dHostAIDLImpl::AidlOutputControllerListener::onFrameRateChanged()
{
    DSLOG_INFO("HDMIOutput frame rate changed");
    return android::binder::Status::ok();
}

android::binder::Status dHostAIDLImpl::AidlOutputControllerListener::onHDCPStatusChanged(
    HDCPStatus hdcpStatus, HDCPProtocolVersion hdcpProtocolVersion)
{
    DSLOG_INFO("HDMIOutput HDCP status changed");
    return android::binder::Status::ok();
}

android::binder::Status dHostAIDLImpl::AidlOutputControllerListener::onEDID(const std::vector<uint8_t>& edid)
{
    DSLOG_INFO("HDMIOutput EDID received, size: %zu bytes, profileType=%d (TV=%d, STB=%d)", 
               edid.size(), profileType, TV, STB);
    
    if (m_impl != nullptr && profileType == STB) {
        // For STB profile, cache the EDID received through notification
        std::lock_guard<std::mutex> edidLock(m_impl->m_edidMutex);
        m_impl->m_cachedEdid = edid;
        m_impl->m_edidReceived = true;
        DSLOG_INFO("STB profile: EDID cached, %zu bytes available for GetEDID()", edid.size());
    } else if (profileType != STB) {
        DSLOG_DEBUG("TV or unknown profile: EDID notification ignored, use getEDID() method");
    }
    
    return android::binder::Status::ok();
}

void dHostAIDLImpl::AidlServiceDeathRecipient::binderDied(const android::wp<android::IBinder>&)
{
    if (m_impl != nullptr) {
        m_impl->onAidlServiceDied();
    }
}

