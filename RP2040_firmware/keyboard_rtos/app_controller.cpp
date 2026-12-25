#include "app_controller.h"
#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include "app_config.h"
#include "app_mode.h"
#include "keymap.h"
#include "ui_service.h"
#include "backlight.h"

/* ------------------------------------------------------------------ modes -- */
static const AppMode_t *const kModes[MODE_COUNT] = {
    &g_mode_dashboard,      /* MODE_DASHBOARD */
    &g_mode_vkbd,           /* MODE_VKBD      */
    &g_mode_power_cfg,      /* MODE_POWER_CFG */
};

static QueueHandle_t   s_keyq = NULL;
static const AppMode_t *s_mode = NULL;
static AppModeId_t     s_mode_id = MODE_COUNT;

void App_SetMode(AppModeId_t id) {
    if (id >= MODE_COUNT || id == s_mode_id) return;
    if (s_mode && s_mode->on_exit) s_mode->on_exit();

    s_mode_id = id;
    s_mode    = kModes[id];
    UiMsg_t m = { UI_MSG_MODE, (uint8_t)id, 0, 0 };
    Ui_Post(&m);                                   /* UI đổi view trước khi mode gửi dữ liệu */
    if (s_mode->on_enter) s_mode->on_enter();
    LOGI("mode -> %s", s_mode->name);
}

AppModeId_t App_GetMode(void) { return s_mode_id; }

/* ------------------------------------------------- FN + phím = lệnh hệ thống */
typedef struct { uint16_t key; void (*fn)(void); } Chord_t;

static void chord_dash(void)  { App_SetMode(MODE_DASHBOARD); }
static void chord_vkbd(void)  { App_SetMode(MODE_VKBD); }
static void chord_power(void) { App_SetMode(MODE_POWER_CFG); }
static void chord_bl(void)    { Backlight_Toggle(); }

static const Chord_t kChords[] = {
    { KC_D, chord_dash  },     /* FN + D : Dashboard          */
    { KC_V, chord_vkbd  },     /* FN + V : Bàn phím ảo        */
    { KC_P, chord_power },     /* FN + P : Cấu hình BQ25895   */
    { KC_B, chord_bl    },     /* FN + B : Bật/tắt đèn nền    */
};

static void run_chord(uint16_t base_code) {
    for (size_t i = 0; i < sizeof(kChords) / sizeof(kChords[0]); i++) {
        if (kChords[i].key == base_code) { kChords[i].fn(); return; }
    }
}

/* ------------------------------------------------------------ key pipeline -- */
static bool s_fn_down = false, s_fn_used = false;
static bool s_swallow[MATRIX_ROWS][MATRIX_COLS];   /* phím đã bị chord "nuốt": nhả cũng bỏ qua */

static void handle_key(const KeyEvent_t *e) {
    if (e->row >= MATRIX_ROWS || e->col >= MATRIX_COLS) return;
    Backlight_Activity();                           /* mọi phím đều đánh thức màn hình */

    const uint16_t base = Keymap_Get(LAYER_BASE, e->row, e->col);   /* nhận diện theo vị trí vật lý */
    bool *swallowed = &s_swallow[e->row][e->col];

    if (base == KC_FN) {
        if (e->event == KEY_EVENT_PRESSED) {
            s_fn_down = true; s_fn_used = false;
        } else if (e->event == KEY_EVENT_RELEASED) {
            s_fn_down = false;
            if (!s_fn_used && s_mode->on_fn_tap) s_mode->on_fn_tap();
        }
        return;
    }

    if (s_fn_down && e->event == KEY_EVENT_PRESSED) {
        s_fn_used = true;
        *swallowed = true;
        run_chord(base);
        return;
    }
    if (*swallowed) {
        if (e->event == KEY_EVENT_RELEASED) *swallowed = false;
        return;
    }
    s_mode->on_key(e);
}

static void ControllerTask(void *arg) {
    (void)arg;
    App_SetMode(MODE_DASHBOARD);
    KeyEvent_t e;
    for (;;) {
        if (xQueueReceive(s_keyq, &e, portMAX_DELAY) == pdPASS) handle_key(&e);
    }
}

bool App_Init(void) {
    s_keyq = xQueueCreate(KEY_QUEUE_LEN, sizeof(KeyEvent_t));
    if (!s_keyq) return false;
    if (xTaskCreateAffinitySet(ControllerTask, "controller", STACK_CONTROLLER, NULL,
                               PRIO_CONTROLLER, AFFINITY_CONTROLLER, NULL) != pdPASS) return false;
    return Keypad_Start(s_keyq);
}
