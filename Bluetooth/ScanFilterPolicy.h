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
#include <vector>

namespace WPEFramework {
namespace Plugin {

/**
 * Reproduces the discovery filtering the legacy BTMgr/btrCore stack applied
 * to scan results, for backends (the Bluetooth SDK) that only expose BlueZ's
 * own SetDiscoveryFilter and therefore report every device BlueZ sees.
 *
 * BTMgr drops these devices inside btrCore_AddDeviceToScannedDevicesArr(), so
 * the BTMgr backend needs nothing from this class.
 *
 * Inputs are POD so the policy has no dependency on bluetooth-sdk types.
 */
class ScanFilterPolicy {
public:
    ScanFilterPolicy() = delete;

    // Mirrors BTRMGR_DEVICE_OP_TYPE_* as selected from the startScan "profile" string.
    enum class Mode {
        Default,        // no/unrecognised profile: no BlueZ filter; only RCUs are excluded, as in every mode
        AudioOutput,
        AudioInput,     // SMARTPHONE / TABLET
        Hid,
        AudioAndHid,
        Le
    };

    static Mode modeFromProfile(const std::string& profile);

    // RDK remote controls (GAP appearance 0x0180 or a known RCU OUI) are never reported by a scan, whatever its profile.
    static bool isRemoteControl(const std::string& mac, uint16_t appearance);

    // Google Stadia controller as btrCore identifies it: a Google OUI, or "Stadia" in the name. Needed because BlueZ
    // may report neither appearance nor the HID service UUID for it, e.g. after a reboot.
    static bool isStadiaGamepad(const std::string& mac, const std::string& name);

    // LE HID device whose auto-connect the plugin manages (BTMgr's LE action list): appearance 0x03C4, the HID over GATT
    // service UUID (0x1812) or a Stadia controller. Classic (non-zero class of device) devices and RDK remotes are excluded.
    static bool isLeHidDevice(const std::string& mac,
                              const std::string& name,
                              uint16_t appearance,
                              uint32_t classOfDevice,
                              const std::vector<std::string>& uuids);

    // Best-effort device type from BlueZ's Icon property (derived by BlueZ from class, appearance and UUIDs),
    // for devices DeviceTypeClassifier cannot place. Returns "UNKNOWN DEVICE" when the icon says nothing.
    static std::string deviceTypeFromIcon(const std::string& icon);

    // True when the legacy stack would not have reported this discovered device
    // for a scan started in `mode`. `deviceType` is a DeviceTypeClassifier string.
    // `typeSettled` is false when called from a discovery event: BlueZ may not have populated
    // class/appearance/UUIDs yet, so an unknown type must not hide the device for good.
    static bool shouldSkipDiscovered(Mode mode,
                                     const std::string& mac,
                                     const std::string& name,
                                     uint16_t appearance,
                                     const std::string& deviceType,
                                     bool typeSettled = true);

private:
    static bool hasOui(const std::string& mac, const char* const* ouis);
    static bool isAudioType(const std::string& deviceType);
    static bool isKnownGamepad(const std::string& mac, const std::string& name);
};

} // namespace Plugin
} // namespace WPEFramework
