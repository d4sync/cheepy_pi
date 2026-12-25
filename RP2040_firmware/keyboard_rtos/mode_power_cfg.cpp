/* ============================================================================
 *  mode_power_cfg - KHÔNG gửi HID. Phím điều khiển menu cấu hình BQ25895:
 *    W/S chọn mục · A/D giảm/tăng (giữ để lặp) · ENTER áp dụng · BACKSPACE thoát
 *  Phím được nhận theo LAYER_BASE (vị trí vật lý), không phụ thuộc lớp ký hiệu.
 * ========================================================================== */
#include "app_mode.h"
#include "keymap.h"
#include "power_service.h"
#include "ui_service.h"

static uint8_t s_sel = 0;
static uint8_t s_pending = 0;

static void post_menu(void) {
    UiMsg_t m = { UI_MSG_MENU, s_sel, s_pending, 0 };
    Ui_Post(&m);
}

static void load_pending(void) {
    PowerStatus_t st;
    s_pending = Power_GetStatus(&st) ? Bq_ParamGetCode(s_sel, st.regs) : 0;
}

static void on_enter(void) { s_sel = 0; load_pending(); post_menu(); }

static void adjust(int delta) {
    const BqParam_t *p = &BQ_PARAMS[s_sel];
    int v = (int)s_pending + delta;
    if (v < p->code_min) v = p->code_min;
    if (v > p->code_max) v = p->code_max;
    s_pending = (uint8_t)v;
}

static void on_key(const KeyEvent_t *e) {
    if (e->event == KEY_EVENT_RELEASED) return;
    const bool repeat = (e->event != KEY_EVENT_PRESSED);
    const uint16_t code = Keymap_Get(LAYER_BASE, e->row, e->col);

    switch (code) {
    case KC_W: s_sel = (s_sel == 0) ? BQ_PARAM_COUNT - 1 : s_sel - 1; load_pending(); break;
    case KC_S: s_sel = (s_sel + 1) % BQ_PARAM_COUNT;                  load_pending(); break;
    case KC_A: adjust(-1); break;
    case KC_D: adjust(+1); break;
    case KC_ENT:
        if (!repeat) { PowerCmd_t c = { PWR_CMD_WRITE_PARAM, s_sel, s_pending }; Power_Post(&c); }
        break;
    case KC_BSPC:
        if (!repeat) App_SetMode(MODE_DASHBOARD);
        return;
    default:
        return;
    }
    post_menu();
}

const AppMode_t g_mode_power_cfg = { "power_cfg", on_enter, NULL, on_key, NULL };
