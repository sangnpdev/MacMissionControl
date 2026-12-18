#pragma once
// Top-level Velora Effects lifecycle manager (03-SYSTEM-ARCHITECTURE.md, 19-MISSION-CONTROL-INTEGRATION.md).
// Strictly opt-in: creates ZERO threads, GPU devices, overlay windows, or hooks while masterEnabled == false.
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "effects/decor_model.h"
#include "effects/effects_renderer.h"
#include "effects/effects_rules.h"
#include "effects/effects_simulation.h"
#include "effects/effects_types.h"
#include "effects/effects_window_tracker.h"
#include "effects/weather_client.h"

namespace mc::effects {

class EffectsManager {
public:
    ~EffectsManager() { shutdown(); }

    void init(HINSTANCE inst);
    void shutdown();

    // Persistence in %LOCALAPPDATA%\MissionControl\effects.json (atomic write + backup, M-19).
    bool loadConfig();
    bool saveConfig() const;
    static std::wstring configPath();

    EffectsConfig config() const;
    void applyConfig(const EffectsConfig& cfg, bool persist = true);
    void setMasterEnabled(bool on);
    bool masterEnabled() const;

    // Decorate mode stickers in %LOCALAPPDATA%\MissionControl\decor.json (atomic write + backup). UI thread.
    static std::wstring decorPath();
    DecorDocument decor() const;
    bool applyDecor(const DecorDocument& doc);  // saves; the overlay picks it up on its next frame
    // While the editor is open it draws the stickers itself: the overlay leaves them out.
    void setDecorEditing(bool on) { decorEditing_.store(on); }

    // Runtime user actions.
    void clearDeposits();
    void triggerCelebration();
    void retryAfterFault();

    // Mission Control & OS lifecycle hooks (called on UI thread, strictly non-blocking, MC-02).
    void setOverviewSuppressed(bool open, std::uint64_t generation);
    void setSessionLocked(bool locked);
    void onDisplayChanged();
    void onPowerSuspend();
    void onPowerResume();
    void onDesktopChanged(std::uint64_t desktopToken, bool valid, int direction);

    // Aggregate status & metrics snapshot for Settings UI and diagnostics.
    RuntimeMetrics metrics() const;
    std::string weatherSummary() const;

    // Tests only: inject GPU device loss on the running Effects thread.
    void simulateDeviceLoss();

private:
    void startWorkerLocked();
    void stopWorker();
    void workerLoop();
    void updateRawMouseSink(HWND msgWnd, bool wantClickSignal);

    static LRESULT CALLBACK rawInputWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp);
    static double nowMonotonicSec();
    static LocalWallClock localWallClock();
    bool loadDecor();
    bool saveDecor(const DecorDocument& doc) const;

    HINSTANCE inst_ = nullptr;
    mutable std::mutex mutex_;
    EffectsConfig config_ = defaultEffectsConfig();
    RuntimeMetrics metrics_;
    std::string weatherSummary_ = "Weather disabled (offline)";

    std::atomic<bool> running_{false};
    std::atomic<std::uint32_t> externalSuppress_{SuppressNone};
    std::atomic<std::uint64_t> overviewGen_{0};
    std::atomic<std::uint64_t> desktopToken_{1};
    std::atomic<bool> desktopValid_{true};
    std::atomic<int> pendingDesktopDir_{0};
    std::atomic<bool> configDirty_{true};  // the scope and exclusions loaded from effects.json apply on the first frame
    std::atomic<bool> topologyDirty_{false};
    std::atomic<bool> clearDepositsReq_{false};
    std::atomic<bool> celebrationReq_{false};
    std::atomic<bool> simulateLossReq_{false};
    std::atomic<bool> retryFaultReq_{false};

    // Cached overlay HWNDs for immediate non-blocking ShowWindowAsync(SW_HIDE) from UI thread on overview open.
    mutable std::mutex hwndMutex_;
    std::vector<HWND> liveOverlays_;

    // Ephemeral click pulse captured via non-blocking RAWINPUT (only while E43 is active; cleared immediately).
    std::atomic<bool> pendingLeftClick_{false};
    std::atomic<bool> pendingRightClick_{false};

    DecorDocument decor_;                   // guarded by mutex_
    std::atomic<std::uint64_t> decorRev_{1};
    std::atomic<bool> decorEditing_{false};
    HANDLE wakeEvent_ = nullptr;
    std::thread worker_;
    WeatherClient weather_;
};

}  // namespace mc::effects
