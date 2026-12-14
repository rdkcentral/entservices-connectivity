/**
* If not stated otherwise in this file or this component's LICENSE
* file the following copyright and licenses apply:
*
* Copyright 2026 RDK Management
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
**/

#pragma once

#include <cstdint>
#include <string>

namespace WPEFramework {
namespace Plugin {

/**
 * Formats device fields the way the legacy BTMgr/btrCore stack did, so getDeviceInfo and the pairing
 * events report the same values on the BTMgr and bluetooth-sdk backends. POD inputs only, so there is no
 * dependency on bluetooth-sdk types.
 */
class DevicePropertyFormat {
public:
    DevicePropertyFormat() = delete;

    // BlueZ modalias ("usb:vVVVVpPPPPdDDDD" or "bluetooth:v...") as "v:VVVV, p:PPPP, d:DDDD", as btrMgr does.
    // Empty when the modalias is empty, unrecognised or all zero.
    static std::string modalias(const std::string& rawModalias);

    // Version string made from the modalias device ID: "A.B.C.D" when the top nibble is set, else "B.C.D".
    // Empty when the device ID is 0.
    static std::string firmwareRevision(const std::string& rawModalias);

    // btrCore's name for the service of a 128-bit UUID, e.g. "Human Interface Device" for both 0x1812 and 0x1124.
    // "Not Identified" for services btrCore has no name for.
    static std::string profileName(const std::string& uuid);

    // btrCore's "vendor" of a device. It is not a manufacturer ID: BTMgr builds it from three characters
    // of the MAC address (the first of the fifth octet and both of the sixth), read as hex.
    static uint16_t vendorIdFromMac(const std::string& mac);
};

} // namespace Plugin
} // namespace WPEFramework
