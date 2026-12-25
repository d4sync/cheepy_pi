#include "ui_service.h"
#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include "app_config.h"
#include "app_types.h"
#include "ui_view.h"
#include "backlight.h"

static QueueHandle_t s_q = NULL;
static TFTDriver     s_tft;

static const UiView_t *const kViews[MODE_COUNT] = {
    &g_view_dashboard,      /* MODE_DASHBOARD */
    &g_view_vkbd,           /* MODE_VKBD      */
    &g_view_power,          /* MODE_POWER_CFG */
};
static const UiView_t *s_view = NULL;

static void set_view(uint8_t mode) {
    if (mode >= MODE_COUNT) return;
    s_view = kViews[mode];
    s_view->enter(s_tft);
}

static void UiTask(void *arg) {
    (void)arg;
    s_tft.init();                       /* phần cứng màn hình khởi tạo ngay trong task sở hữu nó */
    set_view(MODE_DASHBOARD);

    for (;;) {
        UiMsg_t m;
        TickType_t wait = pdMS_TO_TICKS(UI_TICK_MS);
        while (xQueueReceive(s_q, &m, wait) == pdPASS) {   /* xả hết hàng đợi rồi mới tick */
            wait = 0;
            if (m.type == UI_MSG_MODE) set_view(m.a);
            else                       s_view->message(s_tft, &m);
        }
        s_view->tick(s_tft, millis(), Backlight_IsOn());
    }
}

bool Ui_Post(const UiMsg_t *msg) {
    return s_q && xQueueSend(s_q, msg, 0) == pdPASS;
}

bool Ui_Init(void) {
    s_q = xQueueCreate(UI_QUEUE_LEN, sizeof(UiMsg_t));
    if (!s_q) return false;
    return xTaskCreateAffinitySet(UiTask, "ui", STACK_UI, NULL,
                                  PRIO_UI, AFFINITY_UI, NULL) == pdPASS;
}
