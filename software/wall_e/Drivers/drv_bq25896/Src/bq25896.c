#include "bq25896.h"

#define REG02 0x02      /* ADC : CONV_START bit7, CONV_RATE bit6 */
#define REG03 0x03      /* WD_RST bit6, OTG_CONFIG bit5, CHG_CONFIG bit4 */
#define REG04 0x04      /* ICHG[6:0], 64 mA/LSB */
#define REG07 0x07      /* WATCHDOG[5:4] */
#define REG0B 0x0B      /* VBUS_STAT[7:5], CHRG_STAT[4:3], PG_STAT bit2 */
#define REG0C 0x0C      /* defauts */
#define REG0E 0x0E      /* BATV[6:0] : 2304 mV + 20 mV/LSB */
#define REG14 0x14      /* PN[5:3] */

static int rd(bq25896_t *d, uint8_t reg, uint8_t *v)
{
    return HAL_I2C_Mem_Read(d->hi2c, BQ25896_ADDR << 1, reg, I2C_MEMADD_SIZE_8BIT, v, 1, 10) == HAL_OK ? 0 : -1;
}

static int wr(bq25896_t *d, uint8_t reg, uint8_t v)
{
    return HAL_I2C_Mem_Write(d->hi2c, BQ25896_ADDR << 1, reg, I2C_MEMADD_SIZE_8BIT, &v, 1, 10) == HAL_OK ? 0 : -1;
}

static int update(bq25896_t *d, uint8_t reg, uint8_t mask, uint8_t bits)
{
    uint8_t v;
    if (rd(d, reg, &v) != 0) return -1;
    v = (uint8_t)((v & ~mask) | (bits & mask));
    return wr(d, reg, v);
}

int bq25896_init(bq25896_t *d, I2C_HandleTypeDef *hi2c)
{
    uint8_t v;
    d->hi2c = hi2c;
    if (rd(d, REG14, &v) != 0) return -1;
    d->part_number = (v >> 3) & 0x07;
    /* ADC en conversion continue (1 mesure par seconde) pour lire VBAT */
    return update(d, REG02, 0xC0, 0x40);
}

int bq25896_kick_watchdog(bq25896_t *d)
{
    return update(d, REG03, 0x40, 0x40);
}

int bq25896_set_otg(bq25896_t *d, bool on)
{
    return update(d, REG03, 0x20, on ? 0x20 : 0x00);
}

int bq25896_set_charge_current(bq25896_t *d, uint16_t ma)
{
    uint8_t code = (uint8_t)(ma / 64u);
    if (code > 0x4F) code = 0x4F;
    return update(d, REG04, 0x7F, code);
}

int bq25896_read_status(bq25896_t *d, bq25896_status_t *st)
{
    uint8_t s, f;
    if (rd(d, REG0B, &s) != 0) return -1;
    if (rd(d, REG0C, &f) != 0) return -1;
    st->vbus_stat  = (s >> 5) & 0x07;
    st->chg        = (bq25896_chg_t)((s >> 3) & 0x03);
    st->power_good = (s >> 2) & 0x01;
    st->faults     = f;
    return 0;
}

uint16_t bq25896_read_vbat_mv(bq25896_t *d)
{
    uint8_t v;
    if (rd(d, REG0E, &v) != 0) return 0;
    return (uint16_t)(2304u + 20u * (v & 0x7F));
}
