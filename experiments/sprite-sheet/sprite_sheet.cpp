// Renders every effects sprite (all variants) into one PNG so the procedural art can be reviewed by eye.
// Not part of the app. Usage: sprite_sheet.exe out.png [firstKind [lastKind]]
#include <windows.h>
#include <d2d1_3.h>
#include <d3d11.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cstdio>
#include <cstdlib>
#include <string>

#include "effects/effects_assets.h"
#include "effects/effects_sprite_art.h"

using Microsoft::WRL::ComPtr;
using namespace mc::effects;

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) {
        std::fwprintf(stderr, L"usage: sprite_sheet out.png [firstKind [lastKind]]\n");
        return 2;
    }
    const int first = argc > 2 ? _wtoi(argv[2]) : int(SpriteKind::LuckyEnvelope);
    const int last = argc > 3 ? _wtoi(argv[3]) : kSpriteKindCount - 1;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    ComPtr<ID3D11Device> d3d;
    D3D_FEATURE_LEVEL fl;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
                                   D3D11_SDK_VERSION, &d3d, &fl, nullptr);
    if (FAILED(hr))
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
                               D3D11_SDK_VERSION, &d3d, &fl, nullptr);
    if (FAILED(hr)) return 3;
    ComPtr<IDXGIDevice> dxgi;
    d3d.As(&dxgi);
    ComPtr<ID2D1Factory1> factory;
    D2D1_FACTORY_OPTIONS fo{};
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &fo, &factory))) return 4;
    ComPtr<ID2D1Device> dev;
    if (FAILED(factory->CreateDevice(dxgi.Get(), &dev))) return 5;

    EffectAssets assets;
    if (!assets.init(dev.Get(), factory.Get())) {
        std::fwprintf(stderr, L"assets init failed\n");
        return 6;
    }

    // One 144 x 160 cell per variant, half dark and half light behind the sprite.
    constexpr UINT cellW = 144, cellH = 164, cols = 8;
    int cells = 0;
    for (int k = first; k <= last; ++k) cells += spriteVariantCount(SpriteKind(k));
    const UINT rows = UINT((cells + int(cols) - 1) / int(cols));
    ComPtr<ID2D1DeviceContext> dc;
    dev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc);
    ComPtr<ID2D1Bitmap1> target;
    const auto props = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                               D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (FAILED(dc->CreateBitmap(D2D1::SizeU(cellW * cols, cellH * rows), nullptr, 0, props, &target))) return 7;
    dc->SetTarget(target.Get());
    dc->SetDpi(96.f, 96.f);

    ComPtr<IDWriteFactory> dw;
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dw.GetAddressOf()));
    ComPtr<IDWriteTextFormat> fmt;
    dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                         11.f, L"", &fmt);
    ComPtr<ID2D1SolidColorBrush> dark, light, text;
    dc->CreateSolidColorBrush(D2D1::ColorF(0x1E293B), &dark);
    dc->CreateSolidColorBrush(D2D1::ColorF(0xE2E8F0), &light);
    dc->CreateSolidColorBrush(D2D1::ColorF(0xF8FAFC), &text);

    dc->BeginDraw();
    dc->Clear(D2D1::ColorF(0x0F172A));
    int idx = 0;
    for (int k = first; k <= last; ++k) {
        for (int v = 0; v < spriteVariantCount(SpriteKind(k)); ++v, ++idx) {
            const float x = float((idx % int(cols)) * int(cellW)), y = float((idx / int(cols)) * int(cellH));
            dc->FillRectangle(D2D1::RectF(x + 2, y + 2, x + cellW / 2.f, y + 140), dark.Get());
            dc->FillRectangle(D2D1::RectF(x + cellW / 2.f, y + 2, x + cellW - 2, y + 140), light.Get());
            ID2D1Bitmap1* b = assets.spriteFor(SpriteKind(k), std::uint8_t(v));
            if (b) {
                const auto s = b->GetPixelSize();
                const float scale = std::min(1.f, 132.f / float(std::max(s.width, s.height)));
                const float w = float(s.width) * scale, h = float(s.height) * scale;
                dc->DrawBitmap(b, D2D1::RectF(x + (cellW - w) / 2, y + 4 + (136 - h) / 2, x + (cellW + w) / 2, y + 4 + (136 + h) / 2));
            }
            wchar_t label[64];
            swprintf_s(label, L"kind %d  v%d", k, v);
            dc->DrawText(label, UINT32(wcslen(label)), fmt.Get(), D2D1::RectF(x + 4, y + 142, x + cellW, y + cellH), text.Get());
        }
    }
    if (FAILED(dc->EndDraw())) return 8;

    // Read back and save as PNG.
    ComPtr<ID2D1Bitmap1> cpu;
    const auto cpuProps = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                                  D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (FAILED(dc->CreateBitmap(D2D1::SizeU(cellW * cols, cellH * rows), nullptr, 0, cpuProps, &cpu))) return 9;
    cpu->CopyFromBitmap(nullptr, target.Get(), nullptr);
    D2D1_MAPPED_RECT m{};
    if (FAILED(cpu->Map(D2D1_MAP_OPTIONS_READ, &m))) return 10;
    ComPtr<IWICImagingFactory> wic;
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> enc;
    ComPtr<IWICBitmapFrameEncode> frame;
    const UINT W = cellW * cols, H = cellH * rows;
    if (FAILED(wic->CreateStream(&stream)) || FAILED(stream->InitializeFromFilename(argv[1], GENERIC_WRITE)) ||
        FAILED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) || FAILED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
        FAILED(enc->CreateNewFrame(&frame, nullptr)) || FAILED(frame->Initialize(nullptr)) || FAILED(frame->SetSize(W, H)))
        return 11;
    WICPixelFormatGUID pf = GUID_WICPixelFormat32bppPBGRA;
    frame->SetPixelFormat(&pf);
    frame->WritePixels(H, m.pitch, m.pitch * H, m.bits);
    frame->Commit();
    enc->Commit();
    cpu->Unmap();
    std::wprintf(L"wrote %ls (%u x %u, %d sprites)\n", argv[1], W, H, idx);
    return 0;
}
