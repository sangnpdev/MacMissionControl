# Velora Event Themes (Chủ đề sự kiện) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Thêm ~80 chủ đề (lễ Việt Nam, lễ quốc tế, mùa/thời tiết, thiên văn, sự kiện cá nhân, công nghệ) vào Velora Effects. Mỗi chủ đề tự bật theo lịch (dương, âm, quy tắc) hoặc được bật tay.

**Architecture:** Một chủ đề là **dữ liệu**: một preset ghép tối đa 8 layer hiệu ứng có sẵn, cộng một quy tắc ngày. Chủ đề không có engine riêng. Mọi thứ thiếu về hình ảnh được gom thành **11 hiệu ứng nền mới (E46–E56)**. Mỗi hiệu ứng nền có tham số `style`, chọn bộ vật liệu/sprite có profile riêng. Ví dụ: một emitter E49 "Vật rơi/bay theo chủ đề" phục vụ lì xì, cánh sen, lá tre, cỏ bốn lá, đồng xu, lông vũ… thay vì 13 hiệu ứng gần giống nhau. Lịch âm Việt Nam được tính bằng thuật toán thiên văn thuần (múi giờ +7). Thuật toán này thay bảng cứng 2024–2036 trong `effects_rules.cpp`.

**Tech Stack:** C++20, Win32, Direct2D/DirectComposition (overlay hiện có), DirectWrite (chỉ để rasterize sẵn chữ/số vào atlas), unit test trong `tests/unit_tests.cpp`.

**Spec:** `docs/docs-effects/` (00, 01, 13, 16, 18, 19–24) cùng spec mở rộng mới `docs/docs-effects/26-EVENT-THEMES.md`. Task 0 viết spec này từ bảng "Bản đồ chủ đề" bên dưới. Danh sách gốc là tin nhắn của người dùng ngày 2026-12-19.

## Global Constraints

- Chuẩn binding `M-01`–`M-20` (`docs/docs-effects/01-MANDATORY-RULES.md`) và mọi luật trong `AGENTS.md` áp cho từng task.
- Effects tắt mặc định. Chủ đề tự động chỉ chạy khi `masterEnabled && automationEnabled`. Master off luôn thắng (M-20).
- Không chụp nội dung màn hình/âm thanh của app khác (M-06). "Khúc xạ" (Liquid Glass, Crystal) chỉ là highlight giả, không đọc pixel desktop.
- Không nhấp nháy mạnh: pháo hoa, glitch, chớp đều fade ≥ 250 ms. Tối đa 3 lần nổ/giây/màn hình. Reduce Motion tắt glitch/chớp và đổi pháo hoa thành lấp lánh tĩnh (M-11).
- Mọi hiệu ứng mới nằm trong trần cứng hiện có: `kHardMaxParticlesGlobal = 4096`, `kHardMaxEntitiesGlobal = 48`, `kHardMaxBurstPerStep = 128`, `kMaxPresetLayers = 8`.
- Không vẽ chữ mỗi frame. Chữ (đếm ngược, lời chúc) được rasterize một lần vào atlas: số `0–9`, dấu `:` và các câu chúc cố định. Chỉ rasterize lại khi chuỗi đổi (ADR-012).
- Hình ảnh tự vẽ procedural trong `effects_assets.cpp`, không copy nhân vật/brand. Không tái tạo game có thật (Pixel World/Arcade chỉ dùng sinh vật gốc). Tên "Matrix Rain" hiển thị là "Mưa ký tự" (E20 đã là bản gốc).
- Cờ Tổ quốc (2/9, 30/4) chỉ là vật trang trí **treo/đứng trên mép cửa sổ** (E51), không bao giờ rơi, chất đống hay bị giẫm. Tỉ lệ 2:3, nền đỏ, sao vàng năm cánh ở giữa. Kích thước sao lấy theo văn bản quy định chính thức, ghi nguồn trong commit.
- Nhãn sự kiện cá nhân chỉ lưu cục bộ trong `effects.json`, tối đa 64 ký tự, không ghi log, không gửi mạng.
- Schema `effects.json` lên `kEffectsSchemaVersion = 2`. Parser hiện tại từ chối key lạ, nên lần ghi v2 đầu tiên phải copy file cũ sang `effects.v1.json.bak` trước, ghi atomic (M-19). File v1 vẫn đọc được.
- Phạm vi mở rộng ngoài catalog 45 hiệu ứng cần maintainer duyệt (roadmap 24, "request approval for scope expansion"). Task 0 là cổng duyệt. Không code trước khi duyệt.
- Kiểm chứng mỗi phase: `scripts\build.ps1`, `build\Release\integration_tests.exe build\Release\mc_testwin.exe`, `benchmarks\effects-bench.ps1`. Báo `PASS/FAIL/NOT TESTED` kèm số đo thật, không báo số không đo.

## Quyết định cần người dùng chốt (trước Task 0)

1. **🎵 Music Reactive** muốn nghe nhạc thì phải WASAPI loopback, tức là bắt âm thanh của app khác. Việc này đụng M-06. Đề xuất: **BLOCKED**, không làm, trừ khi maintainer sửa luật bằng ADR riêng.
2. **🎯 Focus Completed / 🏆 Achievement**: Velora chưa có Pomodoro. Đề xuất: không xây timer. Thêm mục tray "🎉 Ăn mừng" phát `ExplicitTaskDone` (trigger đã có). Pomodoro là tính năng riêng, ngoài plan này.
3. **🪔 Diwali** theo lịch Hindu, không có thuật toán đơn giản. Đề xuất: bảng ngày 2026–2036 lấy từ nguồn chính thức, ghi nguồn. Ngoài bảng thì chỉ bật tay.
4. **Mặc định tự động:** lễ Việt Nam và Christmas/Valentine/Halloween/Năm mới bật auto. Các lễ quốc tế khác (Thanksgiving, St. Patrick, Diwali, Tanabata, Día de los Muertos, Pride, Easter, April Fools) mặc định **tắt auto**, chỉ bật tay hoặc người dùng tự bật.

## Review Focus

1. **Hai chủ đề trùng ngày**: Ông Táo, Valentine, Tết rơi gần nhau. Christmas trùng "tháng 12". Sinh nhật trùng lễ. Mong đợi: cá nhân > lễ VN > lễ quốc tế > mùa > giờ trong ngày, hoà thì theo `id` tăng dần, kết quả xác định. Test trong Task 4.
2. **Máy ngủ qua 00:00 ngày 1/1** hoặc đồng hồ nhảy. Mong đợi: không bắn bù pháo hoa/burst đã lỡ (DYN-02). Countdown chỉ hiện khi còn ≤ 60 s thật. Test trong Task 9 và Task 16.
3. **Sinh nhật 29/2 vào năm không nhuận** và năm ngoài miền thuật toán âm lịch. Mong đợi: 29/2 hiện vào 28/2. Năm < 1900 hoặc > 2199 thì lunar rule trả "không hoạt động", app không crash. Test trong Task 1 và Task 17.
4. **File `effects.json` v1 cũ, hoặc file v2 mở bằng bản cũ.** Mong đợi: v1 nạp đủ, không mất cài đặt. Bản v2 tạo backup v1 trước khi ghi đè. Test trong Task 3.
5. **Reduce Motion / Battery Saver với chủ đề nặng** (pháo hoa, glitch, VHS, black hole). Mong đợi: không có độ chói đổi đột ngột, density giảm theo `PerformancePolicy`. Test trong Task 9 và Task 14.

---

## Bản đồ chủ đề (nguồn cho spec 26)

Ký hiệu ngày: `D(dd/mm)` là dương lịch cố định. `L(dd/mm)` là âm lịch Việt Nam. `N(thứ, tuần, tháng)` là thứ n trong tháng. `Easter` là ngày Phục Sinh tính theo computus. `T(bảng)` là bảng có nguồn. `—` là chỉ bật tay. Cột Phase là nhóm task phải xong thì chủ đề mới đầy đủ. Chủ đề có thể ship sớm hơn ở dạng rút gọn chỉ với các layer đã có.

### 1. Lễ Việt Nam

| id | Tên | Layers | Ngày (cửa sổ) | Phase |
|---|---|---|---|---|
| `vn-tet` | Tết Nguyên Đán | E02, E03, E26, E49:LuckyEnvelope, E46 (chỉ đêm giao thừa 23:00–00:30) | L(29/12)–L(6/1) | A rút gọn → B |
| `vn-mid-autumn` | Tết Trung Thu | E27, E47, E53:FullMoon (+thỏ ngọc) | L(13/8)–L(16/8) | A → B |
| `vn-new-year` | Tết Dương lịch | E55:Countdown, E46, E29 | D(31/12) 18:00 – D(1/1) | B |
| `vn-doan-ngo` | Tết Đoan Ngọ | E52:DragonBoat, E54:OceanShimmer, E49:BambooLeaf | L(5/5) | B |
| `vn-nguyen-tieu` | Tết Nguyên Tiêu | E48, E53:FullMoon | L(15/1) | B |
| `vn-vu-lan` | Lễ Vu Lan | E49:LotusPetal, E48, E31 (chỉ cánh hồng, `petalRatio=1`) | L(15/7) | B |
| `vn-national-day` | Quốc khánh 2/9 | E51:VietnamFlag, E46, E49:GoldStar | D(2/9) | B |
| `vn-reunification` | Ngày 30/4 | E50:Dove, E51:VietnamFlag | D(30/4) | B |
| `vn-hung-kings` | Giỗ Tổ Hùng Vương | E53:BronzeDrum, E50:LacBird, E53:AncientClouds | L(10/3) | B |
| `vn-women-2010` | Ngày Phụ nữ VN 20/10 | E31 (`petalRatio=1`) | D(20/10) | A |
| `vn-teachers` | Ngày Nhà giáo 20/11 | E49:PaperLetter, E50:PaperPlane, E49:TulipPetal | D(20/11) | B |
| `vn-kitchen-gods` | Ông Công Ông Táo | E50:GoldenCarp, E53:AncientClouds, E17 | L(23/12) | B |

### 2. Lễ quốc tế

| id | Tên | Layers | Ngày | Phase |
|---|---|---|---|---|
| `int-christmas` | Christmas | E28, E01, E08, E50:ReindeerSleigh | D(24/12)–D(26/12) | A → B |
| `int-halloween` | Halloween | E30, E50:Bat, E50:Ghost, E54:TintMist `#7C3AED` | D(29/10)–D(31/10) | A → B |
| `int-valentine` | Valentine | E31, E49:PaperLetter | D(14/2) | A |
| `int-white-valentine` | White Valentine | E49:WhiteChocolate, E49:CrystalHeart | D(14/3) | B |
| `int-easter` | Easter | E51:EasterEgg, E52:Rabbit | Easter−2 … Easter+1 | B |
| `int-st-patrick` | St. Patrick's Day | E49:Clover, E49:GoldCoin | D(17/3) | B |
| `int-thanksgiving` | Thanksgiving | E06, E51:Pumpkin(tái dùng sprite E30) | N(Thu, 4, 11) | B |
| `int-earth-day` | Earth Day | E51:Sprout, E24, E22 | D(22/4) | A → B |
| `int-womens-day` | Quốc tế Phụ nữ 8/3 | E49:TulipPetal (pastel) | D(8/3) | B |
| `int-childrens-day` | Quốc tế Thiếu nhi | E32 (chỉ bóng), E49:Candy, E50:PaperPlane | D(1/6) | A → B |
| `int-pride` | Pride Month | E54:PrideRibbon | D(1/6)–D(30/6) | B |
| `int-diwali` | Diwali | E51:DiyaLamp, E16, E46 | T(diwali) | B |
| `int-tanabata` | Tanabata | E51:WishStrips, E14 (tỉ lệ sao băng cao) | D(7/7) | B |
| `int-hanami` | Hanami | E04 (deposit bật) | D(25/3)–D(15/4), người dùng sửa được | A |
| `int-dia-muertos` | Día de los Muertos | E49:MarigoldPetal, E51:Candle, E51:MarigoldGarland | D(1/11)–D(2/11) | B |
| `int-april-fools` | April Fools | E52:PixelCritter (dáng tinh nghịch), E49:Candy | D(1/4) | D |

### 3. Mùa và thời tiết (không có ngày; quy tắc mùa tuỳ chọn)

| id | Tên | Layers | Phase |
|---|---|---|---|
| `season-spring` | Spring Awakening | E24, E51:Sprout, E04 (density thấp) | A → B |
| `season-summer` | Summer Breeze | E05 | A |
| `season-autumn` | Autumn Memories | E06 | A |
| `season-winter` | Winter Wonderland | E01, E08 | A |
| `weather-rain` | Rainy Day | E07 | A |
| `weather-storm` | Thunderstorm | E10 (`flashOptIn` mặc định false) | A |
| `weather-fog` | Foggy Morning | E09 | A |
| `weather-golden-hour` | Golden Hour | E53:GoldenHour, E05 | B |
| `weather-midnight` | Midnight | E14, E53:FullMoon | A → B |
| `weather-after-rain` | After Rain | E12, E07 (density 0.1) | A |
| `weather-windy` | Windy Day | E06 (`windStrength=0.9`), E05 | A |
| `weather-ocean` | Ocean Breeze | E54:OceanShimmer, E17 | B |

### 4. Thiên văn và huyền ảo

| id | Tên | Layers | Phase |
|---|---|---|---|
| `sky-aurora` | Aurora Borealis | E15, E14 | A |
| `sky-meteor` | Meteor Shower | E14 (`shootingRatio` 0.35) | A (tham số mới, Task 6). Tự động tuỳ chọn: Perseids D(12/8)–D(13/8), Geminids D(13/12)–D(14/12) |
| `sky-eclipse` | Solar Eclipse | E53:SolarEclipse | B |
| `sky-blood-moon` | Blood Moon | E53:BloodMoon, E09 tint đỏ | B |
| `sky-solar-system` | Solar System | E53:SolarSystem | B |
| `sky-milky-way` | Milky Way | E53:MilkyWay, E14 | B |
| `sky-black-hole` | Black Hole | E53:BlackHole (hút hạt của layer khác về tâm) | B |
| `sky-stardust` | Stardust | E14, E44 | A |
| `sky-enchanted-forest` | Enchanted Forest | E13, E49:GlowSpore | A → B |
| `sky-deep-ocean` | Deep Ocean | E18, E50:Jellyfish | A → B |
| `sky-butterfly-dream` | Butterfly Dream | E24 | A |
| `sky-crystal` | Crystal Realm | E51:CrystalCluster, E19 | B |
| `sky-celestial` | Celestial | E49:WhiteFeather, E53:Halo | B |
| `sky-whale` | Sky Whale | E50:SkyWhale (tối đa 1), E53:AncientClouds | B |

### 5. Sự kiện cá nhân (Task 12–13)

| id | Tên | Layers | Kích hoạt |
|---|---|---|---|
| `me-birthday` | Birthday | E32, E55:Greeting("Chúc mừng sinh nhật") | ngày người dùng nhập (migrate `birthdayMonth/Day`) |
| `me-anniversary` | Anniversary | E31, E55:Greeting | ngày người dùng nhập |
| `me-graduation` | Graduation | E29, E49:GraduationCap | ngày người dùng nhập |
| `me-achievement` | Achievement | E29 burst | mục tray "Ăn mừng" (`ExplicitTaskDone`) |
| `me-countdown` | Countdown | E55:Countdown, sau đó E46 | ngày/giờ người dùng nhập |
| `me-surprise` | Surprise Day | chủ đề do người dùng chọn, E55:Greeting(câu của người dùng) | ngày người dùng nhập |
| `me-first-launch` | First Launch Anniversary | E29, E55:Greeting | `firstRunDate` ghi một lần |
| `me-focus-done` | Focus Completed | như Achievement | xem quyết định 2 |
| `me-bedtime` | Bedtime | chuyển sang `weather-midnight` | giờ người dùng nhập (mặc định 23:00) |
| `me-morning` | Morning Greeting | E05, E55:Greeting("Chào buổi sáng") 8 s | lần đầu mở khoá máy sau 05:00 mỗi ngày |

### 6. Công nghệ (Task 15)

| id | Tên | Layers |
|---|---|---|
| `tech-digital-rain` | Mưa ký tự | E20 |
| `tech-cyberpunk` | Cyberpunk | E07 tint `#F472B6`, E54:NeonEdges, E54:Glitch (opt-in) |
| `tech-vhs` | Retro VHS | E54:Scanlines |
| `tech-pixel-world` | Pixel World | E52:PixelCritter |
| `tech-arcade` | Arcade | E49:PixelCoin, E52:PixelCritter |
| `tech-liquid-glass` | Liquid Glass | E07 chỉ droplet (`density` rơi 0), highlight giả |
| `tech-digital-ocean` | Digital Ocean | E54:DataWaves |
| `tech-music` | Music Reactive | **BLOCKED** (quyết định 1) |
| `tech-quantum` | Quantum | E56 |
| `tech-terminal` | Terminal | E20 `style=Terminal` (dòng code tổng hợp trôi ngang) |

### Hiệu ứng nền mới và `style`

| ID | Tên | Category | `style` |
|---|---|---|---|
| E46 | Fireworks (Pháo hoa) | Festive | `Classic, Gold, Peony` |
| E47 | Sky Lanterns (Đèn lồng bay) | Festive | `Paper, StarShaped` |
| E48 | Water Lanterns (Hoa đăng) | Festive | `Lotus, Candle` |
| E49 | Themed Drift (Vật rơi/bay) | Ambient | `LuckyEnvelope, LotusPetal, BambooLeaf, Clover, GoldCoin, GoldStar, WhiteFeather, TulipPetal, MarigoldPetal, Candy, PaperLetter, CrystalHeart(bay lên), GlowSpore(bay lên), WhiteChocolate, GraduationCap, PixelCoin` |
| E50 | Flyers (Vật bay ngang) | LivingDesktop | `Dove, PaperPlane, Bat, Ghost, LacBird, ReindeerSleigh, GoldenCarp, Jellyfish, SkyWhale` |
| E51 | Ledge Decor (Trang trí mép cửa sổ) | LivingDesktop | `VietnamFlag, WishStrips, DiyaLamp, Candle, MarigoldGarland, EasterEgg, Sprout, CrystalCluster, Pumpkin` |
| E52 | Walkers (Sinh vật đi trên mép) | LivingDesktop | `Rabbit, PixelCritter, DragonBoat(trên mặt nước đáy)` |
| E53 | Sky Backdrop (Thiên thể/phông) | Ambient | `FullMoon, BloodMoon, SolarEclipse, MilkyWay, SolarSystem, BlackHole, BronzeDrum, AncientClouds, GoldenHour, Halo` |
| E54 | Screen Atmosphere (Lớp không khí) | Weather | `TintMist, Scanlines, NeonEdges, PrideRibbon, DataWaves, OceanShimmer, Glitch` |
| E55 | Text Banner (Chữ) | Festive | `Countdown, Greeting` |
| E56 | Quantum Links | Ambient | `Default` |

`style` là `std::uint8_t`. Mỗi hiệu ứng có bảng giá trị và profile vật liệu riêng: kích thước, khối lượng, biên độ lắc, xoay 3D, có deposit hay không. Vì vậy không có "đổi màu là xong" (M-13).

---

## File Structure

| File | Vai trò |
|---|---|
| Create `src/effects/event_calendar.h/.cpp` | Thuần. Đổi dương↔âm lịch VN, quy tắc ngày, `nextOccurrence`. Không `<windows.h>`. |
| Create `src/effects/effects_themes.h/.cpp` | Thuần. Registry chủ đề (bảng trên), `themeById`, `themesActiveOn`. |
| Modify `src/effects/effects_types.h` | `EffectId` E46–E56, `kEffectCount = 56`, `EffectParams::style`, `EffectParams::shootingRatio`, `DynamicRule::themeId`, `RuleTrigger::ThemeCalendar`, `PersonalEvent`, `EffectsConfig::personalEvents/firstRunDate/bedtimeHour/themeAuto`, `kEffectsSchemaVersion = 2`. |
| Modify `src/effects/effects_catalog.cpp` | Descriptor E46–E56, JSON v1/v2, `styleCountOf`, validate. |
| Modify `src/effects/effects_rules.h/.cpp` | Bỏ bảng Tết/Trung Thu, gọi `event_calendar`. Đánh giá chủ đề và sự kiện cá nhân. `RuleEvaluation::themeId`. |
| Modify `src/effects/effects_manager.cpp` | `composeEffectiveLayers` mở chủ đề thành layer. Backup v1 khi ghi v2. |
| Modify `src/effects/effects_simulation.h/.cpp` | `SpriteKind` mới. Spawn/update cho E46–E56. `EntityKind` mới. |
| Modify `src/effects/effects_assets.h/.cpp` | Sprite procedural mới, atlas chữ/số. |
| Modify `src/effects/effects_renderer.cpp` | Vẽ backdrop E53, filter E54, banner E55, link E56. |
| Modify `src/app/control_center_window.cpp` | Tab "Chủ đề", trình sửa sự kiện cá nhân. |
| Modify `src/app/tray.cpp` | Mục "🎉 Ăn mừng". |
| Modify `CMakeLists.txt:15-34` | Thêm hai file mới vào `mc_core`. |
| Modify `tests/unit_tests.cpp` | Test cho mọi task thuần, và test bounded cho E46–E56. |
| Modify `benchmarks/effects-bench.ps1` | Thêm kịch bản chủ đề nặng nhất. |

---

## Phase A: Nền tảng và các chủ đề chỉ dùng hiệu ứng có sẵn

Kết thúc Phase A, khoảng 25 chủ đề chạy được, chưa cần sprite mới. Đây là điểm dừng để duyệt.

### Task 0: Spec mở rộng và cổng duyệt

**Files:**
- Create: `docs/docs-effects/26-EVENT-THEMES.md` (bảng "Bản đồ chủ đề" và "Hiệu ứng nền mới" ở trên, cộng acceptance `TH-AC` cho mỗi nhóm)
- Create: `docs/decisions/ADR-016-event-themes-as-data.md` (chủ đề là preset + quy tắc ngày, 11 hiệu ứng nền, schema v2, Music Reactive BLOCKED)
- Modify: `docs/docs-effects/24-IMPLEMENTATION-ROADMAP.md` (thêm Phase 16 Event Themes, phụ thuộc phase 10 và 12)
- Modify: `docs/docs-effects/README.md` (index thêm 26)

- [ ] **Step 1:** Viết ba tài liệu. Ghi rõ 4 quyết định ở đầu plan cùng lựa chọn người dùng đã chốt.
- [ ] **Step 2:** Dừng lại, xin người dùng duyệt phạm vi. Không làm Task 1 trước khi duyệt.
- [ ] **Step 3:** Commit `docs(effects): event themes spec 26 and ADR-016`.

### Task 1: Lịch âm Việt Nam và quy tắc ngày

**Files:**
- Create: `src/effects/event_calendar.h`, `src/effects/event_calendar.cpp`
- Modify: `CMakeLists.txt` (`mc_core`)
- Test: `tests/unit_tests.cpp`

**Interfaces:**
- Produces:
  ```cpp
  namespace mc::effects {
  struct SolarDate { int year, month, day; auto operator<=>(const SolarDate&) const = default; };
  struct LunarDate { int year, month, day; bool leap = false; bool operator==(const LunarDate&) const = default; };
  std::optional<LunarDate> solarToLunarVN(SolarDate d);          // nullopt ngoài [1900, 2199]
  std::optional<SolarDate> lunarToSolarVN(LunarDate d);          // nullopt nếu ngày âm không tồn tại
  enum class DateRuleKind : std::uint8_t { Fixed, Lunar, NthWeekday, Easter, Table };
  struct DateRule {
      DateRuleKind kind = DateRuleKind::Fixed;
      int month = 1, day = 1;            // Fixed/Lunar: ngày gốc
      int weekday = 0, nth = 1;          // NthWeekday: 0=CN..6=T7, nth 1..5
      int spanBefore = 0, spanAfter = 0; // cửa sổ quanh ngày gốc
      const SolarDate* table = nullptr; std::size_t tableSize = 0; // Table: ngày gốc theo năm
  };
  bool isActiveOn(const DateRule& r, SolarDate today);
  std::optional<SolarDate> nextOccurrence(const DateRule& r, SolarDate from); // ngày gốc gần nhất >= from, trong 2 năm tới
  SolarDate easterSunday(int year);
  SolarDate clampToMonth(int year, int month, int day); // 29/2 năm không nhuận -> 28/2
  }
  ```

- [ ] **Step 1: Viết test lỗi**

```cpp
TEST(event_calendar_vietnamese_lunar_and_rules) {
    using namespace mc::effects;
    CHECK(lunarToSolarVN({2026, 1, 1}) == SolarDate{2026, 2, 17});
    CHECK(lunarToSolarVN({2025, 1, 1}) == SolarDate{2025, 1, 29});
    CHECK(lunarToSolarVN({2027, 1, 1}) == SolarDate{2027, 2, 6});
    CHECK(lunarToSolarVN({2025, 8, 15}) == SolarDate{2025, 10, 6});
    CHECK(lunarToSolarVN({2026, 8, 15}) == SolarDate{2026, 9, 25});
    // Round trip mọi ngày 2024-2036
    for (SolarDate d{2024, 1, 1}; d.year <= 2036; d = addDays(d, 1))   // addDays: helper nội bộ của test
        CHECK(lunarToSolarVN(*solarToLunarVN(d)) == d);
    // Mùng 1 Tết phải nằm trong bảng đã kiểm chứng cũ của effects_rules.cpp (copy bảng vào test)
    CHECK(easterSunday(2025) == SolarDate{2025, 4, 20});
    CHECK(easterSunday(2026) == SolarDate{2026, 4, 5});
    CHECK(easterSunday(2027) == SolarDate{2027, 3, 28});
    DateRule thanks{DateRuleKind::NthWeekday, 11, 1, 4, 4};
    CHECK(isActiveOn(thanks, {2026, 11, 26}) && !isActiveOn(thanks, {2026, 11, 19}));
    DateRule tet{DateRuleKind::Lunar, 1, 1, 0, 0, 2, 5};
    CHECK(isActiveOn(tet, {2026, 2, 15}) && isActiveOn(tet, {2026, 2, 22}) && !isActiveOn(tet, {2026, 2, 23}));
    CHECK(clampToMonth(2027, 2, 29) == SolarDate{2027, 2, 28});
    CHECK(!solarToLunarVN({2300, 1, 1}));
    CHECK(nextOccurrence(tet, {2026, 3, 1}) == SolarDate{2027, 2, 6});
}
```

Implementer kiểm thêm 3 ngày âm khác (Giỗ Tổ L(10/3), Ông Táo L(23/12), Vu Lan L(15/7) của 2026) bằng lịch vạn niên đã công bố. Ghi nguồn vào commit message. Không bịa giá trị.

- [ ] **Step 2:** `scripts\build.ps1`. Mong đợi: FAIL, `event_calendar.h` chưa tồn tại.
- [ ] **Step 3:** Cài đặt. Dùng thuật toán thiên văn công khai của Hồ Ngọc Đức: new moon, sun longitude, tháng 11 âm chứa đông chí, tháng nhuận đầu tiên không chứa trung khí. Tham số `timeZone = 7.0`. `easterSunday` dùng thuật toán Meeus/Jones/Butcher. Cửa sổ Lunar nhiều ngày dùng ngày gốc của năm âm tương ứng. Cửa sổ vắt qua năm dương (L(29/12) rơi vào tháng 1 hoặc 2) phải đúng.
- [ ] **Step 4:** `scripts\build.ps1`. Mong đợi: PASS, toàn bộ unit test xanh.
- [ ] **Step 5:** Commit `feat(effects): Vietnamese lunar calendar and date rules`.

### Task 2: Rule engine dùng lịch mới thay bảng cứng

**Files:**
- Modify: `src/effects/effects_rules.cpp:9-36` (xoá `kTetDates`, `kMidAutumnDates`), `:63-69`
- Test: `tests/unit_tests.cpp` (`effects_dynamic_rules_calendar_lunar_and_suppression` giữ nguyên, phải vẫn PASS)

**Interfaces:**
- Consumes: `isActiveOn`, `DateRule` (Task 1)
- Produces: `isVietnameseTetWindow`/`isVietnameseMidAutumnWindow` giữ chữ ký, chạy cho mọi năm 1900–2199.

- [ ] **Step 1:** Thêm vào test có sẵn: `CHECK(isVietnameseTetWindow(2040, 2, 12));` (Tết Canh Thân 2040 = 12/2/2040, kiểm lại bằng lịch vạn niên trước khi commit) và `CHECK(isVietnameseMidAutumnWindow(2026, 9, 25));`.
- [ ] **Step 2:** Build. Mong đợi: FAIL, 2040 nằm ngoài bảng.
- [ ] **Step 3:** Thay thân hai hàm bằng `DateRule{Lunar,1,1,spanBefore=2,spanAfter=5}` và `DateRule{Lunar,8,15,spanBefore=2,spanAfter=1}`. Hai rule này giữ đúng cửa sổ của bảng cũ.
- [ ] **Step 4:** Build. Mong đợi: PASS.
- [ ] **Step 5:** Commit `refactor(effects): festival windows from the lunar calendar`.

### Task 3: Schema v2: `style`, `shootingRatio`, chủ đề, sự kiện cá nhân

**Files:**
- Modify: `src/effects/effects_types.h`, `src/effects/effects_catalog.cpp` (parse/serialize/validate/clamp), `src/effects/effects_manager.cpp` (ghi backup)
- Test: `tests/unit_tests.cpp`

**Interfaces:**
- Produces:
  ```cpp
  inline constexpr int kEffectsSchemaVersion = 2;
  inline constexpr std::size_t kMaxPersonalEvents = 32;
  inline constexpr std::size_t kMaxPersonalLabel = 64;    // UTF-8 bytes sau khi cắt đúng ranh giới ký tự
  // EffectParams thêm:
  std::uint8_t style = 0;          // < styleCountOf(effectId)
  double shootingRatio = 0.04;     // [0.0, 0.5], chỉ E14
  enum class PersonalEventKind : std::uint8_t { Birthday, Anniversary, Graduation, Countdown, Surprise };
  struct PersonalEvent {
      std::string id; PersonalEventKind kind = PersonalEventKind::Birthday;
      int month = 1, day = 1, year = 0;  // year 0 = lặp hằng năm
      int hour = 0, minute = 0;          // chỉ Countdown
      std::string themeId;               // rỗng = chủ đề mặc định của kind
      std::string label;                 // chỉ cục bộ, không log
      bool enabled = true;
      bool operator==(const PersonalEvent&) const = default;
  };
  // EffectsConfig thêm:
  std::vector<PersonalEvent> personalEvents;
  std::string firstRunDate;              // "YYYY-MM-DD", ghi một lần
  int bedtimeHour = -1;                  // -1 tắt, 0..23
  std::map<std::string, bool> themeAuto; // ghi đè auto mặc định theo themeId
  int styleCountOf(EffectId id);         // E01-E45: 1; E14: 1; E20: 2 (Classic, Terminal); E46-E56: theo bảng
  ```
- Đọc file `schemaVersion: 1` thì nạp vào struct v2 với giá trị mặc định. `birthdayMonth/Day` khác 0 thì sinh `PersonalEvent{id="birthday", kind=Birthday}`. Hai field cũ giữ lại khi đọc nhưng không ghi nữa.

- [ ] **Step 1: Viết test lỗi** `effects_config_v2_migration_and_personal_events`:
  - JSON v1 có `"birthdayMonth":5,"birthdayDay":12` qua `parseEffectsConfigJson` → không lỗi, `personalEvents.size()==1`, `month==5 && day==12`, `schemaVersion==2`.
  - Round trip: `serialize` rồi `parse` một config v2 đầy đủ → `==` bản gốc.
  - Có 33 sự kiện → lỗi chứa `"personalEvents"`. Nhãn 300 byte → bị cắt còn ≤ 64 byte, vẫn là UTF-8 hợp lệ (test nhãn tiếng Việt có dấu).
  - `style = styleCountOf(E49)` → lỗi validate. `shootingRatio = 0.9` → clamp về 0.5.
  - `month=2, day=30` → lỗi. `month=2, day=29` → hợp lệ.
- [ ] **Step 2:** Build. Mong đợi: FAIL.
- [ ] **Step 3:** Cài đặt. Parser chấp nhận `schemaVersion` 1 hoặc 2. Thêm key mới vào danh sách key hợp lệ ở `effects_catalog.cpp:190` và `:612`. Trong `effects_manager.cpp`, trước lần ghi đầu tiên mà file trên đĩa đang có `schemaVersion: 1`, copy file sang `effects.v1.json.bak` rồi mới ghi (ghi tạm + `MoveFileExW(MOVEFILE_REPLACE_EXISTING)`, theo cách ghi hiện có).
- [ ] **Step 4:** Build. Mong đợi: PASS. Test cũ `effects_config_and_preset_validation_security` vẫn PASS.
- [ ] **Step 5:** Commit `feat(effects): config schema v2 with style, personal events, theme auto`.

### Task 4: Registry chủ đề và đánh giá theo lịch

**Files:**
- Create: `src/effects/effects_themes.h`, `src/effects/effects_themes.cpp`
- Modify: `src/effects/effects_rules.h/.cpp`, `CMakeLists.txt`
- Test: `tests/unit_tests.cpp`

**Interfaces:**
- Consumes: `DateRule`, `isActiveOn`, `nextOccurrence` (Task 1). `PersonalEvent`, `themeAuto` (Task 3).
- Produces:
  ```cpp
  enum class ThemeGroup : std::uint8_t { VietnamHoliday, International, SeasonWeather, Celestial, Personal, Tech };
  struct ThemeDescriptor {
      const char* id; const char* nameEn; const char* nameVi; const char* emoji;
      ThemeGroup group;
      std::optional<DateRule> when;        // nullopt = chỉ bật tay
      int startHour = 0, endHour = 24;     // giới hạn giờ trong cửa sổ (vn-new-year: ngày 31/12 từ 18)
      bool autoByDefault;
      int priority;                        // Personal 95, VN 90, International 80, Season 40, time-of-day 30
      std::vector<EffectLayerConfig> layers;   // <= kMaxPresetLayers, chỉ ID đã implement
      bool blocked = false;                // tech-music
  };
  const std::vector<ThemeDescriptor>& themeCatalog();
  const ThemeDescriptor* themeById(std::string_view id);
  // RuleEvaluation thêm: std::string themeId;
  // RuleContext thêm: không đổi (wall clock đã có)
  ```
- Ưu tiên: chủ đề cá nhân đang hoạt động > chủ đề có `when` đang hoạt động và auto bật (`themeAuto[id]` nếu có, ngược lại `autoByDefault`) > `cfg.rules` cũ. Cùng priority thì so `id` tăng dần. `blocked` không bao giờ khớp.
- Phase A chỉ đăng ký chủ đề có layer đã implement (cột Phase chứa "A"). Layer chưa có thì bỏ khỏi danh sách cho tới phase sau. Đây là dạng "A rút gọn".

- [ ] **Step 1: Viết test lỗi** `effects_themes_catalog_and_resolution`:
  - Mọi theme: `layers.size() <= kMaxPresetLayers`, `id` duy nhất, `nameVi` không rỗng, mọi layer qua `validatePreset`.
  - `wall={2026,2,17,20,0}` → `ev.themeId == "vn-tet"`.
  - `wall={2026,12,25,10,0}` → `"int-christmas"`, không phải rule December.
  - `wall={2026,12,31,17,0}` → không phải `vn-new-year`. Lúc `18:00` thì phải là nó.
  - `themeAuto["int-christmas"]=false` → ngày 25/12 rơi về rule `rule-december` cũ.
  - `wall={2026,3,17,..}` với `autoByDefault=false` mặc định → không phải `int-st-patrick`.
  - Sinh nhật 17/2/2026 trùng Tết → `themeId == "me-birthday"`.
  - `masterEnabled=false` → `suppressed`, `themeId` rỗng.
  - `themeById("tech-music")->blocked == true`, không bao giờ khớp.
- [ ] **Step 2:** Build. Mong đợi: FAIL.
- [ ] **Step 3:** Cài đặt registry theo bảng, rồi gọi registry trong `DynamicRuleEngine::evaluate` trước vòng `cfg.rules`.
- [ ] **Step 4:** Build. Mong đợi: PASS.
- [ ] **Step 5:** Commit `feat(effects): theme registry resolved from the calendar`.

### Task 5: Manager mở chủ đề thành layer, bật chủ đề bằng tay

**Files:**
- Modify: `src/effects/effects_manager.h/.cpp:342-356` (`composeEffectiveLayers`), `src/effects/effects_types.h` (`EffectsConfig::manualThemeId`)
- Test: `tests/unit_tests.cpp`

**Interfaces:**
- Consumes: `themeById`, `RuleEvaluation::themeId` (Task 4)
- Produces: `std::string EffectsConfig::manualThemeId;` (rỗng = không). Thứ tự: `eval.themeId` (khi automation bật) > `manualThemeId` > `cfg.layers`. Motion/Cursor layers giữ nguyên cách nối hiện tại. Tổng số layer cắt ở `kMaxPresetLayers`.
- Đổi `composeEffectiveLayers` thành hàm tự do thuần, khai báo trong `effects_themes.h`, để test được: `std::vector<EffectLayerConfig> composeEffectiveLayers(const EffectsConfig&, const RuleEvaluation&);`. Manager gọi hàm này.

- [ ] **Step 1:** Test `effects_compose_theme_layers`: theme Tết cho ra đúng layer của registry. `manualThemeId="sky-aurora"` khi không có rule nào khớp → layer E15, E14. 8 layer chủ đề + 2 cursor layer → `size()==8`.
- [ ] **Step 2:** Build. Mong đợi: FAIL.
- [ ] **Step 3:** Cài đặt.
- [ ] **Step 4:** Build. Mong đợi: PASS. Rồi chạy `build\Release\integration_tests.exe build\Release\mc_testwin.exe`, mong đợi: PASS.
- [ ] **Step 5:** Commit `feat(effects): expand themes into effect layers`.

### Task 6: `shootingRatio` cho E14 (Meteor Shower)

**Files:** Modify `src/effects/effects_simulation.cpp:815` (hằng `0.04`). Test trong `tests/unit_tests.cpp`.

- [ ] **Step 1:** Test `effects_stardust_shooting_ratio`: chạy 600 frame với `density=1`, `shootingRatio=0.35`. Tỉ lệ `ShootingStar` trên tổng spawn nằm trong `[0.25, 0.45]`. Với `0.04` thì `< 0.1`. Reduce Motion → tỉ lệ = 0.
- [ ] **Step 2:** Build → FAIL. **Step 3:** Thay hằng bằng `pr.shootingRatio`. **Step 4:** Build → PASS.
- [ ] **Step 5:** Commit `feat(effects): adjustable shooting star ratio`.

### Task 7: Tab "Chủ đề" trong Control Center

**Files:**
- Modify: `src/app/control_center_window.cpp` (thêm filter `ID_FX_CAT_BASE + 8` "Chủ đề" cạnh các tab ở `:955`; card grid dùng `themeCatalog()` thay `effectCatalog()` khi filter = 8)
- Test: `tests/unit_tests.cpp` (`control_center_layout_and_feel_presets` mở rộng, chỉ phần layout thuần nếu có), `scripts\ui-smoke.ps1`

**Interfaces:**
- Consumes: `themeCatalog`, `nextOccurrence`, `manualThemeId`, `themeAuto`
- Card: emoji + `nameVi`/`nameEn` theo ngôn ngữ UI hiện tại; dòng phụ "Lần tới: dd/mm/yyyy" hoặc "Bật tay". Click → đặt/huỷ `manualThemeId`. Nút phụ (vị trí `auxHitRect` như card effect) → bật/tắt `themeAuto`. Nhóm theo `ThemeGroup` bằng header chữ. Chủ đề `blocked` không hiển thị (UX-01: chỉ hiện cái đã làm).
- Live demo của Control Center (commit `b1a305c`) chạy layer của chủ đề đang chọn.

- [ ] **Step 1:** Cài đặt theo pattern card hiện có. Không đổi design language (M-01).
- [ ] **Step 2:** `scripts\build.ps1` → PASS. `scripts\ui-smoke.ps1` → PASS.
- [ ] **Step 3:** Mở app, chụp tab Chủ đề bằng `scripts\screenshot.ps1`. Kiểm tra tiếng Việt có dấu, DPI 100% và 150%.
- [ ] **Step 4:** Commit `feat(control-center): themes tab with next date and auto toggle`.

### Task 8: Cổng Phase A

- [ ] `scripts\build.ps1` PASS. `integration_tests.exe` PASS. `benchmarks\effects-bench.ps1` chạy được: effects off không đổi so với baseline; thêm kịch bản `vn-tet` (E02+E03+E26) @60 FPS. Ghi kết quả vào `docs/benchmarks/` cùng trạng thái `PASS/FAIL`.
- [ ] Báo cáo cho người dùng: danh sách chủ đề đã chạy, chủ đề còn rút gọn, số đo. **Dừng, chờ duyệt Phase B.**

---

## Phase B: Hiệu ứng nền mới E46–E54

Quy ước chung cho mỗi task E4x:
- Thêm `EffectId`, descriptor trong `effects_catalog.cpp` (tên EN và VI, `priority = P2`, caps). Tăng `kEffectCount`.
- Thêm `SpriteKind` vào `effects_simulation.h:15`, vẽ procedural trong `effects_assets.cpp` (mỗi style ≥ 1 sprite riêng), đưa vào atlas qua `buildAtlas()`.
- Spawn và update trong `effects_simulation.cpp` theo mẫu `case EffectId::E31_ValentinesDay`. Base rate đặt ở `:595`.
- Test chung đã có (`effects_distinct_botanical_profiles_and_all_45_effects_bounded`, vòng `for id 1..45`) đổi thành `for id 1..kEffectCount` và chạy **mọi `style`**. Test vẫn yêu cầu: bounded, tọa độ hữu hạn, clock jump 10 s cap ở `kMaxStepsPerTick`.
- Mỗi task bổ sung chủ đề dùng nó vào registry (Task 4), tức là chuyển từ "A rút gọn" sang đầy đủ.
- Sau mỗi task: `scripts\build.ps1` PASS, nhìn tận mắt trong live demo, commit `feat(effects): E4x <tên>`.

### Task 9: E46 Fireworks

**Interfaces:**
- `SpriteKind::FireworkRocket, FireworkSpark`. Rocket bay lên tới `y ∈ [0.15, 0.45]·h`, nổ ra 40–90 spark (≤ `kHardMaxBurstPerStep`). Spark có trọng lực, drag, fade 0.8–1.6 s.
- `std::uint32_t EffectsSimulation::fireworkBurstsThisSecond(int monitor) const;` dùng cho test.
- Reduce Motion: không rocket, chỉ spark lấp lánh tại chỗ, không có vòng nổ.

- [ ] **Step 1: Test lỗi** `effects_fireworks_bounded_and_gentle`:
  - Chạy 10 s, `density=1`, mỗi giây `fireworkBurstsThisSecond(m) <= 3`.
  - Tổng `glow` của mọi spark mới trong một frame ≤ 1.0 (không tạo chớp toàn màn).
  - `update(10.0, ...)` sau khi ngủ → số rocket mới trong frame đó ≤ 1 (không bắn bù).
  - Reduce Motion → không có `FireworkRocket` nào active.
- [ ] **Step 2–5:** FAIL → cài đặt → PASS → commit. Hoàn tất `vn-new-year`, `vn-national-day`, `int-diwali` (layer E46). Tết: E46 chỉ trong khung giao thừa, dùng `startHour/endHour` của một theme con `vn-tet-eve` (L(30/12 hoặc 29/12 nếu tháng thiếu) 23:00 → L(1/1) 00:30, priority 91).

### Task 10: E49 Themed Drift

- Bảng `DriftProfile { SpriteKind sprite; int variants; double sizeMin, sizeMax, gravity (âm = bay lên), flutter, tumble3d; bool deposit; std::uint32_t palette[4]; }`, mỗi style một dòng (16 style ở bảng "Hiệu ứng nền mới").
- `LuckyEnvelope`: chữ nhật đỏ có viền vàng và hoạ tiết vàng **trừu tượng**, không chữ, tumble 3D chậm, deposit trên mép cửa sổ (dùng `DiscreteDeposit` như E02). `LotusPetal`: deposit. `GoldStar`: không deposit, không rơi xuống đất (như quy tắc cờ). `CrystalHeart`, `GlowSpore`: gravity âm.
- [ ] **Step 1:** Test `effects_themed_drift_profiles`. Mỗi style phải spawn đúng `sprite` của profile. Style có `gravity<0` thì sau 2 s trung bình `vy < 0`. Style có `deposit=false` thì `discreteDeposits()` vẫn rỗng sau 20 s. Hai style bất kỳ phải khác nhau ở `sprite` hoặc ở `variants` (không phải chỉ đổi màu).
- [ ] **Step 2–5:** FAIL → cài đặt → PASS → commit. Hoàn tất `vn-tet` (lì xì), `vn-vu-lan`, `vn-doan-ngo` (lá tre), `int-st-patrick`, `int-womens-day`, `int-white-valentine`, `int-dia-muertos`, `vn-teachers`, `sky-celestial`, `sky-enchanted-forest`, `tech-arcade`.

### Task 11: E47 Sky Lanterns, E48 Water Lanterns

- E47: tối đa 12 đèn/màn hình. Bay lên chậm 18–40 DIP/s, lắc nhẹ, glow ấm, fade ở 15% trên cùng.
- E48: đèn trôi ngang trên "mặt nước" đáy màn hình, dùng `GroundWaterState` có sẵn của E07. Nếu E07 không bật thì vẽ dải nước mỏng riêng (cao 18 DIP). Tối đa 10 đèn/màn hình. Đèn né taskbar khi taskbar hiện (dùng work area `monitors[i].work`).
- [ ] **Step 1:** Test `effects_lanterns_bounded`: E47 đếm ≤ 12×số màn hình, mọi đèn có `y` giảm dần. E48: mọi đèn có `y` trong `[work.bottom − 40·dpi, work.bottom]`, `vy == 0`.
- [ ] **Step 2–5:** FAIL → cài đặt → PASS → commit. Hoàn tất `vn-mid-autumn`, `vn-nguyen-tieu`, `vn-vu-lan`.

### Task 12: E51 Ledge Decor

- Entity mới `EntityKind::LedgeDecor` neo vào mép trên cửa sổ đang lộ ra (dùng cơ chế neo `anchorSurface` như `TetLantern`). Cửa sổ bị che, đóng hoặc thu nhỏ thì vật trang trí ẩn theo (M-10, M-14). Tối đa 6 vật/màn hình. Không che nút tiêu đề: tránh 140 DIP bên phải mép trên.
- `VietnamFlag`: lá cờ lay nhẹ, dùng biến dạng sóng 3 đoạn trên sprite, không bao giờ `Fall`. `Sprout`: mọc dần với `growth` 0→1 trong 20 s.
- [ ] **Step 1:** Test `effects_ledge_decor_respects_windows`. Đóng cửa sổ neo (xoá khỏi snapshot) → vật ẩn trong ≤ 1 frame. Mọi vật có `x` ngoài vùng 140 DIP bên phải. Style `VietnamFlag` không bao giờ ở state `Fall`.
- [ ] **Step 2–5:** FAIL → cài đặt → PASS → commit. Hoàn tất `vn-national-day`, `vn-reunification`, `int-easter` (trứng), `int-tanabata`, `int-diwali`, `int-dia-muertos`, `int-earth-day`, `season-spring`, `sky-crystal`, `int-thanksgiving`.

### Task 13: E50 Flyers

- Bay ngang theo đường sin, vào từ một cạnh, ra cạnh kia. Tối đa 4 con/màn hình; `SkyWhale` tối đa 1 trên toàn bộ, thời gian băng qua 40–60 s. `GoldenCarp` bơi từ đáy lên rồi biến mất trong mây. Né con trỏ như E24 khi `cursorInteraction`.
- [ ] **Step 1:** Test `effects_flyers_bounded`: `SkyWhale` ≤ 1 trên 3 màn hình. Mọi flyer ra khỏi màn hình trong ≤ `lifetime`. Clock jump 10 s không sinh thêm con nào.
- [ ] **Step 2–5:** FAIL → cài đặt → PASS → commit. Hoàn tất `vn-reunification` (bồ câu), `vn-hung-kings` (chim Lạc), `vn-kitchen-gods`, `vn-teachers`, `int-halloween`, `int-christmas` (xe tuần lộc bóng đen bay ngang trên cùng), `sky-deep-ocean`, `sky-whale`, `int-childrens-day`.

### Task 14: E52 Walkers, E53 Sky Backdrop, E54 Screen Atmosphere, E56 Quantum

Bốn task con, mỗi cái một commit, cùng khuôn: test lỗi → cài đặt → PASS → commit.

- **E52 Walkers:** tái dùng logic đi/ngủ/nhảy của `PetCat/PetDog` (E21) qua `EntityKind::Walker` + `style`. `DragonBoat` chỉ đi trên mặt nước đáy (như E48). Test `effects_walkers_stay_on_ledges`: mọi walker ở state `Walk` có `y` bằng mép trên của surface neo ± 1 px.
- **E53 Sky Backdrop:** vẽ một lần vào bitmap khi bật hoặc đổi kích thước màn hình, rồi chỉ transform (xoay/trôi) mỗi frame. `BlackHole` đặt điểm hút tại tâm màn hình cho mọi hạt có `canCollide=false`, dùng lại code trường lực E44 với tâm cố định. `SolarSystem` gồm 8 hành tinh quay quanh góc trên phải, bán kính ≤ 22% chiều cao màn hình. `BronzeDrum` là hoạ tiết đồng tâm gốc, opacity ≤ 0.12, chỉ `BehindWindows`. Test `effects_backdrop_static_and_black_hole`: E53 không tạo particle. Với `BlackHole` + E14, khoảng cách trung bình tới tâm giảm sau 3 s.
- **E54 Screen Atmosphere:** opacity ≤ 0.15 cho mọi style; `Scanlines` và `Glitch` mặc định `BehindWindows`. `Glitch` chỉ chạy khi `flashOptIn = true` và không Reduce Motion, tối đa 1 lần/8 s, mỗi lần 120 ms dịch dải ngang ≤ 6 DIP, không đổi độ sáng. `PrideRibbon` là dải cầu vồng 6 màu trôi chậm dọc mép trên. Test `effects_atmosphere_safe`: `opacity` trong render packet ≤ 0.15. Reduce Motion → `glitchOffset == 0` suốt 60 s.
- **E56 Quantum Links:** ≤ 64 điểm, nối cặp có khoảng cách < 140 DIP, tối đa 128 đoạn/frame (lưới ô để tránh O(n²) toàn màn hình). Test `effects_quantum_links_bounded`: `linkCount() <= 128` khi `density=1`.

Hoàn tất mọi chủ đề còn lại của nhóm 1–4.

### Task 15: Cổng Phase B

- [ ] Build, integration, benchmark. Kịch bản nặng nhất: `vn-tet` đầy đủ (E02+E03+E26+E49+E46) và `sky-black-hole` + E14 trên 2 màn hình nếu có. So với baseline Phase A. Báo `PASS/FAIL` theo 21-PERFORMANCE-STANDARDS.
- [ ] Kiểm tay: Reduce Motion bật trong Windows Settings, chạy `vn-new-year` và `tech-cyberpunk`. Mong đợi: không chớp.
- [ ] **Dừng, chờ duyệt Phase C.**

---

## Phase C: Chữ và sự kiện cá nhân

### Task 16: E55 Text Banner

**Interfaces:**
- `EffectAssets::glyphAtlas()`: rasterize sẵn `0–9`, `:` và các câu cố định ("Chúc mừng năm mới", "Chúc mừng sinh nhật", "Chào buổi sáng", "Happy New Year", …). Câu của người dùng (Surprise) được rasterize một lần khi cấu hình đổi, tối đa 64 ký tự. Bitmap nằm trong atlas tách riêng.
- `RenderPacket::banner { std::u16string_view key; double opacity; Rect at; }` đặt giữa mép trên màn hình chính. Countdown hiện khi còn ≤ 60 s; giây cuối kích hoạt E46 trong 20 s.
- [ ] **Step 1:** Test thuần `effects_countdown_text`: hàm `std::string countdownText(SolarDate, int h, int m, int s, const PersonalEvent&)` trả `"00:59"`… Còn > 60 s → rỗng. Đã qua → rỗng. Clock nhảy qua mốc → không trả `"00:00"` lần hai.
- [ ] **Step 2–5:** FAIL → cài đặt → PASS → commit. Đo bằng `--bench-chrome` (cờ đã có trong manager) rằng frame có banner không tăng `maxCostMs` quá 1 ms so với frame không banner. Ghi số đo thật.

### Task 17: Sự kiện cá nhân và mục tray "Ăn mừng"

**Files:** `src/effects/effects_rules.cpp` (đánh giá `personalEvents`, `firstRunDate`, `bedtimeHour`, Morning Greeting), `src/effects/effects_manager.cpp` (ghi `firstRunDate` một lần khi rỗng), `src/app/control_center_window.cpp` (danh sách thêm/sửa/xoá: loại, ngày, giờ cho Countdown, chủ đề, nhãn), `src/app/tray.cpp` (mục "🎉 Ăn mừng" phát `ExplicitTaskDone`).

- [ ] **Step 1:** Test `effects_personal_events_resolution`:
  - Sinh nhật 29/2 → hoạt động ngày 28/2/2027.
  - `firstRunDate="2025-12-19"` → `me-first-launch` hoạt động 19/12/2026, không hoạt động 19/12/2025.
  - `bedtimeHour=23`, 23:30 → `weather-midnight`. Nhưng có lễ đang hoạt động thì lễ thắng.
  - Morning Greeting chỉ bật một lần mỗi ngày: hai lần mở khoá cùng ngày → greeting một lần (cooldown monotonic + ngày).
  - Sự kiện `enabled=false` → không bao giờ khớp.
- [ ] **Step 2–5:** FAIL → cài đặt → PASS → commit.
- [ ] **Step 6:** Rà log (`src/diagnostics/log.cpp` callers mới) bằng `grep -n "label" src/effects src/app`. Mong đợi: không có lời gọi `log::write` nào chứa nhãn.

---

## Phase D: Chủ đề công nghệ còn lại và hoàn thiện

### Task 18: E20 `style=Terminal`, PixelCritter, April Fools, Liquid Glass

- E20 style 1 `Terminal`: các dòng mã tổng hợp từ bảng token cố định (`fn`, `{}`, `=>`, `0x`, …) trôi ngang chậm, opacity ≤ 0.25. Không đọc nội dung thật (M-06).
- `PixelCritter` (E52 style): 3 sinh vật pixel gốc 16×16, scale theo DPI bằng nearest-neighbor.
- `tech-liquid-glass`: E07 chỉ droplet (`density` rơi = 0), thêm highlight specular procedural trên droplet. Không lấy mẫu nền.
- [ ] Test, cài đặt, PASS, commit cho từng mục (khuôn như Phase B).

### Task 19: Cổng cuối

- [ ] Đặt lại test catalog `effects_catalog_has_all_45_ids_and_defaults` thành `..._all_56_ids...`. Kiểm `kEffectCount == 56` và mọi chủ đề trong `themeCatalog()` chỉ dùng ID đã implement.
- [ ] Toàn bộ lệnh ở "Verify before claiming done" trong `AGENTS.md`, cộng `benchmarks\effects-bench.ps1` với 3 chủ đề nặng nhất. Ghi `docs/benchmarks/event-themes-results.md`.
- [ ] Cập nhật `docs/docs-effects/23-ACCEPTANCE-CRITERIA.md` bằng các dòng `TH-AC`, mỗi dòng có trạng thái thật.
- [ ] Báo cáo cuối: chủ đề `PASS`, chủ đề `BLOCKED` (Music Reactive), mục `NOT TESTED` (ví dụ đa màn hình nếu máy chỉ có 1 màn hình).
