/* ============================================================================
 *  keyboard_rtos - RP2040 (arduino-pico, FreeRTOS SMP)
 *
 *   [HW]     keypad task  ──KeyEvent──►  controller task ──►  hid_service  ──► USB
 *            trackpad task ──────────────────────────────►  hid_service
 *                                           │ (mode state machine)
 *                                           ├──UiMsg────►  ui_service (TFT)
 *                                           └──PowerCmd─►  power_service (BQ25895)
 *            power_service ──mailbox(PowerStatus)──►  ui / mode
 *            backlight  ◄── Backlight_Activity() từ mọi nơi có tương tác
 *
 *  Quy tắc: mỗi ngoại vi có ĐÚNG MỘT task sở hữu; task khác chỉ gửi message.
 *  File .ino chỉ khởi động các dịch vụ, không chứa logic.
 * ========================================================================== */
#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include "app_config.h"
#include "HW_def.h"
#include "backlight.h"
#include "hid_service.h"
#include "power_service.h"
#include "trackpad.h"
#include "ui_service.h"
#include "app_controller.h"

static void fatal(const char *what) {
    (void)what;
    LOGI("init failed: %s", what);
    for (;;) { analogWrite(PIN_BACKLIGHT, 16); delay(150); analogWrite(PIN_BACKLIGHT, 0); delay(150); }
}

void setup() {
#if APP_LOG_ENABLE
    Serial.begin(115200);
#endif
    /* Thứ tự: nơi nhận trước, nơi gửi sau */
    if (!Backlight_Init()) fatal("backlight");
    if (!Hid_Init())       fatal("hid");
    if (!Power_Init())     fatal("power");
    if (!Ui_Init())        fatal("ui");
    if (!App_Init())       fatal("app");        /* tạo controller + keypad */
    if (!Trackpad_Init())  fatal("trackpad");
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));            /* mọi việc đã nằm trong các task */
}
