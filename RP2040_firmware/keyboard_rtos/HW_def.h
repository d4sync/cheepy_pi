#ifndef HW_DEF_H
#define HW_DEF_H
/* ============================================================================
 *  HW_def.h  -  Board Support (CHỈ chứa định nghĩa phần cứng, không có logic)
 * ========================================================================== */
#include <stdint.h>

/* ---- Display ST7789 (SPI0) ---- */
#define PIN_TFT_DC          0
#define PIN_TFT_CS          1
#define PIN_TFT_SCK         2
#define PIN_TFT_MOSI        3
#define PIN_TFT_RST         4
#define backlight_ctrl_pin  5          /* PWM đèn nền */
#define PIN_BACKLIGHT       backlight_ctrl_pin

/* ---- I2C1: BQ25895 (Wire1) ---- */
#define I2C_SDA_PIN_bq      6
#define I2C_SCL_PIN_bq      7
#define BQ25895_ADDR        0x6A

/* ---- I2C0: Trackpad (Wire) ---- */
#define PIN_TRACKPAD_SDA    20
#define PIN_TRACKPAD_SCL    21
#define PIN_TRACKPAD_RESET  19
#define PIN_TRACKPAD_MOTION 18
#define TRACKPAD_I2C_ADDR   0x3B
#define REG_PRODUCT_ID      0x00
#define REG_MOTION          0x02
#define REG_DELTA_X         0x03
#define REG_DELTA_Y         0x04

/* ---- Key matrix ---- */
#define MATRIX_ROWS         7
#define MATRIX_COLS         7
static const uint8_t rowPins[MATRIX_ROWS] = {27, 26, 25, 24, 23, 22, 17};
static const uint8_t colPins[MATRIX_COLS] = {10, 11, 12, 13, 14, 15, 16};

#endif /* HW_DEF_H */
