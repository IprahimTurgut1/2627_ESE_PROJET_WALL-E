#include "bq27220.h"

#define CMD_TEMPERATURE   0x06     /* 0,1 K */
#define CMD_VOLTAGE       0x08     /* mV */
#define CMD_CURRENT       0x0C     /* mA, signe */
#define CMD_SOC           0x2C     /* % */

static int rd16(bq27220_t *d, uint8_t cmd, uint16_t *v)
{
    uint8_t b[2];
    if (HAL_I2C_Mem_Read(d->hi2c, BQ27220_ADDR << 1, cmd, I2C_MEMADD_SIZE_8BIT, b, 2, 10) != HAL_OK)
        return -1;
    *v = (uint16_t)(b[0] | (b[1] << 8));
    return 0;
}

int bq27220_init(bq27220_t *d, I2C_HandleTypeDef *hi2c)
{
    d->hi2c = hi2c;
    return HAL_I2C_IsDeviceReady(hi2c, BQ27220_ADDR << 1, 3, 10) == HAL_OK ? 0 : -1;
}

uint16_t bq27220_voltage_mv(bq27220_t *d)
{
    uint16_t v;
    return rd16(d, CMD_VOLTAGE, &v) == 0 ? v : 0;
}

int16_t bq27220_current_ma(bq27220_t *d)
{
    uint16_t v;
    return rd16(d, CMD_CURRENT, &v) == 0 ? (int16_t)v : 0;
}

uint8_t bq27220_soc_percent(bq27220_t *d)
{
    uint16_t v;
    if (rd16(d, CMD_SOC, &v) != 0) return 0xFF;
    return (uint8_t)(v > 100 ? 100 : v);
}

int16_t bq27220_temperature_dc(bq27220_t *d)
{
    uint16_t v;
    if (rd16(d, CMD_TEMPERATURE, &v) != 0) return 0;
    return (int16_t)((int32_t)v - 2731);     /* 0,1 K -> 0,1 degre C */
}
