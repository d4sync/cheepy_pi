#ifndef BACKLIGHT_H
#define BACKLIGHT_H
/* ============================================================================
 *  backlight - tự tắt đèn nền sau BACKLIGHT_TIMEOUT_MS không hoạt động.
 *  Bất kỳ task nào gọi Backlight_Activity() khi có tương tác -> bật lại.
 * ========================================================================== */
#include <stdbool.h>

bool Backlight_Init(void);
void Backlight_Activity(void);   /* gọi từ task (không dùng trong ISR) */
void Backlight_Toggle(void);     /* bật/tắt thủ công */
bool Backlight_IsOn(void);

#endif /* BACKLIGHT_H */
