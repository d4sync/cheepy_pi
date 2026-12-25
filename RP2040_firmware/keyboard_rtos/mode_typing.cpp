/* ============================================================================
 *  mode_typing - 2 mode gõ HID: DASHBOARD (không echo) và VKBD (echo lên màn).
 *  Điểm quan trọng: lưu keycode TẠI THỜI ĐIỂM NHẤN để nhả đúng phím đó, kể cả
 *  khi lớp phím đã đổi giữa chừng (code cũ tra theo lớp hiện tại -> kẹt phím).
 * ========================================================================== */
#include "app_mode.h"
#include "keymap.h"
#include "hid_service.h"
#include "ui_service.h"

static uint16_t   s_down[MATRIX_ROWS][MATRIX_COLS];
static KeyLayer_t s_layer = LAYER_BASE;
static bool       s_echo  = false;

static void post_layer(void) {
    if (!s_echo) return;
    UiMsg_t m = { UI_MSG_LAYER, (uint8_t)s_layer, 0, 0 };
    Ui_Post(&m);
}

static void post_key(uint16_t code, bool pressed) {
    if (!s_echo || code == KC_SYM) return;
    if (code == KC_SHSYM) code = KC_LSHFT;           /* UI hiển thị như Shift */
    UiMsg_t m = { UI_MSG_KEY, (uint8_t)pressed, 0, code };
    Ui_Post(&m);
}

static void enter(bool echo) {
    for (uint8_t r = 0; r < MATRIX_ROWS; r++)
        for (uint8_t c = 0; c < MATRIX_COLS; c++) s_down[r][c] = KC_NO;
    s_layer = LAYER_BASE;
    s_echo  = echo;
    post_layer();
}

static void on_exit_typing(void) { Hid_ReleaseAll(); }     /* không để kẹt phím khi rời mode */

static void on_key(const KeyEvent_t *e) {
    uint16_t code;
    switch (e->event) {
    case KEY_EVENT_PRESSED:
        code = Keymap_Get(s_layer, e->row, e->col);
        s_down[e->row][e->col] = code;
        if (code == KC_NO) return;
        if (code == KC_SYM || code == KC_SHSYM) {
            s_layer = (s_layer == LAYER_BASE) ? LAYER_SYM : LAYER_BASE;
            post_key(code, true);
            post_layer();
            if (code == KC_SYM) return;
            code = KC_LSHFT;
        } else {
            post_key(code, true);
        }
        Hid_KeyDown(code);
        break;

    case KEY_EVENT_RELEASED:
        code = s_down[e->row][e->col];
        s_down[e->row][e->col] = KC_NO;
        if (code == KC_NO) return;
        post_key(code, false);
        if (code == KC_SYM) return;
        if (code == KC_SHSYM) code = KC_LSHFT;
        Hid_KeyUp(code);
        break;

    default:            /* HOLD / HOLD_REPEAT: host tự lo auto-repeat */
        break;
    }
}

/* ---- Dashboard ---- */
static void dash_enter(void) { enter(false); }
static void dash_fn_tap(void) {
    UiMsg_t m = { UI_MSG_PAGE_NEXT, 0, 0, 0 };
    Ui_Post(&m);
}
const AppMode_t g_mode_dashboard = { "dashboard", dash_enter, on_exit_typing, on_key, dash_fn_tap };

/* ---- Virtual keyboard ---- */
static void vkbd_enter(void) { enter(true); }
const AppMode_t g_mode_vkbd = { "vkbd", vkbd_enter, on_exit_typing, on_key, NULL };
