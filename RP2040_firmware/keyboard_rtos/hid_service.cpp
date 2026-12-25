#include "hid_service.h"
#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <Keyboard.h>
#include <Mouse.h>
#include "app_config.h"
#include "keymap.h"

typedef enum {
    HID_CMD_KEY_DOWN,
    HID_CMD_KEY_UP,
    HID_CMD_RELEASE_ALL,
    HID_CMD_POINTER
} HidCmdType_t;

typedef struct {
    uint8_t  type;
    uint16_t code;
    int8_t   dx;
    int8_t   dy;
} HidCmd_t;

static QueueHandle_t s_q = NULL;

/* --- trạng thái chỉ task HID được đụng --- */
static bool       s_scroll_mode = false;
static int32_t    s_raw_dx = 0, s_raw_dy = 0;       /* delta thô gom giữa 2 lần flush  */
static int32_t    s_res_x = 0, s_res_y = 0;         /* phần dư Q8 -> chuyển động mượt  */
static int32_t    s_scroll_res = 0;
static TickType_t s_last_flush = 0;

/* ---------------------------------------------------------------- helpers -- */
static inline int32_t iabs32(int32_t v) { return v < 0 ? -v : v; }
static inline int8_t clamp8(int32_t v) { return (int8_t)(v > 127 ? 127 : (v < -127 ? -127 : v)); }

static void mouse_send(int32_t x, int32_t y, int32_t w) {
    while (x || y || w) {                   /* report HID chỉ chứa int8 -> chia nhỏ */
        int8_t cx = clamp8(x), cy = clamp8(y), cw = clamp8(w);
        Mouse.move(cx, cy, cw);
        x -= cx; y -= cy; w -= cw;
    }
}

static void reset_pointer_state(void) {
    s_raw_dx = s_raw_dy = 0;
    s_res_x = s_res_y = 0;
    s_scroll_res = 0;
}

static void do_key(uint16_t code, bool down) {
    switch (code) {
    case KC_LCLICK: down ? Mouse.press(MOUSE_LEFT)  : Mouse.release(MOUSE_LEFT);  break;
    case KC_RCLICK: down ? Mouse.press(MOUSE_RIGHT) : Mouse.release(MOUSE_RIGHT); break;
    case KC_SCROLL: s_scroll_mode = down; reset_pointer_state(); break;
    default:
        if (code < 0x100) { down ? Keyboard.press((uint8_t)code) : Keyboard.release((uint8_t)code); }
        break;                              /* action khác: không phải việc của HID */
    }
}

/* Gom delta -> áp gain/gia tốc -> giữ phần dư -> gửi 1 report/chu kỳ */
static void flush_pointer(void) {
    const int32_t dx = s_raw_dx, dy = s_raw_dy;
    s_raw_dx = s_raw_dy = 0;
    if (!dx && !dy) return;

    if (s_scroll_mode) {
        s_scroll_res += -dy;
        int32_t wheel = s_scroll_res / SCROLL_DIVISOR;
        s_scroll_res -= wheel * SCROLL_DIVISOR;
        if (wheel) mouse_send(0, 0, wheel);
        return;
    }

    int32_t speed = iabs32(dx) > iabs32(dy) ? iabs32(dx) : iabs32(dy);
    if (speed > POINTER_ACCEL_CAP) speed = POINTER_ACCEL_CAP;
    const int32_t gain = POINTER_GAIN_Q8 + speed * POINTER_ACCEL_Q8;

    s_res_x += dx * gain;
    s_res_y += dy * gain;
    const int32_t ox = s_res_x / 256, oy = s_res_y / 256;   /* chia về 0 */
    s_res_x -= ox * 256;
    s_res_y -= oy * 256;
    if (ox || oy) mouse_send(ox, oy, 0);
}

static void handle(const HidCmd_t *c) {
    switch (c->type) {
    case HID_CMD_KEY_DOWN:    do_key(c->code, true);  break;
    case HID_CMD_KEY_UP:      do_key(c->code, false); break;
    case HID_CMD_RELEASE_ALL:
        Keyboard.releaseAll();
        Mouse.release(MOUSE_LEFT);
        Mouse.release(MOUSE_RIGHT);
        s_scroll_mode = false;
        reset_pointer_state();
        break;
    case HID_CMD_POINTER:
        s_raw_dx += c->dx;
        s_raw_dy += c->dy;
        break;
    }
}

/* ------------------------------------------------------------------- task -- */
static void HidTask(void *arg) {
    (void)arg;
    const TickType_t period = pdMS_TO_TICKS(HID_MOUSE_PERIOD_MS);
    s_last_flush = xTaskGetTickCount();

    for (;;) {
        TickType_t wait = portMAX_DELAY;
        if (s_raw_dx || s_raw_dy) {
            TickType_t elapsed = xTaskGetTickCount() - s_last_flush;
            wait = (elapsed >= period) ? 0 : (period - elapsed);
        }

        HidCmd_t cmd;
        if (xQueueReceive(s_q, &cmd, wait) == pdPASS) {
            handle(&cmd);
            while (xQueueReceive(s_q, &cmd, 0) == pdPASS) handle(&cmd);   /* drain */
        }

        if ((s_raw_dx || s_raw_dy) && (xTaskGetTickCount() - s_last_flush) >= period) {
            flush_pointer();
            s_last_flush = xTaskGetTickCount();
        }
    }
}

/* -------------------------------------------------------------------- API -- */
static bool post_cmd(uint8_t type, uint16_t code) {
    HidCmd_t c = { type, code, 0, 0 };
    /* phím là sự kiện KHÔNG được mất: cho phép chờ ngắn */
    return s_q && xQueueSend(s_q, &c, pdMS_TO_TICKS(5)) == pdPASS;
}

bool Hid_KeyDown(uint16_t keycode) { return post_cmd(HID_CMD_KEY_DOWN, keycode); }
bool Hid_KeyUp(uint16_t keycode)   { return post_cmd(HID_CMD_KEY_UP, keycode); }
void Hid_ReleaseAll(void)          { post_cmd(HID_CMD_RELEASE_ALL, 0); }

bool Hid_PostPointer(int8_t dx, int8_t dy) {
    if (!s_q || uxQueueSpacesAvailable(s_q) <= HID_QUEUE_KEY_RESERVE) return false;
    HidCmd_t c = { HID_CMD_POINTER, 0, dx, dy };
    return xQueueSend(s_q, &c, 0) == pdPASS;
}

bool Hid_Init(void) {
    Keyboard.begin();
    Mouse.begin();
    s_q = xQueueCreate(HID_QUEUE_LEN, sizeof(HidCmd_t));
    if (!s_q) return false;
    return xTaskCreateAffinitySet(HidTask, "hid", STACK_HID, NULL,
                                  PRIO_HID, AFFINITY_HID, NULL) == pdPASS;
}
