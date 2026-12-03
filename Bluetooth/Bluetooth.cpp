/**
* If not stated otherwise in this file or this component's LICENSE
* file the following copyright and licenses apply:
*
* Copyright 2020 RDK Management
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

#include <algorithm>
#include <cstdint>
#include <fstream>

#include "Bluetooth.h"

#include "UtilsUnused.h"
#include "UtilsCStr.h"
#include "UtilsString.h"
#include "UtilsJsonRpc.h"

#include <stdlib.h>

// IMPLEMENTATION NOTE
//
// Bluetooth Settings API in Thunder follows the schema proposed by Metrological what differs from the underlying
// Bluetooth Manager API in RDK, which the plugin calls.
// As a result, the exposed (registered) methods are implemented as wrappers that follow the Metrological notation. The wrappers then call the private methods
// with RDK naming schema  which, in turn, call to actual Bluetooth Manager functions. These "internal" methods are similar to what we had in Service Manager as public APIs.
// For example, the exposed "startScan" method is mapped to "startScanWrapper()" and that one calls to "startDeviceDiscovery()" internally,
// which finally calls to "BTRMGR_StartDeviceDiscovery()" in Bluetooth Manager.

//#define BLUETOOTH_DEBUG

#define API_VERSION_NUMBER_MAJOR 1
#define API_VERSION_NUMBER_MINOR 1
#define API_VERSION_NUMBER_PATCH 0

const string WPEFramework::Plugin::Bluetooth::SERVICE_NAME = "org.rdk.Bluetooth";
const string WPEFramework::Plugin::Bluetooth::METHOD_START_SCAN = "startScan";
const string WPEFramework::Plugin::Bluetooth::METHOD_STOP_SCAN = "stopScan";
const string WPEFramework::Plugin::Bluetooth::METHOD_IS_DISCOVERABLE = "isDiscoverable";
const string WPEFramework::Plugin::Bluetooth::METHOD_GET_DISCOVERED_DEVICES = "getDiscoveredDevices";
const string WPEFramework::Plugin::Bluetooth::METHOD_GET_PAIRED_DEVICES = "getPairedDevices";
const string WPEFramework::Plugin::Bluetooth::METHOD_GET_CONNECTED_DEVICES = "getConnectedDevices";
const string WPEFramework::Plugin::Bluetooth::METHOD_CONNECT = "connect";
const string WPEFramework::Plugin::Bluetooth::METHOD_DISCONNECT = "disconnect";
const string WPEFramework::Plugin::Bluetooth::METHOD_SET_AUDIO_STREAM = "setAudioStream";
const string WPEFramework::Plugin::Bluetooth::METHOD_PAIR = "pair";
const string WPEFramework::Plugin::Bluetooth::METHOD_UNPAIR = "unpair";
const string WPEFramework::Plugin::Bluetooth::METHOD_ENABLE = "enable";
const string WPEFramework::Plugin::Bluetooth::METHOD_DISABLE = "disable";
const string WPEFramework::Plugin::Bluetooth::METHOD_SET_DISCOVERABLE = "setDiscoverable";
const string WPEFramework::Plugin::Bluetooth::METHOD_GET_NAME = "getName";
const string WPEFramework::Plugin::Bluetooth::METHOD_SET_NAME = "setName";
const string WPEFramework::Plugin::Bluetooth::METHOD_SET_AUDIO_PLAYBACK_COMMAND = "sendAudioPlaybackCommand";
const string WPEFramework::Plugin::Bluetooth::METHOD_SET_EVENT_RESPONSE = "respondToEvent";
const string WPEFramework::Plugin::Bluetooth::METHOD_GET_DEVICE_INFO = "getDeviceInfo";
const string WPEFramework::Plugin::Bluetooth::METHOD_GET_AUDIO_INFO = "getAudioInfo";
const string WPEFramework::Plugin::Bluetooth::METHOD_GET_API_VERSION_NUMBER = "getApiVersionNumber";
const string WPEFramework::Plugin::Bluetooth::METHOD_GET_DEVICE_VOLUME_MUTE_INFO = "getDeviceVolumeMuteInfo";
const string WPEFramework::Plugin::Bluetooth::METHOD_SET_DEVICE_VOLUME_MUTE_INFO = "setDeviceVolumeMuteInfo";
const string WPEFramework::Plugin::Bluetooth::METHOD_SET_AUTO_CONNECT = "setAutoConnect";
const string WPEFramework::Plugin::Bluetooth::METHOD_GET_AUTO_CONNECT_STATUS = "getAutoConnect";
#ifdef BLUETOOTH_ENABLE_PERSISTENCE_MIGRATION
const string WPEFramework::Plugin::Bluetooth::METHOD_PERFORM_MIGRATION = "performMigration";
const string WPEFramework::Plugin::Bluetooth::METHOD_CLEAR_MIGRATION = "clearMigration";
#endif

const string WPEFramework::Plugin::Bluetooth::EVT_STATUS_CHANGED = "onStatusChanged";
const string WPEFramework::Plugin::Bluetooth::EVT_PAIRING_REQUEST = "onPairingRequest";
const string WPEFramework::Plugin::Bluetooth::EVT_REQUEST_FAILED = "onRequestFailed";
const string WPEFramework::Plugin::Bluetooth::EVT_CONNECTION_REQUEST = "onConnectionRequest";
const string WPEFramework::Plugin::Bluetooth::EVT_PLAYBACK_REQUEST = "onPlaybackRequest";

const string WPEFramework::Plugin::Bluetooth::EVT_PLAYBACK_CHANGE = "onPlaybackChange";

const string WPEFramework::Plugin::Bluetooth::EVT_PLAYBACK_POSITION = "onPlaybackProgress";
const string WPEFramework::Plugin::Bluetooth::EVT_PLAYBACK_NEW_TRACK = "onPlaybackNewTrack";
const string WPEFramework::Plugin::Bluetooth::EVT_DEVICE_FOUND = "onDeviceFound";
const string WPEFramework::Plugin::Bluetooth::EVT_DEVICE_LOST_OR_OUT_OF_RANGE = "onDeviceLost";
const string WPEFramework::Plugin::Bluetooth::EVT_DEVICE_DISCOVERY_UPDATE = "onDiscoveredDevice";
const string WPEFramework::Plugin::Bluetooth::EVT_DEVICE_MEDIA_STATUS = "onDeviceMediaStatus";

const string WPEFramework::Plugin::Bluetooth::STATUS_NO_BLUETOOTH_HARDWARE = "NO_BLUETOOTH_HARDWARE";
const string WPEFramework::Plugin::Bluetooth::STATUS_SOFTWARE_DISABLED = "SOFTWARE_DISABLED";
const string WPEFramework::Plugin::Bluetooth::STATUS_AVAILABLE = "AVAILABLE";
const string WPEFramework::Plugin::Bluetooth::ENABLE_CONNECT = "CONNECT";
const string WPEFramework::Plugin::Bluetooth::ENABLE_DISCONNECT = "DISCONNECT";
const string WPEFramework::Plugin::Bluetooth::ENABLE_BLUETOOTH_ENABLED = "BLUETOOTH_ENABLED";
const string WPEFramework::Plugin::Bluetooth::ENABLE_BLUETOOTH_DISABLED = "BLUETOOTH_DISABLED";
const string WPEFramework::Plugin::Bluetooth::ENABLE_BLUETOOTH_INPUT_ENABLED = "BLUETOOTH_INPUT_ENABLED";

const string WPEFramework::Plugin::Bluetooth::ENABLE_PRIMARY_AUDIO = "PRIMARY";
const string WPEFramework::Plugin::Bluetooth::ENABLE_AUXILIARY_AUDIO = "AUXILIARY";
const string WPEFramework::Plugin::Bluetooth::STATUS_HARDWARE_AVAILABLE = "HARDWARE_AVAILABLE";
const string WPEFramework::Plugin::Bluetooth::STATUS_HARDWARE_DISABLED = "HARDWARE_DISABLED";
const string WPEFramework::Plugin::Bluetooth::STATUS_SOFTWARE_ENABLED = "SOFTWARE_ENABLED";
const string WPEFramework::Plugin::Bluetooth::STATUS_SOFTWARE_INPUT_ENABLED = "SOFTWARE_INPUT_ENABLED";
const string WPEFramework::Plugin::Bluetooth::STATUS_PAIRING_CHANGE = "PAIRING_CHANGE";
const string WPEFramework::Plugin::Bluetooth::STATUS_CONNECTION_CHANGE = "CONNECTION_CHANGE";
const string WPEFramework::Plugin::Bluetooth::STATUS_DISCOVERY_STARTED = "DISCOVERY_STARTED";
const string WPEFramework::Plugin::Bluetooth::STATUS_DISCOVERY_COMPLETED = "DISCOVERY_COMPLETED";
const string WPEFramework::Plugin::Bluetooth::STATUS_PAIRING_FAILED = "PAIRING_FAILED";
const string WPEFramework::Plugin::Bluetooth::STATUS_CONNECTION_FAILED= "CONNECTION_FAILED";
const string WPEFramework::Plugin::Bluetooth::STATUS_AUTOCONNECT_STATUS_CHANGE= "AUTOCONNECT_STATUS_CHANGE";

const string WPEFramework::Plugin::Bluetooth::CMD_AUDIO_CTRL_PLAY = "PLAY";
const string WPEFramework::Plugin::Bluetooth::CMD_AUDIO_CTRL_STOP = "STOP";
const string WPEFramework::Plugin::Bluetooth::CMD_AUDIO_CTRL_PAUSE = "PAUSE";
const string WPEFramework::Plugin::Bluetooth::CMD_AUDIO_CTRL_RESUME = "RESUME";
const string WPEFramework::Plugin::Bluetooth::CMD_AUDIO_CTRL_SKIP_NEXT = "SKIP_NEXT";
const string WPEFramework::Plugin::Bluetooth::CMD_AUDIO_CTRL_SKIP_PREV = "SKIP_PREV";
const string WPEFramework::Plugin::Bluetooth::CMD_AUDIO_CTRL_RESTART = "RESTART";
const string WPEFramework::Plugin::Bluetooth::CMD_AUDIO_CTRL_VOLUME_UP = "VOLUME_UP";
const string WPEFramework::Plugin::Bluetooth::CMD_AUDIO_CTRL_VOLUME_DOWN = "VOLUME_DOWN";
const string WPEFramework::Plugin::Bluetooth::CMD_AUDIO_CTRL_MUTE = "AUDIO_MUTE";
const string WPEFramework::Plugin::Bluetooth::CMD_AUDIO_CTRL_UNMUTE = "AUDIO_UNMUTE";
const string WPEFramework::Plugin::Bluetooth::CMD_AUDIO_CTRL_UNKNOWN = "CMD_UNKNOWN";

namespace WPEFramework
{
    namespace {

        static Plugin::Metadata<Plugin::Bluetooth> metadata(
            // Version (Major, Minor, Patch)
            API_VERSION_NUMBER_MAJOR, API_VERSION_NUMBER_MINOR, API_VERSION_NUMBER_PATCH,
            // Preconditions
            {},
            // Terminations
            {},
            // Controls
            {}
        );
    }
    
    namespace Plugin
    {
        SERVICE_REGISTRATION(Bluetooth, API_VERSION_NUMBER_MAJOR, API_VERSION_NUMBER_MINOR, API_VERSION_NUMBER_PATCH);

        static Core::TimerType<DiscoveryTimer> _discoveryTimer(64 * 1024, "DiscoveryTimer");

        Bluetooth::Bluetooth()
        : PluginHost::JSONRPC()
        , m_apiVersionNumber(API_VERSION_NUMBER_MAJOR)
        , m_discoveryRunning(false)
        , m_discoveryTimer(this)
        , m_powerManagerNotification(*this)
        {
        }

        Bluetooth::~Bluetooth()
        {
        }

        void Bluetooth::disconnectExternallyConnectedDevices()
        {
            JsonArray connectedDevicesJson = getConnectedDevices();

            for (size_t i = 0; i < connectedDevicesJson.Length(); i++)
            {
                JsonObject device = connectedDevicesJson[i].Object();
                string deviceID = device["deviceID"].String();
                string deviceType = device["deviceType"].String();

                if (device.HasLabel("autoconnect") &&
                    !device["autoconnect"].Boolean() &&
                    deviceType != "HUMAN INTERFACE DEVICE")
                {
                    LOGINFO("Disconnecting externally connected device with deviceID=%s\n", deviceID.c_str());
                    try {
                        (void)setDeviceConnection(std::stoll(deviceID), false, deviceType);
                    } catch (const std::exception& e) {
                        LOGERR("Failed to disconnect device with deviceID=%s: %s\n", deviceID.c_str(), e.what());
                    }
                }
            }
        }

        const string Bluetooth::Initialize(PluginHost::IShell* service)
        {
            string message = "";

            Register(METHOD_GET_API_VERSION_NUMBER, &Bluetooth::getApiVersionNumber, this);
            Register(METHOD_START_SCAN, &Bluetooth::startScanWrapper, this);
            Register(METHOD_STOP_SCAN, &Bluetooth::stopScanWrapper, this);
            Register(METHOD_IS_DISCOVERABLE, &Bluetooth::isDiscoverableWrapper, this);
            Register(METHOD_GET_DISCOVERED_DEVICES, &Bluetooth::getDiscoveredDevicesWrapper, this);
            Register(METHOD_GET_PAIRED_DEVICES, &Bluetooth::getPairedDevicesWrapper, this);
            Register(METHOD_GET_CONNECTED_DEVICES, &Bluetooth::getConnectedDevicesWrapper, this);
            Register(METHOD_CONNECT, &Bluetooth::connectWrapper, this);
            Register(METHOD_DISCONNECT, &Bluetooth::disconnectWrapper, this);
            Register(METHOD_SET_AUDIO_STREAM, &Bluetooth::setAudioStreamWrapper, this);
            Register(METHOD_PAIR, &Bluetooth::pairWrapper, this);
            Register(METHOD_UNPAIR, &Bluetooth::unpairWrapper, this);
            Register(METHOD_ENABLE, &Bluetooth::enableWrapper, this);
            Register(METHOD_DISABLE, &Bluetooth::disableWrapper, this);
            Register(METHOD_SET_DISCOVERABLE, &Bluetooth::setDiscoverableWrapper, this);
            Register(METHOD_GET_NAME, &Bluetooth::getNameWrapper, this);
            Register(METHOD_SET_NAME, &Bluetooth::setNameWrapper, this);
            Register(METHOD_SET_AUDIO_PLAYBACK_COMMAND, &Bluetooth::sendAudioPlaybackCommandWrapper, this);
            Register(METHOD_SET_EVENT_RESPONSE, &Bluetooth::setEventResponseWrapper, this);
            Register(METHOD_GET_DEVICE_INFO, &Bluetooth::getDeviceInfoWrapper, this);
            Register(METHOD_GET_AUDIO_INFO, &Bluetooth::getMediaTrackInfoWrapper, this);
            Register(METHOD_GET_DEVICE_VOLUME_MUTE_INFO, &Bluetooth::getDeviceVolumeMuteInfoWrapper, this);
            Register(METHOD_SET_DEVICE_VOLUME_MUTE_INFO, &Bluetooth::setDeviceVolumeMuteInfoWrapper, this);
            Register(METHOD_SET_AUTO_CONNECT, &Bluetooth::setAutoConnectWrapper, this);
            Register(METHOD_GET_AUTO_CONNECT_STATUS, &Bluetooth::getAutoConnectWrapper, this);
#ifdef BLUETOOTH_ENABLE_PERSISTENCE_MIGRATION
            Register(METHOD_PERFORM_MIGRATION, &Bluetooth::performMigrationWrapper, this);
            Register(METHOD_CLEAR_MIGRATION, &Bluetooth::clearMigrationWrapper, this);
#endif

            // Build EventBridge callbacks — translate SDK events to plugin notifications.
            BtEventCallbacks evtCbs;
            evtCbs.onStatusChanged = [this](const std::string& eventId, const std::string& newStatus,
                                            const std::string& deviceId, const std::string& name,
                                            const std::string& deviceType, uint32_t rawType,
                                            uint16_t bleType, bool paired, bool connected,
                                            bool lastConnected, bool hasAC, bool autoConnect) {
                JsonObject params;
                params["newStatus"] = newStatus;
                if (!deviceId.empty()) {
                    params["deviceID"]           = deviceId;
                    params["name"]               = name;
                    params["deviceType"]         = deviceType;
                    params["rawDeviceType"]      = std::to_string(rawType);
                    params["rawBleDeviceType"]   = std::to_string(bleType);
                    params["lastConnectedState"] = lastConnected;
                    params["paired"]             = paired;
                    params["connected"]          = connected;
                    // Legacy adds autoconnect to CONNECTION_CHANGE only, not to PAIRING_CHANGE or the failure events.
                    if (hasAC && newStatus == STATUS_CONNECTION_CHANGE) params["autoconnect"] = autoConnect;
                }
                sendNotify(C_STR(EVT_STATUS_CHANGED), params);
            };
            evtCbs.onDiscoveredDevice = [this](const std::string& deviceId, const std::string& name,
                                               const std::string& deviceType, uint32_t rawType,
                                               uint16_t bleType, bool paired, bool lastConnected,
                                               const std::string& discoveryType) {
                JsonObject params;
                params["deviceID"]           = deviceId;
                params["discoveryType"]      = discoveryType;
                params["name"]               = name;
                params["deviceType"]         = deviceType;
                params["rawDeviceType"]      = std::to_string(rawType);
                params["rawBleDeviceType"]   = std::to_string(bleType);
                params["lastConnectedState"] = lastConnected;
                params["paired"]             = paired;
                sendNotify(C_STR(EVT_DEVICE_DISCOVERY_UPDATE), params);
            };
            evtCbs.onDeviceFound = [this](const std::string& deviceId, const std::string& name,
                                          const std::string& deviceType, uint32_t rawType,
                                          uint16_t bleType, bool lastConnected) {
                JsonObject params;
                params["deviceID"]           = deviceId;
                params["name"]               = name;
                params["deviceType"]         = deviceType;
                params["rawDeviceType"]      = std::to_string(rawType);
                params["rawBleDeviceType"]   = std::to_string(bleType);
                params["lastConnectedState"] = lastConnected;
                sendNotify(C_STR(EVT_DEVICE_FOUND), params);
            };
            evtCbs.onDeviceLost = [this](const std::string& deviceId, const std::string& name,
                                         const std::string& deviceType, uint32_t rawType,
                                         uint16_t bleType, bool lastConnected) {
                JsonObject params;
                params["deviceID"]           = deviceId;
                params["name"]               = name;
                params["deviceType"]         = deviceType;
                params["rawDeviceType"]      = std::to_string(rawType);
                params["rawBleDeviceType"]   = std::to_string(bleType);
                params["lastConnectedState"] = lastConnected;
                sendNotify(C_STR(EVT_DEVICE_LOST_OR_OUT_OF_RANGE), params);
            };
            evtCbs.onRequestFailed = [this](const std::string& newStatus, const std::string& deviceId,
                                            const std::string& name, const std::string& deviceType,
                                            uint32_t rawType, uint16_t bleType, bool lastConnected,
                                            bool paired, bool connected) {
                JsonObject params;
                params["newStatus"]          = newStatus;
                params["deviceID"]           = deviceId;
                params["name"]               = name;
                params["deviceType"]         = deviceType;
                params["rawDeviceType"]      = std::to_string(rawType);
                params["rawBleDeviceType"]   = std::to_string(bleType);
                params["lastConnectedState"] = lastConnected;
                params["paired"]             = paired;
                params["connected"]          = connected;
                sendNotify(C_STR(EVT_REQUEST_FAILED), params);
            };
            evtCbs.getAutoConnect = [this](const std::string& handleStr, bool& autoConnect) -> bool {
                AutoConnectStatus status;
                if (Core::ERROR_NONE == m_bluetoothDeviceManager.getAutoConnect(handleStr, status)
                    && AUTO_CONNECT_STATUS_UNSET != status) {
                    autoConnect = (AUTO_CONNECT_STATUS_ENABLED == status);
                    return true;
                }
                return false;
            };
            evtCbs.onPlaybackChange = [this](const std::string& action, long long int deviceId,
                                             uint32_t duration, uint32_t position) {
                JsonObject params;
                params["action"]      = action;
                params["deviceID"]    = std::to_string(deviceId);
                // Legacy contract omits position/Duration for the "ended" action.
                if (action != "ended") {
                    params["position"] = std::to_string(position);
                    params["Duration"] = std::to_string(duration);
                }
                sendNotify(C_STR(EVT_PLAYBACK_CHANGE), params);
            };
            evtCbs.onPlaybackProgress = [this](long long int deviceId, uint32_t duration, uint32_t position) {
                JsonObject params;
                params["deviceID"] = std::to_string(deviceId);
                params["position"] = std::to_string(position);
                params["Duration"] = std::to_string(duration);
                sendNotify(C_STR(EVT_PLAYBACK_POSITION), params);
            };
            evtCbs.onDeviceMediaStatus = [this](long long int deviceId, const std::string& name,
                                                const std::string& deviceType, uint8_t volume,
                                                bool mute, const std::string& command) {
                JsonObject params;
                params["deviceID"]   = std::to_string(deviceId);
                params["name"]       = name;
                params["deviceType"] = deviceType;
                params["volume"]     = std::to_string(volume);
                params["mute"]       = mute;
                params["command"]    = command;
                sendNotify(C_STR(EVT_DEVICE_MEDIA_STATUS), params);
            };
            evtCbs.onNewTrack = [this](long long int deviceId,
                                       const std::string& album, const std::string& genre,
                                       const std::string& title, const std::string& artist,
                                       uint32_t duration, uint32_t trackNumber,
                                       uint32_t numberOfTracks) {
                JsonObject params;
                params["deviceID"]           = std::to_string(deviceId);
                params["album"]              = album;
                params["genre"]              = genre;
                params["title"]              = title;
                params["artist"]             = artist;
                params["ui32Duration"]       = std::to_string(duration);
                params["ui32TrackNumber"]    = std::to_string(trackNumber);
                params["ui32NumberOfTracks"] = std::to_string(numberOfTracks);
                sendNotify(C_STR(EVT_PLAYBACK_NEW_TRACK), params);
            };

            // Build AuthBridge callbacks — emit auth request notifications to clients.
            BtAuthCallbacks authCbs;
            authCbs.onPairingRequest = [this](const std::string& deviceId, const std::string& name,
                                              const std::string& deviceType, uint32_t vendorId,
                                              const std::string& mac, const std::string& profile,
                                              bool pinRequired, uint32_t pinValue) {
                JsonObject params;
                params["deviceID"]         = deviceId;
                params["name"]             = name;
                params["deviceType"]       = deviceType;
                params["manufacturer"]     = std::to_string(vendorId);
                params["MAC"]              = mac;
                params["supportedProfile"] = profile;
                params["pinRequired"]      = pinRequired ? "true" : "false";
                // Intentionally unchanged: leading zeros of the PIN are dropped, but this is latent - no backend supplies
                // a PIN today (AuthBridge always passes pinRequired=false); format with %06u if a PIN source is added.
                if (pinRequired) params["pinValue"] = std::to_string(pinValue);
                sendNotifyMaskParameters(C_STR(EVT_PAIRING_REQUEST), params);
            };
            authCbs.onConnectionRequest = [this](const std::string& deviceId, const std::string& name,
                                                 const std::string& deviceType, uint32_t vendorId,
                                                 const std::string& mac, const std::string& profile) {
                JsonObject params;
                params["deviceID"]         = deviceId;
                params["name"]             = name;
                params["deviceType"]       = deviceType;
                params["manufacturer"]     = std::to_string(vendorId);
                params["MAC"]              = mac;
                params["supportedProfile"] = profile;
                sendNotify(C_STR(EVT_CONNECTION_REQUEST), params);
            };
            authCbs.onPlaybackRequest = [this](const std::string& deviceId, const std::string& name,
                                               const std::string& deviceType, uint32_t vendorId,
                                               const std::string& mac, const std::string& profile) {
                JsonObject params;
                params["deviceID"]         = deviceId;
                params["name"]             = name;
                params["deviceType"]       = deviceType;
                params["manufacturer"]     = std::to_string(vendorId);
                params["MAC"]              = mac;
                params["supportedProfile"] = profile;
                sendNotify(C_STR(EVT_PLAYBACK_REQUEST), params);
            };
            authCbs.getConnectAutoResponse = [this](const std::string& handleStr, bool& accept) -> bool {
#ifdef BLUETOOTH_ENABLE_PERSISTENCE_MIGRATION
                if (!m_bluetoothDeviceManager.isMigrated()) {
                    return false;
                }
                AutoConnectStatus status;
                if (Core::ERROR_NONE == m_bluetoothDeviceManager.getAutoConnect(handleStr, status)) {
                    accept = (AUTO_CONNECT_STATUS_ENABLED == status);
                    return true;
                }
                return false;
#else
                return false;
#endif
            };

            authCbs.getLastConnectTime = [this](const std::string& handleStr, long long& lastConnectTimeUtc) -> bool {
                std::string persisted;
                if (Core::ERROR_NONE != m_bluetoothDeviceManager.getLastConnectTimeUtc(handleStr, persisted)
                    || persisted.empty()) {
                    return false;
                }
                char* end = nullptr;
                const long long value = std::strtoll(persisted.c_str(), &end, 10);
                if (end == persisted.c_str() || *end != '\0' || value <= 0) {
                    return false;
                }
                lastConnectTimeUtc = value;
                return true;
            };
            authCbs.isLegacyAutoConnect = [this](const std::string& handleStr) -> bool {
#ifdef BLUETOOTH_ENABLE_PERSISTENCE_MIGRATION
                return m_bluetoothDeviceManager.isLegacyAutoConnect(handleStr);
#else
                return false;
#endif
            };
            authCbs.onAutoConnected = [this](const std::string& handleStr) {
                m_bluetoothDeviceManager.setLastConnectTimeUtc(handleStr);
            };
            authCbs.getLastVolume = [this](const std::string& handleStr, uint8_t& volume) -> bool {
                long long stored = 0;
                if (!m_bluetoothDeviceManager.getLastVolumeSetting(handleStr, stored) || stored < 0 || stored > 255) {
                    return false;
                }
                volume = static_cast<uint8_t>(stored);
                return true;
            };
            authCbs.setLastVolume = [this](const std::string& handleStr, uint8_t volume) {
                (void)m_bluetoothDeviceManager.setLastVolumeSetting(handleStr, static_cast<long long>(volume));
            };
            authCbs.getLastMute = [this](bool& mute) -> bool {
                return m_bluetoothDeviceManager.getLastMuteState(mute);
            };
            authCbs.setLastMute = [this](bool mute) {
                (void)m_bluetoothDeviceManager.setLastMuteState(mute);
            };

            message = m_btAdapter.init(service, std::move(evtCbs), std::move(authCbs));
            if (!message.empty()) {
                LOGERR("%s", message.c_str());
                return message;
            }

            // The adapter must be set first: init() uses it to populate the paired-device cache
            // when persistence migration is disabled.
            m_bluetoothDeviceManager.setBtAdapter(&m_btAdapter);

            // Must run before the PowerManager registration/initial onPowerModeChanged() call below:
            // that call needs the migration state and paired-device cache already restored.
            if (Core::ERROR_NONE != m_bluetoothDeviceManager.init(service)) {
                message = "Failed to initialize BluetoothDeviceManager";
                LOGERR("%s", message.c_str());
                return message;
            }

            {
                std::lock_guard<std::mutex> lock(m_powerModeQueueLock);
                m_powerModeEventQueue = std::make_unique<PowerModeEventQueue>(*this);
            }
            LOGINFO("Initialize: device manager ready, acquiring PowerManager");

            m_powerManagerPlugin = PowerManagerInterfaceBuilder(_T("org.rdk.PowerManager"))
                .withIShell(service)
                .withRetryIntervalMS(200)
                .withRetryCount(25)
                .createInterface();
            LOGINFO("Initialize: PowerManager %s", m_powerManagerPlugin ? "acquired" : "unavailable");

            bool powerOnOrUnknown = true;

            if (m_powerManagerPlugin) {
                m_powerManagerPlugin->Register(&m_powerManagerNotification);

                WPEFramework::Exchange::IPowerManager::PowerState currentState, prevState;
                if (Core::ERROR_NONE == m_powerManagerPlugin->GetPowerState(currentState, prevState)) {
                    powerOnOrUnknown = (WPEFramework::Exchange::IPowerManager::PowerState::POWER_STATE_ON == currentState);
                    onPowerModeChanged(prevState, currentState);
                } else {
                    LOGERR("Failed to get current power state");
                }
            } else {
                LOGERR("Failed to get PowerManager interface");
            }

            disconnectExternallyConnectedDevices();

            // The SDK has no daemon doing the boot-time reconnect that BTMgr does, so do it here.
            m_startupComplete = true;
            if (powerOnOrUnknown) {
                m_btAdapter.startAutoConnect();
            }
            LOGINFO("Initialize: complete");

            return message;
        }

        void Bluetooth::Deinitialize(PluginHost::IShell* service)
        {
            Unregister(METHOD_GET_API_VERSION_NUMBER);
            Unregister(METHOD_START_SCAN);
            Unregister(METHOD_STOP_SCAN);
            Unregister(METHOD_IS_DISCOVERABLE);
            Unregister(METHOD_GET_DISCOVERED_DEVICES);
            Unregister(METHOD_GET_PAIRED_DEVICES);
            Unregister(METHOD_GET_CONNECTED_DEVICES);
            Unregister(METHOD_CONNECT);
            Unregister(METHOD_DISCONNECT);
            Unregister(METHOD_SET_AUDIO_STREAM);
            Unregister(METHOD_PAIR);
            Unregister(METHOD_UNPAIR);
            Unregister(METHOD_ENABLE);
            Unregister(METHOD_DISABLE);
            Unregister(METHOD_SET_DISCOVERABLE);
            Unregister(METHOD_GET_NAME);
            Unregister(METHOD_SET_NAME);
            Unregister(METHOD_SET_AUDIO_PLAYBACK_COMMAND);
            Unregister(METHOD_SET_EVENT_RESPONSE);
            Unregister(METHOD_GET_DEVICE_INFO);
            Unregister(METHOD_GET_AUDIO_INFO);
            Unregister(METHOD_GET_DEVICE_VOLUME_MUTE_INFO);
            Unregister(METHOD_SET_DEVICE_VOLUME_MUTE_INFO);
            Unregister(METHOD_SET_AUTO_CONNECT);
            Unregister(METHOD_GET_AUTO_CONNECT_STATUS);
#ifdef BLUETOOTH_ENABLE_PERSISTENCE_MIGRATION
            Unregister(METHOD_PERFORM_MIGRATION);
            Unregister(METHOD_CLEAR_MIGRATION);
#endif

            m_startupComplete = false;
            // Revoke unconditionally: m_discoveryTimer is scheduled on the shared,
            // process-wide static _discoveryTimer and outlives this instance otherwise,
            // firing into a destroyed Bluetooth object.
            stopDiscoveryTimer();
            {
                // Revoke() does not wait for an in-flight Timed(); taking the lock lets it finish,
                // and any later onDiscoveryTimer() sees false and returns without touching m_btAdapter.
                Core::SafeSyncType<Core::CriticalSection> lock(m_discoveryLock);
                m_discoveryRunning = false;
            }

            if (m_powerManagerPlugin) {
                m_powerManagerPlugin->Unregister(&m_powerManagerNotification);
            }

            // Joins the queue's dedicated thread, guaranteeing no onPowerModeChanged() call is
            // still queued or in flight before the members below are torn down.
            std::unique_ptr<PowerModeEventQueue> powerModeEventQueue;
            {
                std::lock_guard<std::mutex> lock(m_powerModeQueueLock);
                powerModeEventQueue = std::move(m_powerModeEventQueue);
            }
            powerModeEventQueue.reset();

            m_bluetoothDeviceManager.deinit();

            if (m_powerManagerPlugin) {
                m_powerManagerPlugin.Reset();
            }

            m_btAdapter.deinit();
        }

        string Bluetooth::Information() const
        {
            return(string("{\"service\": \"") + SERVICE_NAME + string("\"}"));
        }

        /// Internal methods begin
        //

        void Bluetooth::getStatusSupport(string& status)
        {
            bool powered = false;
            if (!m_btAdapter.getAdapterPowered(powered)) {
                status = STATUS_NO_BLUETOOTH_HARDWARE;
            } else {
                status = powered ? STATUS_AVAILABLE : STATUS_SOFTWARE_DISABLED;
            }
            LOGINFO("getStatusSupport: returning %s", C_STR(status));
        }

        bool Bluetooth::isAdapterDiscoverable()
        {
            bool discoverable = false;
            m_btAdapter.isAdapterDiscoverable(discoverable);
            return discoverable;
        }

        string Bluetooth::startDeviceDiscovery(int timeout, const string &discProfile)
        {
            Core::SafeSyncType<Core::CriticalSection> lock(m_discoveryLock);
            if (m_discoveryRunning) {
                // The backend may have stopped the scan itself, e.g. before a connect (as BTMgr does).
                if (m_btAdapter.isScanning()) {
                    LOGWARN("Discovery is in progress..!");
                    return STATUS_AVAILABLE;
                }
                stopDiscoveryTimer();
                m_discoveryRunning = false;
            }

            if (!m_btAdapter.startScan(discProfile)) {
                LOGERR("Failed to start the discovery..!");
                return STATUS_NO_BLUETOOTH_HARDWARE;
            }

            LOGWARN("Started discovery..!");
            m_discoveryRunning = true;

            // Intentionally unchanged: a non-positive timeout starts then immediately stops the scan and still
            // returns STATUS_AVAILABLE; legacy alignment with the BTMgr-based plugin.
            if (timeout <= 0) {
                stopDeviceDiscovery();
            } else {
                const uint64_t msec = static_cast<uint64_t>(timeout) * 1000;
                startDiscoveryTimer(static_cast<uint32_t>(std::min<uint64_t>(msec, UINT32_MAX)));
            }

            return STATUS_AVAILABLE;
        }

        bool Bluetooth::stopDeviceDiscovery()
        {
            Core::SafeSyncType<Core::CriticalSection> lock(m_discoveryLock);
            if (m_discoveryRunning) {
                stopDiscoveryTimer();
                bool ok = m_btAdapter.stopScan();
                if (!ok) LOGERR("Failed to stop the discovery..!");
                else     LOGWARN("Stopped discovery..!");
                // Intentionally unchanged: cleared even if stopScan() failed (failure is only returned); leaving it set
                // with no timer would make startDeviceDiscovery() return early forever, so discovery could never restart.
                m_discoveryRunning = false;
                return ok;
            }
            return false;
        }

        void Bluetooth::startDiscoveryTimer(uint32_t msec)
        {
            stopDiscoveryTimer();
            _discoveryTimer.Schedule(Core::Time::Now().Add(msec), m_discoveryTimer);
        }

        void Bluetooth::stopDiscoveryTimer()
        {
            _discoveryTimer.Revoke(m_discoveryTimer);
        }

        void Bluetooth::onDiscoveryTimer()
        {
            Core::SafeSyncType<Core::CriticalSection> lock(m_discoveryLock);
            stopDeviceDiscovery();
        }

        JsonArray Bluetooth::getDiscoveredDevices()
        {
            JsonArray deviceArray;
            for (const auto& info : m_btAdapter.getDiscoveredDevices()) {
                JsonObject deviceDetails;
                deviceDetails["deviceID"]         = info.handleStr;
                deviceDetails["name"]             = info.name;
                deviceDetails["deviceType"]       = info.deviceType;
                deviceDetails["connected"]        = info.connected;
                deviceDetails["paired"]           = info.paired;
                deviceDetails["rawDeviceType"]    = std::to_string(info.classOfDevice);
                deviceDetails["rawBleDeviceType"] = std::to_string(info.appearance);
                deviceArray.Add(deviceDetails);
            }
            return deviceArray;
        }

        JsonArray Bluetooth::getPairedDevices()
        {
            JsonArray deviceArray;
            for (const auto& info : m_btAdapter.getPairedDevices()) {
                JsonObject deviceDetails;
                deviceDetails["deviceID"]         = info.handleStr;
                deviceDetails["name"]             = info.name;
                deviceDetails["deviceType"]       = info.deviceType;
                deviceDetails["connected"]        = info.connected;
                deviceDetails["rawDeviceType"]    = std::to_string(info.classOfDevice);
                deviceDetails["rawBleDeviceType"] = std::to_string(info.appearance);

                std::string lastConnectTimeUtc;
                if (Core::ERROR_NONE == m_bluetoothDeviceManager.getLastConnectTimeUtc(info.handleStr, lastConnectTimeUtc)
                    && !lastConnectTimeUtc.empty()) {
                    deviceDetails["lastConnectTimeUtc"] = lastConnectTimeUtc;
                }
                AutoConnectStatus autoConnectStatus;
                if (Core::ERROR_NONE == m_bluetoothDeviceManager.getAutoConnect(info.handleStr, autoConnectStatus)
                    && AUTO_CONNECT_STATUS_UNSET != autoConnectStatus) {
                    deviceDetails["autoconnect"] = (AUTO_CONNECT_STATUS_ENABLED == autoConnectStatus);
                }
                deviceArray.Add(deviceDetails);
            }
            return deviceArray;
        }

        JsonArray Bluetooth::getConnectedDevices()
        {
            JsonArray deviceArray;
            for (const auto& info : m_btAdapter.getConnectedDevices()) {
                JsonObject deviceDetails;
                deviceDetails["deviceID"]         = info.handleStr;
                deviceDetails["name"]             = info.name;
                deviceDetails["deviceType"]       = info.deviceType;
                deviceDetails["activeState"]      = std::to_string(info.powerStatus);
                deviceDetails["rawDeviceType"]    = std::to_string(info.classOfDevice);
                deviceDetails["rawBleDeviceType"] = std::to_string(info.appearance);

                std::string lastConnectTimeUtc;
                if (Core::ERROR_NONE == m_bluetoothDeviceManager.getLastConnectTimeUtc(info.handleStr, lastConnectTimeUtc)
                    && !lastConnectTimeUtc.empty()) {
                    deviceDetails["lastConnectTimeUtc"] = lastConnectTimeUtc;
                }
                AutoConnectStatus autoConnectStatus;
                if (Core::ERROR_NONE == m_bluetoothDeviceManager.getAutoConnect(info.handleStr, autoConnectStatus)
                    && AUTO_CONNECT_STATUS_UNSET != autoConnectStatus) {
                    deviceDetails["autoconnect"] = (AUTO_CONNECT_STATUS_ENABLED == autoConnectStatus);
                }
                deviceArray.Add(deviceDetails);
            }
            return deviceArray;
        }

        bool Bluetooth::setDeviceConnection(long long int deviceID, bool connect, const string &deviceType)
        {
            // Connection dispatch table eliminated: SDK Device::connect/disconnect handles profile selection.
            const string deviceIdStr = std::to_string(deviceID);
            bool ok = connect ? m_btAdapter.connectDevice(deviceIdStr, deviceType)
                              : m_btAdapter.disconnectDevice(deviceIdStr, deviceType);

            if (ok && connect) {
                m_bluetoothDeviceManager.setLastConnectTimeUtc(deviceIdStr);
            } else if (!ok) {
                LOGERR("Failed to do setDeviceConnection");
            }
            return ok;
        }

        bool Bluetooth::setAudioStream(long long int deviceID, const string &audioStreamName)
        {
            return m_btAdapter.setAudioStream(deviceID, audioStreamName);
        }

        bool Bluetooth::setDevicePairing(long long int deviceID, bool pair)
        {
            const string deviceIdStr = std::to_string(deviceID);
            bool ok = pair ? m_btAdapter.pairDevice(deviceIdStr)
                           : m_btAdapter.unpairDevice(deviceIdStr);

            if (!ok) {
                LOGERR("Failed to do %s", (pair ? "Pair" : "Unpair"));
                return false;
            }

            Core::hresult result = pair ? m_bluetoothDeviceManager.addDevice(deviceIdStr)
                                        : m_bluetoothDeviceManager.removeDevice(deviceIdStr);

            if (Core::ERROR_NONE == result) {
                LOGINFO("Successfully done %s", (pair ? "Pair" : "Unpair"));
            } else {
                LOGERR("Failed to update cache: result=%d", result);
            }
            return true;
        }

        bool Bluetooth::setBluetoothEnabled(const string &enabled)
        {
            if (enabled == "BLUETOOTH_DISABLED") {
                return m_btAdapter.setAdapterPowered(false);
            } else if (enabled == "BLUETOOTH_ENABLED") {
                return m_btAdapter.setAdapterPowered(true);
            } else if (enabled == "BLUETOOTH_INPUT_ENABLED") {
                LOGERR("Bluetooth IN is not supported by STB");
            }
            return false;
        }

        bool Bluetooth::setBluetoothDiscoverable(bool enabled, int timeout)
        {
            // Intentionally unchanged: the client timeout (seconds) is passed to the backend unvalidated;
            // legacy alignment - forwarded unchanged, as in the BTMgr-based plugin.
            return m_btAdapter.setAdapterDiscoverable(enabled, timeout);
        }

        // Sets adapter name. No support for "power" yet
        bool Bluetooth::setBluetoothProperties(const JsonObject& parameters)
        {
            if (parameters.HasLabel("name")) {
                string name;
                getStringParameter("name", name);
                LOGWARN("Name received as %s", C_STR(name));
                return m_btAdapter.setAdapterName(name);
            }
            return false;
        }

        // Gets adapter name. No support for "power" yet
        bool Bluetooth::getBluetoothProperties(JsonObject* rp)
        {
            std::string name;
            bool ok = m_btAdapter.getAdapterName(name);
            if (rp) (*rp)["name"] = name;
            return ok;
        }

        bool Bluetooth::setAudioControlCommand(long long int deviceID, const string &audioCtrlCmd)
        {
            return m_btAdapter.setAudioControlCommand(deviceID, audioCtrlCmd);
        }

        bool Bluetooth::setDeviceVolumeMuteProperties(long long int deviceID, const string &deviceProfile, unsigned char ui8volume, unsigned char mute)
        {
            return m_btAdapter.setDeviceVolumeMute(deviceID, deviceProfile, ui8volume, static_cast<bool>(mute));
        }

        JsonObject Bluetooth::getDeviceVolumeMuteProperties(long long int deviceID, const string &deviceProfile)
        {
            const auto info = m_btAdapter.getDeviceVolumeMute(deviceID, deviceProfile);
            JsonObject volumeInfo;
            if (info.valid) {
                volumeInfo["volume"] = std::to_string(info.volume);
                volumeInfo["mute"]   = info.mute;
            }
            return volumeInfo;
        }

        bool Bluetooth::setEventResponse(long long int deviceID, const string &eventType, const string &respValue)
        {
            const string deviceIdStr = std::to_string(deviceID);
            bool accepted = Utils::String::equal(respValue, "ACCEPTED");

            if (!m_btAdapter.respondToEvent(deviceIdStr, eventType, accepted)) {
                LOGERR("Failed to do setEventResponse");
                return false;
            }

            LOGINFO("Successfully done setEventResponse");
            return true;
        }

        JsonObject Bluetooth::getDeviceInfo(long long int deviceID)
        {
            JsonObject deviceDetails;
            const string deviceIdStr = std::to_string(deviceID);

            IBtAdapter::BtDeviceProperties props;
            if (!m_btAdapter.getDeviceProperties(deviceIdStr, props)) {
                LOGERR("Failed to get device details for deviceID=%lld", deviceID);
                return deviceDetails;
            }

            deviceDetails["deviceID"]         = deviceIdStr;
            deviceDetails["name"]             = props.name;
            deviceDetails["deviceType"]       = props.deviceType;
            deviceDetails["manufacturer"]     = std::to_string(props.vendorId);
            deviceDetails["MAC"]              = props.mac;
            deviceDetails["signalStrength"]   = std::to_string(props.signalLevel);
            deviceDetails["rssi"]             = std::to_string(props.rssi);
            deviceDetails["batteryLevel"]     = std::to_string(props.batteryLevel);
            deviceDetails["modalias"]         = props.modalias;
            deviceDetails["firmwareRevision"] = props.firmwareRevision;

            std::string profileInfo;
            for (const auto& uuid : props.uuids) {
                if (!profileInfo.empty()) profileInfo += ";";
                profileInfo += uuid;
            }
            deviceDetails["supportedProfile"] = profileInfo;

            return deviceDetails;
        }

        JsonObject Bluetooth::getMediaTrackInfo(long long int deviceID)
        {
            const auto info = m_btAdapter.getMediaTrackInfo(deviceID);
            JsonObject result;
            if (!info.valid) {
                return result;
            }
            result["album"]              = info.album;
            result["genre"]              = info.genre;
            result["title"]              = info.title;
            result["artist"]             = info.artist;
            result["ui32Duration"]        = std::to_string(info.duration);
            result["ui32TrackNumber"]     = std::to_string(info.trackNumber);
            result["ui32NumberOfTracks"]  = std::to_string(info.numberOfTracks);
            return result;
        }

        //
        /// Internal methods end

        /// Registered methods begin
        //
        uint32_t Bluetooth::getApiVersionNumber(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            UNUSED(parameters);
            response["version"] = m_apiVersionNumber;
            returnResponse(true);
        }

        uint32_t Bluetooth::startScanWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            int timeout = -1;
            string profile;
            bool timeoutDefined = false;
            bool profileDefined = false;
            // Intentionally unchanged: success is reported regardless of the startDeviceDiscovery() outcome
            // (incl. NO_BLUETOOTH_HARDWARE); legacy alignment - the status string, not the success flag, carries the result.
            bool successFlag;
            if (parameters.HasLabel("timeout"))
            {
                getNumberParameter("timeout", timeout);
                timeoutDefined = true;
            }

            if (parameters.HasLabel("profile"))
            {
                getStringParameter("profile", profile);
                profileDefined = true;
            }
            if (timeoutDefined && profileDefined)
            {
                LOGINFO("Making a call with timeout=%d sec profile=%s", timeout, profile.c_str());
                response["status"] = startDeviceDiscovery(timeout, profile);
                successFlag = true;
            } else if (timeoutDefined) {
                LOGINFO("Making a call with timeout=%d sec", timeout);
                response["status"] = startDeviceDiscovery(timeout);
                successFlag = true;
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"timeout\": \"5\", \"profile\": \"SMARTPHONE\"}");
                successFlag = false;
            }
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::stopScanWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            UNUSED(parameters);
            // Intentionally unchanged: the result of stopDeviceDiscovery() is ignored and true is always returned;
            // legacy alignment (idempotent stop).
            stopDeviceDiscovery();
            returnResponse(true);
        }

        uint32_t Bluetooth::isDiscoverableWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            UNUSED(parameters);
            response["discoverable"] = isAdapterDiscoverable();
            returnResponse(true);
        }

        uint32_t Bluetooth::setDiscoverableWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            bool successFlag;
            bool discoverable = false;
            int timeout;

            if (parameters.HasLabel("timeout"))
            {
                getNumberParameter("timeout", timeout);
            } else {
                timeout = -1;
            }

            if (parameters.HasLabel("discoverable")) {
                getBoolParameter("discoverable", discoverable);
                LOGINFO("Making a call with discoverable: %s timeout=%d", discoverable ? "YES" : "NO", timeout);
                successFlag = setBluetoothDiscoverable(discoverable, timeout);
            } else {
                LOGERR("Please specify parameters. Example (timeout is optional): \"params\": {\"discoverable\": true, \"timeout\": \"10\"}");
                successFlag = false;
            }

            returnResponse(successFlag);
        }

        uint32_t Bluetooth::getDiscoveredDevicesWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            UNUSED(parameters);
            response["discoveredDevices"] = getDiscoveredDevices();
            returnResponse(true);
        }

        uint32_t Bluetooth::getPairedDevicesWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            UNUSED(parameters);
            response["pairedDevices"] = getPairedDevices();
            returnResponse(true);
        }

        uint32_t Bluetooth::getConnectedDevicesWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            UNUSED(parameters);
            response["connectedDevices"] = getConnectedDevices();
            returnResponse(true);
        }

        bool Bluetooth::parseDeviceID(const std::string& deviceIDStr,long long int& deviceID)
        {
			size_t pos = 0;
			try
		    {
				deviceID = std::stoll(deviceIDStr, &pos);
				if (pos != deviceIDStr.length())
				{
					LOGERR("Invalid deviceID: %s", deviceIDStr.c_str());
					return false;
				}
				return true;
			}
			catch (const std::invalid_argument&)
			{
				LOGERR("Invalid deviceID: %s", deviceIDStr.c_str());
				return false;
			}
			catch (const std::out_of_range&)
			{
				LOGERR("deviceID out of range: %s", deviceIDStr.c_str());
				return false;
			}
		}

        // Numeric IDs are canonicalised to match the std::to_string(deviceID) paired-device cache keys.
        // Anything else is passed through unchanged: migrated entries may be keyed by MAC address.
        std::string Bluetooth::toCacheKey(const std::string& deviceIDStr)
        {
            try
            {
                size_t pos = 0;
                const long long int parsedID = std::stoll(deviceIDStr, &pos);
                if (pos == deviceIDStr.length())
                {
                    return std::to_string(parsedID);
                }
            }
            catch (const std::exception&)
            {
            }
            return deviceIDStr;
        }

        uint32_t Bluetooth::connectWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            string deviceIDStr;
            long long int deviceID = 0;
            bool deviceIDDefined = false;
            string deviceType;
            bool deviceTypeDefined = false;
            bool successFlag;

            if (parameters.HasLabel("deviceID"))
            {
                getStringParameter("deviceID", deviceIDStr);
				if (!parseDeviceID(deviceIDStr, deviceID))
				{
					successFlag = false;
					returnResponse(successFlag);
				}
				deviceIDDefined = true;
			}

            if (parameters.HasLabel("deviceType"))
            {
                getStringParameter("deviceType", deviceType);
                deviceTypeDefined = true;
            } else {
                deviceType = "SMARTPHONE";
            }

            if (deviceIDDefined && deviceTypeDefined)
            {
                LOGINFO("Making a call with deviceID=%lld enable=%s deviceType=%s", deviceID, "CONNECT", deviceType.c_str());
                successFlag = setDeviceConnection(deviceID, true, deviceType);
            } else if (deviceIDDefined) {
                LOGINFO("Making a call with deviceID=%lld enable=%s", deviceID, "CONNECT");
                successFlag = setDeviceConnection(deviceID, true);
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"deviceID\": \"271731989589742\"}");
                successFlag = false;
            }
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::disconnectWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            string deviceIDStr;
            long long int deviceID = 0;
            bool deviceIDDefined = false;
            string deviceType;
            bool deviceTypeDefined = false;
            bool successFlag;

            if (parameters.HasLabel("deviceID"))
            {
                getStringParameter("deviceID", deviceIDStr);
				if (!parseDeviceID(deviceIDStr, deviceID))
				{
					successFlag = false;
					returnResponse(successFlag);
				}
                deviceIDDefined = true;
            }

            if (parameters.HasLabel("deviceType"))
            {
                getStringParameter("deviceType", deviceType);
                deviceTypeDefined = true;
            } else {
                deviceType = "SMARTPHONE";
            }

            if (deviceIDDefined && deviceTypeDefined)
            {
                LOGINFO("Making a call with deviceID=%lld enable=%s deviceType=%s", deviceID, "DISCONNECT", deviceType.c_str());
                successFlag = setDeviceConnection(deviceID, false, deviceType);
            } else if (deviceIDDefined) {
                LOGINFO("Making a call with deviceID=%lld enable=%s", deviceID, "DISCONNECT");
                successFlag = setDeviceConnection(deviceID, false);
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"deviceID\": \"271731989589742\"}");
                successFlag = false;
            }
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::setAudioStreamWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            string deviceIDStr;
            long long int deviceID = 0;
            bool deviceIDDefined = false;
            string audioStreamName; //"PRIMARY" or "AUXILIARY"
            bool audioStreamNameDefined = false;
            bool successFlag;

            if (parameters.HasLabel("deviceID"))
            {
                getStringParameter("deviceID", deviceIDStr);
				if (!parseDeviceID(deviceIDStr, deviceID))
				{
					successFlag = false;
					returnResponse(successFlag);
				}
                deviceIDDefined = true;
            }

            if (parameters.HasLabel("audioStreamName"))
            {
                getStringParameter("audioStreamName", audioStreamName);
                audioStreamNameDefined = true;
            }
            if (deviceIDDefined && audioStreamNameDefined)
            {
                LOGINFO("Making a call with deviceID=%lld audioStreamName=%s", deviceID, audioStreamName.c_str());
                successFlag = setAudioStream(deviceID, audioStreamName);
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"deviceID\": \"271731989589742\", \"audioStreamName\": \"PRIMARY\"}");
                successFlag = false;
            }
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::pairWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            bool successFlag;
            string deviceIDStr;
            long long int deviceID = 0;
            bool deviceIDDefined = false;
            bool pair = true;

            if (parameters.HasLabel("deviceID")) {
                getStringParameter("deviceID", deviceIDStr);
				if (!parseDeviceID(deviceIDStr, deviceID))
				{
					successFlag = false;
					returnResponse(successFlag);
				}
                deviceIDDefined = true;
            }

            if(deviceIDDefined)
            {
                LOGINFO("Making a call with deviceID=%lld pair=%s", deviceID, pair?"true":"false");
                successFlag = setDevicePairing(deviceID, pair);
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"deviceID\": \"271731989589742\"}");
                successFlag = false;
            }
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::unpairWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            bool successFlag;
            string deviceIDStr;
            long long int deviceID = 0;
            bool deviceIDDefined = false;
            bool pair = false;

            if (parameters.HasLabel("deviceID")) {
                getStringParameter("deviceID", deviceIDStr);
				if (!parseDeviceID(deviceIDStr, deviceID))
				{
					successFlag = false;
					returnResponse(successFlag);
				}
                deviceIDDefined = true;
            }

            if(deviceIDDefined)
            {
                LOGINFO("Making a call with deviceID=%lld pair=%s", deviceID, pair?"true":"false");
                successFlag = setDevicePairing(deviceID, pair);
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"deviceID\": \"271731989589742\"}");
                successFlag = false;
            }
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::enableWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            bool successFlag;
            string enabled = ENABLE_BLUETOOTH_ENABLED;
            successFlag = setBluetoothEnabled(enabled);
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::disableWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            bool successFlag;
            string enabled = ENABLE_BLUETOOTH_DISABLED;
            successFlag = setBluetoothEnabled(enabled);
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::getNameWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            bool successFlag;
            successFlag = getBluetoothProperties(&response);
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::setNameWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            bool successFlag;
            successFlag = setBluetoothProperties(parameters);
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::sendAudioPlaybackCommandWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            string deviceIDStr;
            long long int deviceID = 0;
            bool deviceIDDefined = false;
            string audioCtrlCmd; // see CMD_AUDIO_CTRL_ entries
            bool audioCtrlCmdDefined = false;
            bool successFlag;

            if (parameters.HasLabel("deviceID"))
            {
                getStringParameter("deviceID", deviceIDStr);
				if (!parseDeviceID(deviceIDStr, deviceID))
				{
					successFlag = false;
					returnResponse(successFlag);
				}
                deviceIDDefined = true;
            }

            if (parameters.HasLabel("command"))
            {
                getStringParameter("command", audioCtrlCmd);
                audioCtrlCmdDefined = true;
            }

            if (deviceIDDefined && audioCtrlCmdDefined)
            {
                LOGINFO("Making a call with deviceID=%lld audioCtrlCmd=%s", deviceID, audioCtrlCmd.c_str());
                successFlag = setAudioControlCommand(deviceID, audioCtrlCmd);
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"deviceID\": \"271731989589742\", \"command\": \"PLAY\"}");
                successFlag = false;
            }
            returnResponse(successFlag);
        }


        uint32_t Bluetooth::getDeviceVolumeMuteInfoWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            bool successFlag;
            string deviceIDStr;
            long long int deviceID = 0;
            bool deviceIDDefined = false;
            string deviceTypeStr;
            bool deviceTypeDefined = false;

            if (parameters.HasLabel("deviceID"))
            {
                getStringParameter("deviceID", deviceIDStr);
				if (!parseDeviceID(deviceIDStr, deviceID))
				{
					successFlag = false;
					returnResponse(successFlag);
				}
                deviceIDDefined = true;
            }
            if (parameters.HasLabel("deviceType"))
            {
                getStringParameter("deviceType", deviceTypeStr);
                deviceTypeDefined = true;
            }
            if (deviceIDDefined && deviceTypeDefined)
            {
                LOGINFO("Making a call with deviceID=%lld ", deviceID);
                response ["volumeinfo"] = getDeviceVolumeMuteProperties(deviceID, deviceTypeStr);
                // Intentionally unchanged: success is reported even when the volume info is not valid (empty object);
                // legacy alignment with the BTMgr-based plugin.
                successFlag = true;
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"deviceID\": \"271731989589742\", \"deviceType\": \"HEADPHONES\"}");
                successFlag = false;
            }
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::setDeviceVolumeMuteInfoWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            bool successFlag;
            string deviceIDStr;
            long long int deviceID = 0;
            bool deviceIDDefined = false;
            string deviceTypeStr;
            bool deviceTypeDefined = false;
            unsigned char ui8volume = 0;
            int ivolume = 0;
            bool volumeDefined = false;
            unsigned char mute = '0';
            int imute = 0;
            bool muteDefined = false;


            if (parameters.HasLabel("deviceID"))
            {
                getStringParameter("deviceID", deviceIDStr);
				if (!parseDeviceID(deviceIDStr, deviceID))
				{
					successFlag = false;
					returnResponse(successFlag);
				}
                deviceIDDefined = true;
            }
            if (parameters.HasLabel("deviceType"))
            {
                getStringParameter("deviceType", deviceTypeStr);
                deviceTypeDefined = true;
            }
            if (parameters.HasLabel("volume"))
            {
                getNumberParameterObject(parameters, "volume", ivolume);
                // Intentionally unchanged: volume/mute are narrowed without range validation or clamping;
                // legacy alignment - the BTMgr-based plugin did the same.
                ui8volume = static_cast<unsigned char>(ivolume);
                volumeDefined = true;
            }
            if (parameters.HasLabel("mute"))
            {
                getNumberParameterObject(parameters, "mute", imute);
                mute = static_cast<unsigned char>(imute);
                muteDefined = true;
            }

            if (deviceIDDefined && deviceTypeDefined && volumeDefined && muteDefined)
            {
                LOGINFO("Making a call with deviceID=%lld ", deviceID);
                successFlag = setDeviceVolumeMuteProperties(deviceID, deviceTypeStr, ui8volume, mute);
                if (successFlag) {
                    m_bluetoothDeviceManager.setLastVolumeSetting(std::to_string(deviceID), static_cast<long long>(ui8volume));
                }
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"deviceID\": \"271731989589742\", \"deviceType\": \"HEADPHONES\", \"volume\": \"0-255\", \"mute\": \"0-1\"}");
                successFlag = false;
            }
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::setEventResponseWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            string deviceIDStr;
            long long int deviceID = 0;
            bool deviceIDDefined = false;
            string eventType; // see EVT_ definitions, e.g. EVT_PAIRING_REQUEST
            bool eventTypeDefined = false;
            bool successFlag;
            string responseValue;
            bool responseValueDefined = false;

            if (parameters.HasLabel("deviceID"))
            {
                getStringParameter("deviceID", deviceIDStr);
				if (!parseDeviceID(deviceIDStr, deviceID))
				{
					successFlag = false;
					returnResponse(successFlag);
				}
                deviceIDDefined = true;
            }

            if (parameters.HasLabel("eventType"))
            {
                getStringParameter("eventType", eventType);
                eventTypeDefined = true;
            }

            if (parameters.HasLabel("responseValue"))
            {
                getStringParameter("responseValue", responseValue);
                responseValueDefined = true;
            }

            if(deviceIDDefined && responseValueDefined && eventTypeDefined)
            {
                LOGINFO("Making a call with deviceID=%lld eventType=%s responseValue=%s", deviceID, C_STR(eventType), C_STR(responseValue));
                successFlag = setEventResponse(deviceID, eventType, responseValue);
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"deviceID\": \"271731989589742\", \"eventType\": \"pairingRequest\", \"responseValue\": \"ACCEPTED\"}");
                successFlag = false;
            }

            returnResponse(successFlag);
        }

        uint32_t Bluetooth::getDeviceInfoWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            string deviceIDStr;
            long long int deviceID = 0;
            bool successFlag;
            if (parameters.HasLabel("deviceID"))
            {
                getStringParameter("deviceID", deviceIDStr);
				if (!parseDeviceID(deviceIDStr, deviceID))
				{
					successFlag = false;
					returnResponse(successFlag);
				}
                response["deviceInfo"] = getDeviceInfo(deviceID);
                // Intentionally unchanged: success is reported even when the lookup fails and deviceInfo is empty;
                // legacy alignment (BTMgr plugin always returned success here) and the deviceInfo key must stay present.
                successFlag = true;
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"deviceID\": \"271731989589742\"}");
                successFlag = false;
            }
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::getMediaTrackInfoWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            string deviceIDStr;
            long long int deviceID = 0;
            bool successFlag;
            if (parameters.HasLabel("deviceID"))
            {
                getStringParameter("deviceID", deviceIDStr);
				if (!parseDeviceID(deviceIDStr, deviceID))
				{
					successFlag = false;
					returnResponse(successFlag);
				}
                response["trackInfo"] = getMediaTrackInfo(deviceID);
                // Intentionally unchanged: success is always reported, even with an empty trackInfo;
                // legacy alignment - same contract as the BTMgr-based plugin.
                successFlag = true;
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"deviceID\": \"271731989589742\"}");
                successFlag = false;
            }
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::setAutoConnectWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            string deviceID;
            bool enable;
            bool successFlag = true;
            if (parameters.HasLabel("deviceID") && parameters.HasLabel("enable"))
            {
                getStringParameter("deviceID", deviceID);
                getBoolParameter("enable", enable);
                const string cacheKey = toCacheKey(deviceID);
                Core::hresult result = m_bluetoothDeviceManager.setAutoConnect(cacheKey, enable);
                if (Core::ERROR_NONE != result) {
                    LOGERR("Failed to set autoConnect status for deviceID=%s, result=0x%08X", cacheKey.c_str(), result);
                    successFlag = false;
                } else {
                    notifyAutoConnectStatusChanged(cacheKey, enable);
                }
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"deviceID\": \"1234567890\", \"enable\": true}");
                successFlag = false;
            }
            
            returnResponse(successFlag);
        }

        uint32_t Bluetooth::getAutoConnectWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            string deviceID;
            bool successFlag = true;
            if (parameters.HasLabel("deviceID"))
            {
                getStringParameter("deviceID", deviceID);
                AutoConnectStatus status;
                const string cacheKey = toCacheKey(deviceID);
                Core::hresult result = m_bluetoothDeviceManager.getAutoConnect(cacheKey, status);

                if (Core::ERROR_NONE == result) {
                    response["autoconnect"] = (AUTO_CONNECT_STATUS_ENABLED == status);
                } else {
                    successFlag = false;
                    LOGWARN("Failed to get autoConnect status for deviceID=%s, result=0x%08X", cacheKey.c_str(), result);
                }
            } else {
                LOGERR("Please specify parameters. Example: \"params\": {\"deviceID\": \"1234567890\"}");
                successFlag = false;
            }
            returnResponse(successFlag);
        }

        //
        /// Registered methods end

#ifdef BLUETOOTH_ENABLE_PERSISTENCE_MIGRATION
        uint32_t Bluetooth::performMigrationWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            UNUSED(parameters);
            const Core::hresult result = m_bluetoothDeviceManager.performMigration();
            if (Core::ERROR_NONE != result) {
                LOGERR("performMigration failed, hresult=%d", result);
            }
            returnResponse(Core::ERROR_NONE == result);
        }

        uint32_t Bluetooth::clearMigrationWrapper(const JsonObject& parameters, JsonObject& response)
        {
            LOGINFOMETHOD();
            UNUSED(parameters);
            const Core::hresult result = m_bluetoothDeviceManager.clearMigration();
            if (Core::ERROR_NONE != result) {
                LOGERR("clearMigration failed, hresult=%d", result);
            }
            returnResponse(Core::ERROR_NONE == result);
        }
#endif

        void Bluetooth::onPowerModeChanged(const WPEFramework::Exchange::IPowerManager::PowerState currentState, const WPEFramework::Exchange::IPowerManager::PowerState newState)
        {
            std::lock_guard<std::mutex> lock(m_powerModeLock);
            // First: a startup reconnect started below, or one still running, must see the new state.
            m_btAdapter.setSystemPowerOn(WPEFramework::Exchange::IPowerManager::PowerState::POWER_STATE_ON == newState);
            applyDevicePowerPolicy(currentState, newState);
            // Independent of the persistence migration: BTMgr handles gamepads on every power change.
            // After the device policy, which may have enabled Bluetooth on wake.
            applyGamepadPowerPolicy(currentState, newState);
        }

        // Mirrors BTMgr's gamepad handling: standby is STANDBY or LIGHT_SLEEP only, so DEEP_SLEEP and OFF leave
        // the mode as it is, and only ON ends it. Backends that handle this themselves ignore the call.
        void Bluetooth::applyGamepadPowerPolicy(const WPEFramework::Exchange::IPowerManager::PowerState currentState, const WPEFramework::Exchange::IPowerManager::PowerState newState)
        {
            if (newState == currentState) {
                return;
            }

            if (WPEFramework::Exchange::IPowerManager::PowerState::POWER_STATE_STANDBY == newState ||
                WPEFramework::Exchange::IPowerManager::PowerState::POWER_STATE_STANDBY_LIGHT_SLEEP == newState) {
                m_btAdapter.setGamepadStandbyMode(true);
            } else if (WPEFramework::Exchange::IPowerManager::PowerState::POWER_STATE_ON == newState) {
                m_btAdapter.setGamepadStandbyMode(false);
            }
        }

        void Bluetooth::applyDevicePowerPolicy(const WPEFramework::Exchange::IPowerManager::PowerState currentState, const WPEFramework::Exchange::IPowerManager::PowerState newState)
        {
            // BTMgr reconnects the previous audio device whenever the box powers on, independent of migration.
            // Runs after the adapter has been powered on, so it is invoked from each return path below.
            const auto reconnectOnPowerOn = [&]() {
                if (m_startupComplete &&
                    WPEFramework::Exchange::IPowerManager::PowerState::POWER_STATE_ON == newState &&
                    currentState != newState) {
                    m_btAdapter.startAutoConnect();
                }
            };

            #ifdef BLUETOOTH_ENABLE_PERSISTENCE_MIGRATION
                if (!m_bluetoothDeviceManager.isMigrated()) {
                    reconnectOnPowerOn();
                    return;
                }

            #ifdef BLUETOOTH_DEBUG
                static const char* powerStateNames[] = {
                    "POWER_STATE_UNKNOWN",
                    "POWER_STATE_OFF",
                    "POWER_STATE_STANDBY",
                    "POWER_STATE_ON",
                    "POWER_STATE_STANDBY_LIGHT_SLEEP",
                    "POWER_STATE_STANDBY_DEEP_SLEEP"
                };

                LOGINFO("%s --> %s\n", powerStateNames[currentState], powerStateNames[newState]);
            #else
                LOGINFO("Power mode changed: %d --> %d\n", currentState, newState);
            #endif

            if (newState == currentState) {
                LOGINFO("Power state unchanged, ignoring transition\n");
                return;
            }

            // ON --> OFF
            if ((WPEFramework::Exchange::IPowerManager::PowerState::POWER_STATE_ON == currentState ||
                WPEFramework::Exchange::IPowerManager::PowerState::POWER_STATE_UNKNOWN == currentState) &&
                (WPEFramework::Exchange::IPowerManager::PowerState::POWER_STATE_OFF == newState ||
                    WPEFramework::Exchange::IPowerManager::PowerState::POWER_STATE_STANDBY == newState ||
                    WPEFramework::Exchange::IPowerManager::PowerState::POWER_STATE_STANDBY_LIGHT_SLEEP == newState)) {

                std::unordered_map<std::string, BluetoothDeviceInfo> pairedDeviceInfos = m_bluetoothDeviceManager.getPairedDeviceInfos();

                for (const auto& entry : pairedDeviceInfos) {
                    const std::string& deviceIdStr = entry.first;
                    const BluetoothDeviceInfo& deviceInfo = entry.second;
                    LOGINFO("pairedDeviceInfos[%s] = { deviceType=%s, autoConnectStatus=%d, lastConnectTimeUtc=%s }\n",
                            deviceIdStr.c_str(), deviceInfo.deviceType.c_str(), static_cast<int>(deviceInfo.autoConnectStatus), deviceInfo.lastConnectTimeUtc.c_str());

                    if (deviceInfo.deviceType == "HUMAN INTERFACE DEVICE") {
                        // Don't disconnect RCU devices on power off/standby, as they are needed to wake up the device.
                        continue;
                    }

                    if (deviceInfo.autoConnectStatus == AutoConnectStatus::AUTO_CONNECT_STATUS_DISABLED) {
                        // Only disconnect if autoConnect was explicitly set false to preserve backward compatibility.
                        try {
                            long long int deviceId = stoll(deviceIdStr);
                            bool bSuccess = setDeviceConnection(deviceId, false, deviceInfo.deviceType);
                            LOGINFO("POWER OFF/STANDBY: Disconnecting deviceID=%lld, success=%s\n", deviceId, bSuccess ? "true" : "false");
                        } catch (const std::exception& e) {
                            LOGERR("Failed to parse deviceId: %s\n", e.what());
                        }
                    }
                }
            }
            // X --> ON
            else if (WPEFramework::Exchange::IPowerManager::PowerState::POWER_STATE_ON == newState ) {
                std::unordered_map<std::string, BluetoothDeviceInfo> pairedDeviceInfos = m_bluetoothDeviceManager.getPairedDeviceInfos();

                LOGINFO("pairedDeviceInfos.size()=%zu\n", pairedDeviceInfos.size());

                uint16_t pairedDevicesCount = 0;

                for (const auto& entry : pairedDeviceInfos) {
                    const std::string& deviceIdStr = entry.first;
                    const BluetoothDeviceInfo& deviceInfo = entry.second;
                    LOGINFO("pairedDeviceInfos[%s] = { deviceType=%s, autoConnectStatus=%d, lastConnectTimeUtc=%s }\n",
                            deviceIdStr.c_str(), deviceInfo.deviceType.c_str(), static_cast<int>(deviceInfo.autoConnectStatus), deviceInfo.lastConnectTimeUtc.c_str());
                    
                    if (deviceInfo.deviceType != "HUMAN INTERFACE DEVICE") {
                        ++pairedDevicesCount;
                    }
                }

                if (pairedDevicesCount > 0) {
                    setBluetoothEnabled(ENABLE_BLUETOOTH_ENABLED);
                }
                reconnectOnPowerOn();
            }
            // X --> DEEP_SLEEP
            else if (WPEFramework::Exchange::IPowerManager::PowerState::POWER_STATE_STANDBY_DEEP_SLEEP == newState ) {

                std::unordered_map<std::string, BluetoothDeviceInfo> pairedDeviceInfos = m_bluetoothDeviceManager.getPairedDeviceInfos();

                LOGINFO("pairedDeviceInfos.size()=%zu\n", pairedDeviceInfos.size());

                for (const auto& entry : pairedDeviceInfos) {
                    const std::string& deviceIdStr = entry.first;
                    const BluetoothDeviceInfo& deviceInfo = entry.second;
                    LOGINFO("pairedDeviceInfos[%s] = { deviceType=%s, autoConnectStatus=%d, lastConnectTimeUtc=%s }\n",
                            deviceIdStr.c_str(), deviceInfo.deviceType.c_str(), static_cast<int>(deviceInfo.autoConnectStatus), deviceInfo.lastConnectTimeUtc.c_str());

                    if (deviceInfo.deviceType == "HUMAN INTERFACE DEVICE") {
                        // Don't disconnect RCU devices when entering DEEP_SLEEP, as they are needed to wake up the device.
                        continue;
                    }

                    try {
                        long long int deviceId = std::stoll(deviceIdStr);
                        bool bSuccess = setDeviceConnection(deviceId, false, deviceInfo.deviceType);
                        LOGINFO("POWER_STATE_STANDBY_DEEP_SLEEP: Disconnecting deviceId=%lld, success=%s\n", deviceId, bSuccess ? "true" : "false");
                    } catch (const std::exception& e) {
                        LOGERR("Failed to parse deviceId: %s\n", e.what());
                    }
                }
            } else {
                LOGWARN("Unhandled transition\n");
            }
            #else
                reconnectOnPowerOn();
            #endif
        }

        void Bluetooth::notifyAutoConnectStatusChanged(const string& deviceID, const bool enable)
        {
            JsonObject params;
            params["deviceID"] = deviceID;
            params["autoconnect"] = enable;
            params["newStatus"] = STATUS_AUTOCONNECT_STATUS_CHANGE;
            sendNotify(C_STR(EVT_STATUS_CHANGED), params);
        }

        uint64_t DiscoveryTimer::Timed(const uint64_t scheduledTime)
        {
            uint64_t result = 0;
            m_bt->onDiscoveryTimer();
            return(result);
        }
    } // Plugin
} // WPEFramework
