# Velora Effects · Hành vi vật lý kiểu KoiArt

Ngày 19/12/2026. Tài liệu này mô tả phần hành vi hiệu ứng được làm lại theo những gì quan sát được từ KoiArt (ảnh chụp màn hình và tài liệu tra cứu `KoiArt-Tra-cuu-tinh-nang.md`). Không dùng mã, ảnh hay tài nguyên nào của KoiArt: mọi hình đều vẽ thủ tục bằng D2D.

## 1. Phạm vi

| Mục KoiArt | Trạng thái | Ghi chú |
|---|---|---|
| 01.02 Tuyết đọng trên cửa sổ, dày ở đáy màn hình | Đã làm | Mặt đất (ground) ở đáy mỗi màn hình |
| 01.04 Mưa bắn tóe khi chạm mép cửa sổ | Có sẵn, giữ nguyên | |
| Mưa rơi xuống mặt nước ở đáy màn hình | Đã làm | Yêu cầu riêng của người dùng |
| 01.08 Cánh anh đào hạ chậm, nằm trên mép cửa sổ | Đã làm | Lật 3D, nằm phẳng khi đáp |
| 01.09 Lá rớt thành đống, rê chuột để tản ra | Đã làm | Quét chuột nhanh qua đống lá |
| 01.10 Đom đóm tụ quanh con trỏ đứng yên | Đã làm | Sau 1,2 s con trỏ đứng yên |
| 01.11 Sao băng vỡ thành tia khi chạm mép cửa sổ | Đã làm | |
| 04.02 Kéo cửa sổ làm tuyết trượt / văng | Đã làm | Quán tính cho cầu tuyết |
| 05.01 Quét chậm vo cầu, quét nhanh tung tuyết | Đã làm | Chỉ theo vị trí con trỏ, không bắt chuột |
| 05.03 Cầu rơi từ cao thì vỡ | Đã làm | |
| 05.05 Ba quả cầu xếp thành người tuyết | Đã làm (tự động) | |
| 05.06 Người tuyết đi theo cửa sổ, rung thì nhảy | Đã làm | |
| 05.02 Cầm, đặt, ném cầu tuyết | Chưa làm | Overlay phải bắt chuột; trái với quy tắc click-through, cần quyết định riêng |
| 04.04–04.06 Xe ủi tuyết | Chưa làm | Nhân vật mới, pha sau |
| 05.07–05.12 Tủ đồ người tuyết | Một phần | 4 kiểu: mũ chóp, mũ len đỏ, mũ len xanh, đầu trần; khăn quàng |
| 06–11 Santa, Yeti, cây thông, bạn bè, tàu, game, World Chat | Ngoài phạm vi | Không phải hiệu ứng; mạng và chat trái M-rules |
| 12–13 Hình nền, screensaver, biểu tượng thư mục | Ngoài phạm vi | Thay đổi hệ thống / sản phẩm khác |

Các hiệu ứng khác (mai, đào, lá thu, hoa hồng) dùng chung mô hình với anh đào: lật 3D, nằm phẳng, rơi xuống đất. Mỗi loại giữ tốc độ lật và màu riêng (M-13: E02, E03, E04 vẫn khác nhau).

## 2. Mặt đất (ground)

- Mỗi màn hình bật hiệu ứng có một bề mặt ở cạnh dưới: `groundSurfaceId(monitor)`, id tổng hợp mang tag `0x47524F55` ở 32 bit cao, không trùng HWND.
- Mặt đất nằm **trước** các cửa sổ chạm đáy màn hình. Như vậy cửa sổ phóng to vẫn có tuyết ở đáy, giống KoiArt.
  - Taskbar đang hiện và ứng dụng bị loại trừ (COL-02) cắt mặt đất ra.
  - Taskbar tự ẩn (chỉ còn vài px trên màn hình) không cắt.
- `CollisionScene::groundSegments()` và `sweepGround()` quản lý mặt đất. `isOccludedForZ` và `visibleDepositSpans` hiểu `kGroundZOrder`, nên renderer không cần nhánh riêng.
- Hạt có cờ `groundLand` (đặt bằng `accumulation` của lớp hiệu ứng) đáp xuống mặt đất, kể cả hạt "foreground" không va cửa sổ.
- Lớp tuyết ở đáy:
  - sâu gấp 1,6 lần lớp trên cửa sổ, tối đa 32 dip;
  - tan chậm gấp 3,3 lần;
  - bin rộng ra để cả màn hình vừa trong 256 bin.
- Hoa và lá trên mặt đất sống 45–90 s (trên cửa sổ 18–42 s).

## 3. Lật 3D cho cánh hoa và lá

- `Particle::tumble` là góc lật quanh trục của cánh; `tumbleRate` là tốc độ lật (rad/s).
- Renderer co trục x của sprite theo `cos(tumble)`:
  - nhỏ nhất 0,14, để cánh nghiêng hẳn vẫn còn một nét mảnh;
  - qua góc nghiêng thì lật gương (mặt sau) và tối đi 8 %;
  - độ sáng 0,80–1,0 theo độ nghiêng.
- Vật lý:
  - cánh ngửa rơi chậm hơn cánh nghiêng: `gravFace = 1,25 − 0,5·cos²`, trung bình vẫn bằng 1;
  - cánh nghiêng trượt ngang: `sin(2·tumble) × 46` dip/s² cho cánh hoa, 70 cho lá.
- Tốc độ lật (rad/s):

| Loại | Tốc độ |
|---|---|
| Anh đào | 4,6–7,4 (khoảng 1 vòng/s, như quan sát) |
| Cánh đào | 4,0–6,4 |
| Cánh mai | 3,4–5,8 |
| Cánh hồng | 3,0–5,4 |
| Lá | 2,2–4,2 |
| Bông nguyên | 1,4–3,0 |

- Reduce Motion: tốc độ lật nhân 0,35.
- Khi đáp, `DiscreteDeposit::flatY` (0,40–0,62) ép sprite theo chiều đứng sau khi xoay, nên cánh trông như nằm phẳng trên gờ. `shade` làm khác độ sáng giữa các cánh.
- Ma trận sprite: `Scale(flipX, 1) · Rotation · Scale(1, flatY) · Translation`. Dùng chung cho `DrawSpriteBatch` và cách vẽ dự phòng.

## 4. Cầu tuyết và người tuyết

`SnowballState`, tối đa `kHardMaxSnowballsGlobal = 24`.

- **Sinh ra:**
  - tuyết dày (bin ≥ 75 % độ sâu tối đa) tự vo thành cầu với xác suất 0,05/s trên mỗi gờ cửa sổ, 0,10/s ở mặt đất;
  - con trỏ quét chậm (40–450 dip/s) dọc đỉnh lớp tuyết cũng tạo cầu, rồi đẩy nó lăn theo.
  - Tối đa 3 quả trên mỗi gờ cửa sổ, 8 quả ở mặt đất.
- **Lăn:**
  - lăn xuống dốc của lớp tuyết, cộng một độ lệch chậm và ma sát lăn;
  - quả cầu gom tuyết dưới nó với diện tích được giữ nguyên, nên `r` tăng theo `√(r² + A/π)`;
  - bán kính tối đa 22 dip trên cửa sổ, 34 dip ở mặt đất.
- **Va chạm:** `classifySnowballContact`, hàm thuần, có test.
  - Hai quả gần bằng nhau (nhỏ > 80 % lớn) thì nhập làm một.
  - Quả nhỏ hơn (40–105 % quả trên cùng của chồng) leo lên chồng; ba tầng là một người tuyết.
  - Các trường hợp khác thì nảy ra.
- **Cửa sổ:**
  - kéo nhanh: cửa sổ trượt khỏi dưới quả cầu (quán tính), nên cầu có thể lăn qua mép và rơi;
  - hất rất mạnh: cầu bị văng đi;
  - người tuyết đi theo cửa sổ và nhảy lên khi cửa sổ bị rung;
  - đóng hoặc thu nhỏ cửa sổ: mọi thứ rơi xuống.
- **Rơi:** trọng lực 1300 dip/s². Quả cầu đáp lên gờ thấp hơn, lên đầu một chồng, hoặc xuống mặt đất. Chạm với vận tốc trên 1150 dip/s thì vỡ thành bụi tuyết và để lại một ít tuyết.
- **Vẽ:**
  - gradient tròn, sáng ở trên bên trái, xanh trong vùng tối, viền mảnh, 3 vệt xoay theo góc lăn, bóng dưới chân;
  - đầu người tuyết có mắt than, mũi cà rốt, miệng chấm và mũ theo `look`;
  - thân có cúc, tay cành cây và có thể có khăn.

## 5. Nước mưa ở đáy màn hình

- **Mực nước:** `GroundWaterState` cho mỗi màn hình. Mực nước dâng trong khoảng 10 s khi mưa (E07 / E10 có `accumulation`) và rút trong khoảng 15 s khi tắt. Độ sâu `(12 + 10·size)` dip.
- **Giọt mưa chạm mặt nước:**
  - 45 % tạo `WaterRipple`, tối đa 96;
  - giọt biến thành hạt bắn tóe.
- **Vẽ:**
  - mặt nước là hai sóng sin chậm;
  - thân nước dùng gradient xanh nhạt ở trên, xanh đậm ở dưới;
  - đường sáng ở mặt nước;
  - vòng gợn là elip dẹt (tỉ lệ 0,22), giãn theo ease-out bậc 3 và mờ dần.

## 6. Con trỏ

- Mỗi lần `update` chỉ giữ vị trí trước đó, vận tốc đã làm mượt và thời gian đứng yên. Không lưu lịch sử (M-06).
- Các tương tác này chỉ chạy khi lớp bật `cursorInteraction` và Reduce Motion tắt.

| Cử chỉ | Ngưỡng | Kết quả |
|---|---|---|
| Quét nhanh qua tuyết | > 650 dip/s | Tung tuyết lên |
| Quét nhanh qua hoa, lá | > 380 dip/s | Từng cánh, từng lá bay theo hướng quét |
| Quét chậm dọc đỉnh lớp tuyết | 40–450 dip/s | Vo và đẩy cầu tuyết |
| Con trỏ đứng yên | > 1,2 s | Đom đóm tụ lại |

## 7. Kiểm chứng

- **Unit test** (`tests/unit_tests.cpp`):
  - `effects_ground_surface_collects_what_misses_windows`
  - `effects_petals_tumble_in_3d_and_lie_flat_on_the_ground`
  - `effects_snowballs_roll_merge_stack_and_fall`
  - `effects_rain_fills_water_at_the_bottom_and_drains`
- **Integration test:** 18/18, không có check nào lỗi.
- **Benchmark ghép cặp:** `benchmarks/effects-bench.ps1`, đã thêm kịch bản E04 và E07. Dữ liệu thô ở `benchmarks/results/koiart-effects/`.

| Kịch bản | CPU % trước | CPU % sau | Frame work trung bình (ms), trước | Frame work trung bình (ms), sau |
|---|---|---|---|---|
| Tắt hiệu ứng | 0 | 0 – 0,013 | – | – |
| E01 tuyết, 60 FPS | 0,75 / 0,84 | 0,92 / 1,06 / 0,97 | 1,67 / 1,69 | 2,24 / 2,48 / 2,16 |
| E01 + E02, 60 FPS | 0,94 / 0,81 | 1,21 / 1,04 / 1,18 | 1,69 / 1,96 | 2,37 / 2,37 / 2,53 |
| E01 + E02, 120 FPS | 1,24 / 1,20 | 2,01 / 1,87 / 1,78 | 1,74 / 1,66 | 2,24 / 2,19 / 2,19 |
| E04 anh đào, 60 FPS | 0,51 / 0,64 | 0,48 / 0,31 / 0,60 | 1,07 / 1,19 | 1,10 / 1,29 / 1,17 |
| E07 mưa, 60 FPS | 0,65 / 0,74 | 0,84 / 0,91 / 0,71 | 1,71 / 1,92 | 1,85 / 1,90 / 1,77 |

- **Đọc bảng:**
  - Tuyết tốn thêm khoảng 0,5 ms mỗi khung, do lớp tuyết ở đáy và cầu tuyết. Vẫn trong ngân sách đề xuất của `21-PERFORMANCE-STANDARDS.md`: dưới 1–2 điểm % CPU, 8,33 ms mỗi khung ở 120 FPS.
  - Tỉ lệ khung "on beat" dao động mạnh giữa hai lần chạy cùng một bản build (tuyết, 60 FPS: 96,1 % so với 80,9 %), nên không dùng để kết luận.
  - Đỉnh lớp tuyết được vẽ bằng polyline làm mượt thay cho spline, nên tessellate rẻ hơn.

## 8. Việc còn lại (cần quyết định)

1. Cầm, ném cầu tuyết bằng chuột (05.02): overlay sẽ phải nhận chuột trên đúng quả cầu, trái với quy tắc click-through hiện tại.
2. Xe ủi tuyết (04.04–04.06) và tùy chọn "Keep windows clear" (03.03).
3. Tùy chọn riêng để tắt cầu tuyết (04.08). Hiện cầu tuyết theo `accumulation`.
4. Lưu người tuyết qua lần khởi động lại (05.06).
