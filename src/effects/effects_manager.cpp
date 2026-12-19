#include "effects/effects_manager.h"
#include "effects/effects_themes.h"
#include "animation/animation.h"

#include <objbase.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdio>

#include "app/edge_poc.h"  // mc::systemAnimationsOn()
#include "diagnostics/log.h"
#include "diagnostics/present_stats.h"
#include "rendering/frame_pacer.h"

namespace mc::effects {

namespace {

constexpr wchar_t kRawMsgClass[] = L"VeloraEffectsRawInputMsg";
constexpr int kMaxDeviceRecoveryAttempts = 3;

}  // namespace

double EffectsManager::nowMonotonicSec() {
    static const double invFreq = [] {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return f.QuadPart > 0 ? 1.0 / double(f.QuadPart) : 0.0;
    }();
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    return double(c.QuadPart) * invFreq;
}

LocalWallClock EffectsManager::localWallClock() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    return {int(st.wYear), int(st.wMonth), int(st.wDay), int(st.wHour), int(st.wMinute), int(st.wSecond)};
}

std::wstring EffectsManager::configPath() {
    return log::directory() + L"\\effects.json";
}

void EffectsManager::init(HINSTANCE inst) {
    inst_ = inst;
    loadConfig();
    bool shouldStart = false;
    {
        std::lock_guard l(mutex_);
        shouldStart = config_.masterEnabled;
        weather_.configure(config_.weather);
        if (!shouldStart) {
            metrics_.state = LifecycleState::Disabled;
            metrics_.suppressionMask = SuppressMasterOff;
            metrics_.activeSummary = "Off";
        }
    }
    if (shouldStart) {
        std::lock_guard l(mutex_);
        startWorkerLocked();
    }
}

void EffectsManager::shutdown() {
    stopWorker();
    weather_.stop();
    std::lock_guard l(mutex_);
    metrics_.state = LifecycleState::Disabled;
    metrics_.activeParticles = 0;
    metrics_.activeDeposits = 0;
    metrics_.activeEntities = 0;
    metrics_.snowBinCount = 0;
    metrics_.activeSummary = "Off";
}

std::wstring EffectsManager::decorPath() {
    return log::directory() + L"\\decor.json";
}

bool EffectsManager::loadDecor() {
    const std::wstring path = decorPath();
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) return false;
    std::string text;
    char buf[4096];
    for (std::size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) {
        text.append(buf, n);
        if (text.size() > kMaxDecorFileBytes) break;
    }
    fclose(f);
    DecorDocument doc;
    std::string err;
    if (!parseDecor(text, doc, err)) {
        log::write("decor.json ignored: %s", err.c_str());
        return false;
    }
    {
        std::lock_guard l(mutex_);
        decor_ = std::move(doc);
    }
    decorRev_.fetch_add(1);
    return true;
}

bool EffectsManager::saveDecor(const DecorDocument& doc) const {
    const std::wstring dir = log::directory();
    CreateDirectoryW(dir.c_str(), nullptr);
    const std::wstring path = decorPath();
    const std::wstring tmp = path + L".tmp";
    const std::string text = serializeDecor(doc);
    FILE* f = nullptr;
    if (_wfopen_s(&f, tmp.c_str(), L"wb") || !f) return false;
    const bool wrote = fwrite(text.data(), 1, text.size(), f) == text.size();
    fflush(f);
    fclose(f);
    if (!wrote) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    CopyFileW(path.c_str(), (path + L".bak").c_str(), FALSE);
    if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp.c_str());
        log::write("decor.json atomic save failed");
        return false;
    }
    return true;
}

DecorDocument EffectsManager::decor() const {
    std::lock_guard l(mutex_);
    return decor_;
}

bool EffectsManager::applyDecor(const DecorDocument& doc) {
    {
        std::lock_guard l(mutex_);
        decor_ = doc;
    }
    decorRev_.fetch_add(1);
    if (wakeEvent_) SetEvent(wakeEvent_);
    return saveDecor(doc);
}

bool EffectsManager::loadConfig() {
    loadDecor();
    const std::wstring path = configPath();
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f) {
        {
            std::lock_guard l(mutex_);
            config_ = defaultEffectsConfig();
            const auto now = localWallClock();
            char date[16];
            std::snprintf(date, sizeof date, "%04d-%02d-%02d", now.year, now.month, now.day);
            config_.firstRunDate = date;  // kept in memory; written with the first save
        }
        return false;
    }
    std::string text;
    char buf[4096];
    for (std::size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) {
        text.append(buf, n);
        if (text.size() > kMaxPresetJsonBytes + 1) break;
    }
    fclose(f);

    EffectsConfig parsed;
    const auto errs = parseEffectsConfigJson(text, parsed);
    if (!errs.empty()) {
        for (const auto& e : errs) log::write("effects.json error: %s", e.c_str());
        log::write("effects.json rejected, using safe defaults (master off)");
        std::lock_guard l(mutex_);
        config_ = defaultEffectsConfig();
        metrics_.lastError = errs.front();
        return false;
    }
    // A version 1 file is kept once as effects.v1.json.bak before the first version 2 write replaces it.
    const auto sv = text.find("\"schemaVersion\"");
    if (sv != std::string::npos) {
        const auto digit = text.find_first_not_of(" \t\r\n:", sv + 15);
        if (digit != std::string::npos && text[digit] == '1' && (digit + 1 >= text.size() || text[digit + 1] < '0' || text[digit + 1] > '9'))
            CopyFileW(path.c_str(), (log::directory() + L"\\effects.v1.json.bak").c_str(), TRUE);
    }
    bool stampFirstRun = false;
    {
        std::lock_guard l(mutex_);
        config_ = std::move(parsed);
        if (config_.firstRunDate.empty()) {
            const auto now = localWallClock();
            char date[16];
            std::snprintf(date, sizeof date, "%04d-%02d-%02d", now.year, now.month, now.day);
            config_.firstRunDate = date;
            stampFirstRun = true;
        }
        log::write("effects: loaded %ls (master=%d, layers=%zu)", path.c_str(), int(config_.masterEnabled), config_.layers.size());
    }
    if (stampFirstRun) saveConfig();
    return true;
}

bool EffectsManager::saveConfig() const {
    EffectsConfig snap;
    {
        std::lock_guard l(mutex_);
        snap = config_;
    }
    const std::wstring dir = log::directory();
    CreateDirectoryW(dir.c_str(), nullptr);
    const std::wstring path = configPath();
    const std::wstring tmp = path + L".tmp";
    const std::wstring bak = path + L".bak";

    const std::string text = serializeEffectsConfigJson(snap);
    FILE* f = nullptr;
    if (_wfopen_s(&f, tmp.c_str(), L"wb") || !f) return false;
    const bool wrote = fwrite(text.data(), 1, text.size(), f) == text.size();
    fflush(f);
    fclose(f);
    if (!wrote) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    // Keep last-known-good backup before atomic replace (M-19, UX-04).
    CopyFileW(path.c_str(), bak.c_str(), FALSE);
    if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp.c_str());
        log::write("effects.json atomic save failed");
        return false;
    }
    return true;
}

EffectsConfig EffectsManager::config() const {
    std::lock_guard l(mutex_);
    return config_;
}

bool EffectsManager::masterEnabled() const {
    std::lock_guard l(mutex_);
    return config_.masterEnabled;
}

void EffectsManager::setMasterEnabled(bool on) {
    EffectsConfig c = config();
    if (c.masterEnabled == on) return;
    c.masterEnabled = on;
    applyConfig(c, true);
}

void EffectsManager::applyConfig(const EffectsConfig& cfg, bool persist) {
    if (!validateConfig(cfg).empty()) return;
    const bool wantRun = cfg.masterEnabled;
    bool wasRunning = false;
    {
        std::lock_guard l(mutex_);
        wasRunning = running_.load();
        config_ = cfg;
        weather_.configure(config_.weather);
        configDirty_ = true;
        if (!wantRun) {
            metrics_.state = LifecycleState::Disabled;
            metrics_.suppressionMask = SuppressMasterOff;
            metrics_.activeSummary = "Off";
        }
    }
    if (persist) saveConfig();

    if (wantRun && !wasRunning) {
        std::lock_guard l(mutex_);
        startWorkerLocked();
    } else if (!wantRun && wasRunning) {
        stopWorker();
    } else if (wantRun && wakeEvent_) {
        SetEvent(wakeEvent_);
    }
}

void EffectsManager::clearDeposits() {
    clearDepositsReq_ = true;
    if (wakeEvent_) SetEvent(wakeEvent_);
}

void EffectsManager::triggerCelebration() {
    celebrationReq_ = true;
    if (wakeEvent_) SetEvent(wakeEvent_);
}

void EffectsManager::retryAfterFault() {
    retryFaultReq_ = true;
    externalSuppress_.fetch_and(~SuppressDeviceFault);
    if (wakeEvent_) SetEvent(wakeEvent_);
}

void EffectsManager::simulateDeviceLoss() {
    simulateLossReq_ = true;
    if (wakeEvent_) SetEvent(wakeEvent_);
}

void EffectsManager::setOverviewSuppressed(bool open, std::uint64_t generation) {
    if (open) {
        overviewGen_.store(generation);
        externalSuppress_.fetch_or(SuppressOverviewOpen);
        // Hide overlays immediately and asynchronously so Mission Control frame 0 NEVER sees an artifact
        // and UI thread NEVER blocks on GPU waits (MC-02, M-09).
        std::lock_guard l(hwndMutex_);
        for (HWND h : liveOverlays_) if (h) ShowWindowAsync(h, SW_HIDE);
    } else {
        // Generation-token check: a stale close after a gesture reopen cannot resurrect the overlay (MC-02).
        if (overviewGen_.load() != generation) return;
        externalSuppress_.fetch_and(~SuppressOverviewOpen);
    }
    if (wakeEvent_) SetEvent(wakeEvent_);
}

void EffectsManager::setSessionLocked(bool locked) {
    if (locked) {
        externalSuppress_.fetch_or(SuppressSessionLocked);
        std::lock_guard l(hwndMutex_);
        for (HWND h : liveOverlays_) if (h) ShowWindowAsync(h, SW_HIDE);
    } else {
        externalSuppress_.fetch_and(~SuppressSessionLocked);
        topologyDirty_ = true;
    }
    if (wakeEvent_) SetEvent(wakeEvent_);
}

void EffectsManager::onDisplayChanged() {
    topologyDirty_ = true;
    if (wakeEvent_) SetEvent(wakeEvent_);
}

void EffectsManager::onPowerSuspend() {
    externalSuppress_.fetch_or(SuppressSessionLocked);
    std::lock_guard l(hwndMutex_);
    for (HWND h : liveOverlays_) if (h) ShowWindowAsync(h, SW_HIDE);
    if (wakeEvent_) SetEvent(wakeEvent_);
}

void EffectsManager::onPowerResume() {
    externalSuppress_.fetch_and(~SuppressSessionLocked);
    topologyDirty_ = true;
    if (wakeEvent_) SetEvent(wakeEvent_);
}

void EffectsManager::onDesktopChanged(std::uint64_t desktopToken, bool valid, int direction) {
    desktopToken_.store(desktopToken);
    desktopValid_.store(valid);
    if (direction != 0) pendingDesktopDir_.store(direction);
    if (!valid) {
        externalSuppress_.fetch_or(SuppressDesktopUnknown);
    } else {
        externalSuppress_.fetch_and(~SuppressDesktopUnknown);
    }
    if (wakeEvent_) SetEvent(wakeEvent_);
}

RuntimeMetrics EffectsManager::metrics() const {
    std::lock_guard l(mutex_);
    return metrics_;
}

std::string EffectsManager::weatherSummary() const {
    std::lock_guard l(mutex_);
    return weatherSummary_;
}

void EffectsManager::startWorkerLocked() {
    if (running_.load() || worker_.joinable()) return;
    if (!wakeEvent_) wakeEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    running_ = true;
    metrics_.state = LifecycleState::Starting;
    metrics_.activeSummary = "Starting...";
    worker_ = std::thread([this] { workerLoop(); });
}

void EffectsManager::stopWorker() {
    // Hide overlays immediately before waiting for worker exit (ARC-04, MC-02).
    {
        std::lock_guard l(hwndMutex_);
        for (HWND h : liveOverlays_) if (h) ShowWindowAsync(h, SW_HIDE);
    }
    running_ = false;
    if (wakeEvent_) SetEvent(wakeEvent_);
    if (worker_.joinable()) worker_.join();
    {
        std::lock_guard l(hwndMutex_);
        liveOverlays_.clear();
    }
    if (wakeEvent_) {
        CloseHandle(wakeEvent_);
        wakeEvent_ = nullptr;
    }
    // Worker is joined: publish final Disabled state with zeroed counters (no race with final frame).
    {
        std::lock_guard l(mutex_);
        metrics_.state = LifecycleState::Disabled;
        metrics_.suppressionMask = SuppressMasterOff;
        metrics_.activeParticles = 0;
        metrics_.activeDeposits = 0;
        metrics_.activeEntities = 0;
        metrics_.snowBinCount = 0;
        metrics_.measuredFps = 0.0;
        metrics_.activeSummary = "Off";
    }
}

LRESULT CALLBACK EffectsManager::rawInputWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = reinterpret_cast<EffectsManager*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        self = static_cast<EffectsManager*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else if (msg == WM_INPUT && self) {
        RAWINPUT ri{};
        UINT sz = sizeof ri;
        if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER)) == sizeof(RAWINPUTHEADER) + sizeof(RAWMOUSE) &&
            ri.header.dwType == RIM_TYPEMOUSE) {
            // Transient click signal only; NEVER logs or records input history (E43, SEC-02).
            if (ri.data.mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_DOWN) self->pendingLeftClick_ = true;
            if (ri.data.mouse.usButtonFlags & RI_MOUSE_RIGHT_BUTTON_DOWN) self->pendingRightClick_ = true;
        }
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void EffectsManager::updateRawMouseSink(HWND msgWnd, bool wantClickSignal) {
    if (!msgWnd) return;
    RAWINPUTDEVICE rid{};
    rid.usUsagePage = 0x01;  // Generic desktop
    rid.usUsage = 0x02;      // Mouse
    rid.dwFlags = wantClickSignal ? RIDEV_INPUTSINK : RIDEV_REMOVE;
    rid.hwndTarget = wantClickSignal ? msgWnd : nullptr;
    RegisterRawInputDevices(&rid, 1, sizeof rid);
}

void EffectsManager::workerLoop() {
    log::write("effects worker thread started");
    const HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    PresentStats presentStats;  // --bench-chrome only
    double statsSince = -1.0, maxCostMs = 0.0, sumCostMs = 0.0, maxCaptureMs = 0.0, maxSimMs = 0.0, maxGapMs = 0.0;
    int costFrames = 0;
    double fpsEma = 0.0;

    // Message-only window for optional non-blocking RAWINPUT click ripple signal (E43).
    WNDCLASSEXW wc{sizeof wc};
    wc.lpfnWndProc = &EffectsManager::rawInputWndProc;
    wc.hInstance = inst_;
    wc.lpszClassName = kRawMsgClass;
    RegisterClassExW(&wc);
    HWND rawWnd = CreateWindowExW(0, kRawMsgClass, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, inst_, this);
    bool rawRegistered = false;

    EffectsRenderer renderer;
    EffectsWindowTracker tracker;
    EffectsSimulation sim;
    DynamicRuleEngine rules;
    PerformancePolicy perf;

    tracker.init();
    int recoveryAttempts = 0;
    bool faulted = false;
    if (!renderer.init(inst_)) {
        faulted = true;
        externalSuppress_.fetch_or(SuppressDeviceFault);
        std::lock_guard l(mutex_);
        metrics_.state = LifecycleState::Faulted;
        metrics_.lastError = "Failed to initialize Direct3D 11 / DirectComposition effects device";
        metrics_.activeSummary = "Faulted (GPU unavailable)";
    }

    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer) timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);

    double lastTick = nowMonotonicSec();
    double nextFrameDeadline = lastTick;
    double lastSceneCapture = -10.0;
    double lastWindowMotion = -10.0;
    double lastPowerCheck = -10.0;
    bool cachedBattery = false;
    bool overlaysShown = false;
    SceneSnapshot snap;
    // E55 morning greeting: the first active frame of each morning (after a lock or a cold start) shows it for 8 s.
    int morningDay = -1;
    double morningUntil = -1.0;
    // E57: the default output's peak meter, opened only while E57 runs. A level, never the sound itself.
    Microsoft::WRL::ComPtr<IAudioMeterInformation> meter;
    double meterRetryAt = 0.0;
    // Decorate-mode stickers of the themes on screen; a theme's stickers pop in one after another when it comes up.
    DecorDocument decorLocal;
    std::uint64_t decorSeen = 0;
    std::vector<std::pair<std::string, std::vector<anim::AnimatedValue>>> stickerAppear;  // per theme on screen

    while (running_.load()) {
        // Pump messages for this thread's overlay HWNDs & RAWINPUT sink.
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running_.load()) break;

        const double now = nowMonotonicSec();
        EffectsConfig cfg = config();

        if (retryFaultReq_.exchange(false) && faulted) {
            recoveryAttempts = 0;
            faulted = false;
            if (!renderer.init(inst_)) {
                faulted = true;
                externalSuppress_.fetch_or(SuppressDeviceFault);
            }
        }
        if (clearDepositsReq_.exchange(false)) sim.clearRuntimeDeposits();
        const bool burstNow = celebrationReq_.exchange(false);
        if (burstNow) sim.triggerCelebrationBurst(EffectId::E29_NewYear, &snap);
        if (const int ddir = pendingDesktopDir_.exchange(0); ddir != 0) sim.notifyDesktopSwitch(ddir);
        if (simulateLossReq_.exchange(false)) renderer.simulateDeviceLoss();

        if (configDirty_.exchange(false) || topologyDirty_.exchange(false)) {
            tracker.setConfigScope(cfg.monitorScope, cfg.selectedMonitors, cfg.excludedApps);
            sim.resetClock();
            lastSceneCapture = -10.0;  // Force fresh snapshot immediately
        }
        tracker.setDesktopToken(desktopToken_.load(), desktopValid_.load());

        // Check battery saver & accessibility at bounded cadence (~1 Hz).
        if (now - lastPowerCheck >= 1.0) {
            cachedBattery = EffectsWindowTracker::isBatterySaverOn();
            lastPowerCheck = now;
        }
        const bool reduceMotion = cfg.respectReduceMotion && !systemAnimationsOn();

        // Capture geometry-only desktop snapshot at bounded cadence (~30 Hz while active, zero when suspended).
        std::uint32_t sup = externalSuppress_.load();
        if (!cfg.masterEnabled) sup |= SuppressMasterOff;
        if (cfg.pauseOnBatterySaver && cachedBattery) sup |= SuppressBatterySaver;
        if (cfg.quietMode) sup |= SuppressQuietMode;
        if (faulted) sup |= SuppressDeviceFault;

        // While a window moves, read the scene every frame: what lies on it must stay glued to it, and the snow
        // reacts to its push. At rest 30 Hz is enough to notice a window starting to move.
        const double captureEvery = (now - lastWindowMotion < 0.4) ? 0.0 : (1.0 / 30.0);
        if (sup == SuppressNone && (now - lastSceneCapture >= captureEvery)) {
            tracker.setSelfWindows(renderer.overlayHandles());
            snap = tracker.capture(now);
            lastSceneCapture = now;
            for (const auto& w : snap.windows)
                if (w.vx != 0.0 || w.vy != 0.0 || w.ax != 0.0 || w.ay != 0.0) { lastWindowMotion = now; break; }
            maxCaptureMs = std::max(maxCaptureMs, (nowMonotonicSec() - now) * 1000.0);
        }
        if (cfg.pauseOnFullscreen && snap.fullscreenActive) sup |= SuppressFullscreen;
        bool anyMonitorEnabled = false;
        for (const auto& m : snap.monitors) if (m.enabled) { anyMonitorEnabled = true; break; }
        if (sup == SuppressNone && !snap.monitors.empty() && !anyMonitorEnabled) sup |= SuppressNoMonitors;

        // Evaluate Dynamic Effects rules & weather (zero network if weather.enabled == false).
        const WeatherStatus wst = weather_.status(now);
        RuleContext rctx;
        rctx.wall = localWallClock();
        rctx.monotonicSec = now;
        rctx.suppressionMask = sup;
        rctx.reduceMotion = reduceMotion;
        rctx.weather = wst.condition;
        rctx.weatherFresh = wst.fresh;
        rctx.explicitTaskCompleted = burstNow;
        {
            const int dayKey = rctx.wall.year * 400 + rctx.wall.month * 32 + rctx.wall.day;
            if (cfg.morningGreeting && sup == SuppressNone && rctx.wall.hour >= 5 && rctx.wall.hour < 11 && morningDay != dayKey) {
                morningDay = dayKey;
                morningUntil = now + 8.0;
            }
            rctx.morningGreetingDue = now < morningUntil;
        }
        const RuleEvaluation eval = rules.evaluate(cfg, rctx);

        if (eval.suppressed || faulted) {
            if (overlaysShown) {
                renderer.setVisible(false);
                renderer.clearAndPresentBlank();
                renderer.trim();
                overlaysShown = false;
            }
            if (rawRegistered) {
                updateRawMouseSink(rawWnd, false);
                rawRegistered = false;
            }
            sim.resetClock();
            {
                std::lock_guard l(mutex_);
                weatherSummary_ = wst.summary;
                metrics_.state = faulted ? LifecycleState::Faulted : LifecycleState::Suspended;
                metrics_.suppressionMask = eval.suppressionMask;
                metrics_.measuredFps = 0.0;
                metrics_.activeSummary = eval.statusReason;
            }
            fpsEma = 0.0;
            statsSince = -1.0;
            // Suspended: sleep cleanly on wakeEvent_ (or 250 ms for fullscreen/battery recheck), zero GPU rendering!
            const DWORD waitMs = (sup & (SuppressFullscreen | SuppressBatterySaver)) ? 250 : 1000;
            MsgWaitForMultipleObjectsEx(1, &wakeEvent_, waitMs, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            lastTick = nowMonotonicSec();
            nextFrameDeadline = lastTick;
            continue;
        }

        // Sync per-monitor DirectComposition targets if topology changed.
        if (!renderer.syncMonitors(snap.monitors)) {
            log::write("effects: monitor target sync failed");
        }
        {
            std::lock_guard l(hwndMutex_);
            liveOverlays_ = renderer.overlayHandles();
        }
        tracker.setSelfWindows(renderer.overlayHandles());

        const auto activeLayers = composeEffectiveLayers(cfg, eval);
        sim.setEffectiveLayers(activeLayers, reduceMotion, cfg.allowPocEffects);
        if (eval.burstTriggered) sim.triggerCelebrationBurst(EffectId::E29_NewYear, &snap);
        sim.setBanner(eval.bannerText, eval.countdownTargetSec >= 0
                                           ? std::max(-1LL, eval.countdownTargetSec - localSeconds(rctx.wall))
                                           : -1LL);
        if (sim.wantsAudioLevel()) {
            if (!meter && now >= meterRetryAt) {
                Microsoft::WRL::ComPtr<IMMDeviceEnumerator> en;
                Microsoft::WRL::ComPtr<IMMDevice> dev;
                if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&en))) ||
                    FAILED(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev)) ||
                    FAILED(dev->Activate(__uuidof(IAudioMeterInformation), CLSCTX_ALL, nullptr, &meter)))
                    meter.Reset();
                meterRetryAt = now + 2.0;  // no device, or it went away: try again later, never every frame
            }
            float peak = 0.f;
            if (meter && FAILED(meter->GetPeakValue(&peak))) { meter.Reset(); peak = 0.f; }
            sim.setAudioLevel(double(peak));
        } else if (meter) {
            meter.Reset();
        }

        bool needClickSink = false;
        for (const auto& l : activeLayers)
            if (l.effectId == EffectId::E43_ClickRipple && l.enabled) needClickSink = true;
        if (needClickSink != rawRegistered) {
            updateRawMouseSink(rawWnd, needClickSink);
            rawRegistered = needClickSink;
        }

        perf.configure(cfg.quality, cfg.fpsLimit, cachedBattery);

        // Ephemeral cursor sample (never logged or persisted, SEC-02).
        EphemeralCursorInput cur;
        POINT pt{};
        if (GetCursorPos(&pt)) {
            cur.valid = true;
            cur.x = double(pt.x);
            cur.y = double(pt.y);
            cur.clickedLeft = pendingLeftClick_.exchange(false);
            cur.clickedRight = pendingRightClick_.exchange(false);
        }

        const double frameGap = now - lastTick;
        const double dt = std::clamp(frameGap, 0.0, EffectsSimulation::kMaxElapsedInput);
        lastTick = now;
        if (frameGap > 1e-4) fpsEma = fpsEma > 0.0 ? fpsEma * 0.9 + 0.1 / frameGap : 1.0 / frameGap;

        const double tSim0 = nowMonotonicSec();
        sim.update(dt, snap, cur, perf);
        RenderPacket pkt = sim.buildRenderPacket(snap);
        pkt.layering = cfg.windowLayering;
        {
            const std::uint64_t rev = decorRev_.load();
            const bool edited = rev != decorSeen;
            if (edited) {
                std::lock_guard l(mutex_);
                decorLocal = decor_;
                decorSeen = rev;
            }
            std::vector<std::pair<std::string, std::vector<anim::AnimatedValue>>> appearNow;
            for (const ThemeDescriptor* t : activeThemes(cfg, eval)) {
                const DecorScene* scene = findDecorScene(decorLocal, t->id);
                const std::size_t n = scene ? scene->items.size() : 0;
                auto prev = std::find_if(stickerAppear.begin(), stickerAppear.end(), [&](const auto& e) { return e.first == t->id; });
                if (prev != stickerAppear.end() && prev->second.size() == n) {
                    appearNow.push_back(std::move(*prev));
                } else {
                    const bool popIn = prev == stickerAppear.end() && !reduceMotion;
                    std::vector<anim::AnimatedValue> a(n, anim::AnimatedValue(popIn ? 0.0 : 1.0));
                    if (popIn)
                        for (std::size_t i = 0; i < n; ++i)
                            a[i].springTo(1.0, now, {420.0, 0.62, 1.0, 0.0}, 0.002, 0.25 + anim::staggerDelay(i, n, 0.06, 0.6));
                    appearNow.emplace_back(t->id, std::move(a));
                }
                if (!scene || decorEditing_.load()) continue;
                const auto& appear = appearNow.back().second;
                for (std::size_t i = 0; i < n; ++i) {
                    const DecorItem& it = scene->items[i];
                    int mi = -1;
                    for (int m = 0; m < int(snap.monitors.size()); ++m) {
                        if (!it.monitor.empty() && snap.monitors[m].deviceName == it.monitor) { mi = m; break; }
                        if (mi < 0 && snap.monitors[m].primary) mi = m;
                    }
                    if (mi < 0 || !snap.monitors[mi].enabled) continue;
                    const auto& mon = snap.monitors[mi];
                    const PlacedDecor pd = placeDecorItem(it, mon.bounds, mon.dpiScale);
                    pkt.stickers.push_back({it.sprite, it.variant, it.customAsset, mi, pd.cx, pd.cy, pd.size,
                                            it.angleDeg * 3.14159265358979323846 / 180.0, it.flipX, appear[i].value(now)});
                }
            }
            stickerAppear = std::move(appearNow);
        }
        const double tSim1 = nowMonotonicSec();

        if (!overlaysShown) {
            renderer.setVisible(true);
            overlaysShown = true;
        }
        renderer.setFrameRateCap(std::max(30, perf.effectiveFpsCap()));
        const bool ok = renderer.renderFrame(pkt, sim.collision());
        const double tRen1 = nowMonotonicSec();

        if (!ok) {
            // Bounded GPU device-loss recovery (REN-04, T15, G13).
            renderer.setVisible(false);
            overlaysShown = false;
            renderer.shutdown();
            ++recoveryAttempts;
            log::write("effects: GPU device lost (attempt %d/%d)", recoveryAttempts, kMaxDeviceRecoveryAttempts);
            if (recoveryAttempts <= kMaxDeviceRecoveryAttempts) {
                Sleep(DWORD(400 * recoveryAttempts));
                if (renderer.init(inst_)) {
                    renderer.syncMonitors(snap.monitors);
                    sim.resetClock();
                    lastTick = nowMonotonicSec();
                    continue;
                }
            }
            faulted = true;
            externalSuppress_.fetch_or(SuppressDeviceFault);
            std::lock_guard l(mutex_);
            metrics_.state = LifecycleState::Faulted;
            metrics_.lastError = "GPU device lost repeatedly; Effects disabled safely (click Retry GPU to recover)";
            metrics_.activeSummary = "Faulted (GPU recovery limit reached)";
            continue;
        }
        recoveryAttempts = 0;

        const double simMs = (tSim1 - tSim0) * 1000.0;
        const double renMs = (tRen1 - tSim1) * 1000.0 - renderer.lastWaitMs();  // waiting for the display is not work
        perf.recordFrameCostMs(simMs + renMs);

        {
            std::lock_guard l(mutex_);
            weatherSummary_ = wst.summary;
            metrics_.state = LifecycleState::Running;
            metrics_.suppressionMask = SuppressNone;
            metrics_.effectiveQuality = perf.effectiveQuality();
            metrics_.effectiveFpsCap = perf.effectiveFpsCap();
            metrics_.activeParticles = sim.activeParticleCount();
            metrics_.activeDeposits = sim.activeDepositCount();
            metrics_.activeEntities = sim.activeEntityCount();
            metrics_.snowBinCount = sim.snowBinCount();
            metrics_.droppedSpawns = sim.droppedSpawns();
            metrics_.shedDeposits = sim.shedDeposits();
            metrics_.lastSimMs = simMs;
            metrics_.lastRenderMs = renMs;
            metrics_.measuredFps = fpsEma;  // the real loop rate, not capped to the target
            metrics_.activeSummary = eval.statusReason;
            metrics_.lastError.clear();
        }

        if (frame_pacer::measuring()) {  // which frames DWM really showed, every 5 s
            if (statsSince < 0.0) { presentStats.begin(); statsSince = now; maxCostMs = sumCostMs = maxCaptureMs = maxSimMs = maxGapMs = 0.0; costFrames = 0; }
            presentStats.poll();
            maxCostMs = std::max(maxCostMs, simMs + renMs);
            maxSimMs = std::max(maxSimMs, simMs);
            maxGapMs = std::max(maxGapMs, frameGap * 1000.0);
            sumCostMs += simMs + renMs;
            ++costFrames;
            if (now - statsSince >= 5.0) {
                const auto r = presentStats.result();
                const unsigned* f = r.perFrame;
                log::write("effects frames: %u presented of %u refreshes, longest gap %.2f ms, loop %.1f fps, "
                           "refreshes per frame 1:%u 2:%u 3:%u 4:%u 5:%u 6+:%u, mean frame work %.2f ms, longest frame work %.2f ms; own frames %s; longest capture %.2f sim %.2f loop gap %.2f ms",
                           r.presented, r.refreshes, r.maxGapMs, fpsEma, f[1], f[2], f[3], f[4], f[5], f[6], sumCostMs / std::max(1, costFrames), maxCostMs,
                           renderer.takePacing().c_str(), maxCaptureMs, maxSimMs, maxGapMs);
                presentStats.begin();
                statsSince = now;
                maxCostMs = sumCostMs = maxCaptureMs = maxSimMs = maxGapMs = 0.0;
                costFrames = 0;
            }
        }

        const double targetPeriodSec = 1.0 / double(std::max(30, perf.effectiveFpsCap()));
        const double afterFrame = nowMonotonicSec();
        if (renderer.pacesItself()) {
            // Each swap chain waits for its own display (Present with a sync interval), so the timer only keeps the loop
            // from spinning if a swap chain stops blocking. A timer drifts against the display: frames landed 3 and 5 refreshes apart.
            nextFrameDeadline = now + 0.5 * targetPeriodSec;
        } else {
            nextFrameDeadline += targetPeriodSec;
            if (nextFrameDeadline < afterFrame - targetPeriodSec || nextFrameDeadline > afterFrame + 2.0 * targetPeriodSec) {
                nextFrameDeadline = afterFrame + targetPeriodSec;
            }
        }
        // Non-busy phase-locked wait for next frame interval using high-res waitable timer + wakeEvent_.
        const double sleepSec = nextFrameDeadline - afterFrame;
        if (sleepSec > 0.0005 && timer) {
            LARGE_INTEGER due{};
            due.QuadPart = -LONGLONG(sleepSec * 1e7);
            SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE);
            HANDLE waits[2] = {wakeEvent_, timer};
            MsgWaitForMultipleObjectsEx(2, waits, DWORD(sleepSec * 1000.0) + 10, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        }
    }

    if (rawRegistered) updateRawMouseSink(rawWnd, false);
    if (rawWnd) DestroyWindow(rawWnd);
    if (timer) CloseHandle(timer);
    renderer.setVisible(false);
    renderer.shutdown();
    tracker.reset();
    sim.resetAll();
    meter.Reset();
    if (SUCCEEDED(co)) CoUninitialize();
    log::write("effects worker thread stopped");
}

}  // namespace mc::effects
