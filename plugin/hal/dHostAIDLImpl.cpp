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

#include "dsHost.h"
#include "dsError.h"
#include "dsUtl.h"
#include "dsTypes.h"

#include "dHostAIDLImpl.h"
#include "DeviceSettingsLogger.h"
#include "DeviceSettingsTypes.h"
#include <dlfcn.h>

#include <WPEFramework/interfaces/IDeviceSettingsHost.h>
#include "DeviceSettingsTypes.h"

#include <binder/IServiceManager.h>
#include <binder/ProcessState.h>
#include <utils/StrongPointer.h>
#include <utils/String16.h>

using android::defaultServiceManager;
using android::interface_cast;
using android::String16;
using android::ProcessState;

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

    if (profileType == STB) {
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
        DSLOG_WARN(" Profile type: %d. Taking TV path as default", profileType);
        if (m_aidlHdmiInput != nullptr) {
            try {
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
            } catch (const std::exception& e) {
                DSLOG_ERR(" Exception in AIDL GetEDID: %s", e.what());
            }
        } else {
            DSLOG_WARN(" AIDL HDMIInput service not available");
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
        sp<IHDMIInputManager> hdmiInputManager = android::interface_cast<IHDMIInputManager>(sm->checkService(android::String16(IHDMIInputManager::serviceName().c_str())));
        if (hdmiInputManager != nullptr) {
            // Get list of HDMI Input IDs
            std::vector<IHDMIInput::Id> inputIds;
            android::binder::Status status = hdmiInputManager->getHDMIInputIds(&inputIds);

            if (status.isOk() && !inputIds.empty()) {
                // Get the first HDMI Input instance (typically ID=0)
                status = hdmiInputManager->getHDMIInput(inputIds[0], &m_aidlHdmiInput);
            }
        }

        if (m_aidlHdmiInput == nullptr) {
            DSLOG_WARN("AIDL HDMIInput service not available");
            return false;
        }

        // For STB profile: Get IHDMIOutputManager to access IHDMIOutput
        sp<IHDMIOutputManager> hdmiOutputManager = android::interface_cast<IHDMIOutputManager>(
            sm->checkService(android::String16(IHDMIOutputManager::serviceName().c_str())));

        if (hdmiOutputManager != nullptr) {
            // Get list of HDMI Output IDs
            std::vector<IHDMIOutput::Id> outputIds;
            android::binder::Status status = hdmiOutputManager->getHDMIOutputIds(&outputIds);

            if (status.isOk() && !outputIds.empty()) {
                // Get the first HDMI Output instance (typically ID=0)
                status = hdmiOutputManager->getHDMIOutput(outputIds[0], &m_aidlHdmiOutput);

                if (status.isOk() && m_aidlHdmiOutput != nullptr) {
                    // Create the listener for EDID notifications
                    m_outputControllerListener = new AidlOutputControllerListener(this);

                    m_outputControllerListener->setHDMIOutput(m_aidlHdmiOutput);
                    // Register the listener with IHDMIOutput::open()
                    // This call returns an IHDMIOutputController handle that we store
                    status = m_aidlHdmiOutput->open(m_outputControllerListener, &m_aidlOutputController);

                    if (status.isOk() && m_aidlOutputController != nullptr) {
                        DSLOG_INFO("Successfully registered EDID listener with IHDMIOutput::open()");
                    } else {
                        DSLOG_WARN("Failed to register listener with IHDMIOutput::open(): %s", 
                                   status.toString8().string());
                        m_aidlHdmiOutput = nullptr;
                        m_outputControllerListener = nullptr;
                    }
                } else {
                    DSLOG_WARN("Failed to get IHDMIOutput instance: %s", status.toString8().string());
                }
            } else {
                DSLOG_WARN("No HDMI Output IDs available or failed to retrieve: %s", 
                           status.toString8().string());
            }
        } else {
            DSLOG_WARN("AIDL IHDMIOutputManager service not available");
        }

        m_serviceDeathRecipient = new AidlServiceDeathRecipient(this);
        
        if (hdmiInputManager != nullptr && android::IInterface::asBinder(hdmiInputManager) != nullptr) {
            android::IInterface::asBinder(hdmiInputManager)->linkToDeath(m_serviceDeathRecipient);
        }
        if (hdmiOutputManager != nullptr && android::IInterface::asBinder(hdmiOutputManager) != nullptr) {
            android::IInterface::asBinder(hdmiOutputManager)->linkToDeath(m_serviceDeathRecipient);
        }

        m_aidlInitialized = true;
        DSLOG_INFO("AIDL service initialization completed (HDMIInput=%s, HDMIOutput listener=%s)", 
                   m_aidlHdmiInput ? "OK" : "FAILED",
                   m_aidlOutputController ? "REGISTERED" : "NOT_REGISTERED");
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
    DSLOG_WARN("AIDL service died - cleaning up resources");

    // Close the output controller if it's registered
    if (m_aidlOutputController != nullptr && m_aidlHdmiOutput != nullptr) {
        try {
            bool closeResult = false;
            android::binder::Status status = m_aidlHdmiOutput->close(m_aidlOutputController, &closeResult);
            if (status.isOk()) {
                DSLOG_INFO("Successfully closed IHDMIOutputController");
            } else {
                DSLOG_WARN("Error closing IHDMIOutputController: %s", status.toString8().string());
            }
        } catch (const std::exception& e) {
            DSLOG_ERR("Exception closing output controller: %s", e.what());
        }
        m_aidlOutputController = nullptr;
    }

    m_aidlHdmiInput = nullptr;
    m_aidlHdmiOutput = nullptr;
    m_outputControllerListener = nullptr;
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
    com::rdk::hal::hdmioutput::HDCPStatus hdcpStatus,
    com::rdk::hal::hdmioutput::HDCPProtocolVersion hdcpProtocolVersion)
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
        DSLOG_WARN("TV or unknown profile: EDID notification ignored, use getEDID() method");
    }

    return android::binder::Status::ok();
}

void dHostAIDLImpl::AidlServiceDeathRecipient::binderDied(const android::wp<android::IBinder>&)
{
    if (m_impl != nullptr) {
        m_impl->onAidlServiceDied();
    }
}

