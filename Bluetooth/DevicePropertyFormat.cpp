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

#include "DevicePropertyFormat.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace WPEFramework {
namespace Plugin {

namespace {

struct ModaliasIds {
    unsigned int vendor{0};
    unsigned int product{0};
    unsigned int device{0};
};

// Same parsing as btrCore_PopulateModaliasValues.
ModaliasIds parseModalias(const std::string& raw) {
    ModaliasIds ids;
    if (raw.find("usb") != std::string::npos) {
        std::sscanf(raw.c_str(), "usb:v%04Xp%04Xd%04X", &ids.vendor, &ids.product, &ids.device);
    } else if (raw.find("bluetooth") != std::string::npos) {
        std::sscanf(raw.c_str(), "bluetooth:v%04Xp%04Xd%04X", &ids.vendor, &ids.product, &ids.device);
    }
    return ids;
}

// Service names of btrCore_BTParseUUIDValue, keyed by the 16-bit value. Where btrCore compares one value twice
// (0x1801) the first name is the one it reports.
struct ServiceName {
    const char* shortUuid;
    const char* name;
};

const ServiceName kServiceNames[] = {
    {"0x1101", "Serial Port"},
    {"0x1108", "Headset"},
    {"0x110a", "Audio Source"},
    {"0x110b", "Audio Sink"},
    {"0x110c", "AV Remote Target"},
    {"0x110d", "Advanced Audio Distribution"},
    {"0x110e", "AV Remote"},
    {"0x110f", "A/V Remote Control Controller"},
    {"0x1112", "Headset - Audio Gateway (AG)"},
    {"0x111e", "Handsfree"},
    {"0x111f", "Handsfree - Audio Gateway"},
    {"0x1131", "Headset - HS"},
    {"0x1203", "GenericAudio"},
    {"0x1200", "PnP Information"},
    {"0x1801", "Generic Attribute"},
    {"0xfeed", "Tile"},
    {"0xfeec", "Tile"},
    {"0xfebe", "Tile"},
    {"0x1800", "Generic Access Profile"},
    {"0x180a", "Device Information"},
    {"0x180f", "Battery Service"},
    {"0x1812", "Human Interface Device"},
    {"0x1124", "Human Interface Device"},
    {"0x0a18", "Xbb"},
    {"0xd6ee", "Xbb"},
    {"0xd41d", "Xbb"},
    {"0xf800", "Remote Device"},
    {"0xf801", "Remote Device"},
    {"0xf802", "Remote Device"},
    {"0xf803", "Remote Device"},
};

constexpr const char* kNotIdentified = "Not Identified";

} // namespace

// static
std::string DevicePropertyFormat::modalias(const std::string& rawModalias) {
    const ModaliasIds ids = parseModalias(rawModalias);
    if (ids.vendor == 0 && ids.product == 0 && ids.device == 0) return "";
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "v:%04X, p:%04X, d:%04X", ids.vendor, ids.product, ids.device);
    return buffer;
}

// static
std::string DevicePropertyFormat::firmwareRevision(const std::string& rawModalias) {
    const unsigned int id = parseModalias(rawModalias).device;
    if (id == 0) return "";
    char buffer[32];
    if (id & 0xF000) {
        std::snprintf(buffer, sizeof(buffer), "%u.%u.%u.%u",
                      (id & 0xF000) >> 12, (id & 0x0F00) >> 8, (id & 0x00F0) >> 4, (id & 0x000F));
    } else {
        std::snprintf(buffer, sizeof(buffer), "%u.%u.%u",
                      (id & 0x0F00) >> 8, (id & 0x00F0) >> 4, (id & 0x000F));
    }
    return buffer;
}

// static
std::string DevicePropertyFormat::profileName(const std::string& uuid) {
    // btrCore takes characters 4-7 of the UUID, the 16-bit value of a Bluetooth base UUID.
    if (uuid.size() < 8) return kNotIdentified;
    std::string key = "0x" + uuid.substr(4, 4);
    for (auto& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (const auto& service : kServiceNames) {
        if (key == service.shortUuid) return service.name;
    }
    return kNotIdentified;
}

// static
uint16_t DevicePropertyFormat::vendorIdFromMac(const std::string& mac) {
    // "AA:BB:CC:DD:EE:FF" is read at the E, F and F positions, as btrCore does.
    if (mac.size() < 17) return 0;
    const char digits[4] = {mac[12], mac[15], mac[16], '\0'};
    return static_cast<uint16_t>(std::strtol(digits, nullptr, 16));
}

} // namespace Plugin
} // namespace WPEFramework
