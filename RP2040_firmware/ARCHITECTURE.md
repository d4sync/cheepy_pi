# keyboard_rtos – kiến trúc

## Luồng dữ liệu
```
keypad task ──KeyEvent(row,col,loại)──► controller task ──► hid_service ──► USB (Keyboard/Mouse)
trackpad task ─────────Hid_PostPointer────────────────────► hid_service
                                  │ (state machine theo mode)
                                  ├─ UiMsg ───────► ui_service ──► TFT (SPI0)
                                  └─ PowerCmd ────► power_service ──► BQ25895 (I2C1)
power_service ── mailbox PowerStatus ──► ui / mode      backlight ◄── Backlight_Activity()
```
**Quy tắc vàng:** mỗi ngoại vi có đúng MỘT task sở hữu (USB, TFT, I2C1, I2C0, PWM). Task khác chỉ gửi message → không cần mutex, không race.

## Tầng và file
| Tầng | File | Biết gì |
|---|---|---|
| BSP | `HW_def.h`, `app_config.h` | chân, mọi thông số tinh chỉnh |
| Driver/Service | `keypad`, `trackpad`, `hid_service`, `bq25895`+`power_service`, `backlight`, `st7789_2_25.h`, `ui_service` | phần cứng; KHÔNG biết mode/keycode (trừ hid) |
| Application | `app_controller`, `mode_typing`, `mode_power_cfg`, `app_mode.h` | mode, keymap, chord |
| UI views | `ui_view_dashboard/vkbd/power` | chỉ vẽ |
| Dữ liệu | `keymap.h`, `app_types.h` | bản đồ phím, id mode |

## Mode (State pattern)
- `MODE_DASHBOARD`: gõ HID, dashboard 2 trang (FN bấm nhanh = đổi trang).
- `MODE_VKBD`: gõ HID + bàn phím ảo, phím nhấn sáng lên trên màn.
- `MODE_POWER_CFG`: **không gửi HID**. W/S chọn mục, A/D giảm/tăng (giữ để lặp), ENTER ghi vào BQ25895, BACKSPACE thoát.

Chuyển mode: giữ **FN** (vị trí (2,1)) + `D` dashboard · `V` bàn phím ảo · `P` cấu hình sạc · `B` bật/tắt đèn nền.
Phím trong chord bị "nuốt", không lọt ra host.

## Mở rộng
- **Mode mới:** thêm id vào `app_types.h` → `mode_xxx.cpp` (1 `AppMode_t`) → đăng ký `kModes[]` trong `app_controller.cpp` → `ui_view_xxx.cpp` (1 `UiView_t`) → đăng ký `kViews[]` trong `ui_service.cpp`.
- **Tham số BQ25895 mới:** thêm 1 dòng vào `BQ_PARAMS[]` (`bq25895.cpp`). Menu, UI, ghi RMW tự có.
- **Chord mới:** thêm 1 dòng vào `kChords[]`.
- **Phím/keymap:** sửa `keymap.h`. **Layout bàn phím ảo:** sửa các bảng `L0..S2` trong `ui_view_vkbd.cpp`.

## Backlight
Tắt sau `BACKLIGHT_TIMEOUT_MS` (60 s) không có phím/trackpad. Phím bất kỳ bật lại (phím đó vẫn được gửi bình thường). Khi đèn tắt UI ngừng vẽ.

## Trackpad mượt hơn nhờ
I2C 400 kHz; ISR chỉ notify; xả dữ liệu khi chân MOTION còn LOW (không kẹt vì mất cạnh ngắt) + poll dự phòng; delta được gom và gửi 125 Hz; giữ phần dư thập phân (di chuyển chậm không mất count); gia tốc nhẹ (`POINTER_ACCEL_Q8`, đặt 0 để tắt); cuộn có nhớ phần dư; tách báo cáo > ±127.
`TP_BURST_READ=1` giảm 3 giao dịch I2C xuống 1 nếu chip hỗ trợ auto-increment.

## Lỗi trong code cũ đã sửa
1. **Nuôi watchdog sai thanh ghi:** BQ25895 `WD_RST` ở **REG03 bit6**; code cũ ghi REG09 bit6 (= `TMR2X_EN`, làm chậm safety timer) và không nuôi watchdog thật → sau 40 s chip reset cấu hình.
2. `.ino` cũ không biên dịch được (ngoặc lệch trong task, `keymap_normal`, `TFT_BLK`, tên include…).
3. Nhả phím tra theo lớp *hiện tại* → đổi lớp giữa lúc giữ phím gây kẹt phím. Nay lưu keycode lúc nhấn.
4. Queue đầy làm mất sự kiện nhả → kẹt phím. Nay keypad chỉ chuyển trạng thái khi gửi được, và `Hid_ReleaseAll` khi rời mode.
5. Nhả phím không debounce; thiếu thời gian ổn định sau khi kéo hàng.
6. `Mouse.move` gọi từ ISR-thread/nhiều nơi, không gom → nay chỉ HID task gọi.
7. Biến toàn cục `volatile float` đọc/ghi tuỳ tiện giữa core → nay là snapshot struct qua mailbox.
8. Vẽ lại số mỗi 50 ms gây nhấp nháy → chỉ vẽ khi giá trị đổi; driver vẽ ký tự theo khối thay vì từng pixel.

## Giả định cần bạn kiểm tra
- Nút cuộn = (2,0), nút FN/đổi trang = (2,1) (suy ra từ code cũ, nơi `keymap` là `KC_NO`).
- `KC_SHSYM` ở (5,4) giữ hành vi cũ: gửi Shift **và** đảo lớp ký hiệu. Muốn thuần đảo lớp, đổi thành `KC_SYM`.
- Chiều quét: hàng = output, cột = input pull-up (như `keypad.cpp` của bạn). Nếu ma trận có diode, hướng diode phải khớp.
- `BQ_ICHG_CODE_MAX` mặc định 3008 mA, **chỉnh theo datasheet cell pin**. Menu có OTG/HIZ/VREG: cẩn thận khi ghi.
- Chưa chạy trên phần cứng; đã kiểm tra biên dịch cú pháp bằng stub.

## Triển khai
Xoá file cũ khỏi thư mục sketch: `BQ25895.h`, `keyboard_MAT.h`. Giữ `image_data.h` của bạn (tự được dùng nếu có). Tools → Operating System → FreeRTOS SMP. Gỡ lỗi stack: bật `APP_LOG_ENABLE` và dùng `uxTaskGetStackHighWaterMark`.
