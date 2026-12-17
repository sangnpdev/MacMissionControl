# 08 — Surface accumulation

## SUR-01: Model

Use material-specific per-surface local state keyed by logical surface ID/generation and monitor/segment identity. Keep geometry separate from deposits. Snow uses sparse bounded heightfield bins (candidate width 4–8 physical px after DPI conversion); flowers/leaves use discrete sprites with local offsets, rotation and age; rain uses bounded droplets; frost uses growth mask/segments. No common flat colored strip for all materials. Capacity per surface, per monitor and global, validated independent of user preset. Candidate starting caps: 256 snow bins/segment, 512 discrete deposits/surface, 8,192 total deposit records; tune with profiling and cap memory before allocation.

## SUR-02: Snow mechanics

On hit, transfer capped mass to nearest local bin, distribute some mass to adjacent bins and apply a bounded smoothing/angle-of-repose rule. Approximate height = mass / (bin_width*density_factor); cap max visual depth (candidate 12 DIP default, configurable with hard safe limit). Smooth interpolated crest with small seeded irregularities; no identical sawtooth or solid flat bar. Apply melting mass = max(0, mass - melt_rate*h); no negative mass. Overflow sheds a bounded portion or discards with counter. Render only exposed footprint, rounded ends and readable titlebar. No deposit above offscreen/maximized top edge if no space.

## SUR-03: Botanical materials

Golden Mai separate five-petal whole-blossom and petal sprites, stamens visible at suitable size; Peach Blossom and Sakura each authored distinct shapes. Deposit scattered clusters with depth/rotation variation, not a continuous snow bank. Leaves overlap naturally with limited stack, may slide at edge. Each material has adhesion, wind lift, decay, friction and release thresholds. Deposit persists as window moves slowly, releases a bounded fraction at fast movement, continues falling onto eligible lower surfaces. Optional fade aging; no unlimited growth. Blooming Mai uses separate anchored entity growth, not particle heap.

## SUR-04: Water, ice and hail

Water droplets merge if nearby within bounded neighborhood and combined volume <= cap; conserve approximate volume, increase radius via monotonic stylized mapping, then travel downward along permitted window surface. Evaporate/expire; don't capture actual contents for refraction. Frost grows incremental branches/mask from corners with depth and melt; clipping prevents text-obscuring fill. Hail bounces; no default accumulation. Side/bottom interaction optional by material.

## SUR-05: Movement, visibility and eviction

Store offsets relative to stable surface origin. Slow move preserves positions. On resize, keep physical local offsets where valid and evict out-of-range or remap proportionally only if chosen policy documented; conservation approximate, never create excess mass. Fast drag sheds according to bounded velocity/acceleration threshold and adhesion (06). Teleport/display change rebuilds without ballistic explosion. Occlusion hides underlying deposits and prevents new deposits there; retained hidden state aged or evicted under budget. Minimize hides; restore only fresh valid state; close deletes. Old desktop state never renders on new desktop. Disable clears runtime deposits and releases resources, not necessarily user preset.

## Acceptance fixtures

Snow growth irregular and bounded, melts with falling disabled; flower/leaves visibly discrete; slow move follows with no ghost deposit; fast move sheds into falling pool and lower ledge catches when eligible; overlapping window clips deposit; resize does not stretch or duplicate; close/reuse removes; taskbar hide no residual; stress cap counters and memory plateau. Capture deterministic state assertions plus authorized visual fixtures. E01–E04/E06 mandatory surface tests in 22–23.

