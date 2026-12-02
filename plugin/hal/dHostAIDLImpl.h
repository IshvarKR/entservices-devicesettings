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
#pragma once

#include <cstdint>
#include <cstdio>
#include <dlfcn.h>
#include <iostream>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include <mutex>

#ifdef LOG_PRI
#undef LOG_PRI
#endif

#include "dHost.h"
#include "dsHost.h"
#include "dsError.h"
#include "dsUtl.h"
#include "dsTypes.h"

#include <WPEFramework/interfaces/IDeviceSettingsHost.h>
#include "DeviceSettingsTypes.h"

#include <binder/IServiceManager.h>
#include <binder/ProcessState.h>
#include <utils/StrongPointer.h>
#include <utils/String16.h>

#include <com/rdk/hal/hdmiinput/IHDMIInput.h>
#include <com/rdk/hal/hdmiinput/IHDMIInputManager.h>
#include <com/rdk/hal/hdmiinput/IHDMIInputController.h>
#include <com/rdk/hal/hdmioutput/IHDMIOutput.h>
#include <com/rdk/hal/hdmioutput/IHDMIOutputManager.h>
#include <com/rdk/hal/hdmioutput/IHDMIOutputController.h>
#include <com/rdk/hal/hdmioutput/IHDMIOutputControllerListener.h>
#include <com/rdk/hal/hdmioutput/BnHDMIOutputControllerListener.h>

using android::sp;
using android::defaultServiceManager;
using android::interface_cast;
using android::String16;
using android::ProcessState;

using namespace com::rdk::hal::hdmiinput;
using namespace com::rdk::hal::hdmioutput;

// MS12 Configuration constants
#ifndef MS12_CONFIG_BUF_SIZE
#define MS12_CONFIG_BUF_SIZE 256
#endif

// EDID constants
#ifndef EDID_MAX_DATA_SIZE
#define EDID_MAX_DATA_SIZE 1024
#endif

class dHostAIDLImpl : public hal::dHost::IPlatform {

    dHostAIDLImpl(const dHostAIDLImpl&) = delete;
    dHostAIDLImpl& operator=(const dHostAIDLImpl&) = delete;

public:
    dHostAIDLImpl();

    virtual ~dHostAIDLImpl();

    static dHostAIDLImpl*& getInstance();

    void InitialiseHAL();

    void DeInitialiseHAL();

    uint32_t GetEDID(uint8_t edId[], const uint16_t edIdLength) override;

    uint32_t GetMS12ConfigType(string &ms12Config) override;

    void setAllCallbacks(const CallbackBundle& bundle) override;

    void getPersistenceValue() override;

private:
    // AIDL Service state
    sp<IHDMIInput> m_aidlHdmiInput;
    sp<IHDMIOutput> m_aidlHdmiOutput;
    sp<IHDMIOutputController> m_aidlOutputController;
    sp<IHDMIOutputControllerListener> m_aidlOutputListener;
    std::mutex m_aidlMutex;
    std::mutex m_edidMutex;
    bool m_aidlInitialized{false};
    std::vector<uint8_t> m_cachedEdid;
    bool m_edidReceived{false};
    bool host_isPlatInitialized = false;

    class AidlOutputControllerListener : public BnHDMIOutputControllerListener {
    public:
        explicit AidlOutputControllerListener(dHostAIDLImpl* impl) : m_impl(impl) {}

        android::binder::Status onHotPlugDetectStateChanged(bool state) override;
        android::binder::Status onFrameRateChanged() override;
        android::binder::Status onHDCPStatusChanged(com::rdk::hal::hdmioutput::HDCPStatus hdcpStatus, com::rdk::hal::hdmioutput::HDCPProtocolVersion hdcpProtocolVersion) override;
        android::binder::Status onEDID(const std::vector<uint8_t>& edid) override;
        int32_t getInterfaceVersion() override { return 1000; }
        std::string getInterfaceHash() override { return "19404cdb282a1b4946d330b0bb3cafdfcec8680c"; }

    private:
        dHostAIDLImpl* m_impl;
    };

    sp<AidlOutputControllerListener> m_outputControllerListener;

    class AidlServiceDeathRecipient : public android::IBinder::DeathRecipient {
    public:
        explicit AidlServiceDeathRecipient(dHostAIDLImpl* impl) : m_impl(impl) {}
        void binderDied(const android::wp<android::IBinder>&) override;

    private:
        dHostAIDLImpl* m_impl;
    };

    sp<AidlServiceDeathRecipient> m_serviceDeathRecipient;

    void onAidlServiceDied();
    bool initializeAidlService();
};