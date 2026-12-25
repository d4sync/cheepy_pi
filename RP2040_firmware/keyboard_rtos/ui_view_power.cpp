/* ============================================================================
 *  View cấu hình BQ25895. Danh sách lấy từ BQ_PARAMS[] -> thêm tham số chỉ cần
 *  thêm 1 dòng trong bq25895.cpp, không đụng tới UI.
 * ========================================================================== */
#include "ui_view.h"
#include <stdio.h>
#include <string.h>
#include "power_service.h"

#define ROW_H      10
#define ROWS_VIS   6
#define LIST_Y     14
#define SEL_BG     0x2945

static uint8_t       s_sel = 0, s_pending = 0;
static PowerStatus_t s_st;
static bool          s_have = false;
static uint32_t      s_last = 0;

static void draw_title(TFTDriver &d) {
    d.fillRect(0, 0, DISPLAY_WIDTH, LIST_Y - 1, BG_DARK);
    d.drawString(4, 2, "BQ25895", ACCENT_CYAN, BG_DARK, 1);
    d.drawString(60, 2, s_st.alive ? "      " : "OFFLINE", ACCENT_RED, BG_DARK, 1);
    d.drawString(110, 2, "W/S:SEL A/D:ADJ ENT:SET BSP:EXIT", TEXT_GRAY, BG_DARK, 1);
}

static void draw_list(TFTDriver &d) {
    uint8_t top = 0;
    if (s_sel > 2) top = s_sel - 2;
    if (top + ROWS_VIS > BQ_PARAM_COUNT) top = (BQ_PARAM_COUNT > ROWS_VIS) ? BQ_PARAM_COUNT - ROWS_VIS : 0;

    for (uint8_t i = 0; i < ROWS_VIS; i++) {
        const uint8_t idx = top + i;
        const int16_t y = LIST_Y + i * ROW_H;
        const bool sel = (idx == s_sel);
        const uint16_t bg = sel ? SEL_BG : CARD_BG;
        d.fillRect(2, y, DISPLAY_WIDTH - 4, ROW_H - 1, bg);
        if (idx >= BQ_PARAM_COUNT) continue;

        char cur[12], pend[12];
        const uint8_t cur_code = Bq_ParamGetCode(idx, s_st.regs);
        const uint8_t pen_code = sel ? s_pending : cur_code;
        Bq_ParamFormat(idx, cur_code, cur, sizeof cur);
        Bq_ParamFormat(idx, pen_code, pend, sizeof pend);

        d.drawString(6,  y + 1, sel ? ">" : " ", ACCENT_YELLOW, bg, 1);
        d.drawString(16, y + 1, BQ_PARAMS[idx].label, TEXT_WHITE, bg, 1);
        d.drawString(90, y + 1, cur, ACCENT_CYAN, bg, 1);
        if (sel) {
            const bool diff = (pen_code != cur_code);
            d.drawString(160, y + 1, "->", TEXT_GRAY, bg, 1);
            d.drawString(180, y + 1, pend, diff ? ACCENT_YELLOW : TEXT_GRAY, bg, 1);
            if (!diff) d.drawString(250, y + 1, "OK", ACCENT_GREEN, bg, 1);
        }
    }
}

static void redraw(TFTDriver &d) { draw_title(d); draw_list(d); }

static void v_enter(TFTDriver &d) {
    memset(&s_st, 0, sizeof(s_st));
    s_have = Power_GetStatus(&s_st);
    s_sel = 0; s_pending = 0;
    d.fillScreen(BG_DARK);
    redraw(d);
}

static void v_message(TFTDriver &d, const UiMsg_t *m) {
    if (m->type != UI_MSG_MENU) return;
    s_sel = m->a < BQ_PARAM_COUNT ? m->a : 0;
    s_pending = m->b;
    redraw(d);
}

static void v_tick(TFTDriver &d, uint32_t now, bool visible) {
    if (!visible || (now - s_last) < 200) return;
    s_last = now;
    PowerStatus_t st;
    if (!Power_GetStatus(&st)) return;
    if (!s_have || memcmp(st.regs, s_st.regs, sizeof st.regs) != 0 || st.alive != s_st.alive) {
        s_st = st; s_have = true;
        redraw(d);
    }
}

const UiView_t g_view_power = { v_enter, v_message, v_tick };
