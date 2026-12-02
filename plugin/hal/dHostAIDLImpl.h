// Out-of-line virtual destructor definition for RTTI/typeinfo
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
#include "dHost.h"
#include "dsHost.h"
#include "dsError.h"
#include "dsUtl.h"
#include "dsTypes.h"

#include <WPEFramework/interfaces/IDeviceSettingsHost.h>
#include "DeviceSettingsTypes.h"

// MS12 Configuration constants
#ifndef MS12_CONFIG_BUF_SIZE
#define MS12_CONFIG_BUF_SIZE 256
#endif

// EDID constants
#ifndef EDID_MAX_DATA_SIZE
#define EDID_MAX_DATA_SIZE 1024
#endif

class dHostAIDLImpl : public hal::dHost::IPlatform {

    // delete copy constructor and assignment operator
    dHostAIDLImpl(const dHostAIDLImpl&) = delete;
    dHostAIDLImpl& operator=(const dHostAIDLImpl&) = delete;

public:
    dHostAIDLImpl();

    virtual ~dHostAIDLImpl();

    // Singleton getInstance method - following VideoPort/HDMIIn pattern
    static dHostAIDLImpl*& getInstance();

    void InitialiseHAL();

    void DeInitialiseHAL();

    uint32_t GetEDID(uint8_t edId[], const uint16_t edIdLength) override;

    uint32_t GetMS12ConfigType(string &ms12Config) override;

    void setAllCallbacks(const CallbackBundle& bundle) override;

    void getPersistenceValue() override;
};