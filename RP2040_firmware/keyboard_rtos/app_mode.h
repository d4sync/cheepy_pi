#ifndef APP_MODE_H
#define APP_MODE_H
/* ============================================================================
 *  app_mode.h - "State pattern" cho ứng dụng.
 *  Mỗi chế độ = 1 AppMode_t. Controller chỉ gọi qua con trỏ hàm, không biết
 *  chi tiết bên trong. Thêm mode: tạo file mode_xxx.cpp + đăng ký trong
 *  bảng kModes[] của app_controller.cpp.
 *  Mọi hàm đều chạy trong CONTEXT TASK CONTROLLER -> không cần khoá.
 * ========================================================================== */
#include "app_types.h"
#include "keypad.h"

typedef struct {
    const char *name;
    void (*on_enter)(void);
    void (*on_exit)(void);
    void (*on_key)(const KeyEvent_t *evt);
    void (*on_fn_tap)(void);        /* FN bấm-nhả nhanh (không kèm phím khác); có thể NULL */
} AppMode_t;

extern const AppMode_t g_mode_dashboard;
extern const AppMode_t g_mode_vkbd;
extern const AppMode_t g_mode_power_cfg;

/* API controller cung cấp cho các mode */
void        App_SetMode(AppModeId_t id);
AppModeId_t App_GetMode(void);

#endif /* APP_MODE_H */
