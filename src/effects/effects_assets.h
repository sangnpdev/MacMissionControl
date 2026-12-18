#pragma once
// GPU sprite atlas generator & safe custom raster texture importer (STD-03, M-13).
// Procedurally authors distinct original botanical silhouettes for E02 Golden Mai, E03 Peach Blossom,
// E04 Sakura, E06 Autumn Leaves, snowflakes, festive lanterns, and Living Desktop sprites on Direct2D.
#include <windows.h>
#include <d2d1_3.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <array>
#include <map>
#include <vector>
#include <string>
#include <unordered_map>

#include "effects/effects_simulation.h"

namespace mc::effects {

struct ManagedAssetResult {
    bool ok = false;
    std::string assetId;
    std::string error;
};

class EffectAssets {
public:
    bool init(ID2D1Device* d2dDevice, ID2D1Factory1* factory);
    void reset();
    bool ready() const { return ready_; }

    // Returns the premultiplied BGRA sprite bitmap for (kind, variant).
    ID2D1Bitmap1* spriteFor(SpriteKind kind, std::uint8_t variant) const;

    // Every sprite above copied into one bitmap, so many can be drawn in one DrawSpriteBatch call. atlasRect: where
    // `sprite` (from spriteFor) sits in it; false if it is not there (no atlas, or a custom texture).
    ID2D1Bitmap1* atlas() const { return atlas_.Get(); }
    bool atlasRect(const ID2D1Bitmap1* sprite, D2D1_RECT_U& out) const;
    // One sprite batch per device, made on first use (null before Windows 10 1607).
    ID2D1SpriteBatch* spriteBatch(ID2D1DeviceContext3* dc);

    // Optional managed custom texture lookup by validated content ID (never raw path).
    ID2D1Bitmap1* customSprite(const std::string& assetId);

    // Safe raster texture importer (STD-03): validates <= 2 MiB encoded, <= 512x512 decoded,
    // strips metadata by re-encoding to managed PNG inside %LOCALAPPDATA%\MissionControl\effects_assets\.
    static ManagedAssetResult importCustomTexture(const std::wstring& sourceFile);
    static std::wstring managedAssetsDir();

private:
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> createOffscreen(UINT size, Microsoft::WRL::ComPtr<ID2D1DeviceContext>& dc);
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeSnowflake(int variant);
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeGoldenMaiWhole(int variant);
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeGoldenMaiPetal(int variant);
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makePeachBlossomWhole(int variant);
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makePeachBlossomPetal(int variant);
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeSakuraPetal(int variant);
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeAutumnLeaf(int variant);
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeRosePetal(int variant);
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeHeart();
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeBubble();
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeTetLantern();
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeStarLantern();
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makePumpkin();
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makePetSprite(bool isCat);
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeButterfly(int variant);
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makePenguin();
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeSnowman();
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeGlowOrb();
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> makeThemed(SpriteKind k, int variant);
    void buildAtlas();

    Microsoft::WRL::ComPtr<ID2D1Device> d2d_;
    Microsoft::WRL::ComPtr<ID2D1Factory1> factory_;
    Microsoft::WRL::ComPtr<IWICImagingFactory> wic_;
    bool ready_ = false;

    std::array<Microsoft::WRL::ComPtr<ID2D1Bitmap1>, 3> snow_;
    std::array<Microsoft::WRL::ComPtr<ID2D1Bitmap1>, 3> maiWhole_;
    std::array<Microsoft::WRL::ComPtr<ID2D1Bitmap1>, 3> maiPetal_;
    std::array<Microsoft::WRL::ComPtr<ID2D1Bitmap1>, 3> peachWhole_;
    std::array<Microsoft::WRL::ComPtr<ID2D1Bitmap1>, 3> peachPetal_;
    std::array<Microsoft::WRL::ComPtr<ID2D1Bitmap1>, 4> sakuraPetal_;
    std::array<Microsoft::WRL::ComPtr<ID2D1Bitmap1>, 4> autumnLeaf_;
    std::array<Microsoft::WRL::ComPtr<ID2D1Bitmap1>, 3> rosePetal_;
    std::array<Microsoft::WRL::ComPtr<ID2D1Bitmap1>, 2> butterfly_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> heart_, bubble_, tetLantern_, starLantern_, pumpkin_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> petCat_, petDog_, penguin_, snowman_, glowOrb_;
    // Event Themes sprites (SpriteKind::LuckyEnvelope and later), indexed by kind then variant.
    std::array<std::vector<Microsoft::WRL::ComPtr<ID2D1Bitmap1>>, kSpriteKindCount> themed_;
    std::map<std::string, Microsoft::WRL::ComPtr<ID2D1Bitmap1>> customCache_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> atlas_;
    std::unordered_map<const ID2D1Bitmap1*, D2D1_RECT_U> atlasRects_;
    Microsoft::WRL::ComPtr<ID2D1SpriteBatch> spriteBatch_;
};

}  // namespace mc::effects
