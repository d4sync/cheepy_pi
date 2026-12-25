#ifndef UI_SERVICE_H
#define UI_SERVICE_H
/* ============================================================================
 *  ui_service - task DUY NHẤT sở hữu màn hình (SPI0). App gửi UiMsg_t, UI tự vẽ.
 * ========================================================================== */
#include <stdint.h>
#include <stdbool.h>

typedef enum {
    UI_MSG_MODE = 1,     /* a = AppModeId_t: đổi view                       */
    UI_MSG_PAGE_NEXT,    /* dashboard: sang trang kế                        */
    UI_MSG_KEY,          /* code = keycode, a = 1 nhấn / 0 nhả (vkbd)       */
    UI_MSG_LAYER,        /* a = KeyLayer_t (vkbd)                           */
    UI_MSG_MENU          /* a = mục đang chọn, b = giá trị đang chỉnh (power)*/
} UiMsgType_t;

typedef struct {
    uint8_t  type;
    uint8_t  a;
    uint8_t  b;
    uint16_t code;
} UiMsg_t;

bool Ui_Init(void);
bool Ui_Post(const UiMsg_t *msg);          /* không block; drop nếu đầy */

#endif /* UI_SERVICE_H */
