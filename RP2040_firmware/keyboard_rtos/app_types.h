#ifndef APP_TYPES_H
#define APP_TYPES_H
/* ============================================================================
 *  app_types.h - kiểu dữ liệu dùng chung giữa các tầng (không phụ thuộc HW)
 * ========================================================================== */
#include <stdint.h>

/* Các chế độ ứng dụng. Thêm mode mới: thêm id ở đây + 1 AppMode_t + 1 UiView_t */
typedef enum {
    MODE_DASHBOARD = 0,     /* gõ HID + dashboard */
    MODE_VKBD,              /* gõ HID + bàn phím ảo trên màn hình */
    MODE_POWER_CFG,         /* KHÔNG gửi HID, phím điều khiển cấu hình BQ25895 */
    MODE_COUNT
} AppModeId_t;

#endif /* APP_TYPES_H */
