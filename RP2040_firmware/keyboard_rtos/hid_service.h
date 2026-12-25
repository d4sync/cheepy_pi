#ifndef HID_SERVICE_H
#define HID_SERVICE_H
/* ============================================================================
 *  hid_service - DUY NHẤT task được chạm vào Keyboard/Mouse (USB HID).
 *  Mọi nơi khác chỉ gọi các hàm dưới (thread-safe, không block lâu).
 *  Nhận KC_xxx: ASCII/KEY_xxx -> Keyboard; KC_LCLICK/KC_RCLICK -> chuột;
 *  KC_SCROLL -> bật chế độ cuộn cho trackpad.
 * ========================================================================== */
#include <stdint.h>
#include <stdbool.h>

bool Hid_Init(void);                              /* Keyboard.begin(), Mouse.begin(), tạo task */
bool Hid_KeyDown(uint16_t keycode);
bool Hid_KeyUp(uint16_t keycode);
void Hid_ReleaseAll(void);                        /* nhả mọi phím + nút chuột + thoát scroll   */
bool Hid_PostPointer(int8_t dx, int8_t dy);       /* từ trackpad; có thể bị drop khi quá tải   */

#endif /* HID_SERVICE_H */
