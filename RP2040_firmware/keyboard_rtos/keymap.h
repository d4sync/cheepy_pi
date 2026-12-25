#ifndef KEYMAP_H
#define KEYMAP_H
/* ============================================================================
 *  keymap.h - Bản đồ phím (thay keyboard_MAT.h)
 *  Keycode < 0x100  : mã Arduino Keyboard (ASCII hoặc KEY_xxx)
 *  Keycode 0xE000.. : ACTION do firmware xử lý (không phải phím HID)
 *  KC_NO            : vị trí không có phím
 * ========================================================================== */
#include <Arduino.h>
#include <Keyboard.h>
#include "HW_def.h"

#define KC_A        (uint16_t)'a'
#define KC_B        (uint16_t)'b'
#define KC_C        (uint16_t)'c'
#define KC_D        (uint16_t)'d'
#define KC_E        (uint16_t)'e'
#define KC_F        (uint16_t)'f'
#define KC_G        (uint16_t)'g'
#define KC_H        (uint16_t)'h'
#define KC_I        (uint16_t)'i'
#define KC_J        (uint16_t)'j'
#define KC_K        (uint16_t)'k'
#define KC_L        (uint16_t)'l'
#define KC_M        (uint16_t)'m'
#define KC_N        (uint16_t)'n'
#define KC_O        (uint16_t)'o'
#define KC_P        (uint16_t)'p'
#define KC_Q        (uint16_t)'q'
#define KC_R        (uint16_t)'r'
#define KC_S        (uint16_t)'s'
#define KC_T        (uint16_t)'t'
#define KC_U        (uint16_t)'u'
#define KC_V        (uint16_t)'v'
#define KC_W        (uint16_t)'w'
#define KC_X        (uint16_t)'x'
#define KC_Y        (uint16_t)'y'
#define KC_Z        (uint16_t)'z'
#define KC_SPC      (uint16_t)' '
#define KC_ENT      (uint16_t)KEY_RETURN
#define KC_BSPC     (uint16_t)KEY_BACKSPACE
#define KC_TAB      (uint16_t)KEY_TAB
#define KC_CAPS     (uint16_t)KEY_CAPS_LOCK
#define KC_LCTRL    (uint16_t)KEY_LEFT_CTRL
#define KC_LSHFT    (uint16_t)KEY_LEFT_SHIFT
#define KC_LALT     (uint16_t)KEY_LEFT_ALT
#define KC_LGUI     (uint16_t)KEY_LEFT_GUI
#define KC_1        (uint16_t)'1'
#define KC_2        (uint16_t)'2'
#define KC_3        (uint16_t)'3'
#define KC_4        (uint16_t)'4'
#define KC_5        (uint16_t)'5'
#define KC_6        (uint16_t)'6'
#define KC_7        (uint16_t)'7'
#define KC_8        (uint16_t)'8'
#define KC_9        (uint16_t)'9'
#define KC_0        (uint16_t)'0'
#define KC_SLSH         (uint16_t)'/'
#define KC_COLN         (uint16_t)':'
#define KC_SCLN         (uint16_t)';'
#define KC_QUOT         (uint16_t)'\''
#define KC_DQUO         (uint16_t)'\"'
#define KC_QUES         (uint16_t)'?'
#define KC_EXLM         (uint16_t)'!'
#define KC_COMM         (uint16_t)','
#define KC_DOT          (uint16_t)'.'
#define KC_ASTR         (uint16_t)'*'
#define KC_HASH         (uint16_t)'#'
#define KC_ngoac1       (uint16_t)'('
#define KC_ngoac2       (uint16_t)')'
#define KC_gachduoi     (uint16_t)'_'
#define KC_gachngang    (uint16_t)'-'
#define KC_plus         (uint16_t)'+'
#define KC_at           (uint16_t)'@'

/* ---- ACTION keycodes ---- */
#define KC_NO       (uint16_t)0xFFFF
#define KC_LCLICK   (uint16_t)0xE001   /* chuột trái                                  */
#define KC_RCLICK   (uint16_t)0xE002   /* chuột phải                                  */
#define KC_SCROLL   (uint16_t)0xE003   /* giữ = trackpad chuyển sang cuộn             */
#define KC_FN       (uint16_t)0xE004   /* giữ + phím khác = lệnh hệ thống; bấm nhanh = tap */
#define KC_SYM      (uint16_t)0xE005   /* đảo lớp ký hiệu, KHÔNG gửi gì cho host      */
#define KC_SHSYM    (uint16_t)0xE006   /* đảo lớp ký hiệu + gửi Shift (hành vi cũ)    */
#define KC_IS_ACTION(c)  ((c) >= 0xE000 && (c) < 0xF000)

typedef enum { LAYER_BASE = 0, LAYER_SYM, LAYER_COUNT } KeyLayer_t;

/* [layer][row][col]  -  row/col là chỉ số trong rowPins[]/colPins[] */
static const uint16_t kKeymap[LAYER_COUNT][MATRIX_ROWS][MATRIX_COLS] = {
  { /* LAYER_BASE */
    { KC_LCLICK, KC_W,     KC_G,     KC_S,     KC_L,     KC_H,     KC_NO },
    { KC_NO,     KC_Q,     KC_R,     KC_E,     KC_O,     KC_U,     KC_NO },
    { KC_SCROLL, KC_FN,    KC_F,     KC_CAPS,  KC_K,     KC_J,     KC_NO },
    { KC_NO,     KC_SPC,   KC_C,     KC_Z,     KC_M,     KC_N,     KC_NO },
    { KC_LGUI,   KC_LCTRL, KC_T,     KC_D,     KC_I,     KC_Y,     KC_NO },
    { KC_RCLICK, KC_LALT,  KC_V,     KC_X,     KC_SHSYM, KC_B,     KC_NO },
    { KC_NO,     KC_A,     KC_NO,    KC_P,     KC_BSPC,  KC_ENT,   KC_NO }
  },
  { /* LAYER_SYM (số / ký hiệu) */
    { KC_LCLICK, KC_1,     KC_SLSH,    KC_4,   KC_DQUO,  KC_COLN,     KC_NO },
    { KC_NO,     KC_HASH,  KC_3,       KC_2,   KC_plus,  KC_gachduoi, KC_NO },
    { KC_SCROLL, KC_FN,    KC_6,       KC_CAPS,KC_QUOT,  KC_SCLN,     KC_NO },
    { KC_NO,     KC_SPC,   KC_9,       KC_7,   KC_DOT,   KC_COMM,     KC_NO },
    { KC_LGUI,   KC_LCTRL, KC_ngoac1,  KC_5,   KC_I,     KC_ngoac2,   KC_NO },
    { KC_RCLICK, KC_LALT,  KC_QUES,    KC_8,   KC_SHSYM, KC_EXLM,     KC_NO },
    { KC_NO,     KC_ASTR,  KC_NO,      KC_at,  KC_BSPC,  KC_ENT,      KC_NO }
  }
};

static inline uint16_t Keymap_Get(uint8_t layer, uint8_t row, uint8_t col) {
    if (layer >= LAYER_COUNT || row >= MATRIX_ROWS || col >= MATRIX_COLS) return KC_NO;
    return kKeymap[layer][row][col];
}

#endif /* KEYMAP_H */
