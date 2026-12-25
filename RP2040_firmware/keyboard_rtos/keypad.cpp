#include "keypad.h"
#include "app_config.h"

typedef enum { KS_RELEASED = 0, KS_PRESSED, KS_HOLD } KState_t;

typedef struct {
    uint8_t    state;
    uint8_t    cnt;          /* bộ đếm debounce (dùng cho cả nhấn lẫn nhả) */
    TickType_t t_press;
    TickType_t t_repeat;
} KInfo_t;

static QueueHandle_t s_q = NULL;
static KInfo_t       s_keys[MATRIX_ROWS][MATRIX_COLS];

/* ---- Low-level: hàng đang quét = OUTPUT LOW, hàng còn lại = High-Z ---- */
static inline void drive_row(uint8_t r, bool active) {
    if (active) {
        digitalWrite(rowPins[r], LOW);
        pinMode(rowPins[r], OUTPUT);
    } else {
        pinMode(rowPins[r], INPUT);
    }
}

static inline bool read_col(uint8_t c) {
    return digitalRead(colPins[c]) == LOW;      /* cột có pull-up, nhấn = LOW */
}

/* Trả về false nếu queue đầy -> FSM KHÔNG chuyển trạng thái, lần quét sau gửi lại.
   Nhờ vậy không bao giờ mất sự kiện PRESSED/RELEASED (tránh kẹt phím phía HID). */
static bool post(uint8_t r, uint8_t c, KeyEventType_t ev) {
    KeyEvent_t m = { r, c, ev };
    return xQueueSend(s_q, &m, 0) == pdPASS;
}

static void update_key(uint8_t r, uint8_t c, bool raw, TickType_t now) {
    KInfo_t *k = &s_keys[r][c];

    switch (k->state) {
    case KS_RELEASED:
        if (!raw) { k->cnt = 0; break; }
        if (k->cnt < KEYPAD_DEBOUNCE_SAMPLES) k->cnt++;
        if (k->cnt >= KEYPAD_DEBOUNCE_SAMPLES && post(r, c, KEY_EVENT_PRESSED)) {
            k->state = KS_PRESSED;
            k->cnt = 0;
            k->t_press = k->t_repeat = now;
        }
        break;

    case KS_PRESSED:
    case KS_HOLD:
        if (!raw) {
            if (k->cnt < KEYPAD_DEBOUNCE_SAMPLES) k->cnt++;
            if (k->cnt >= KEYPAD_DEBOUNCE_SAMPLES && post(r, c, KEY_EVENT_RELEASED)) {
                k->state = KS_RELEASED;
                k->cnt = 0;
            }
            break;
        }
        k->cnt = 0;
        if (k->state == KS_PRESSED) {
            if ((now - k->t_press) >= pdMS_TO_TICKS(KEYPAD_HOLD_MS) &&
                post(r, c, KEY_EVENT_HOLD)) {
                k->state = KS_HOLD;
                k->t_repeat = now;
            }
        } else if ((now - k->t_repeat) >= pdMS_TO_TICKS(KEYPAD_REPEAT_MS) &&
                   post(r, c, KEY_EVENT_HOLD_REPEAT)) {
            k->t_repeat = now;
        }
        break;
    }
}

static void scan_once(void) {
    const TickType_t now = xTaskGetTickCount();
    for (uint8_t r = 0; r < MATRIX_ROWS; r++) {
        drive_row(r, true);
        delayMicroseconds(KEYPAD_SETTLE_US);
        for (uint8_t c = 0; c < MATRIX_COLS; c++) {
            update_key(r, c, read_col(c), now);
        }
        drive_row(r, false);
    }
}

static void KeypadTask(void *arg) {
    (void)arg;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        scan_once();
        vTaskDelayUntil(&last, pdMS_TO_TICKS(KEYPAD_SCAN_PERIOD_MS));
    }
}

bool Keypad_Start(QueueHandle_t event_queue) {
    s_q = event_queue;

    for (uint8_t c = 0; c < MATRIX_COLS; c++) pinMode(colPins[c], INPUT_PULLUP);
    for (uint8_t r = 0; r < MATRIX_ROWS; r++) pinMode(rowPins[r], INPUT);
    memset(s_keys, 0, sizeof(s_keys));

    return xTaskCreateAffinitySet(KeypadTask, "keypad", STACK_KEYPAD, NULL,
                                  PRIO_KEYPAD, AFFINITY_KEYPAD, NULL) == pdPASS;
}
