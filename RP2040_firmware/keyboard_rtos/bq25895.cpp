#include "bq25895.h"
#include <Arduino.h>
#include <Wire.h>
#include <stdio.h>
#include "app_config.h"
#include "HW_def.h"

#define REG02_CONV_START   0x80
#define REG02_CONV_RATE    0x40
#define REG03              0x03
#define REG03_WD_RST       0x40         /* LƯU Ý: WD_RST nằm ở REG03 bit6 (không phải REG09) */

bool Bq_Read(uint8_t reg, uint8_t *val) {
    Wire1.beginTransmission(BQ25895_ADDR);
    Wire1.write(reg);
    if (Wire1.endTransmission(false) != 0) return false;
    if (Wire1.requestFrom((uint8_t)BQ25895_ADDR, (size_t)1) != 1) return false;
    *val = (uint8_t)Wire1.read();
    return true;
}

bool Bq_Write(uint8_t reg, uint8_t val) {
    Wire1.beginTransmission(BQ25895_ADDR);
    Wire1.write(reg);
    Wire1.write(val);
    return Wire1.endTransmission() == 0;
}

bool Bq_Update(uint8_t reg, uint8_t mask, uint8_t val) {
    uint8_t cur;
    if (!Bq_Read(reg, &cur)) return false;
    cur = (uint8_t)((cur & ~mask) | (val & mask));
    return Bq_Write(reg, cur);
}

bool Bq_ReadAll(uint8_t regs[BQ_REG_COUNT]) {
    Wire1.beginTransmission(BQ25895_ADDR);
    Wire1.write((uint8_t)0x00);
    if (Wire1.endTransmission(false) != 0) return false;
    if (Wire1.requestFrom((uint8_t)BQ25895_ADDR, (size_t)BQ_REG_COUNT) != BQ_REG_COUNT) return false;
    for (uint8_t i = 0; i < BQ_REG_COUNT; i++) regs[i] = (uint8_t)Wire1.read();

    /* REG0C là thanh ghi lỗi dạng "latched": đọc lần 2 để lấy trạng thái hiện tại */
    if (regs[0x0C]) { uint8_t v; if (Bq_Read(0x0C, &v)) regs[0x0C] = v; }
    return true;
}

bool Bq_FeedWatchdog(void) {
    return Bq_Update(REG03, REG03_WD_RST, REG03_WD_RST);
}

bool Bq_EnableAdc(void) {
    /* ADC chuyển đổi liên tục mỗi 1s (như code cũ: REG02 |= 0xC0) */
    return Bq_Update(0x02, REG02_CONV_START | REG02_CONV_RATE,
                           REG02_CONV_START | REG02_CONV_RATE);
}

bool Bq_Begin(void) {
    Wire1.setSDA(I2C_SDA_PIN_bq);
    Wire1.setSCL(I2C_SCL_PIN_bq);
    Wire1.setClock(BQ_I2C_HZ);
    Wire1.begin();
    return Bq_EnableAdc();
}

/* ---------------------------------------------------------------- params -- */
const BqParam_t BQ_PARAMS[] = {
    /* label      unit  reg   sh w  base  step cmin cmax            bool */
    { "IN LIM",   "mA", 0x00, 0, 6,  100,  50,  0,  63,              false },
    { "ICHG",     "mA", 0x04, 0, 7,    0,  64,  0,  BQ_ICHG_CODE_MAX,false },
    { "VREG",     "mV", 0x06, 2, 6, 3840,  16,  0,  23,              false },  /* 3.840..4.208V */
    { "ITERM",    "mA", 0x05, 0, 4,   64,  64,  0,  15,              false },
    { "IPRE",     "mA", 0x05, 4, 4,   64,  64,  0,  15,              false },
    { "CHG EN",   "",   0x03, 4, 1,    0,   1,  0,   1,              true  },
    { "HIZ",      "",   0x00, 7, 1,    0,   1,  0,   1,              true  },
    { "OTG",      "",   0x03, 5, 1,    0,   1,  0,   1,              true  },
};
const uint8_t BQ_PARAM_COUNT = sizeof(BQ_PARAMS) / sizeof(BQ_PARAMS[0]);

uint8_t Bq_ParamMask(uint8_t idx) {
    if (idx >= BQ_PARAM_COUNT) return 0;
    const BqParam_t *p = &BQ_PARAMS[idx];
    return (uint8_t)(((1u << p->width) - 1u) << p->shift);
}

uint8_t Bq_ParamGetCode(uint8_t idx, const uint8_t regs[BQ_REG_COUNT]) {
    if (idx >= BQ_PARAM_COUNT) return 0;
    const BqParam_t *p = &BQ_PARAMS[idx];
    return (uint8_t)((regs[p->reg] & Bq_ParamMask(idx)) >> p->shift);
}

void Bq_ParamFormat(uint8_t idx, uint8_t code, char *out, size_t n) {
    if (idx >= BQ_PARAM_COUNT) { snprintf(out, n, "-"); return; }
    const BqParam_t *p = &BQ_PARAMS[idx];
    if (p->is_bool) { snprintf(out, n, "%s", code ? "ON" : "OFF"); return; }
    snprintf(out, n, "%ld%s", (long)(p->base + (int32_t)code * p->step), p->unit);
}
