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

// Real bluetooth-sdk implementation of IBtAdapter, selected at runtime by
// BtAdapter::ensureImpl() alongside BtMgrAdapterImpl. Compiles against
// the external Bluetooth SDK package (production) or Tests/mocks/ (test
// builds).

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <bluetooth/Adapter.h>
#include <bluetooth/Device.h>
#include <bluetooth/Manager.h>
#include <Status.h>

#include "AudioBridge.h"
#include "AuthBridge.h"
#include "DeviceRegistry.h"
#include "DeviceTypeClassifier.h"
#include "DiscoveryNameGate.h"
#include "EventBridge.h"
#include "IBtAdapter.h"
#include "ScanFilterPolicy.h"

namespace WPEFramework {
namespace PluginHost { class IShell; }
namespace Plugin {

class BtSdkAdapterImpl : public IBtAdapter {
public:
    BtSdkAdapterImpl()  = default;
    ~BtSdkAdapterImpl() override;

    std::string init(PluginHost::IShell* service,
                     BtEventCallbacks&& eventCallbacks,
                     BtAuthCallbacks&& authCallbacks) override;
    void deinit() override;

    bool getAdapterPowered(bool& powered) const override;
    bool setAdapterPowered(bool powered) override;
    bool getAdapterName(std::string& name) const override;
    bool setAdapterName(const std::string& name) override;
    bool isAdapterDiscoverable(bool& discoverable) const override;
    bool setAdapterDiscoverable(bool discoverable, int timeoutSeconds) override;

    bool startScan(const std::string& profile) override;
    bool stopScan() override;
    bool isScanning() const override { return m_scanning.load(); }

    std::vector<BtDeviceInfo> getDiscoveredDevices() const override;
    std::vector<BtDeviceInfo> getPairedDevices()     const override;
    bool queryPairedDevices(std::vector<BtDeviceInfo>& out) const override;
    std::vector<BtDeviceInfo> getConnectedDevices()  const override;

    bool pairDevice(const std::string& handleStr) override;
    bool unpairDevice(const std::string& handleStr) override;
    bool connectDevice(const std::string& handleStr, const std::string& deviceType = "") override;
    bool disconnectDevice(const std::string& handleStr, const std::string& deviceType = "") override;

    bool getDeviceProperties(const std::string& handleStr,
                             BtDeviceProperties& props) const override;

    std::string getMacForHandle(const std::string& handleStr) const override;

    bool respondToEvent(const std::string& handleStr, const std::string& eventType, bool accepted) override;

    // Volume, mute and the volume/mute commands use the SDK's audio API; setAudioStream accepts only
    // PRIMARY, the SDK's one stream. Track info is not provided.
    bool               setAudioStream(long long int deviceID, const std::string& streamName) override;
    bool               setAudioControlCommand(long long int deviceID, const std::string& cmd) override;
    bool               setDeviceVolumeMute(long long int deviceID, const std::string& profile,
                                            uint8_t volume, bool mute) override;
    BtDeviceVolumeMute getDeviceVolumeMute(long long int deviceID,
                                           const std::string& profile) const override;
    BtMediaTrackInfo   getMediaTrackInfo(long long int deviceID) const override;

    // Reconnects the previously used audio output device (see runAutoConnectPass). Runs on a worker thread.
    void startAutoConnect() override;

    // Stops the startup reconnect from starting, or a running pass from continuing, while the box is not ON.
    void setSystemPowerOn(bool on) override;
    // Mirrors BTMgr's gamepad standby handling (see IBtAdapter::setGamepadStandbyMode).
    void setGamepadStandbyMode(bool standby) override;

private:
    void onAdapterEvent(bluetooth::AdapterEvent event, bluetooth::AdapterEventData data);
    void autoConnectWorker();
    // Returns true if the client did not answer and the pass should be retried later.
    bool runAutoConnectPass(bool secondAttempt);
    void stopAutoConnectWorker();

    // Paired HID devices that are not RDK remote controls: what BTMgr's standby handling manages.
    std::vector<std::shared_ptr<bluetooth::Device>> managedHidDevices();
    // While gamepad standby mode is on, keeps a copy of a discovered gamepad's `event`
    // instead of reporting it (BTMgr does not post the found event in standby). Returns true if it did.
    bool suppressInStandby(const bluetooth::AdapterEventData& event);
    void registerDeviceEvents(std::shared_ptr<bluetooth::Device> device);
    void unregisterDeviceEvents(std::shared_ptr<bluetooth::Device> device);
    bluetooth::ScanFilter buildScanFilter(ScanFilterPolicy::Mode mode) const;
    // Drops unpaired devices from the previous scan, as the legacy stack did when a scan started.
    void pruneDiscoveredDevices();
    // True for an unpaired device the legacy BTMgr stack would not have reported for the current scan.
    bool isFilteredFromDiscovery(const std::shared_ptr<bluetooth::Device>& device, bool typeSettled = true) const;

    BtDeviceInfo deviceToInfo(std::shared_ptr<bluetooth::Device> device) const;

    // Takes m_devicesMutex only for the lookup, so callers can use the device across blocking SDK calls.
    std::shared_ptr<bluetooth::Device> findDevice(const std::string& handleStr) const;

    // Marks a device as being paired or connected by the plugin itself while in scope, so AuthBridge
    // accepts the connection authorisation the SDK raises meanwhile.
    class OperationScope {
    public:
        OperationScope(BtSdkAdapterImpl& owner, const std::shared_ptr<bluetooth::Device>& device);
        ~OperationScope();
        OperationScope(const OperationScope&)            = delete;
        OperationScope& operator=(const OperationScope&) = delete;
    private:
        BtSdkAdapterImpl& m_owner;
        std::string       m_mac;
    };
    bool isOperationInProgress(const std::string& mac) const;

    // Like BTMgr's btrMgr_StartAudioStreamingOut, keeps at most one audio output device connected: disconnects every
    // connected audio output device other than targetHandle. False if one of them cannot be disconnected.
    bool disconnectOtherAudioOutputDevices(const std::string& targetHandle);
    // stopScan(); a silent stop leaves the client's view of the scan alone (see stopScanBeforeOperation).
    bool stopScanImpl(bool silent);
    // Stops a running scan before a connect, or a pair of a device that is not HID, as BTMgr does
    // (btrMgr_PreCheckDiscoveryStatus): a connect or pair made during a scan is slow and can time out.
    // The stop is silent, as BTMgr's. False if the scan could not be stopped, in which case the operation is not attempted.
    bool stopScanBeforeOperation(bool pairing, const std::shared_ptr<bluetooth::Device>& device, const std::string& handleStr);

    // Discovery name gate (see DiscoveryNameGate): unpaired devices BlueZ has not named yet are held back
    // from clients, and re-read by a worker thread until they are named or their wait runs out.
    struct PendingDevice {
        bluetooth::AdapterEventData        event;
        std::chrono::steady_clock::time_point since;
        bool                               timed{false};   // has a wait that expires by itself (audio, controller)
        std::chrono::steady_clock::time_point nextPoll{};  // not read again before this; unset means due now
    };
    // Reads the device's properties; true if it can be reported now.
    bool isReadyToReport(const std::shared_ptr<bluetooth::Device>& device, const std::string& mac,
                         int heldMs, DiscoveryNameGate::Kind& kind) const;
    void holdDevice(const std::string& mac, bluetooth::AdapterEventData&& event);
    bool isHeld(const std::string& mac) const;
    // True for a device already filtered out (never announced, or pruned by us); needs no further D-Bus reads.
    bool isSuppressed(const std::string& mac) const;
    void clearHeldDevices();
    void pendingWorker();
    void stopPendingWorker();
    void releaseDevice(bluetooth::AdapterEventData&& event);

    // Guards SDK callbacks, which run on SDK threads and capture the adapter. Callbacks hold the gate by
    // shared_ptr and only touch the adapter while inside an Entry; deinit() closes the gate and waits for
    // in-flight callbacks to finish, so none can reach a destroyed bridge or adapter, even a late one.
    class CallbackGate {
    public:
        class Entry {
        public:
            explicit Entry(CallbackGate& gate) : m_gate(gate), m_entered(gate.enter()) {}
            ~Entry() { if (m_entered) m_gate.leave(); }
            Entry(const Entry&)            = delete;
            Entry& operator=(const Entry&) = delete;
            explicit operator bool() const { return m_entered; }
        private:
            CallbackGate& m_gate;
            bool          m_entered;
        };

        // Rejects new entries, then blocks until every entered callback has left.
        void closeAndDrain() {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_closed = true;
            m_cv.wait(lock, [this] { return m_inFlight == 0; });
        }

    private:
        bool enter() {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_closed) return false;
            ++m_inFlight;
            return true;
        }
        void leave() {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (--m_inFlight == 0 && m_closed) m_cv.notify_all();
        }

        std::mutex              m_mutex;
        std::condition_variable m_cv;
        unsigned                m_inFlight{0};
        bool                    m_closed{false};
    };
    std::shared_ptr<CallbackGate> m_callbackGate;

    // Keep SDK objects unset until init(); this type is constructed at plugin load.
    // Not owned: the Manager lives for the whole process (see g_manager in BtSdkAdapterImpl.cpp).
    bluetooth::Manager* m_manager{nullptr};
    std::shared_ptr<bluetooth::Adapter> m_adapter;

    // Device pointer map (handle → Device); parallel to DeviceRegistry metadata.
    mutable std::mutex m_devicesMutex;
    std::unordered_map<std::string, std::shared_ptr<bluetooth::Device>> m_devicesByHandle;

    // MACs the plugin is currently pairing or connecting, with the number of requests in flight for each.
    mutable std::mutex m_operationsMutex;
    std::unordered_map<std::string, unsigned> m_operationsInProgress;

    // MACs whose DeviceDisappeared event must not be forwarded (never announced, or pruned by us).
    mutable std::mutex m_suppressedMutex;
    std::unordered_set<std::string> m_suppressedMacs;

    // MACs BlueZ connected while the plugin paired them and that have not been connected by the client since.
    std::mutex m_connectedDuringPairMutex;
    std::unordered_set<std::string> m_connectedDuringPair;

    // What getDiscoveredDevices() last worked out for each unpaired device: whether the scan filter hides it and,
    // if not, its info. Clients poll the list continuously and reading a device is a D-Bus call, so polls are
    // served from here; an entry is read again once it is old (a few per call), and dropped when the device
    // is paired or connected, when we prune it, or when a scan starts (which also changes the filter). When BlueZ
    // drops an unpaired device after the scan stopped the entry is kept, marked retained, and still listed until the
    // next scan (BTMgr keeps its list of found devices likewise).
    struct DiscoveredSnapshot {
        bool                                  filtered{false};
        bool                                  retained{false};
        BtDeviceInfo                          info;
        std::chrono::steady_clock::time_point at;
    };
    mutable std::mutex m_snapshotMutex;
    mutable std::unordered_map<std::string, DiscoveredSnapshot> m_discoveredSnapshots;
    void clearDiscoveredSnapshots();

    // Mode of the most recent startScan(); retained after stopScan() so the discovered list stays consistent.
    std::atomic<ScanFilterPolicy::Mode> m_scanMode{ScanFilterPolicy::Mode::Default};
    std::atomic<bool> m_scanning{false};
    std::atomic<bool> m_scanStopping{false};   // stopScan() is inside the SDK call; m_scanning is still set
    // The plugin stopped the scan itself before a connect or pair (stopScanBeforeOperation). m_silentScanStop
    // swallows the DiscoveryStopped event BlueZ raises for it; m_completionOwed makes the client's own stop report
    // DISCOVERY_COMPLETED, which the client is still waiting for.
    std::atomic<bool> m_silentScanStop{false};
    std::atomic<bool> m_completionOwed{false};

    mutable std::mutex                       m_pendingMutex;
    std::condition_variable                  m_pendingCv;
    std::unordered_map<std::string, PendingDevice> m_pending;   // keyed by MAC
    std::thread                              m_pendingThread;
    bool                                     m_pendingStop{false};
    std::atomic<bool>                        m_shuttingDown{false};   // set by deinit(), cleared by init()

    // Startup auto-connect worker.
    std::mutex                               m_autoConnectMutex;
    std::condition_variable                  m_autoConnectCv;
    std::thread                              m_autoConnectThread;
    bool                                     m_autoConnectRunning{false};
    bool                                     m_autoConnectStop{false};
    bool                                     m_systemPowerOn{true};   // guarded by m_autoConnectMutex

    // Gamepad standby mode: set while the box is in STANDBY or LIGHT_SLEEP.
    std::mutex                               m_gamepadStandbyModeMutex;   // serialises setGamepadStandbyMode()
    std::atomic<bool>                        m_gamepadStandby{false};
    std::mutex                               m_standbyHeldMutex;
    std::unordered_map<std::string, bluetooth::AdapterEventData> m_standbyHeld;   // keyed by MAC

    DeviceRegistry m_registry;
    std::unique_ptr<EventBridge> m_eventBridge;
    std::unique_ptr<AuthBridge>  m_authBridge;
    std::unique_ptr<AudioBridge> m_audioBridge;
};

} // namespace Plugin
} // namespace WPEFramework
