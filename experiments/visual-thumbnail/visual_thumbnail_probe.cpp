// Probe for ADR-011: DWM thumbnails moved with DwmUpdateThumbnailProperties (one call per card, whole pixels) against
// the same live thumbnails as DirectComposition visuals (DwmpCreateSharedThumbnailVisual: one commit, float positions).
//   visual_thumbnail_probe.exe            checks that the visual works: content, sub-pixel position, opacity, order
//   visual_thumbnail_probe.exe --bench N  animates N existing MCBenchWindow windows (mc_testwin.exe N) for 4 s with
//                                         each method; prints our CPU time per frame and the frames DWM really presented
#include <windows.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dwmapi.h>
#include <dxgi.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace {

using CreateVisualFn = HRESULT(WINAPI*)(HWND dest, HWND source, DWORD flags, DWM_THUMBNAIL_PROPERTIES* props, void* dcompDevice, void** visual, HTHUMBNAIL* id);
constexpr WORD kCreateVisualOrdinal = 147;
constexpr DWORD kTnpEnable3D = 0x4000000;

double nowMs() {
    static const double f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return double(q.QuadPart); }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return double(c.QuadPart) * 1000.0 / f;
}
void pump(DWORD ms) {
    const ULONGLONG end = GetTickCount64() + ms;
    for (ULONGLONG now; (now = GetTickCount64()) < end;) {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, DWORD(end - now), QS_ALLINPUT);
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    }
}
double pct(std::vector<double> v, double p) {
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    return v[std::size_t(p * double(v.size() - 1))];
}

struct Stage {
    HWND hwnd = nullptr;
    ComPtr<ID3D11Device> d3d;
    ComPtr<IDCompositionDesktopDevice> device;
    ComPtr<IDCompositionTarget> target;
    ComPtr<IDCompositionVisual2> root;
    CreateVisualFn create = nullptr;

    bool init(int x, int y, int w, int h) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = DefWindowProcW;
        wc.lpszClassName = L"MCVisualThumbProbe";
        RegisterClassW(&wc);
        hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP, wc.lpszClassName, L"", WS_POPUP, x, y, w, h, nullptr, nullptr, nullptr, nullptr);
        ComPtr<IDXGIDevice> dxgi;
        create = reinterpret_cast<CreateVisualFn>(GetProcAddress(LoadLibraryW(L"dwmapi.dll"), MAKEINTRESOURCEA(kCreateVisualOrdinal)));
        if (!hwnd || !create || FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, &d3d, nullptr, nullptr)) ||
            FAILED(d3d.As(&dxgi)) || FAILED(DCompositionCreateDevice2(dxgi.Get(), IID_PPV_ARGS(&device))) ||
            FAILED(device->CreateTargetForHwnd(hwnd, TRUE, &target)) || FAILED(device->CreateVisual(&root)))
            return false;
        target->SetRoot(root.Get());
        // Opaque dark background, so nothing behind the probe can be mistaken for a thumbnail.
        ComPtr<IDCompositionSurface> bg;
        ComPtr<IDXGISurface> s;
        POINT off{};
        if (FAILED(device->CreateSurface(UINT(w), UINT(h), DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_ALPHA_MODE_IGNORE, &bg)) || FAILED(bg->BeginDraw(nullptr, IID_PPV_ARGS(&s), &off))) return false;
        ComPtr<ID3D11Texture2D> tex;
        s.As(&tex);
        ComPtr<ID3D11RenderTargetView> rtv;
        d3d->CreateRenderTargetView(tex.Get(), nullptr, &rtv);
        ComPtr<ID3D11DeviceContext> ctx;
        d3d->GetImmediateContext(&ctx);
        const float black[4] = {0, 0, 0, 1};
        if (rtv) ctx->ClearRenderTargetView(rtv.Get(), black);
        bg->EndDraw();
        root->SetContent(bg.Get());
        device->Commit();
        ShowWindow(hwnd, SW_SHOWNOACTIVATE);
        return true;
    }
};

struct VisualThumb {
    ComPtr<IDCompositionVisual2> visual;
    ComPtr<IDCompositionVisual3> visual3;
    HTHUMBNAIL id = nullptr;
    SIZE size{};

    HRESULT create(Stage& st, HWND source) {
        RECT r{};
        GetWindowRect(source, &r);
        size = {r.right - r.left, r.bottom - r.top};
        DWM_THUMBNAIL_PROPERTIES p{};
        p.dwFlags = DWM_TNP_SOURCECLIENTAREAONLY | DWM_TNP_VISIBLE | DWM_TNP_RECTDESTINATION | DWM_TNP_RECTSOURCE | DWM_TNP_OPACITY | kTnpEnable3D;
        p.opacity = 255;
        p.fVisible = TRUE;
        p.rcDestination = p.rcSource = {0, 0, size.cx, size.cy};
        const HRESULT hr = st.create(st.hwnd, source, 2, &p, st.device.Get(), reinterpret_cast<void**>(visual.ReleaseAndGetAddressOf()), &id);
        if (SUCCEEDED(hr) && visual) {
            visual.As(&visual3);
            visual->SetBitmapInterpolationMode(DCOMPOSITION_BITMAP_INTERPOLATION_MODE_LINEAR);
            visual->SetBorderMode(DCOMPOSITION_BORDER_MODE_SOFT);
            st.root->AddVisual(visual.Get(), FALSE, nullptr);  // above everything before it
        }
        return hr;
    }
    void place(double x, double y, double scale, double opacity) {
        const D2D_MATRIX_3X2_F m{{{float(scale), 0.f, 0.f, float(scale), float(x), float(y)}}};
        visual->SetTransform(m);
        if (visual3) visual3->SetOpacity(float(opacity));
    }
};

COLORREF pixel(int x, int y) {
    HDC dc = GetDC(nullptr);
    const COLORREF c = GetPixel(dc, x, y);
    ReleaseDC(nullptr, dc);
    return c;
}
void print(const char* what, COLORREF c) { std::printf("  %-34s %3d %3d %3d\n", what, GetRValue(c), GetGValue(c), GetBValue(c)); }

// Solid-color windows of this process: every expected pixel is known.
HWND colorWindow(COLORREF c, int x) {
    static int n = 0;
    const std::wstring cls = L"MCVisualThumbColor" + std::to_wstring(n++);
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.lpszClassName = cls.c_str();
    wc.hbrBackground = CreateSolidBrush(c);
    RegisterClassW(&wc);
    HWND h = CreateWindowExW(WS_EX_TOOLWINDOW, cls.c_str(), L"", WS_POPUP | WS_VISIBLE, x, 300, 400, 300, nullptr, nullptr, nullptr, nullptr);
    UpdateWindow(h);
    return h;
}

int functional() {
    Stage st;
    const HWND red = colorWindow(RGB(255, 0, 0), 100), green = colorWindow(RGB(0, 255, 0), 600);
    pump(300);
    if (!st.init(200, 200, 900, 600)) { std::printf("setup failed\n"); return 1; }
    VisualThumb a, b;
    const double t0 = nowMs();
    const HRESULT ha = a.create(st, red);
    const double t1 = nowMs();
    const HRESULT hb = b.create(st, green);
    std::printf("create: hr=0x%08lX %.2f ms, hr=0x%08lX %.2f ms\n", static_cast<unsigned long>(ha), t1 - t0, static_cast<unsigned long>(hb), nowMs() - t1);
    if (FAILED(ha) || FAILED(hb) || !a.visual || !b.visual) return 1;
    a.place(50, 50, 0.5, 1.0);
    b.place(150, 100, 0.5, 1.0);
    st.device->Commit();
    pump(500);
    print("red alone", pixel(200 + 60, 200 + 60));
    print("overlap (green is later: on top)", pixel(200 + 200, 200 + 150));
    print("background", pixel(200 + 700, 200 + 500));
    a.place(50.5, 50, 0.5, 1.0);
    b.place(400, 300, 0.5, 0.5);
    st.device->Commit();
    pump(300);
    print("red left edge at x+0.5", pixel(200 + 50, 200 + 100));
    print("green at opacity 0.5", pixel(200 + 450, 200 + 350));
    DestroyWindow(green);
    pump(500);
    print("after the source is destroyed", pixel(200 + 450, 200 + 350));
    b.place(410, 300, 0.5, 0.5);
    std::printf("commit after that: hr=0x%08lX\n", static_cast<unsigned long>(st.device->Commit()));
    pump(200);
    st.root->RemoveVisual(b.visual.Get());
    b = {};
    // What the app needs on top: the source size from the handle, and a crop set after creation.
    SIZE q{};
    HRESULT hq = DwmQueryThumbnailSourceSize(a.id, &q);
    std::printf("  source size from the handle: hr=0x%08lX %ldx%ld\n", static_cast<unsigned long>(hq), q.cx, q.cy);
    HDC dc = GetDC(red);
    const RECT right{200, 0, 400, 300};
    HBRUSH blue = CreateSolidBrush(RGB(0, 0, 255));
    FillRect(dc, &right, blue);
    DeleteObject(blue);
    ReleaseDC(red, dc);
    DWM_THUMBNAIL_PROPERTIES p{};
    p.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_RECTSOURCE | kTnpEnable3D;
    p.rcSource = {200, 0, 400, 300};
    p.rcDestination = {0, 0, 100, 150};
    hq = DwmUpdateThumbnailProperties(a.id, &p);
    a.place(50, 50, 2.0, 1.0);
    st.device->Commit();
    pump(300);
    std::printf("  crop to the blue half, 100x150 at scale 2: hr=0x%08lX\n", static_cast<unsigned long>(hq));
    print("crop: top left (blue)", pixel(200 + 55, 200 + 55));
    print("crop: bottom right (blue)", pixel(200 + 245, 200 + 345));
    print("crop: just outside (background)", pixel(200 + 255, 200 + 345));
    ShowWindow(red, SW_SHOWMINNOACTIVE);
    pump(600);
    hq = DwmQueryThumbnailSourceSize(a.id, &q);
    std::printf("  minimized afterwards: hr=0x%08lX %ldx%ld\n", static_cast<unsigned long>(hq), q.cx, q.cy);
    print("minimized afterwards", pixel(200 + 55, 200 + 55));
    std::printf("device after release: hr=0x%08lX\n", static_cast<unsigned long>(st.device->Commit()));
    DestroyWindow(st.hwnd);
    DestroyWindow(red);
    return 0;
}

struct PresentLog {
    COMPOSITION_FRAME_ID last = 0;
    std::vector<COMPOSITION_TARGET_ID> ids;
    struct T { UINT firstPresent = 0, lastPresent = 0, firstRefresh = 0, lastRefresh = 0; std::vector<double> gaps; UINT64 lastTime = 0; };
    std::vector<T> per;

    void poll() {
        COMPOSITION_FRAME_ID id = 0;
        if (FAILED(DCompositionGetFrameId(COMPOSITION_FRAME_ID_COMPLETED, &id))) return;
        if (!last) last = id;
        for (; last < id; ++last) {
            COMPOSITION_FRAME_STATS fs{};
            COMPOSITION_TARGET_ID t[8];
            UINT n = 0;
            if (FAILED(DCompositionGetStatistics(last + 1, &fs, 8, t, &n))) continue;
            for (UINT i = 0; i < std::min(n, 8u); ++i) {
                COMPOSITION_TARGET_STATS ts{};
                if (FAILED(DCompositionGetTargetStatistics(last + 1, &t[i], &ts))) continue;
                auto it = std::find_if(ids.begin(), ids.end(), [&](const auto& k) { return k == t[i]; });
                if (it == ids.end()) { ids.push_back(t[i]); per.emplace_back(); it = ids.end() - 1; }
                T& p = per[std::size_t(it - ids.begin())];
                const auto& c = ts.completedStats;
                if (!c.time || c.time == p.lastTime) continue;
                if (p.lastTime && c.time > p.lastTime && c.presentCount > p.lastPresent) {
                    LARGE_INTEGER f;
                    QueryPerformanceFrequency(&f);
                    p.gaps.push_back(double(c.time - p.lastTime) * 1000.0 / double(f.QuadPart) / double(c.presentCount - p.lastPresent));
                }
                if (!p.lastTime) { p.firstPresent = c.presentCount; p.firstRefresh = c.refreshCount; }
                p.lastPresent = c.presentCount;
                p.lastRefresh = c.refreshCount;
                p.lastTime = c.time;
            }
        }
    }
    void print() const {
        for (std::size_t i = 0; i < per.size(); ++i) {
            const T& p = per[i];
            std::printf("    display %zu: presented %u of %u refreshes, gap p50 %.2f p95 %.2f p99 %.2f max %.2f ms\n", i, p.lastPresent - p.firstPresent,
                        p.lastRefresh - p.firstRefresh, pct(p.gaps, .5), pct(p.gaps, .95), pct(p.gaps, .99), pct(p.gaps, 1));
        }
    }
};

int bench(int n) {
    std::vector<HWND> src;
    for (HWND h = nullptr; (h = FindWindowExW(nullptr, h, L"MCBenchWindow", nullptr)) && int(src.size()) < n;) src.push_back(h);
    if (src.empty()) { std::printf("start mc_testwin.exe first\n"); return 1; }
    const int W = GetSystemMetrics(SM_CXVIRTUALSCREEN), H = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    const int ox = -GetSystemMetrics(SM_XVIRTUALSCREEN), oy = -GetSystemMetrics(SM_YVIRTUALSCREEN);
    for (int mode : {0, 1, 0, 1}) {
        Stage st;
        if (!st.init(-ox, -oy, W, H)) return 1;
        std::vector<VisualThumb> vis(src.size());
        std::vector<HTHUMBNAIL> dwm(src.size());
        std::vector<RECT> real(src.size());
        const double c0 = nowMs();
        for (std::size_t i = 0; i < src.size(); ++i) {
            GetWindowRect(src[i], &real[i]);
            if (mode == 1 && FAILED(vis[i].create(st, src[i]))) return 1;
            if (mode == 0 && FAILED(DwmRegisterThumbnail(st.hwnd, src[i], &dwm[i]))) return 1;
        }
        const double created = nowMs() - c0;
        pump(300);
        PresentLog log;
        std::vector<double> work, gap;
        const double start = nowMs();
        double last = 0;
        for (double now; (now = nowMs()) - start < 4000;) {
            DCompositionWaitForCompositorClock(0, nullptr, INFINITE);
            const double t = nowMs();
            if (last > 0) gap.push_back(t - last);
            last = t;
            const double q = 0.5 - 0.5 * std::cos((t - start) / 1000.0 * 3.14159 * 2.0);  // always moving
            for (std::size_t i = 0; i < src.size(); ++i) {
                const double w = real[i].right - real[i].left, h = real[i].bottom - real[i].top, s = 1.0 - 0.5 * q;
                const double tx = ox + 100 + double(i % 5) * 340.0, ty = oy + 150 + double(i / 5) * 200.0;
                const double x = (real[i].left + ox) * (1 - q) + tx * q, y = (real[i].top + oy) * (1 - q) + ty * q;
                if (mode == 1) vis[i].place(x, y, s, 1.0);
                else {
                    DWM_THUMBNAIL_PROPERTIES p{};
                    p.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY;
                    p.fVisible = TRUE;
                    p.opacity = 255;
                    p.rcDestination = {std::lround(x), std::lround(y), std::lround(x + w * s), std::lround(y + h * s)};
                    DwmUpdateThumbnailProperties(dwm[i], &p);
                }
            }
            st.device->Commit();
            work.push_back(nowMs() - t);
            log.poll();
        }
        std::printf("%s, %zu windows: create all %.1f ms; our work mean %.3f p99 %.3f max %.3f ms; clock gap p99 %.2f max %.2f ms\n",
                    mode ? "visuals   " : "DWM update", src.size(), created, [&] { double s = 0; for (double v : work) s += v; return s / double(work.size()); }(),
                    pct(work, .99), pct(work, 1), pct(gap, .99), pct(gap, 1));
        log.print();
        for (auto h : dwm) if (h) DwmUnregisterThumbnail(h);
        vis.clear();
        DestroyWindow(st.hwnd);
        pump(500);
    }
    return 0;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    return argc > 2 && std::wstring(argv[1]) == L"--bench" ? bench(_wtoi(argv[2])) : functional();
}
