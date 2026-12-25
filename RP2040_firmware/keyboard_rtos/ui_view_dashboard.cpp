#include "ui_view.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include "app_config.h"
#include "power_service.h"

/* Animation tuỳ chọn: chỉ bật khi tồn tại image_data.h trong sketch */
#if defined(__has_include)
#  if __has_include("image_data.h")
#    include "image_data.h"
#    define UI_HAS_ANIM 1
#  endif
#endif

/* ---- cache để chỉ vẽ lại khi giá trị đổi (hết nhấp nháy, giảm tải SPI) ---- */
enum { F_VBAT, F_VBUS, F_VSYS, F_ICHG, F_NTC, F_ILIM, F_ALIVE, F_STAT, F_SRC, F_FAULT, F_COUNT };
typedef struct { char text[12]; uint16_t color; } Field_t;
static Field_t s_f[F_COUNT];

static uint8_t  s_page = 1;
static uint32_t s_last_data = 0, s_last_anim = 0;
static bool     s_force = true;
#ifdef UI_HAS_ANIM
static uint8_t  s_frame = 0;
#endif

static void field(TFTDriver &d, uint8_t id, int x, int y, const char *txt, uint16_t col) {
    Field_t &f = s_f[id];
    if (f.text[0] && f.color == col && strncmp(f.text, txt, sizeof(f.text) - 1) == 0) return;
    d.drawString(x, y, txt, col, CARD_BG, 1);
    strncpy(f.text, txt, sizeof(f.text) - 1);
    f.text[sizeof(f.text) - 1] = 0;
    f.color = col;
}

static void fmt_v(char *b, size_t n, uint16_t mv) {
    uint32_t cs = ((uint32_t)mv + 5) / 10;
    snprintf(b, n, "%lu.%02luV  ", (unsigned long)(cs / 100), (unsigned long)(cs % 100));
}

static const char *fault_text(uint8_t f) {
    if (f == 0)     return "OK      ";
    if (f & 0x80)   return "WD TMR  ";
    if (f & 0x40)   return "BST FLT ";
    if (f & 0x08)   return "BAT OVP ";
    uint8_t chg = (f >> 4) & 0x03;
    if (chg == 1)   return "VBUS Err";
    if (chg == 2)   return "IC HOT! ";
    if (chg == 3)   return "TMR EXP ";
    switch (f & 0x07) {
    case 1: return "BAT COLD";
    case 2: return "BAT HOT ";
    case 3: return "BST COLD";
    case 4: return "BST HOT ";
    case 5: return "BAT WARM";
    case 6: return "BAT COOL";
    }
    return "UNKNOWN ";
}

/* ------------------------------------------------------------ layouts ---- */
static void layout1(TFTDriver &d) {
    d.fillScreen(BG_DARK);
    d.fillRect(4, 6, 79, 64, CARD_BG);
    d.fillRect(87, 6, 93, 64, CARD_BG);
    d.drawString(93, 10, "POWER VOLT", TEXT_GRAY, CARD_BG, 1);
    d.drawString(93, 24, "VBAT: ", TEXT_GRAY, CARD_BG, 1);
    d.drawString(93, 38, "VBUS: ", TEXT_GRAY, CARD_BG, 1);
    d.drawString(93, 52, "VSYS: ", TEXT_GRAY, CARD_BG, 1);
    d.fillRect(184, 6, 96, 64, CARD_BG);
    d.drawString(190, 25, "ICHG:", TEXT_GRAY, CARD_BG, 1);
    d.drawString(190, 38, "NTC :", TEXT_GRAY, CARD_BG, 1);
    d.drawString(190, 52, "ILIM:", TEXT_GRAY, CARD_BG, 1);
    d.drawString(190, 10, "BQ25895:", TEXT_GRAY, CARD_BG, 1);
}

static void layout2(TFTDriver &d) {
    d.fillScreen(BG_DARK);
    d.fillRect(4, 4, 88, 68, CARD_BG);
    d.drawString(8, 8,  "VOLTAGE", TEXT_GRAY, CARD_BG, 1);
    d.drawString(8, 22, "VBAT:", TEXT_GRAY, CARD_BG, 1);
    d.drawString(8, 35, "VBUS:", TEXT_GRAY, CARD_BG, 1);
    d.drawString(8, 48, "VSYS:", TEXT_GRAY, CARD_BG, 1);
    d.fillRect(96, 4, 92, 68, CARD_BG);
    d.drawString(100, 8,  "CURRENT/NTC", TEXT_GRAY, CARD_BG, 1);
    d.drawString(100, 22, "ICHG:", TEXT_GRAY, CARD_BG, 1);
    d.drawString(100, 35, "ILIM:", TEXT_GRAY, CARD_BG, 1);
    d.drawString(100, 48, "NTC :", TEXT_GRAY, CARD_BG, 1);
    d.fillRect(192, 4, 88, 68, CARD_BG);
    d.drawString(196, 8,  "DIAGNOSTIC", TEXT_GRAY, CARD_BG, 1);
    d.drawString(196, 22, "STAT:", TEXT_GRAY, CARD_BG, 1);
    d.drawString(196, 35, "VBUS:", TEXT_GRAY, CARD_BG, 1);
    d.drawString(196, 48, "FLT :", TEXT_GRAY, CARD_BG, 1);
}

static void draw_layout(TFTDriver &d) {
    if (s_page == 1) layout1(d); else layout2(d);
    memset(s_f, 0, sizeof(s_f));
    s_force = true;
}

/* -------------------------------------------------------------- data ----- */
static void update_data(TFTDriver &d) {
    PowerStatus_t st;
    memset(&st, 0, sizeof(st));
    Power_GetStatus(&st);
    char b[12];

    if (s_page == 1) {
        fmt_v(b, sizeof b, st.vbat_mv); field(d, F_VBAT, 122, 24, b, ACCENT_CYAN);
        fmt_v(b, sizeof b, st.vbus_mv); field(d, F_VBUS, 122, 38, b, TEXT_WHITE);
        fmt_v(b, sizeof b, st.vsys_mv); field(d, F_VSYS, 122, 52, b, TEXT_WHITE);
        snprintf(b, sizeof b, "%umA   ", st.ichg_ma);      field(d, F_ICHG, 225, 25, b, ACCENT_CYAN);
        snprintf(b, sizeof b, "%u%%   ", st.ntc_x10 / 10); field(d, F_NTC, 225, 38, b, ACCENT_GREEN);
        snprintf(b, sizeof b, "%umA   ", st.iinlim_ma);    field(d, F_ILIM, 225, 52, b, ACCENT_CYAN);
        field(d, F_ALIVE, 240, 10, st.alive ? "Alive  " : "Dead   ", st.alive ? ACCENT_GREEN : ACCENT_RED);
        return;
    }

    fmt_v(b, sizeof b, st.vbat_mv); field(d, F_VBAT, 44, 22, b, ACCENT_CYAN);
    fmt_v(b, sizeof b, st.vbus_mv); field(d, F_VBUS, 44, 35, b, TEXT_WHITE);
    fmt_v(b, sizeof b, st.vsys_mv); field(d, F_VSYS, 44, 48, b, TEXT_WHITE);
    snprintf(b, sizeof b, "%umA   ", st.ichg_ma);
    field(d, F_ICHG, 136, 22, b, ACCENT_CYAN);
    if (st.iinlim_ma >= 3250) field(d, F_ILIM, 136, 35, "MAX    ", ACCENT_CYAN);
    else { snprintf(b, sizeof b, "%umA   ", st.iinlim_ma); field(d, F_ILIM, 136, 35, b, ACCENT_CYAN); }
    snprintf(b, sizeof b, "%u%%   ", st.ntc_x10 / 10);
    field(d, F_NTC, 136, 48, b, ACCENT_GREEN);

    if (!st.alive) {
        field(d, F_STAT, 232, 22, "OFFLine", ACCENT_RED);
    } else {
        switch (st.chg_stat) {
        case 0:  field(d, F_STAT, 232, 22, "DISCHG ", TEXT_GRAY);      break;
        case 1:  field(d, F_STAT, 232, 22, "PRE-C  ", ACCENT_YELLOW);  break;
        case 2:  field(d, F_STAT, 232, 22, "FAST   ", ACCENT_CYAN);    break;
        default: field(d, F_STAT, 232, 22, "FULL   ", ACCENT_GREEN);   break;
        }
    }
    switch (st.vbus_stat) {
    case 0:  field(d, F_SRC, 232, 35, "NO IN  ", TEXT_GRAY);     break;
    case 1:  field(d, F_SRC, 232, 35, "USB PC ", TEXT_WHITE);    break;
    case 2:  field(d, F_SRC, 232, 35, "USB CDP", TEXT_WHITE);    break;
    case 3:  field(d, F_SRC, 232, 35, "ADAPT  ", ACCENT_CYAN);   break;
    case 7:  field(d, F_SRC, 232, 35, "OTG OUT", ACCENT_YELLOW); break;
    default: field(d, F_SRC, 232, 35, "UNKNOWN", TEXT_GRAY);     break;
    }
    uint16_t col = ACCENT_GREEN;
    if (st.fault) {
        uint8_t ntc = st.fault & 0x07;
        col = ((st.fault & 0xF8) == 0 && (ntc == 5 || ntc == 6)) ? ACCENT_YELLOW : ACCENT_RED;
    }
    field(d, F_FAULT, 232, 48, fault_text(st.fault), col);
}

/* ------------------------------------------------------------ interface -- */
static void v_enter(TFTDriver &d) { draw_layout(d); }

static void v_message(TFTDriver &d, const UiMsg_t *m) {
    if (m->type == UI_MSG_PAGE_NEXT) {
        s_page = (s_page >= DASH_PAGE_COUNT) ? 1 : s_page + 1;
        draw_layout(d);
    }
}

static void v_tick(TFTDriver &d, uint32_t now, bool visible) {
    if (!visible) return;                       /* đèn nền tắt: không tốn CPU/SPI */

    if (s_force || (now - s_last_data) >= DASH_REFRESH_MS) {
        s_last_data = now;
        s_force = false;
        update_data(d);
    }
#ifdef UI_HAS_ANIM
    if (s_page == 1 && TOTAL_IMAGES > 0 && (now - s_last_anim) >= DASH_ANIM_FRAME_MS) {
        s_last_anim = now;
        const uint16_t *img = (const uint16_t *)pgm_read_ptr(&(all_images[s_frame]));
        d.pushImage(8, 6, IMAGE_WIDTH, IMAGE_HEIGHT, img);
        s_frame = (s_frame + 1) % TOTAL_IMAGES;
    }
#else
    (void)s_last_anim;
#endif
}

const UiView_t g_view_dashboard = { v_enter, v_message, v_tick };
