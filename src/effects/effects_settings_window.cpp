#include "effects/effects_settings_window.h"

#include <commdlg.h>
#include <d2d1_1helper.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "diagnostics/log.h"

namespace mc::effects {

using Microsoft::WRL::ComPtr;

namespace {

constexpr wchar_t kSettingsClass[] = L"VeloraEffectsSettingsWindow";
constexpr wchar_t kPreviewClass[] = L"VeloraEffectsStudioPreview";
constexpr UINT_PTR kTimerStatus = 1;
constexpr UINT_PTR kTimerPreview = 2;

enum CtrlId {
    IDC_MASTER = 1000, IDC_TAB, IDC_APPLY, IDC_CANCEL, IDC_RESET, IDC_CLEAR_DEP, IDC_RETRY_GPU,
    IDC_CAT_FILTER, IDC_EFFECT_LIST, IDC_PRESET_CMB, IDC_APPLY_PRESET, IDC_CELEBRATE,
    IDC_SLD_DENSITY, IDC_SLD_SIZE, IDC_SLD_SPEED, IDC_SLD_WIND, IDC_SLD_WINDDIR, IDC_SLD_GRAVITY,
    IDC_SLD_OPACITY, IDC_SLD_GLOW, IDC_SLD_DEPTH, IDC_SLD_MELT, IDC_SLD_RATIO, IDC_SLD_CURSTR,
    IDC_CHK_COLLISION, IDC_CHK_ACCUM, IDC_CHK_TASKBAR, IDC_CHK_CURSOR, IDC_CHK_FLASH,
    IDC_STUDIO_LIST, IDC_STUDIO_DUP, IDC_STUDIO_IMPORT, IDC_STUDIO_EXPORT, IDC_STUDIO_TEX, IDC_STUDIO_DEL, IDC_STUDIO_CLEAR,
    IDC_AUTO_ENABLE, IDC_MANUAL_OVR, IDC_RULES_LIST, IDC_BDAY_M, IDC_BDAY_D, IDC_TASK_DONE, IDC_WEATHER_ON, IDC_WEATHER_CITY,
    IDC_CMB_FPS, IDC_CMB_QUALITY, IDC_CMB_MONSCOPE, IDC_MON_LIST, IDC_EXCL_LIST, IDC_EXCL_ADD, IDC_EXCL_REM,
    IDC_CHK_PAUSE_FS, IDC_CHK_PAUSE_BATT, IDC_CHK_REDUCE, IDC_CHK_QUIET, IDC_CHK_POC
};

std::wstring widen(std::string_view s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(std::size_t(std::max(0, n)), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}

std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(std::size_t(std::max(0, n)), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

double nowSec() {
    static const double invF = [] { LARGE_INTEGER f{}; QueryPerformanceFrequency(&f); return f.QuadPart > 0 ? 1.0 / double(f.QuadPart) : 0.0; }();
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    return double(c.QuadPart) * invF;
}

void showCtrl(HWND h, bool vis) { if (h) ShowWindow(h, vis ? SW_SHOW : SW_HIDE); }

}  // namespace

int EffectsSettingsWindow::S(int px) const { return MulDiv(px, dpi_, 96); }

void EffectsSettingsWindow::show(HINSTANCE inst, EffectsManager* mgr) {
    inst_ = inst;
    mgr_ = mgr;
    if (hwnd_) {
        if (IsIconic(hwnd_)) ShowWindow(hwnd_, SW_RESTORE);
        SetForegroundWindow(hwnd_);
        syncFromManager();
        return;
    }

    INITCOMMONCONTROLSEX icc{sizeof icc, ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc{sizeof wc};
    wc.lpfnWndProc = &EffectsSettingsWindow::wndProc;
    wc.hInstance = inst;
    wc.lpszClassName = kSettingsClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    RegisterClassExW(&wc);

    WNDCLASSEXW pwc{sizeof pwc};
    pwc.lpfnWndProc = &EffectsSettingsWindow::previewWndProc;
    pwc.hInstance = inst;
    pwc.lpszClassName = kPreviewClass;
    pwc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    pwc.hbrBackground = nullptr;
    RegisterClassExW(&pwc);

    const UINT dpi = GetDpiForSystem();
    hwnd_ = CreateWindowExW(WS_EX_CONTROLPARENT, kSettingsClass, L"Velora Effects — Settings & Effect Studio",
                            WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                            MulDiv(980, dpi, 96), MulDiv(720, dpi, 96), nullptr, nullptr, inst, this);
    if (!hwnd_) { log::lastError("CreateWindow(VeloraEffectsSettings)"); return; }
    ShowWindow(hwnd_, SW_SHOWNORMAL);
    SetForegroundWindow(hwnd_);
}

void EffectsSettingsWindow::close() {
    if (hwnd_) DestroyWindow(hwnd_);
}

bool EffectsSettingsWindow::preTranslate(MSG* msg) {
    return hwnd_ && IsDialogMessageW(hwnd_, msg);
}

LRESULT CALLBACK EffectsSettingsWindow::wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    EffectsSettingsWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = static_cast<EffectsSettingsWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = h;
    } else {
        self = reinterpret_cast<EffectsSettingsWindow*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    }
    return self ? self->onMessage(msg, wp, lp) : DefWindowProcW(h, msg, wp, lp);
}

LRESULT CALLBACK EffectsSettingsWindow::previewWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = reinterpret_cast<EffectsSettingsWindow*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        self = static_cast<EffectsSettingsWindow*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    return self ? self->onPreviewMessage(h, msg, wp, lp) : DefWindowProcW(h, msg, wp, lp);
}

EffectLayerConfig* EffectsSettingsWindow::findOrAddLayer(EffectId id, bool createIfMissing) {
    const auto cat = descriptorOf(id).category;
    auto& vec = (cat == EffectCategory::WindowMotion) ? draft_.motionLayers
              : (cat == EffectCategory::Cursor) ? draft_.cursorLayers : draft_.layers;
    for (auto& l : vec) if (l.effectId == id) return &l;
    if (!createIfMissing) return nullptr;
    if (vec.size() >= kMaxPresetLayers) vec.erase(vec.begin());
    vec.push_back({id, true, descriptorOf(id).defaults});
    return &vec.back();
}

const EffectLayerConfig* EffectsSettingsWindow::findLayer(EffectId id) const {
    const auto cat = descriptorOf(id).category;
    const auto& vec = (cat == EffectCategory::WindowMotion) ? draft_.motionLayers
                    : (cat == EffectCategory::Cursor) ? draft_.cursorLayers : draft_.layers;
    for (const auto& l : vec) if (l.effectId == id) return &l;
    return nullptr;
}

void EffectsSettingsWindow::createControls() {
    dpi_ = int(GetDpiForWindow(hwnd_));
    NONCLIENTMETRICSW ncm{sizeof ncm};
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0, UINT(dpi_));
    font_ = CreateFontIndirectW(&ncm.lfMessageFont);
    LOGFONTW bf = ncm.lfMessageFont;
    bf.lfWeight = FW_SEMIBOLD;
    boldFont_ = CreateFontIndirectW(&bf);

    auto mk = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int id = 0, DWORD ex = 0, bool bold = false) {
        HWND c = CreateWindowExW(ex, cls, text, WS_CHILD | style, 0, 0, 10, 10, hwnd_,
                                 reinterpret_cast<HMENU>(INT_PTR(id)), inst_, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(bold ? boldFont_ : font_), TRUE);
        return c;
    };
    auto mkSlider = [&](const wchar_t* lbl, int id, int lo, int hi) -> SliderRow {
        SliderRow r;
        r.label = mk(L"STATIC", lbl, SS_LEFT);
        r.slider = mk(TRACKBAR_CLASSW, L"", TBS_HORZ | TBS_NOTICKS | WS_TABSTOP, id);
        SendMessageW(r.slider, TBM_SETRANGE, TRUE, MAKELPARAM(lo, hi));
        r.value = mk(L"STATIC", L"0", SS_RIGHT);
        return r;
    };

    // Global Header & Footer
    chkMaster_ = mk(L"BUTTON", L"Enable Velora Effects (Master Switch)", BS_AUTOCHECKBOX | WS_VISIBLE | WS_TABSTOP, IDC_MASTER, 0, true);
    lblStatus_ = mk(L"STATIC", L"Status: Off", WS_VISIBLE | SS_RIGHT);
    btnClearDep_ = mk(L"BUTTON", L"Clear Deposits", BS_PUSHBUTTON | WS_VISIBLE | WS_TABSTOP, IDC_CLEAR_DEP);
    btnRetryGpu_ = mk(L"BUTTON", L"Retry GPU", BS_PUSHBUTTON | WS_TABSTOP, IDC_RETRY_GPU);
    btnReset_ = mk(L"BUTTON", L"Reset Defaults", BS_PUSHBUTTON | WS_VISIBLE | WS_TABSTOP, IDC_RESET);
    btnCancel_ = mk(L"BUTTON", L"Cancel", BS_PUSHBUTTON | WS_VISIBLE | WS_TABSTOP, IDC_CANCEL);
    btnApply_ = mk(L"BUTTON", L"Apply & Save", BS_DEFPUSHBUTTON | WS_VISIBLE | WS_TABSTOP, IDC_APPLY);

    tab_ = mk(WC_TABCONTROLW, L"", WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS, IDC_TAB);
    const wchar_t* tabs[] = {L"Atmosphere & Catalog", L"Parameters", L"Effect Studio (Live Preview)", L"Automation", L"Performance & Scope"};
    for (int i = 0; i < 5; ++i) {
        TCITEMW ti{TCIF_TEXT};
        ti.pszText = const_cast<wchar_t*>(tabs[i]);
        TabCtrl_InsertItem(tab_, i, &ti);
    }

    // Tab 0: Atmosphere & Effects Catalog
    cmbCategory_ = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, IDC_CAT_FILTER);
    const wchar_t* cats[] = {L"All Effects (E01-E45)", L"Seasonal (E01-E06)", L"Weather (E07-E12)", L"Ambient (E13-E20)",
                             L"Living Desktop (E21-E25)", L"Festive (E26-E32)", L"Window Motion (E33-E41)", L"Cursor (E42-E45)"};
    for (auto* s : cats) SendMessageW(cmbCategory_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
    SendMessageW(cmbCategory_, CB_SETCURSEL, 0, 0);

    cmbPreset_ = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, IDC_PRESET_CMB);
    btnApplyPreset_ = mk(L"BUTTON", L"Apply Preset", BS_PUSHBUTTON | WS_TABSTOP, IDC_APPLY_PRESET);
    btnCelebrate_ = mk(L"BUTTON", L"Trigger Celebration", BS_PUSHBUTTON | WS_TABSTOP, IDC_CELEBRATE);

    lstEffects_ = mk(WC_LISTVIEWW, L"", LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_TABSTOP | WS_BORDER, IDC_EFFECT_LIST, WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(lstEffects_, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    const wchar_t* eCols[] = {L"ID", L"Effect", L"Category", L"Priority"};
    const int eW[] = {75, 290, 140, 85};
    for (int i = 0; i < 4; ++i) {
        LVCOLUMNW c{LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM};
        c.pszText = const_cast<wchar_t*>(eCols[i]); c.cx = S(eW[i]); c.iSubItem = i;
        ListView_InsertColumn(lstEffects_, i, &c);
    }
    txtDesc_ = mk(L"EDIT", L"", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_BORDER, 0, WS_EX_CLIENTEDGE);

    // Tab 1: Parameters
    lblParamTitle_ = mk(L"STATIC", L"Selected Effect Parameters", SS_LEFT, 0, 0, true);
    sldDensity_ = mkSlider(L"Density", IDC_SLD_DENSITY, 0, 100);
    sldSize_ = mkSlider(L"Particle Size", IDC_SLD_SIZE, 10, 200);
    sldSpeed_ = mkSlider(L"Movement Speed", IDC_SLD_SPEED, 10, 200);
    sldWind_ = mkSlider(L"Wind Strength", IDC_SLD_WIND, 0, 100);
    sldWindDir_ = mkSlider(L"Wind Direction", IDC_SLD_WINDDIR, -100, 100);
    sldGravity_ = mkSlider(L"Gravity", IDC_SLD_GRAVITY, 0, 200);
    sldOpacity_ = mkSlider(L"Opacity", IDC_SLD_OPACITY, 5, 100);
    sldGlow_ = mkSlider(L"Brightness / Glow", IDC_SLD_GLOW, 0, 100);
    sldDepth_ = mkSlider(L"Accumulation Depth (DIP)", IDC_SLD_DEPTH, 2, 32);
    sldMelt_ = mkSlider(L"Melt / Fade Rate", IDC_SLD_MELT, 0, 100);
    sldRatio_ = mkSlider(L"Blossom / Petal Mix", IDC_SLD_RATIO, 0, 100);
    sldCursorStr_ = mkSlider(L"Cursor Field Strength", IDC_SLD_CURSTR, -100, 100);
    chkCollision_ = mk(L"BUTTON", L"Window Edge Collision", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CHK_COLLISION);
    chkAccum_ = mk(L"BUTTON", L"Surface Accumulation", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CHK_ACCUM);
    chkTaskbar_ = mk(L"BUTTON", L"Taskbar Accumulation", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CHK_TASKBAR);
    chkCursor_ = mk(L"BUTTON", L"Cursor Interaction", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CHK_CURSOR);
    chkFlashOptIn_ = mk(L"BUTTON", L"Thunderstorm Muted Glow (Off by Default; Disabled under Reduce Motion)", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CHK_FLASH);

    // Tab 2: Effect Studio (Live Interactive GPU/D2D Preview)
    previewHwnd_ = CreateWindowExW(WS_EX_CLIENTEDGE, kPreviewClass, L"", WS_CHILD, 0, 0, 10, 10, hwnd_, nullptr, inst_, this);
    lblStudioHint_ = mk(L"STATIC", L"Interactive Live Preview: Drag either mock window slowly (deposits follow) or rapidly (shedding onto lower ledge & taskbar); move cursor to interact.", SS_LEFT);
    lstStudioPresets_ = mk(WC_LISTVIEWW, L"", LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_TABSTOP | WS_BORDER, IDC_STUDIO_LIST, WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(lstStudioPresets_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    {
        LVCOLUMNW c{LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM};
        c.pszText = const_cast<wchar_t*>(L"Preset"); c.cx = S(220); c.iSubItem = 0;
        ListView_InsertColumn(lstStudioPresets_, 0, &c);
    }
    btnStudioDup_ = mk(L"BUTTON", L"Duplicate Preset", BS_PUSHBUTTON | WS_TABSTOP, IDC_STUDIO_DUP);
    btnStudioImport_ = mk(L"BUTTON", L"Import JSON...", BS_PUSHBUTTON | WS_TABSTOP, IDC_STUDIO_IMPORT);
    btnStudioExport_ = mk(L"BUTTON", L"Export JSON...", BS_PUSHBUTTON | WS_TABSTOP, IDC_STUDIO_EXPORT);
    btnStudioTex_ = mk(L"BUTTON", L"Import Texture...", BS_PUSHBUTTON | WS_TABSTOP, IDC_STUDIO_TEX);
    btnStudioDel_ = mk(L"BUTTON", L"Delete User Preset", BS_PUSHBUTTON | WS_TABSTOP, IDC_STUDIO_DEL);
    btnStudioClear_ = mk(L"BUTTON", L"Clear Preview", BS_PUSHBUTTON | WS_TABSTOP, IDC_STUDIO_CLEAR);

    // Tab 3: Automation (Dynamic Effects)
    chkAuto_ = mk(L"BUTTON", L"Enable Dynamic Effects Automation (Local Calendar, Time-of-Day, Opt-In Weather)", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_AUTO_ENABLE, 0, true);
    chkManualOverride_ = mk(L"BUTTON", L"Manual Override (Pause rules until unchecked)", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_MANUAL_OVR);
    lstRules_ = mk(WC_LISTVIEWW, L"", LVS_REPORT | LVS_SINGLESEL | WS_TABSTOP | WS_BORDER, IDC_RULES_LIST, WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(lstRules_, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    const wchar_t* rCols[] = {L"Rule", L"Effect", L"Priority"};
    const int rW[] = {340, 120, 80};
    for (int i = 0; i < 3; ++i) {
        LVCOLUMNW c{LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM};
        c.pszText = const_cast<wchar_t*>(rCols[i]); c.cx = S(rW[i]); c.iSubItem = i;
        ListView_InsertColumn(lstRules_, i, &c);
    }
    lblBday_ = mk(L"STATIC", L"Birthday Date (Month / Day, 0 = off):", SS_LEFT);
    edtBdayMonth_ = mk(L"EDIT", L"0", ES_NUMBER | WS_BORDER | WS_TABSTOP, IDC_BDAY_M, WS_EX_CLIENTEDGE);
    edtBdayDay_ = mk(L"EDIT", L"0", ES_NUMBER | WS_BORDER | WS_TABSTOP, IDC_BDAY_D, WS_EX_CLIENTEDGE);
    btnTaskCelebrate_ = mk(L"BUTTON", L"Task Completed (Trigger E29 Confetti Burst)", BS_PUSHBUTTON | WS_TABSTOP, IDC_TASK_DONE);
    chkWeather_ = mk(L"BUTTON", L"Opt-in Live Weather (HTTPS Open-Meteo, Coarse City Only, No GPS)", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_WEATHER_ON);
    lblCity_ = mk(L"STATIC", L"City / Region:", SS_LEFT);
    edtCity_ = mk(L"EDIT", L"", WS_BORDER | WS_TABSTOP, IDC_WEATHER_CITY, WS_EX_CLIENTEDGE);
    lblWeatherStatus_ = mk(L"STATIC", L"Weather disabled (offline)", SS_LEFT);

    // Tab 4: Performance & Scope
    lblFps_ = mk(L"STATIC", L"Frame Rate Cap:", SS_LEFT);
    cmbFps_ = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, IDC_CMB_FPS);
    for (auto* s : {L"30 FPS", L"60 FPS", L"120 FPS"}) SendMessageW(cmbFps_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
    lblQuality_ = mk(L"STATIC", L"Quality Level:", SS_LEFT);
    cmbQuality_ = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, IDC_CMB_QUALITY);
    for (auto* s : {L"Auto (Adaptive)", L"High", L"Balanced", L"Low"}) SendMessageW(cmbQuality_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
    lblMonScope_ = mk(L"STATIC", L"Monitor Scope:", SS_LEFT);
    cmbMonScope_ = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, IDC_CMB_MONSCOPE);
    for (auto* s : {L"All Monitors", L"Primary Monitor Only", L"Selected Monitors"}) SendMessageW(cmbMonScope_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));

    lstMonitors_ = mk(WC_LISTVIEWW, L"", LVS_REPORT | LVS_SINGLESEL | WS_TABSTOP | WS_BORDER, IDC_MON_LIST, WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(lstMonitors_, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT);
    {
        LVCOLUMNW c{LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM};
        c.pszText = const_cast<wchar_t*>(L"Display"); c.cx = S(340); c.iSubItem = 0;
        ListView_InsertColumn(lstMonitors_, 0, &c);
    }
    lblExcl_ = mk(L"STATIC", L"Excluded Applications (never receive effects; remain occluders):", SS_LEFT);
    lstExcl_ = mk(WC_LISTVIEWW, L"", LVS_REPORT | LVS_SINGLESEL | WS_TABSTOP | WS_BORDER, IDC_EXCL_LIST, WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(lstExcl_, LVS_EX_FULLROWSELECT);
    {
        LVCOLUMNW c{LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM};
        c.pszText = const_cast<wchar_t*>(L"Executable"); c.cx = S(280); c.iSubItem = 0;
        ListView_InsertColumn(lstExcl_, 0, &c);
    }
    btnExclAdd_ = mk(L"BUTTON", L"Add EXE...", BS_PUSHBUTTON | WS_TABSTOP, IDC_EXCL_ADD);
    btnExclRem_ = mk(L"BUTTON", L"Remove", BS_PUSHBUTTON | WS_TABSTOP, IDC_EXCL_REM);
    chkPauseFs_ = mk(L"BUTTON", L"Auto-pause during Fullscreen Games / Videos", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CHK_PAUSE_FS);
    chkPauseBatt_ = mk(L"BUTTON", L"Auto-pause / Throttle on Battery Saver", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CHK_PAUSE_BATT);
    chkReduceMot_ = mk(L"BUTTON", L"Respect Windows Reduce Motion (Accessibility)", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CHK_REDUCE);
    chkQuiet_ = mk(L"BUTTON", L"Quiet / Focus Mode (Suspend Effects)", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CHK_QUIET);
    chkAllowPoc_ = mk(L"BUTTON", L"Enable POC Motion Proxies (E38-E41 Geometry-Only)", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CHK_POC);
}

void EffectsSettingsWindow::layoutControls() {
    if (!tab_) return;
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    const int W = rc.right, H = rc.bottom, m = S(12), bh = S(28), hdrH = S(30);

    MoveWindow(chkMaster_, m, m, S(310), hdrH, TRUE);
    MoveWindow(lblStatus_, m + S(320), m + S(4), W - 2 * m - S(320), hdrH - S(4), TRUE);

    const int fy = H - m - bh;
    MoveWindow(btnClearDep_, m, fy, S(115), bh, TRUE);
    MoveWindow(btnRetryGpu_, m + S(123), fy, S(95), bh, TRUE);
    MoveWindow(btnReset_, m + S(226), fy, S(115), bh, TRUE);
    MoveWindow(btnApply_, W - m - S(115), fy, S(115), bh, TRUE);
    MoveWindow(btnCancel_, W - m - S(220), fy, S(95), bh, TRUE);

    const int tabTop = m + hdrH + S(6);
    const int tabH = fy - m - tabTop;
    MoveWindow(tab_, m, tabTop, W - 2 * m, tabH, TRUE);

    RECT pg{m, tabTop, W - m, tabTop + tabH};
    TabCtrl_AdjustRect(tab_, FALSE, &pg);
    InflateRect(&pg, -S(8), -S(8));
    const int px = pg.left, py = pg.top, pw = pg.right - pg.left, ph = pg.bottom - pg.top;

    // Tab 0: Catalog
    MoveWindow(cmbCategory_, px, py, S(210), S(240), TRUE);
    MoveWindow(cmbPreset_, px + S(220), py, S(260), S(240), TRUE);
    MoveWindow(btnApplyPreset_, px + S(490), py, S(105), bh, TRUE);
    MoveWindow(btnCelebrate_, px + S(605), py, S(145), bh, TRUE);
    const int descH = S(78);
    MoveWindow(lstEffects_, px, py + bh + S(8), pw, ph - bh - descH - S(16), TRUE);
    MoveWindow(txtDesc_, px, pg.bottom - descH, pw, descH, TRUE);

    // Tab 1: Parameters (2 columns of 6 sliders + checkboxes below)
    MoveWindow(lblParamTitle_, px, py, pw, S(22), TRUE);
    SliderRow* rows[12] = {&sldDensity_, &sldSize_, &sldSpeed_, &sldWind_, &sldWindDir_, &sldGravity_,
                           &sldOpacity_, &sldGlow_, &sldDepth_, &sldMelt_, &sldRatio_, &sldCursorStr_};
    const int colW = (pw - S(24)) / 2;
    for (int i = 0; i < 12; ++i) {
        const int col = i / 6, row = i % 6;
        const int x = px + col * (colW + S(24));
        const int y = py + S(32) + row * S(44);
        MoveWindow(rows[i]->label, x, y + S(4), S(145), S(20), TRUE);
        MoveWindow(rows[i]->slider, x + S(148), y, colW - S(205), S(28), TRUE);
        MoveWindow(rows[i]->value, x + colW - S(52), y + S(4), S(52), S(20), TRUE);
    }
    const int cy = py + S(32) + 6 * S(44) + S(12);
    MoveWindow(chkCollision_, px, cy, S(190), S(24), TRUE);
    MoveWindow(chkAccum_, px + S(200), cy, S(190), S(24), TRUE);
    MoveWindow(chkTaskbar_, px + S(400), cy, S(190), S(24), TRUE);
    MoveWindow(chkCursor_, px + S(600), cy, S(190), S(24), TRUE);
    MoveWindow(chkFlashOptIn_, px, cy + S(32), pw, S(24), TRUE);

    // Tab 2: Effect Studio (left 250 px presets + buttons; right live interactive GPU preview!)
    const int sideW = S(245);
    MoveWindow(lstStudioPresets_, px, py, sideW, ph - 3 * (bh + S(6)), TRUE);
    const int sbY = pg.bottom - 3 * (bh + S(6)) + S(4);
    MoveWindow(btnStudioDup_, px, sbY, (sideW - S(6)) / 2, bh, TRUE);
    MoveWindow(btnStudioDel_, px + (sideW + S(6)) / 2, sbY, (sideW - S(6)) / 2, bh, TRUE);
    MoveWindow(btnStudioImport_, px, sbY + bh + S(6), (sideW - S(6)) / 2, bh, TRUE);
    MoveWindow(btnStudioExport_, px + (sideW + S(6)) / 2, sbY + bh + S(6), (sideW - S(6)) / 2, bh, TRUE);
    MoveWindow(btnStudioTex_, px, sbY + 2 * (bh + S(6)), (sideW - S(6)) / 2, bh, TRUE);
    MoveWindow(btnStudioClear_, px + (sideW + S(6)) / 2, sbY + 2 * (bh + S(6)), (sideW - S(6)) / 2, bh, TRUE);
    const int pvX = px + sideW + S(12), pvW = pw - sideW - S(12), hintH = S(34);
    MoveWindow(lblStudioHint_, pvX, py, pvW, hintH, TRUE);
    MoveWindow(previewHwnd_, pvX, py + hintH + S(4), pvW, ph - hintH - S(4), TRUE);
    if (pvRt_) {
        RECT pr{};
        GetClientRect(previewHwnd_, &pr);
        pvRt_->Resize(D2D1::SizeU(UINT(std::max(1L, pr.right)), UINT(std::max(1L, pr.bottom))));
    }

    // Tab 3: Automation
    MoveWindow(chkAuto_, px, py, pw, S(24), TRUE);
    MoveWindow(chkManualOverride_, px, py + S(28), pw, S(24), TRUE);
    const int botAutoH = S(116);
    MoveWindow(lstRules_, px, py + S(58), pw, ph - S(64) - botAutoH, TRUE);
    const int ay = pg.bottom - botAutoH + S(8);
    MoveWindow(lblBday_, px, ay + S(4), S(225), S(20), TRUE);
    MoveWindow(edtBdayMonth_, px + S(230), ay, S(48), S(24), TRUE);
    MoveWindow(edtBdayDay_, px + S(286), ay, S(48), S(24), TRUE);
    MoveWindow(btnTaskCelebrate_, px + S(355), ay - S(2), S(285), bh, TRUE);
    MoveWindow(chkWeather_, px, ay + S(36), pw, S(24), TRUE);
    MoveWindow(lblCity_, px, ay + S(68), S(95), S(20), TRUE);
    MoveWindow(edtCity_, px + S(100), ay + S(64), S(210), S(24), TRUE);
    MoveWindow(lblWeatherStatus_, px + S(325), ay + S(68), pw - S(325), S(20), TRUE);

    // Tab 4: Performance & Scope
    MoveWindow(lblFps_, px, py + S(4), S(120), S(20), TRUE);
    MoveWindow(cmbFps_, px + S(125), py, S(130), S(160), TRUE);
    MoveWindow(lblQuality_, px + S(275), py + S(4), S(100), S(20), TRUE);
    MoveWindow(cmbQuality_, px + S(380), py, S(160), S(160), TRUE);
    MoveWindow(lblMonScope_, px, py + S(38), S(120), S(20), TRUE);
    MoveWindow(cmbMonScope_, px + S(125), py + S(34), S(180), S(160), TRUE);
    const int halfW = (pw - S(16)) / 2;
    const int listY = py + S(70), listH = S(185);
    MoveWindow(lstMonitors_, px, listY, halfW, listH, TRUE);
    MoveWindow(lblExcl_, px + halfW + S(16), py + S(40), halfW, S(24), TRUE);
    MoveWindow(lstExcl_, px + halfW + S(16), listY, halfW, listH - bh - S(6), TRUE);
    MoveWindow(btnExclAdd_, px + halfW + S(16), listY + listH - bh, S(105), bh, TRUE);
    MoveWindow(btnExclRem_, px + halfW + S(129), listY + listH - bh, S(95), bh, TRUE);

    const int py2 = listY + listH + S(16);
    MoveWindow(chkPauseFs_, px, py2, halfW, S(24), TRUE);
    MoveWindow(chkPauseBatt_, px + halfW + S(16), py2, halfW, S(24), TRUE);
    MoveWindow(chkReduceMot_, px, py2 + S(30), halfW, S(24), TRUE);
    MoveWindow(chkQuiet_, px + halfW + S(16), py2 + S(30), halfW, S(24), TRUE);
    MoveWindow(chkAllowPoc_, px, py2 + S(60), pw, S(24), TRUE);
}

void EffectsSettingsWindow::showTab(int tab) {
    tabIndex_ = tab;
    const bool t0 = tab == 0, t1 = tab == 1, t2 = tab == 2, t3 = tab == 3, t4 = tab == 4;
    for (HWND h : {cmbCategory_, cmbPreset_, btnApplyPreset_, btnCelebrate_, lstEffects_, txtDesc_}) showCtrl(h, t0);
    for (HWND h : {lblParamTitle_, chkCollision_, chkAccum_, chkTaskbar_, chkCursor_, chkFlashOptIn_}) showCtrl(h, t1);
    SliderRow* rows[12] = {&sldDensity_, &sldSize_, &sldSpeed_, &sldWind_, &sldWindDir_, &sldGravity_,
                           &sldOpacity_, &sldGlow_, &sldDepth_, &sldMelt_, &sldRatio_, &sldCursorStr_};
    for (auto* r : rows) { showCtrl(r->label, t1); showCtrl(r->slider, t1); showCtrl(r->value, t1); }
    for (HWND h : {previewHwnd_, lblStudioHint_, lstStudioPresets_, btnStudioDup_, btnStudioImport_, btnStudioExport_, btnStudioTex_, btnStudioDel_, btnStudioClear_})
        showCtrl(h, t2);
    for (HWND h : {chkAuto_, chkManualOverride_, lstRules_, lblBday_, edtBdayMonth_, edtBdayDay_, btnTaskCelebrate_, chkWeather_, lblCity_, edtCity_, lblWeatherStatus_})
        showCtrl(h, t3);
    for (HWND h : {lblFps_, cmbFps_, lblQuality_, cmbQuality_, lblMonScope_, cmbMonScope_, lstMonitors_, lblExcl_, lstExcl_, btnExclAdd_, btnExclRem_, chkPauseFs_, chkPauseBatt_, chkReduceMot_, chkQuiet_, chkAllowPoc_})
        showCtrl(h, t4);

    if (t1) populateParamsForSelected();
    if (t2) {
        populateStudioPresets();
        initPreviewGraphics();
        SetTimer(hwnd_, kTimerPreview, 16, nullptr);
    } else {
        KillTimer(hwnd_, kTimerPreview);
    }
    if (t3) populateAutomation();
    if (t4) populatePerformance();
}

void EffectsSettingsWindow::syncFromManager() {
    if (!mgr_) return;
    committed_ = mgr_->config();
    draft_ = committed_;
    updatingUi_ = true;
    SendMessageW(chkMaster_, BM_SETCHECK, draft_.masterEnabled ? BST_CHECKED : BST_UNCHECKED, 0);

    // Populate quick preset combobox
    SendMessageW(cmbPreset_, CB_RESETCONTENT, 0, 0);
    allPresets_ = builtInPresets();
    for (const auto& up : draft_.userPresets) allPresets_.push_back(up);
    int sel = 0;
    for (std::size_t i = 0; i < allPresets_.size(); ++i) {
        SendMessageW(cmbPreset_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(widen(allPresets_[i].name).c_str()));
        if (allPresets_[i].id == draft_.activePresetId) sel = int(i);
    }
    SendMessageW(cmbPreset_, CB_SETCURSEL, sel, 0);
    updatingUi_ = false;

    populateEffectsList();
    populateParamsForSelected();
    populateAutomation();
    populateStudioPresets();
    populatePerformance();
    updateStatusBar();
}

void EffectsSettingsWindow::pushDraftLive() {
    if (!mgr_) return;
    mgr_->applyConfig(draft_, false);  // Live preview without disk churn on slider drags (UX-04)
}

void EffectsSettingsWindow::commitDraft() {
    committed_ = draft_;
    if (mgr_) mgr_->applyConfig(committed_, true);
    updateStatusBar();
}

void EffectsSettingsWindow::cancelDraft() {
    draft_ = committed_;
    if (mgr_) mgr_->applyConfig(committed_, false);
    syncFromManager();
}

void EffectsSettingsWindow::populateEffectsList() {
    updatingUi_ = true;
    ListView_DeleteAllItems(lstEffects_);
    visibleEffects_.clear();

    const char* prioStr[] = {"P0", "P1", "P2", "P3", "POC"};
    int row = 0;
    for (const auto& d : effectCatalog()) {
        if (categoryFilter_ > 0 && int(d.category) != (categoryFilter_ - 1)) continue;
        visibleEffects_.push_back(d.id);
        std::wstring code = widen(d.code);
        std::wstring name = widen(d.displayName);
        std::wstring cat = widen(categoryName(d.category));
        std::wstring prio = widen(prioStr[int(d.priority)]);
        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = row;
        item.pszText = code.data();
        ListView_InsertItem(lstEffects_, &item);
        ListView_SetItemText(lstEffects_, row, 1, name.data());
        ListView_SetItemText(lstEffects_, row, 2, cat.data());
        ListView_SetItemText(lstEffects_, row, 3, prio.data());
        const auto* l = findLayer(d.id);
        ListView_SetCheckState(lstEffects_, row, l && l->enabled);
        if (d.id == selectedEffect_) ListView_SetItemState(lstEffects_, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ++row;
    }
    const auto& sd = descriptorOf(selectedEffect_);
    std::wstring desc = widen(std::string(sd.code) + " — " + sd.displayName + "\r\n" + sd.description);
    SetWindowTextW(txtDesc_, desc.c_str());
    updatingUi_ = false;
}

void EffectsSettingsWindow::populateParamsForSelected() {
    updatingUi_ = true;
    const auto& d = descriptorOf(selectedEffect_);
    const auto* l = findLayer(selectedEffect_);
    const EffectParams p = l ? l->params : d.defaults;

    SetWindowTextW(lblParamTitle_, widen(std::string("Parameters for ") + d.code + " — " + d.displayName).c_str());
    auto setSld = [](SliderRow& r, int pos, const wchar_t* fmt, double disp) {
        SendMessageW(r.slider, TBM_SETPOS, TRUE, pos);
        wchar_t b[32]; swprintf_s(b, fmt, disp);
        SetWindowTextW(r.value, b);
    };
    setSld(sldDensity_, int(std::lround(p.density * 100.0)), L"%.0f%%", p.density * 100.0);
    setSld(sldSize_, int(std::lround(p.size * 100.0)), L"%.2fx", p.size);
    setSld(sldSpeed_, int(std::lround(p.speed * 100.0)), L"%.2fx", p.speed);
    setSld(sldWind_, int(std::lround(p.windStrength * 100.0)), L"%.0f%%", p.windStrength * 100.0);
    setSld(sldWindDir_, int(std::lround(p.windDirection * 100.0)), L"%+.2f", p.windDirection);
    setSld(sldGravity_, int(std::lround(p.gravity * 100.0)), L"%.2fx", p.gravity);
    setSld(sldOpacity_, int(std::lround(p.opacity * 100.0)), L"%.0f%%", p.opacity * 100.0);
    setSld(sldGlow_, int(std::lround(p.glow * 100.0)), L"%.0f%%", p.glow * 100.0);
    setSld(sldDepth_, int(std::lround(p.maxDepthDip)), L"%.0f", p.maxDepthDip);
    setSld(sldMelt_, int(std::lround(p.meltRate * 100.0)), L"%.0f%%", p.meltRate * 100.0);
    setSld(sldRatio_, int(std::lround(p.petalRatio * 100.0)), L"%.0f%%", p.petalRatio * 100.0);
    setSld(sldCursorStr_, int(std::lround(p.cursorStrength * 100.0)), L"%+.2f", p.cursorStrength);

    SendMessageW(chkCollision_, BM_SETCHECK, p.collision ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkAccum_, BM_SETCHECK, p.accumulation ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkTaskbar_, BM_SETCHECK, p.taskbarAccumulation ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkCursor_, BM_SETCHECK, p.cursorInteraction ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkFlashOptIn_, BM_SETCHECK, p.flashOptIn ? BST_CHECKED : BST_UNCHECKED, 0);
    EnableWindow(chkFlashOptIn_, (d.caps & CapFlashesOptIn) != 0);
    updatingUi_ = false;
}

void EffectsSettingsWindow::readParamsFromControls() {
    auto* l = findOrAddLayer(selectedEffect_, true);
    if (!l) return;
    auto pos = [](const SliderRow& r) { return int(SendMessageW(r.slider, TBM_GETPOS, 0, 0)); };
    l->params.density = pos(sldDensity_) / 100.0;
    l->params.size = pos(sldSize_) / 100.0;
    l->params.speed = pos(sldSpeed_) / 100.0;
    l->params.windStrength = pos(sldWind_) / 100.0;
    l->params.windDirection = pos(sldWindDir_) / 100.0;
    l->params.gravity = pos(sldGravity_) / 100.0;
    l->params.opacity = pos(sldOpacity_) / 100.0;
    l->params.glow = pos(sldGlow_) / 100.0;
    l->params.maxDepthDip = double(pos(sldDepth_));
    l->params.meltRate = pos(sldMelt_) / 100.0;
    l->params.petalRatio = pos(sldRatio_) / 100.0;
    l->params.cursorStrength = pos(sldCursorStr_) / 100.0;
    l->params.collision = SendMessageW(chkCollision_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    l->params.accumulation = SendMessageW(chkAccum_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    l->params.taskbarAccumulation = SendMessageW(chkTaskbar_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    l->params.cursorInteraction = SendMessageW(chkCursor_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    l->params.flashOptIn = SendMessageW(chkFlashOptIn_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    clampParams(l->params);
    populateParamsForSelected();
    pushDraftLive();
}

void EffectsSettingsWindow::populateStudioPresets() {
    updatingUi_ = true;
    ListView_DeleteAllItems(lstStudioPresets_);
    allPresets_ = builtInPresets();
    for (const auto& up : draft_.userPresets) allPresets_.push_back(up);
    for (std::size_t i = 0; i < allPresets_.size(); ++i) {
        std::wstring nm = widen(allPresets_[i].name + (allPresets_[i].builtIn ? " [Built-in]" : " [User]"));
        LVITEMW it{}; it.mask = LVIF_TEXT; it.iItem = int(i); it.pszText = nm.data();
        ListView_InsertItem(lstStudioPresets_, &it);
        if (allPresets_[i].id == draft_.activePresetId)
            ListView_SetItemState(lstStudioPresets_, int(i), LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }
    updatingUi_ = false;
}

void EffectsSettingsWindow::populateAutomation() {
    updatingUi_ = true;
    SendMessageW(chkAuto_, BM_SETCHECK, draft_.automationEnabled ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkManualOverride_, BM_SETCHECK, draft_.manualOverride ? BST_CHECKED : BST_UNCHECKED, 0);
    ListView_DeleteAllItems(lstRules_);
    for (std::size_t i = 0; i < draft_.rules.size(); ++i) {
        const auto& r = draft_.rules[i];
        std::wstring nm = widen(r.name), ef = widen(descriptorOf(r.actionEffect).displayName), pr = std::to_wstring(r.priority);
        LVITEMW it{}; it.mask = LVIF_TEXT; it.iItem = int(i); it.pszText = nm.data();
        ListView_InsertItem(lstRules_, &it);
        ListView_SetItemText(lstRules_, int(i), 1, ef.data());
        ListView_SetItemText(lstRules_, int(i), 2, pr.data());
        ListView_SetCheckState(lstRules_, int(i), r.enabled);
    }
    SetWindowTextW(edtBdayMonth_, std::to_wstring(draft_.birthdayMonth).c_str());
    SetWindowTextW(edtBdayDay_, std::to_wstring(draft_.birthdayDay).c_str());
    SendMessageW(chkWeather_, BM_SETCHECK, draft_.weather.enabled ? BST_CHECKED : BST_UNCHECKED, 0);
    SetWindowTextW(edtCity_, widen(draft_.weather.city).c_str());
    if (mgr_) SetWindowTextW(lblWeatherStatus_, widen(mgr_->weatherSummary()).c_str());
    updatingUi_ = false;
}

void EffectsSettingsWindow::populatePerformance() {
    updatingUi_ = true;
    SendMessageW(cmbFps_, CB_SETCURSEL, draft_.fpsLimit == 30 ? 0 : (draft_.fpsLimit == 120 ? 2 : 1), 0);
    SendMessageW(cmbQuality_, CB_SETCURSEL, int(draft_.quality), 0);
    SendMessageW(cmbMonScope_, CB_SETCURSEL, int(draft_.monitorScope), 0);

    liveMonitors_ = EffectsWindowTracker::enumerateMonitors();
    ListView_DeleteAllItems(lstMonitors_);
    for (std::size_t i = 0; i < liveMonitors_.size(); ++i) {
        const auto& m = liveMonitors_[i];
        char buf[128];
        std::snprintf(buf, sizeof buf, "%s (%dx%d @ %dHz, %.0f%%)%s", m.deviceName.c_str(),
                      int(m.bounds.w), int(m.bounds.h), m.refreshHz, m.dpiScale * 100.f, m.primary ? " [Primary]" : "");
        std::wstring t = widen(buf);
        LVITEMW it{}; it.mask = LVIF_TEXT; it.iItem = int(i); it.pszText = t.data();
        ListView_InsertItem(lstMonitors_, &it);
        const bool sel = draft_.monitorScope == MonitorScope::All ||
                         (draft_.monitorScope == MonitorScope::PrimaryOnly && m.primary) ||
                         std::find(draft_.selectedMonitors.begin(), draft_.selectedMonitors.end(), m.deviceName) != draft_.selectedMonitors.end();
        ListView_SetCheckState(lstMonitors_, int(i), sel);
    }
    EnableWindow(lstMonitors_, draft_.monitorScope == MonitorScope::Selected);

    ListView_DeleteAllItems(lstExcl_);
    for (std::size_t i = 0; i < draft_.excludedApps.size(); ++i) {
        std::wstring s = widen(draft_.excludedApps[i]);
        LVITEMW it{}; it.mask = LVIF_TEXT; it.iItem = int(i); it.pszText = s.data();
        ListView_InsertItem(lstExcl_, &it);
    }

    SendMessageW(chkPauseFs_, BM_SETCHECK, draft_.pauseOnFullscreen ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkPauseBatt_, BM_SETCHECK, draft_.pauseOnBatterySaver ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkReduceMot_, BM_SETCHECK, draft_.respectReduceMotion ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkQuiet_, BM_SETCHECK, draft_.quietMode ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chkAllowPoc_, BM_SETCHECK, draft_.allowPocEffects ? BST_CHECKED : BST_UNCHECKED, 0);
    updatingUi_ = false;
}

void EffectsSettingsWindow::updateStatusBar() {
    if (!mgr_ || !lblStatus_) return;
    const RuntimeMetrics m = mgr_->metrics();
    const char* st = "Off";
    switch (m.state) {
    case LifecycleState::Disabled: st = "Off"; break;
    case LifecycleState::Starting: st = "Starting"; break;
    case LifecycleState::Running: st = "Running"; break;
    case LifecycleState::Suspended: st = "Paused"; break;
    case LifecycleState::Stopping: st = "Stopping"; break;
    case LifecycleState::Faulted: st = "Faulted"; break;
    }
    char buf[256];
    if (m.state == LifecycleState::Running) {
        std::snprintf(buf, sizeof buf, "Status: %s (%.0f FPS) | Particles: %d | Deposits: %d | Snow Bins: %d | Sim %.2f ms / GPU %.2f ms",
                      st, m.measuredFps, m.activeParticles, m.activeDeposits, m.snowBinCount, m.lastSimMs, m.lastRenderMs);
    } else {
        std::snprintf(buf, sizeof buf, "Status: %s — %s", st, m.activeSummary.c_str());
    }
    SetWindowTextW(lblStatus_, widen(buf).c_str());
    showCtrl(btnRetryGpu_, m.state == LifecycleState::Faulted);
    if (tabIndex_ == 3) SetWindowTextW(lblWeatherStatus_, widen(mgr_->weatherSummary()).c_str());
}

void EffectsSettingsWindow::onDuplicatePreset() {
    EffectsPreset pr;
    pr.id = "user-preset-" + std::to_string(GetTickCount64());
    pr.name = "Custom Preset #" + std::to_string(draft_.userPresets.size() + 1);
    pr.builtIn = false;
    pr.layers = draft_.layers;
    pr.fpsLimit = draft_.fpsLimit;
    pr.quality = draft_.quality;
    if (draft_.userPresets.size() < kMaxUserPresets) {
        draft_.userPresets.push_back(pr);
        draft_.activePresetId = pr.id;
        populateStudioPresets();
        pushDraftLive();
    }
}

void EffectsSettingsWindow::onExportPreset() {
    wchar_t path[MAX_PATH] = L"velora-preset.json";
    OPENFILENAMEW ofn{sizeof ofn};
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = L"Velora Preset JSON (*.json)\0*.json\0All Files\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    ofn.lpstrDefExt = L"json";
    if (!GetSaveFileNameW(&ofn)) return;

    EffectsPreset pr;
    pr.id = draft_.activePresetId.empty() ? "exported-preset" : draft_.activePresetId;
    pr.name = "Exported Velora Preset";
    pr.layers = draft_.layers;
    pr.fpsLimit = draft_.fpsLimit;
    pr.quality = draft_.quality;
    const std::string text = serializePresetJson(pr);
    FILE* f = nullptr;
    if (!_wfopen_s(&f, path, L"wb") && f) {
        fwrite(text.data(), 1, text.size(), f);
        fclose(f);
        MessageBoxW(hwnd_, L"Preset exported cleanly.", L"Velora Effect Studio", MB_ICONINFORMATION);
    }
}

void EffectsSettingsWindow::onImportPreset() {
    wchar_t path[MAX_PATH] = L"";
    OPENFILENAMEW ofn{sizeof ofn};
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = L"Velora Preset JSON (*.json)\0*.json\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return;

    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") || !f) return;
    std::string text;
    char buf[4096];
    for (std::size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) {
        text.append(buf, n);
        if (text.size() > kMaxPresetJsonBytes + 1) break;
    }
    fclose(f);

    EffectsPreset imported;
    const auto errs = parsePresetJson(text, imported);
    if (!errs.empty()) {
        std::string msg = "Preset import rejected (existing settings unchanged):\n";
        for (std::size_t i = 0; i < errs.size() && i < 6; ++i) msg += "- " + errs[i] + "\n";
        MessageBoxW(hwnd_, widen(msg).c_str(), L"Preset Validation Error", MB_ICONWARNING);
        return;
    }
    // Namespace imported ID so built-in presets remain immutable (STD-02).
    if (imported.id.rfind("builtin-", 0) == 0) imported.id = "imported-" + imported.id;
    imported.builtIn = false;
    if (draft_.userPresets.size() < kMaxUserPresets) draft_.userPresets.push_back(imported);
    draft_.activePresetId = imported.id;
    draft_.layers = imported.layers;
    draft_.fpsLimit = imported.fpsLimit;
    draft_.quality = imported.quality;
    populateStudioPresets();
    populateEffectsList();
    pushDraftLive();
}

void EffectsSettingsWindow::onImportTexture() {
    wchar_t path[MAX_PATH] = L"";
    OPENFILENAMEW ofn{sizeof ofn};
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = L"PNG / Image (*.png;*.jpg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return;

    const auto res = EffectAssets::importCustomTexture(path);
    if (!res.ok) {
        MessageBoxW(hwnd_, widen("Texture import rejected: " + res.error).c_str(), L"Asset Validation Error", MB_ICONWARNING);
        return;
    }
    if (auto* l = findOrAddLayer(selectedEffect_, true)) l->params.customTextureId = res.assetId;
    pushDraftLive();
    MessageBoxW(hwnd_, widen("Texture validated and stored safely as managed asset ID: " + res.assetId).c_str(),
                L"Velora Effect Studio", MB_ICONINFORMATION);
}

void EffectsSettingsWindow::onAddExcludedApp() {
    wchar_t path[MAX_PATH] = L"";
    OPENFILENAMEW ofn{sizeof ofn};
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = L"Programs (*.exe)\0*.exe\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return;
    std::wstring full(path);
    const auto p = full.find_last_of(L'\\');
    std::string exe = narrow(p != std::wstring::npos ? full.substr(p + 1) : full);
    for (char& ch : exe) if (ch >= 'A' && ch <= 'Z') ch = char(ch + 32);
    if (!exe.empty() && std::find(draft_.excludedApps.begin(), draft_.excludedApps.end(), exe) == draft_.excludedApps.end() &&
        draft_.excludedApps.size() < kMaxExcludedApps) {
        draft_.excludedApps.push_back(exe);
        populatePerformance();
        pushDraftLive();
    }
}

void EffectsSettingsWindow::onCommand(int id, int code) {
    if (updatingUi_) return;
    switch (id) {
    case IDC_MASTER:
        draft_.masterEnabled = SendMessageW(chkMaster_, BM_GETCHECK, 0, 0) == BST_CHECKED;
        commitDraft();  // Master toggle applies & persists immediately (UX-02)
        break;
    case IDC_APPLY: commitDraft(); break;
    case IDC_CANCEL: cancelDraft(); break;
    case IDC_RESET:
        draft_ = defaultEffectsConfig();
        draft_.masterEnabled = committed_.masterEnabled;
        commitDraft();
        syncFromManager();
        break;
    case IDC_CLEAR_DEP:
        if (mgr_) mgr_->clearDeposits();
        pvSim_.clearRuntimeDeposits();
        break;
    case IDC_RETRY_GPU:
        if (mgr_) mgr_->retryAfterFault();
        break;
    case IDC_CAT_FILTER:
        if (code == CBN_SELCHANGE) {
            categoryFilter_ = int(SendMessageW(cmbCategory_, CB_GETCURSEL, 0, 0));
            populateEffectsList();
        }
        break;
    case IDC_APPLY_PRESET: {
        const int idx = int(SendMessageW(cmbPreset_, CB_GETCURSEL, 0, 0));
        if (idx >= 0 && idx < int(allPresets_.size())) {
            draft_.activePresetId = allPresets_[idx].id;
            draft_.layers = allPresets_[idx].layers;
            draft_.fpsLimit = allPresets_[idx].fpsLimit;
            draft_.quality = allPresets_[idx].quality;
            if (!draft_.layers.empty()) selectedEffect_ = draft_.layers.front().effectId;
            populateEffectsList();
            populateParamsForSelected();
            pushDraftLive();
        }
        break;
    }
    case IDC_CELEBRATE:
    case IDC_TASK_DONE:
        if (mgr_) mgr_->triggerCelebration();
        pvSim_.triggerCelebrationBurst(EffectId::E29_NewYear);
        break;
    case IDC_CHK_COLLISION:
    case IDC_CHK_ACCUM:
    case IDC_CHK_TASKBAR:
    case IDC_CHK_CURSOR:
    case IDC_CHK_FLASH:
        readParamsFromControls();
        break;
    case IDC_STUDIO_DUP: onDuplicatePreset(); break;
    case IDC_STUDIO_IMPORT: onImportPreset(); break;
    case IDC_STUDIO_EXPORT: onExportPreset(); break;
    case IDC_STUDIO_TEX: onImportTexture(); break;
    case IDC_STUDIO_CLEAR: pvSim_.clearRuntimeDeposits(); break;
    case IDC_STUDIO_DEL: {
        const int sel = ListView_GetNextItem(lstStudioPresets_, -1, LVNI_SELECTED);
        if (sel >= 0 && sel < int(allPresets_.size()) && !allPresets_[sel].builtIn) {
            const std::string delId = allPresets_[sel].id;
            std::erase_if(draft_.userPresets, [&](const EffectsPreset& p) { return p.id == delId; });
            populateStudioPresets();
            pushDraftLive();
        }
        break;
    }
    case IDC_AUTO_ENABLE:
        draft_.automationEnabled = SendMessageW(chkAuto_, BM_GETCHECK, 0, 0) == BST_CHECKED;
        pushDraftLive();
        break;
    case IDC_MANUAL_OVR:
        draft_.manualOverride = SendMessageW(chkManualOverride_, BM_GETCHECK, 0, 0) == BST_CHECKED;
        pushDraftLive();
        break;
    case IDC_BDAY_M:
    case IDC_BDAY_D:
        if (code == EN_CHANGE) {
            wchar_t b1[16]{}, b2[16]{};
            GetWindowTextW(edtBdayMonth_, b1, 16);
            GetWindowTextW(edtBdayDay_, b2, 16);
            draft_.birthdayMonth = std::clamp(_wtoi(b1), 0, 12);
            draft_.birthdayDay = std::clamp(_wtoi(b2), 0, 31);
            pushDraftLive();
        }
        break;
    case IDC_WEATHER_ON:
        draft_.weather.enabled = SendMessageW(chkWeather_, BM_GETCHECK, 0, 0) == BST_CHECKED;
        pushDraftLive();
        break;
    case IDC_WEATHER_CITY:
        if (code == EN_CHANGE) {
            wchar_t b[128]{};
            GetWindowTextW(edtCity_, b, 128);
            draft_.weather.city = narrow(b);
            draft_.weather.latitude = 0.0;
            draft_.weather.longitude = 0.0;
            pushDraftLive();
        }
        break;
    case IDC_CMB_FPS:
        if (code == CBN_SELCHANGE) {
            const int s = int(SendMessageW(cmbFps_, CB_GETCURSEL, 0, 0));
            draft_.fpsLimit = s == 0 ? 30 : (s == 2 ? 120 : 60);
            pushDraftLive();
        }
        break;
    case IDC_CMB_QUALITY:
        if (code == CBN_SELCHANGE) {
            draft_.quality = QualityLevel(std::clamp(int(SendMessageW(cmbQuality_, CB_GETCURSEL, 0, 0)), 0, 3));
            pushDraftLive();
        }
        break;
    case IDC_CMB_MONSCOPE:
        if (code == CBN_SELCHANGE) {
            draft_.monitorScope = MonitorScope(std::clamp(int(SendMessageW(cmbMonScope_, CB_GETCURSEL, 0, 0)), 0, 2));
            populatePerformance();
            pushDraftLive();
        }
        break;
    case IDC_EXCL_ADD: onAddExcludedApp(); break;
    case IDC_EXCL_REM: {
        const int sel = ListView_GetNextItem(lstExcl_, -1, LVNI_SELECTED);
        if (sel >= 0 && sel < int(draft_.excludedApps.size())) {
            draft_.excludedApps.erase(draft_.excludedApps.begin() + sel);
            populatePerformance();
            pushDraftLive();
        }
        break;
    }
    case IDC_CHK_PAUSE_FS: draft_.pauseOnFullscreen = SendMessageW(chkPauseFs_, BM_GETCHECK, 0, 0) == BST_CHECKED; pushDraftLive(); break;
    case IDC_CHK_PAUSE_BATT: draft_.pauseOnBatterySaver = SendMessageW(chkPauseBatt_, BM_GETCHECK, 0, 0) == BST_CHECKED; pushDraftLive(); break;
    case IDC_CHK_REDUCE: draft_.respectReduceMotion = SendMessageW(chkReduceMot_, BM_GETCHECK, 0, 0) == BST_CHECKED; pushDraftLive(); break;
    case IDC_CHK_QUIET: draft_.quietMode = SendMessageW(chkQuiet_, BM_GETCHECK, 0, 0) == BST_CHECKED; pushDraftLive(); break;
    case IDC_CHK_POC: draft_.allowPocEffects = SendMessageW(chkAllowPoc_, BM_GETCHECK, 0, 0) == BST_CHECKED; pushDraftLive(); break;
    }
}

void EffectsSettingsWindow::onHScroll(HWND) {
    if (updatingUi_) return;
    readParamsFromControls();
}

// ---------- Live Interactive Effect Studio GPU/D2D Preview (STD-01) ----------

void EffectsSettingsWindow::initPreviewGraphics() {
    if (pvRt_ || !previewHwnd_) return;
    RECT r{};
    GetClientRect(previewHwnd_, &r);
    const D2D1_SIZE_U sz = D2D1::SizeU(UINT(std::max(1L, r.right)), UINT(std::max(1L, r.bottom)));
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), nullptr, reinterpret_cast<void**>(pvD2dFactory_.GetAddressOf())))) return;
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(pvDwrite_.GetAddressOf()));
    const auto rtProps = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                                      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (FAILED(pvD2dFactory_->CreateHwndRenderTarget(rtProps, D2D1::HwndRenderTargetProperties(previewHwnd_, sz), &pvRt_))) return;
    pvRt_.As(&pvDc_);
    if (pvDc_) {
        pvDc_->GetDevice(&pvD2d_);
        pvAssets_.init(pvD2d_.Get(), pvD2dFactory_.Get());
    }
    pvLastTime_ = nowSec();
}

void EffectsSettingsWindow::destroyPreviewGraphics() {
    pvAssets_.reset();
    pvDc_.Reset();
    pvRt_.Reset();
    pvD2d_.Reset();
    pvDwrite_.Reset();
    pvD2dFactory_.Reset();
    pvD3d_.Reset();
}

SceneSnapshot EffectsSettingsWindow::buildStudioSnapshot(double nowSecVal) const {
    RECT r{};
    GetClientRect(previewHwnd_, &r);
    const double W = std::max(200.0, double(r.right));
    const double H = std::max(160.0, double(r.bottom));
    SceneSnapshot snap;
    snap.revision = pvRev_;
    snap.timestampSec = nowSecVal;
    snap.desktopToken = 1;
    snap.desktopValid = true;
    MonitorGeom mon;
    mon.deviceName = "StudioPreview";
    mon.bounds = {0, 0, W, H};
    mon.workArea = {0, 0, W, H - 36.0};
    mon.dpiScale = 1.0f;
    mon.refreshHz = 60;
    mon.primary = true;
    mon.enabled = true;
    snap.monitors.push_back(mon);

    // Front overlapping mock window (zOrder = 0)
    WindowGeom wf;
    wf.id = {2, 1};
    wf.bounds = mockWinFront_;
    wf.zOrder = 0;
    wf.dpiScale = 1.0f;
    wf.focused = true;
    wf.vx = mockVx_[1]; wf.vy = mockVy_[1];
    snap.windows.push_back(wf);

    // Back overlapped mock window (zOrder = 1)
    WindowGeom wb;
    wb.id = {1, 1};
    wb.bounds = mockWinBack_;
    wb.zOrder = 1;
    wb.dpiScale = 1.0f;
    wb.vx = mockVx_[0]; wb.vy = mockVy_[0];
    snap.windows.push_back(wb);

    // Mock taskbar (zOrder = 2)
    WindowGeom tb;
    tb.id = {3, 1};
    tb.bounds = {0, H - 36.0, W, 36.0};
    tb.zOrder = 2;
    tb.dpiScale = 1.0f;
    tb.isTaskbar = true;
    snap.windows.push_back(tb);
    return snap;
}

void EffectsSettingsWindow::tickAndRenderPreview() {
    if (!pvDc_ || !pvRt_ || !IsWindowVisible(previewHwnd_)) return;
    const double now = nowSec();
    const double dt = std::clamp(now - pvLastTime_, 0.0, 0.05);
    pvLastTime_ = now;
    ++pvRev_;

    std::vector<EffectLayerConfig> combined = draft_.layers;
    for (const auto& l : draft_.motionLayers) if (l.enabled) combined.push_back(l);
    for (const auto& l : draft_.cursorLayers) if (l.enabled) combined.push_back(l);
    pvSim_.setEffectiveLayers(combined, false, draft_.allowPocEffects);
    pvPerf_.configure(draft_.quality, 60, false);

    const SceneSnapshot snap = buildStudioSnapshot(now);
    pvSim_.update(dt, snap, pvCursor_, pvPerf_);
    pvCursor_.clickedLeft = false;
    pvCursor_.clickedRight = false;
    mockVx_[0] *= 0.8; mockVy_[0] *= 0.8;
    mockVx_[1] *= 0.8; mockVy_[1] *= 0.8;

    const RenderPacket pkt = pvSim_.buildRenderPacket(snap);
    RECT pr{};
    GetClientRect(previewHwnd_, &pr);
    const Rect vp{0, 0, double(std::max(1L, pr.right)), double(std::max(1L, pr.bottom))};

    pvDc_->BeginDraw();
    pvDc_->SetTransform(D2D1::Matrix3x2F::Identity());
    // Dark twilight synthetic desktop background so snow, Golden Mai, fireflies, and glow read clearly.
    pvDc_->Clear(D2D1::ColorF(0.08f, 0.11f, 0.17f, 1.f));

    // Draw synthetic desktop windows & taskbar beneath the real effects layer!
    ComPtr<ID2D1SolidColorBrush> winBackBr, winFrontBr, titleBr, borderBr, taskBr;
    pvDc_->CreateSolidColorBrush(D2D1::ColorF(0.16f, 0.20f, 0.28f, 1.f), &winBackBr);
    pvDc_->CreateSolidColorBrush(D2D1::ColorF(0.20f, 0.25f, 0.35f, 1.f), &winFrontBr);
    pvDc_->CreateSolidColorBrush(D2D1::ColorF(0.25f, 0.31f, 0.42f, 1.f), &titleBr);
    pvDc_->CreateSolidColorBrush(D2D1::ColorF(0.42f, 0.50f, 0.65f, 0.8f), &borderBr);
    pvDc_->CreateSolidColorBrush(D2D1::ColorF(0.05f, 0.07f, 0.11f, 0.96f), &taskBr);

    auto drawMockWin = [&](const Rect& r, ID2D1SolidColorBrush* body) {
        const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(D2D1::RectF(float(r.x), float(r.y), float(r.right()), float(r.bottom())), 8.f, 8.f);
        pvDc_->FillRoundedRectangle(rr, body);
        pvDc_->FillRectangle(D2D1::RectF(float(r.x), float(r.y), float(r.right()), float(r.y + 26.0)), titleBr.Get());
        pvDc_->DrawRoundedRectangle(rr, borderBr.Get(), 1.2f);
    };
    drawMockWin(mockWinBack_, winBackBr.Get());
    drawMockWin(mockWinFront_, winFrontBr.Get());
    pvDc_->FillRectangle(D2D1::RectF(0.f, float(vp.h - 36.0), float(vp.w), float(vp.h)), taskBr.Get());

    // Render real Effects using the exact shared GPU pipeline!
    drawPacketToContext(pvDc_.Get(), pvD2dFactory_.Get(), pvDwrite_.Get(), pvAssets_, pkt, pvSim_.collision(), vp, 0, 1.0f, 1.0f);

    if (pvDc_->EndDraw() == D2DERR_RECREATE_TARGET) destroyPreviewGraphics();
}

LRESULT EffectsSettingsWindow::onPreviewMessage(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_LBUTTONDOWN: {
        const double x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        pvCursor_.valid = true; pvCursor_.x = x; pvCursor_.y = y; pvCursor_.clickedLeft = true;
        if (mockWinFront_.contains(x, y)) {
            draggingMock_ = 1;
            dragOffset_ = {LONG(x - mockWinFront_.x), LONG(y - mockWinFront_.y)};
            SetCapture(h);
        } else if (mockWinBack_.contains(x, y)) {
            draggingMock_ = 0;
            dragOffset_ = {LONG(x - mockWinBack_.x), LONG(y - mockWinBack_.y)};
            SetCapture(h);
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        const double x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        pvCursor_.valid = true; pvCursor_.x = x; pvCursor_.y = y;
        if (draggingMock_ >= 0) {
            Rect& target = draggingMock_ == 1 ? mockWinFront_ : mockWinBack_;
            const double nx = x - dragOffset_.x, ny = y - dragOffset_.y;
            mockVx_[draggingMock_] = (nx - target.x) * 45.0;
            mockVy_[draggingMock_] = (ny - target.y) * 45.0;
            target.x = nx;
            target.y = ny;
        }
        return 0;
    }
    case WM_LBUTTONUP:
        if (draggingMock_ >= 0) { draggingMock_ = -1; ReleaseCapture(); }
        return 0;
    case WM_RBUTTONDOWN:
        pvCursor_.valid = true; pvCursor_.x = GET_X_LPARAM(lp); pvCursor_.y = GET_Y_LPARAM(lp); pvCursor_.clickedRight = true;
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(h, &ps);
        tickAndRenderPreview();
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

LRESULT EffectsSettingsWindow::onMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        createControls();
        layoutControls();
        syncFromManager();
        showTab(0);
        SetTimer(hwnd_, kTimerStatus, 400, nullptr);
        return 0;
    case WM_SIZE:
        layoutControls();
        return 0;
    case WM_TIMER:
        if (wp == kTimerStatus) updateStatusBar();
        else if (wp == kTimerPreview && tabIndex_ == 2) tickAndRenderPreview();
        return 0;
    case WM_HSCROLL:
        onHScroll(reinterpret_cast<HWND>(lp));
        return 0;
    case WM_COMMAND:
        onCommand(LOWORD(wp), HIWORD(wp));
        return 0;
    case WM_NOTIFY: {
        const auto* hdr = reinterpret_cast<const NMHDR*>(lp);
        if (hdr->idFrom == IDC_TAB && hdr->code == TCN_SELCHANGE) {
            showTab(TabCtrl_GetCurSel(tab_));
            return 0;
        }
        if (updatingUi_) return 0;
        if (hdr->idFrom == IDC_EFFECT_LIST && hdr->code == LVN_ITEMCHANGED) {
            const auto* lv = reinterpret_cast<const NMLISTVIEW*>(lp);
            if (lv->iItem >= 0 && lv->iItem < int(visibleEffects_.size())) {
                const EffectId eid = visibleEffects_[lv->iItem];
                if ((lv->uChanged & LVIF_STATE) && (lv->uNewState & LVIS_SELECTED)) {
                    selectedEffect_ = eid;
                    const auto& sd = descriptorOf(eid);
                    SetWindowTextW(txtDesc_, widen(std::string(sd.code) + " — " + sd.displayName + "\r\n" + sd.description).c_str());
                }
                const UINT oldChk = (lv->uOldState & LVIS_STATEIMAGEMASK) >> 12;
                const UINT newChk = (lv->uNewState & LVIS_STATEIMAGEMASK) >> 12;
                if (oldChk != 0 && newChk != 0 && oldChk != newChk) {
                    const bool on = (newChk == 2);
                    if (on) {
                        if (auto* l = findOrAddLayer(eid, true)) l->enabled = true;
                        if (descriptorOf(eid).caps & CapPocProxy) draft_.allowPocEffects = true;
                    } else {
                        if (auto* l = findOrAddLayer(eid, false)) l->enabled = false;
                    }
                    pushDraftLive();
                }
            }
        } else if (hdr->idFrom == IDC_STUDIO_LIST && hdr->code == LVN_ITEMCHANGED) {
            const auto* lv = reinterpret_cast<const NMLISTVIEW*>(lp);
            if ((lv->uNewState & LVIS_SELECTED) && lv->iItem >= 0 && lv->iItem < int(allPresets_.size())) {
                draft_.activePresetId = allPresets_[lv->iItem].id;
                draft_.layers = allPresets_[lv->iItem].layers;
                draft_.fpsLimit = allPresets_[lv->iItem].fpsLimit;
                draft_.quality = allPresets_[lv->iItem].quality;
                pvSim_.clearRuntimeDeposits();
                pushDraftLive();
            }
        } else if (hdr->idFrom == IDC_RULES_LIST && hdr->code == LVN_ITEMCHANGED) {
            const auto* lv = reinterpret_cast<const NMLISTVIEW*>(lp);
            const UINT oldChk = (lv->uOldState & LVIS_STATEIMAGEMASK) >> 12;
            const UINT newChk = (lv->uNewState & LVIS_STATEIMAGEMASK) >> 12;
            if (oldChk != 0 && newChk != 0 && oldChk != newChk && lv->iItem >= 0 && lv->iItem < int(draft_.rules.size())) {
                draft_.rules[lv->iItem].enabled = (newChk == 2);
                pushDraftLive();
            }
        } else if (hdr->idFrom == IDC_MON_LIST && hdr->code == LVN_ITEMCHANGED && draft_.monitorScope == MonitorScope::Selected) {
            const auto* lv = reinterpret_cast<const NMLISTVIEW*>(lp);
            const UINT oldChk = (lv->uOldState & LVIS_STATEIMAGEMASK) >> 12;
            const UINT newChk = (lv->uNewState & LVIS_STATEIMAGEMASK) >> 12;
            if (oldChk != 0 && newChk != 0 && oldChk != newChk && lv->iItem >= 0 && lv->iItem < int(liveMonitors_.size())) {
                const std::string dev = liveMonitors_[lv->iItem].deviceName;
                if (newChk == 2) {
                    if (std::find(draft_.selectedMonitors.begin(), draft_.selectedMonitors.end(), dev) == draft_.selectedMonitors.end())
                        draft_.selectedMonitors.push_back(dev);
                } else {
                    std::erase(draft_.selectedMonitors, dev);
                }
                pushDraftLive();
            }
        }
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd_);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd_, kTimerStatus);
        KillTimer(hwnd_, kTimerPreview);
        destroyPreviewGraphics();
        if (font_) { DeleteObject(font_); font_ = nullptr; }
        if (boldFont_) { DeleteObject(boldFont_); boldFont_ = nullptr; }
        hwnd_ = nullptr;
        return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

}  // namespace mc::effects
