#ifndef KEYPAD_H
#define KEYPAD_H
/* ============================================================================
 *  keypad - DRIVER + TASK quét ma trận. Chỉ biết vị trí vật lý (row, col).
 *  Không biết keycode, không biết mode, không biết HID.
 * ========================================================================== */
#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include "HW_def.h"

typedef enum {
    KEY_EVENT_PRESSED,       /* nhấn xuống (đã qua debounce)          */
    KEY_EVENT_HOLD,          /* giữ quá KEYPAD_HOLD_MS (1 lần)        */
    KEY_EVENT_HOLD_REPEAT,   /* lặp mỗi KEYPAD_REPEAT_MS khi đang giữ */
    KEY_EVENT_RELEASED       /* thả (đã qua debounce)                 */
} KeyEventType_t;

typedef struct {
    uint8_t        row;
    uint8_t        col;
    KeyEventType_t event;
} KeyEvent_t;

/* Cấu hình GPIO, tạo task quét; sự kiện đẩy vào event_queue (item = KeyEvent_t). */
bool Keypad_Start(QueueHandle_t event_queue);

#endif /* KEYPAD_H */
