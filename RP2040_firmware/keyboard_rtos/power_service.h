#ifndef POWER_SERVICE_H
#define POWER_SERVICE_H
/* ============================================================================
 *  power_service - task DUY NHẤT sở hữu bus I2C1/BQ25895.
 *  - Đọc định kỳ, nuôi watchdog, công bố snapshot (mailbox 1 phần tử).
 *  - Nhận lệnh ghi cấu hình qua queue (không ai khác ghi trực tiếp vào chip).
 * ========================================================================== */
#include <stdint.h>
#include <stdbool.h>
#include "bq25895.h"

typedef struct {
    bool     alive;
    uint16_t vbat_mv, vsys_mv, vbus_mv;
    uint16_t ichg_ma;          /* dòng sạc đo thực tế (REG12)   */
    uint16_t iinlim_ma;        /* giới hạn dòng vào (REG00)     */
    uint16_t ntc_x10;          /* % TS * 10                      */
    uint8_t  chg_stat;         /* 0 none, 1 pre, 2 fast, 3 done  */
    uint8_t  vbus_stat;
    uint8_t  fault;
    uint8_t  bat_pct;
    uint8_t  regs[BQ_REG_COUNT];
} PowerStatus_t;

typedef enum { PWR_CMD_WRITE_PARAM = 1, PWR_CMD_REFRESH } PowerCmdType_t;
typedef struct { uint8_t type; uint8_t param; uint8_t code; } PowerCmd_t;

bool Power_Init(void);
bool Power_GetStatus(PowerStatus_t *out);      /* false nếu chưa có dữ liệu */
bool Power_Post(const PowerCmd_t *cmd);

#endif /* POWER_SERVICE_H */
