#ifndef BQ25895_H
#define BQ25895_H
/* ============================================================================
 *  bq25895 - DRIVER mức thấp (Wire1). Chỉ task power_service được gọi.
 *  + Bảng tham số cấu hình (data-driven) để menu UI không phải hard-code.
 * ========================================================================== */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define BQ_REG_COUNT   0x15            /* REG00..REG14 */

bool Bq_Begin(void);                                   /* khởi tạo bus I2C1 + bật ADC liên tục */
bool Bq_EnableAdc(void);                               /* chỉ cấu hình ADC (gọi lại khi chip sống lại) */
bool Bq_ReadAll(uint8_t regs[BQ_REG_COUNT]);           /* đọc liền REG00..REG14, 1 giao dịch */
bool Bq_Read(uint8_t reg, uint8_t *val);
bool Bq_Write(uint8_t reg, uint8_t val);
bool Bq_Update(uint8_t reg, uint8_t mask, uint8_t val);/* đọc-sửa-ghi; val đã dịch bit */
bool Bq_FeedWatchdog(void);                            /* REG03 bit6 WD_RST */

/* ---- Tham số cấu hình: giá trị thật = base + code * step ---- */
typedef struct {
    const char *label;     /* tối đa 8 ký tự để vừa màn hình */
    const char *unit;      /* "mA", "mV", hoặc "" */
    uint8_t     reg;
    uint8_t     shift;
    uint8_t     width;     /* số bit của trường */
    int32_t     base;
    int32_t     step;
    uint8_t     code_min;
    uint8_t     code_max;
    bool        is_bool;   /* hiển thị ON/OFF */
} BqParam_t;

extern const BqParam_t BQ_PARAMS[];
extern const uint8_t   BQ_PARAM_COUNT;

uint8_t Bq_ParamGetCode(uint8_t idx, const uint8_t regs[BQ_REG_COUNT]);
void    Bq_ParamFormat(uint8_t idx, uint8_t code, char *out, size_t n);
uint8_t Bq_ParamMask(uint8_t idx);

#endif /* BQ25895_H */
