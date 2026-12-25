/* ============================================================================
 *  Bàn phím ảo. Layout là DỮ LIỆU (bảng bên dưới) - sửa bảng để khớp phím thật.
 *  View tìm ô theo keycode nên không phụ thuộc vị trí ma trận.
 * ========================================================================== */
#include "ui_view.h"
#include <string.h>
#include "keymap.h"

typedef struct { const char *label; uint16_t code; uint8_t units; } VKey_t;
typedef struct { const VKey_t *keys; uint8_t count; } VRow_t;

#define N(a) (uint8_t)(sizeof(a) / sizeof((a)[0]))

static const VKey_t L0[] = {{"Q",'q',1},{"W",'w',1},{"E",'e',1},{"R",'r',1},{"T",'t',1},{"Y",'y',1},{"U",'u',1},{"I",'i',1},{"O",'o',1},{"P",'p',1}};
static const VKey_t L1[] = {{"A",'a',1},{"S",'s',1},{"D",'d',1},{"F",'f',1},{"G",'g',1},{"H",'h',1},{"J",'j',1},{"K",'k',1},{"L",'l',1}};
static const VKey_t L2[] = {{"Z",'z',1},{"X",'x',1},{"C",'c',1},{"V",'v',1},{"B",'b',1},{"N",'n',1},{"M",'m',1},{"BS",KC_BSPC,2}};
static const VKey_t L3[] = {{"SH",KC_LSHFT,1},{"CT",KC_LCTRL,1},{"AL",KC_LALT,1},{"GU",KC_LGUI,1},{"SPACE",KC_SPC,4},{"ENT",KC_ENT,2}};

static const VKey_t S0[] = {{"1",'1',1},{"2",'2',1},{"3",'3',1},{"4",'4',1},{"5",'5',1},{"6",'6',1},{"7",'7',1},{"8",'8',1},{"9",'9',1},{"0",'0',1}};
static const VKey_t S1[] = {{"#",'#',1},{"/",'/',1},{"(",'(',1},{")",')',1},{"\"",'"',1},{"'",'\'',1},{":",':',1},{";",';',1},{"_",'_',1},{"+",'+',1}};
static const VKey_t S2[] = {{"?",'?',1},{"!",'!',1},{".",'.',1},{",",',',1},{"*",'*',1},{"@",'@',1},{"BS",KC_BSPC,2}};

static const VRow_t kBase[4] = { {L0,N(L0)}, {L1,N(L1)}, {L2,N(L2)}, {L3,N(L3)} };
static const VRow_t kSym[4]  = { {S0,N(S0)}, {S1,N(S1)}, {S2,N(S2)}, {L3,N(L3)} };

#define UNIT_W   27
#define CELL_H   15
#define PITCH_Y  18
#define TOP_Y    2

#define COL_BG        BG_DARK
#define COL_KEY       CARD_BG
#define COL_KEY_DOWN  ACCENT_CYAN

static uint8_t  s_layer = 0;
static uint16_t s_down[8];
static uint8_t  s_ndown = 0;

static bool is_down(uint16_t code) {
    for (uint8_t i = 0; i < s_ndown; i++) if (s_down[i] == code) return true;
    return false;
}

static void set_down(uint16_t code, bool down) {
    for (uint8_t i = 0; i < s_ndown; i++) {
        if (s_down[i] == code) {
            if (!down) s_down[i] = s_down[--s_ndown];
            return;
        }
    }
    if (down && s_ndown < sizeof(s_down) / sizeof(s_down[0])) s_down[s_ndown++] = code;
}

/* Vẽ toàn bộ bàn phím, hoặc chỉ ô có keycode == only (0xFFFF = tất cả) */
static void draw_board(TFTDriver &d, uint16_t only) {
    const VRow_t *rows = s_layer ? kSym : kBase;
    for (uint8_t r = 0; r < 4; r++) {
        uint16_t total = 0;
        for (uint8_t i = 0; i < rows[r].count; i++) total += rows[r].keys[i].units;
        int16_t x = (DISPLAY_WIDTH - total * UNIT_W) / 2;
        const int16_t y = TOP_Y + r * PITCH_Y;

        for (uint8_t i = 0; i < rows[r].count; i++) {
            const VKey_t &k = rows[r].keys[i];
            const int16_t w = k.units * UNIT_W - 2;
            if (only == 0xFFFF || only == k.code) {
                const bool dn = is_down(k.code);
                d.fillRect(x, y, w, CELL_H, dn ? COL_KEY_DOWN : COL_KEY);
                const int16_t tw = (int16_t)strlen(k.label) * 6 - 1;
                d.drawString(x + (w - tw) / 2, y + 4, k.label,
                             dn ? BG_DARK : TEXT_WHITE, dn ? COL_KEY_DOWN : COL_KEY, 1);
            }
            x += k.units * UNIT_W;
        }
    }
}

static void v_enter(TFTDriver &d) {
    s_layer = 0;
    s_ndown = 0;
    d.fillScreen(COL_BG);
    draw_board(d, 0xFFFF);
}

static void v_message(TFTDriver &d, const UiMsg_t *m) {
    if (m->type == UI_MSG_KEY) {
        set_down(m->code, m->a != 0);
        draw_board(d, m->code);
    } else if (m->type == UI_MSG_LAYER) {
        s_layer = m->a ? 1 : 0;
        d.fillScreen(COL_BG);
        draw_board(d, 0xFFFF);          /* ô đang giữ (vd Shift) vẫn sáng nhờ s_down */
    }
}

static void v_tick(TFTDriver &d, uint32_t now, bool visible) {
    (void)d; (void)now; (void)visible;  /* vẽ hoàn toàn theo sự kiện */
}

const UiView_t g_view_vkbd = { v_enter, v_message, v_tick };
