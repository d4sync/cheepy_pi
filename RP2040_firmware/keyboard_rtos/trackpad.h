#ifndef TRACKPAD_H
#define TRACKPAD_H
/* ============================================================================
 *  trackpad - driver + task (I2C0). Ngắt MOTION đánh thức task; task đọc delta
 *  rồi đẩy sang hid_service (không tự chạm vào USB).
 * ========================================================================== */
#include <stdbool.h>

bool Trackpad_Init(void);

#endif /* TRACKPAD_H */
