#include "backlight.h"
#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include "app_config.h"
#include "HW_def.h"

#define BL_EVT_ACTIVITY   (1u << 0)
#define BL_EVT_TOGGLE     (1u << 1)

static TaskHandle_t  s_task = NULL;
static volatile bool s_on   = true;

static void set_level(int lvl) { analogWrite(PIN_BACKLIGHT, lvl); }

static void fade_to(int from, int to, uint32_t ms) {
    const int steps = 10;
    for (int i = 1; i <= steps; i++) {
        set_level(from + (to - from) * i / steps);
        vTaskDelay(pdMS_TO_TICKS(ms / steps));
    }
}

static void BacklightTask(void *arg) {
    (void)arg;
    TickType_t last_activity = xTaskGetTickCount();
    const TickType_t timeout = pdMS_TO_TICKS(BACKLIGHT_TIMEOUT_MS);

    for (;;) {
        TickType_t wait = portMAX_DELAY;
        if (s_on) {
            TickType_t elapsed = xTaskGetTickCount() - last_activity;
            wait = (elapsed >= timeout) ? 0 : (timeout - elapsed);
        }

        uint32_t bits = 0;
        xTaskNotifyWait(0, 0xFFFFFFFFu, &bits, wait);

        if (bits & BL_EVT_TOGGLE) {
            if (s_on) { s_on = false; fade_to(BACKLIGHT_LEVEL, 0, BACKLIGHT_FADE_MS); }
            else      { s_on = true;  set_level(BACKLIGHT_LEVEL); last_activity = xTaskGetTickCount(); }
        } else if (bits & BL_EVT_ACTIVITY) {
            last_activity = xTaskGetTickCount();
            if (!s_on) { s_on = true; set_level(BACKLIGHT_LEVEL); }   /* bật lại tức thì */
        } else if (s_on && (xTaskGetTickCount() - last_activity) >= timeout) {
            s_on = false;
            fade_to(BACKLIGHT_LEVEL, 0, BACKLIGHT_FADE_MS);
        }
    }
}

bool Backlight_Init(void) {
    pinMode(PIN_BACKLIGHT, OUTPUT);
    set_level(BACKLIGHT_LEVEL);
    s_on = true;
    return xTaskCreateAffinitySet(BacklightTask, "backlight", STACK_BACKLIGHT, NULL,
                                  PRIO_BACKLIGHT, AFFINITY_BACKLIGHT, &s_task) == pdPASS;
}

void Backlight_Activity(void) { if (s_task) xTaskNotify(s_task, BL_EVT_ACTIVITY, eSetBits); }
void Backlight_Toggle(void)   { if (s_task) xTaskNotify(s_task, BL_EVT_TOGGLE,   eSetBits); }
bool Backlight_IsOn(void)     { return s_on; }
