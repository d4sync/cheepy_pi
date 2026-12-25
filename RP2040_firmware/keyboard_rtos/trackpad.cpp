#include "trackpad.h"
#include <Arduino.h>
#include <Wire.h>
#include <FreeRTOS.h>
#include <task.h>
#include "app_config.h"
#include "HW_def.h"
#include "hid_service.h"
#include "backlight.h"

static TaskHandle_t s_task = NULL;

/* ISR chỉ làm 1 việc: đánh thức task */
static void motion_isr(void) {
    BaseType_t woken = pdFALSE;
    if (s_task) {
        vTaskNotifyGiveFromISR(s_task, &woken);
        portYIELD_FROM_ISR(woken);
    }
}

/* ---- I2C helpers ---- */
static bool tp_read(uint8_t reg, uint8_t *buf, uint8_t n) {
    Wire.beginTransmission(TRACKPAD_I2C_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((uint8_t)TRACKPAD_I2C_ADDR, (size_t)n) != n) return false;
    for (uint8_t i = 0; i < n; i++) buf[i] = (uint8_t)Wire.read();
    return true;
}

static bool tp_probe(void) {
    uint8_t id;
    return tp_read(REG_PRODUCT_ID, &id, 1);
}

static void tp_hw_init(void) {
    Wire.setSDA(PIN_TRACKPAD_SDA);
    Wire.setSCL(PIN_TRACKPAD_SCL);
    Wire.setClock(TP_I2C_HZ);
    Wire.begin();

    pinMode(PIN_TRACKPAD_MOTION, INPUT_PULLUP);
    pinMode(PIN_TRACKPAD_RESET, OUTPUT);
    digitalWrite(PIN_TRACKPAD_RESET, LOW);
    vTaskDelay(pdMS_TO_TICKS(20));
    digitalWrite(PIN_TRACKPAD_RESET, HIGH);
    vTaskDelay(pdMS_TO_TICKS(50));
}

/* Đọc 1 mẫu; trả về true nếu có chuyển động hợp lệ */
static bool tp_sample(int8_t *dx, int8_t *dy) {
    int8_t x, y;
#if TP_BURST_READ
    uint8_t b[3];
    if (!tp_read(REG_MOTION, b, 3)) return false;
    x = (int8_t)b[1];
    y = (int8_t)b[2];
#else
    uint8_t m, rx, ry;
    if (!tp_read(REG_MOTION, &m, 1))  return false;     /* đọc để xoá cờ motion */
    if (!tp_read(REG_DELTA_X, &rx, 1)) return false;
    if (!tp_read(REG_DELTA_Y, &ry, 1)) return false;
    x = (int8_t)rx;
    y = (int8_t)ry;
#endif
    if (x == -32 && y == -32) return false;             /* mẫu không hợp lệ (như code cũ) */
    if (x == 0 && y == 0)     return false;

#if TP_INVERT_X
    x = (int8_t)(-x);
#endif
#if TP_INVERT_Y
    y = (int8_t)(-y);
#endif
    *dx = x;
    *dy = y;
    return true;
}

static void TrackpadTask(void *arg) {
    (void)arg;
    s_task = xTaskGetCurrentTaskHandle();

    tp_hw_init();
    bool ok = tp_probe();
    attachInterrupt(digitalPinToInterrupt(PIN_TRACKPAD_MOTION), motion_isr, FALLING);

    for (;;) {
        uint32_t n = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(TP_FALLBACK_POLL_MS));

        if (!ok) {                                       /* chưa thấy chip: thử lại chậm */
            vTaskDelay(pdMS_TO_TICKS(500));
            ok = tp_probe();
            continue;
        }
        /* Không có ngắt và chân MOTION đang cao -> không có gì để đọc */
        if (n == 0 && digitalRead(PIN_TRACKPAD_MOTION) != LOW) continue;

        /* Xả hết dữ liệu: nếu cảm biến giữ MOTION=LOW thì sẽ không có cạnh xuống mới */
        uint8_t guard = 0;
        do {
            int8_t dx, dy;
            if (tp_sample(&dx, &dy)) {
                Hid_PostPointer(dx, dy);
#if TP_WAKE_BACKLIGHT
                Backlight_Activity();
#endif
            }
        } while (digitalRead(PIN_TRACKPAD_MOTION) == LOW && ++guard < TP_DRAIN_MAX);
    }
}

bool Trackpad_Init(void) {
    return xTaskCreateAffinitySet(TrackpadTask, "trackpad", STACK_TRACKPAD, NULL,
                                  PRIO_TRACKPAD, AFFINITY_TRACKPAD, NULL) == pdPASS;
}
