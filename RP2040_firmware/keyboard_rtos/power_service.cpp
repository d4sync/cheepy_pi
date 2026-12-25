#include "power_service.h"
#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <string.h>
#include "app_config.h"

static QueueHandle_t s_cmdq    = NULL;
static QueueHandle_t s_mailbox = NULL;     /* length 1, xQueueOverwrite / xQueuePeek */
static PowerStatus_t s_st;
static bool          s_alive = false;

static void decode(const uint8_t *r, PowerStatus_t *st) {
    st->iinlim_ma = (uint16_t)(100 + (r[0x00] & 0x3F) * 50);
    st->vbat_mv   = (uint16_t)(2304 + (r[0x0E] & 0x7F) * 20);
    st->vsys_mv   = (uint16_t)(2304 + (r[0x0F] & 0x7F) * 20);
    st->ntc_x10   = (uint16_t)(210 + (r[0x10] & 0x7F) * 465 / 100);
    st->vbus_mv   = (r[0x11] & 0x7F) ? (uint16_t)(2600 + (r[0x11] & 0x7F) * 100) : 0;
    st->ichg_ma   = (uint16_t)((r[0x12] & 0x7F) * 50);
    st->vbus_stat = (r[0x0B] >> 5) & 0x07;
    st->chg_stat  = (r[0x0B] >> 3) & 0x03;
    st->fault     = r[0x0C];

    int32_t pct = ((int32_t)st->vbat_mv - 3300) * 100 / (4200 - 3300);
    st->bat_pct = (uint8_t)(pct < 0 ? 0 : (pct > 100 ? 100 : pct));
    memcpy(st->regs, r, BQ_REG_COUNT);
}

static void refresh(void) {
    uint8_t regs[BQ_REG_COUNT];
    bool ok = Bq_ReadAll(regs);

    if (ok) {
        if (!s_alive) Bq_EnableAdc();         /* chip vừa sống lại (hoặc watchdog reset) -> cấu hình lại ADC */
        Bq_FeedWatchdog();
        decode(regs, &s_st);
    }
    s_alive = ok;
    s_st.alive = ok;
    xQueueOverwrite(s_mailbox, &s_st);
}

static void handle_cmd(const PowerCmd_t *c) {
    if (c->type == PWR_CMD_WRITE_PARAM && c->param < BQ_PARAM_COUNT) {
        const BqParam_t *p = &BQ_PARAMS[c->param];
        uint8_t code = c->code;
        if (code < p->code_min) code = p->code_min;
        if (code > p->code_max) code = p->code_max;
        const bool ok = Bq_Update(p->reg, Bq_ParamMask(c->param), (uint8_t)(code << p->shift));
        LOGI("bq write %s=%u -> %s", p->label, code, ok ? "ok" : "FAIL");
        (void)ok;
    }
}

static void PowerTask(void *arg) {
    (void)arg;
    s_alive = Bq_Begin();
    refresh();

    TickType_t next = xTaskGetTickCount() + pdMS_TO_TICKS(POWER_POLL_MS);
    for (;;) {
        TickType_t now  = xTaskGetTickCount();
        TickType_t wait = ((int32_t)(next - now) > 0) ? (next - now) : 0;

        PowerCmd_t cmd;
        if (xQueueReceive(s_cmdq, &cmd, wait) == pdPASS) {
            handle_cmd(&cmd);
            refresh();                      /* hiển thị kết quả ngay, không chờ chu kỳ sau */
            continue;
        }
        refresh();
        next = xTaskGetTickCount() + pdMS_TO_TICKS(POWER_POLL_MS);
    }
}

bool Power_GetStatus(PowerStatus_t *out) {
    return s_mailbox && xQueuePeek(s_mailbox, out, 0) == pdPASS;
}

bool Power_Post(const PowerCmd_t *cmd) {
    return s_cmdq && xQueueSend(s_cmdq, cmd, 0) == pdPASS;
}

bool Power_Init(void) {
    s_cmdq    = xQueueCreate(POWER_QUEUE_LEN, sizeof(PowerCmd_t));
    s_mailbox = xQueueCreate(1, sizeof(PowerStatus_t));
    if (!s_cmdq || !s_mailbox) return false;
    memset(&s_st, 0, sizeof(s_st));
    return xTaskCreateAffinitySet(PowerTask, "power", STACK_POWER, NULL,
                                  PRIO_POWER, AFFINITY_POWER, NULL) == pdPASS;
}
