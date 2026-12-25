#ifndef APP_CONFIG_H
#define APP_CONFIG_H
/* ============================================================================
 *  app_config.h - TẤT CẢ thông số tinh chỉnh nằm ở đây (task, timing, tuning)
 *  Sửa ở đây, không sửa rải rác trong code.
 * ========================================================================== */
#include <stdint.h>

/* ---- Logging (Serial.begin() được gọi trong setup() khi bật) ---- */
#define APP_LOG_ENABLE            0
#if APP_LOG_ENABLE
  #include <Arduino.h>
  #define LOGI(fmt, ...)  Serial.printf("[I] " fmt "\n", ##__VA_ARGS__)
#else
  #define LOGI(...)       ((void)0)
#endif

/* ---- Task: priority (cao = gấp), stack (WORDS = 4 byte), core affinity ---- */
#define CORE0_MASK                (1u << 0)
#define CORE1_MASK                (1u << 1)

#define PRIO_BACKLIGHT            1
#define PRIO_POWER                1
#define PRIO_UI                   2
#define PRIO_CONTROLLER           3
#define PRIO_KEYPAD               4
#define PRIO_TRACKPAD             4
#define PRIO_HID                  5

#define STACK_BACKLIGHT           512
#define STACK_POWER               1024
#define STACK_UI                  2048
#define STACK_CONTROLLER          1024
#define STACK_KEYPAD              768
#define STACK_TRACKPAD            1024
#define STACK_HID                 1024

/* USB/HID + input chạy core 0; đồ hoạ + I2C sạc chạy core 1 */
#define AFFINITY_KEYPAD           CORE0_MASK
#define AFFINITY_TRACKPAD         CORE0_MASK
#define AFFINITY_CONTROLLER       CORE0_MASK
#define AFFINITY_HID              CORE0_MASK
#define AFFINITY_UI               CORE1_MASK
#define AFFINITY_POWER            CORE1_MASK
#define AFFINITY_BACKLIGHT        CORE1_MASK

/* ---- Queue depth ---- */
#define KEY_QUEUE_LEN             32     /* keypad  -> controller */
#define HID_QUEUE_LEN             48     /* controller/trackpad -> hid */
#define HID_QUEUE_KEY_RESERVE     12     /* chừa chỗ cho phím: pointer bị drop trước */
#define UI_QUEUE_LEN              24     /* app -> ui */
#define POWER_QUEUE_LEN           4      /* app -> power */

/* ---- Keypad ---- */
#define KEYPAD_SCAN_PERIOD_MS     5
#define KEYPAD_DEBOUNCE_SAMPLES   2      /* 2 x 5ms = 10ms, áp dụng cả nhấn và nhả */
#define KEYPAD_SETTLE_US          10     /* chờ tín hiệu ổn định sau khi kéo hàng xuống */
#define KEYPAD_HOLD_MS            500
#define KEYPAD_REPEAT_MS          120

/* ---- Trackpad ---- */
#define TP_I2C_HZ                 400000
#define TP_BURST_READ             0      /* 1 = đọc liền REG_MOTION..DELTA_Y trong 1 giao dịch
                                            (chỉ bật nếu cảm biến hỗ trợ auto-increment) */
#define TP_INVERT_X               1      /* giữ nguyên hành vi cũ: Mouse.move(-dx, dy) */
#define TP_INVERT_Y               0
#define TP_DRAIN_MAX              8      /* số lần đọc liên tiếp tối đa mỗi lần được đánh thức */
#define TP_FALLBACK_POLL_MS       20     /* lưới an toàn nếu lỡ cạnh ngắt */
#define TP_WAKE_BACKLIGHT         1

/* ---- Pointer shaping (làm ở HID service) ---- */
#define HID_MOUSE_PERIOD_MS       8      /* gom delta, gửi tối đa 125 báo cáo/giây */
#define POINTER_GAIN_Q8           256    /* 256 = x1.0 */
#define POINTER_ACCEL_Q8          12     /* tăng gain theo tốc độ; 0 = tắt gia tốc */
#define POINTER_ACCEL_CAP         16     /* tốc độ (count/chu kỳ) tối đa tính gia tốc */
#define SCROLL_DIVISOR            4      /* giữ như cũ: wheel = -dy/4 (có nhớ phần dư) */

/* ---- Power (BQ25895) ---- */
#define BQ_I2C_HZ                 400000
#define POWER_POLL_MS             1000   /* cũng là chu kỳ nuôi watchdog (WD mặc định 40s) */
#define BQ_ICHG_CODE_MAX          47     /* 47*64mA = 3008mA. CHỈNH THEO DATASHEET CELL PIN */

/* ---- Backlight ---- */
#define BACKLIGHT_LEVEL           16     /* PWM 0..255 (giá trị cũ: analogWrite(5,16)) */
#define BACKLIGHT_TIMEOUT_MS      60000UL
#define BACKLIGHT_FADE_MS         400

/* ---- UI ---- */
#define UI_TICK_MS                20
#define DASH_REFRESH_MS           250
#define DASH_ANIM_FRAME_MS        80
#define DASH_PAGE_COUNT           2

#endif /* APP_CONFIG_H */
