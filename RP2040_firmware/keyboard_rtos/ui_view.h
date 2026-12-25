#ifndef UI_VIEW_H
#define UI_VIEW_H
/* ============================================================================
 *  ui_view.h - giao diện 1 view. Mỗi AppModeId_t tương ứng đúng 1 view.
 *  Mọi hàm chạy trong UI task. View không giữ con trỏ tới tft ngoài lời gọi.
 * ========================================================================== */
#include <stdint.h>
#include <stdbool.h>
#include "st7789_2_25.h"
#include "ui_service.h"

typedef struct {
    void (*enter)(TFTDriver &d);                                    /* vẽ khung tĩnh      */
    void (*message)(TFTDriver &d, const UiMsg_t *m);                /* xử lý sự kiện      */
    void (*tick)(TFTDriver &d, uint32_t now_ms, bool visible);      /* định kỳ; visible=false khi đèn nền tắt -> đừng vẽ */
} UiView_t;

extern const UiView_t g_view_dashboard;
extern const UiView_t g_view_vkbd;
extern const UiView_t g_view_power;

#endif /* UI_VIEW_H */
