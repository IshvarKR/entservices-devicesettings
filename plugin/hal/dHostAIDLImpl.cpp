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
#include "dHostAIDLImpl.h"
using namespace std;
using namespace WPEFramework;
using namespace plugin::hal;

dHostAIDLImpl::dHostAIDLImpl()
{
    DSLOG_INFO("Constructor");
    getInstance() = this; // Set static instance for callback access
}

dHostAIDLImpl::~dHostAIDLImpl()
{
    DSLOG_INFO("Destructor");
    getInstance() = nullptr; // Clear static instance
}

// Singleton getInstance method - following VideoPort/HDMIIn pattern
dHostAIDLImpl*& dHostAIDLImpl::getInstance()
{
    static dHostAIDLImpl* instance = nullptr;
    return instance;
}

void dHostAIDLImpl::InitialiseHAL()
{
}

void dHostAIDLImpl::DeInitialiseHAL()
{
}

uint32_t dHostAIDLImpl::GetEDID(uint8_t edId[], const uint16_t edIdLength)
{

}

uint32_t dHostAIDLImpl::GetMS12ConfigType(string &ms12Config)
{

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
