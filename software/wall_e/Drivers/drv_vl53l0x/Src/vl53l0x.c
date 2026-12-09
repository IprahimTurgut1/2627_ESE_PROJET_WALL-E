/**
 * vl53l0x.c - Driver allege du capteur de distance VL53L0X (STM32 HAL)
 */
#include "vl53l0x.h"

/* --- Registres --- */
#define SYSRANGE_START                         0x00
#define SYSTEM_SEQUENCE_CONFIG                 0x01
#define SYSTEM_INTERRUPT_CONFIG_GPIO           0x0A
#define SYSTEM_INTERRUPT_CLEAR                 0x0B
#define RESULT_INTERRUPT_STATUS                0x13
#define RESULT_RANGE_STATUS                    0x14
#define FINAL_RANGE_MIN_COUNT_RATE_RTN_LIMIT   0x44
#define MSRC_CONFIG_TIMEOUT_MACROP             0x46
#define DYNAMIC_SPAD_NUM_REQUESTED_REF_SPAD    0x4E
#define DYNAMIC_SPAD_REF_EN_START_OFFSET       0x4F
#define PRE_RANGE_CONFIG_VCSEL_PERIOD          0x50
#define PRE_RANGE_CONFIG_TIMEOUT_MACROP_HI     0x51
#define MSRC_CONFIG_CONTROL                    0x60
#define FINAL_RANGE_CONFIG_VCSEL_PERIOD        0x70
#define FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI   0x71
#define GPIO_HV_MUX_ACTIVE_HIGH                0x84
#define VHV_CONFIG_PAD_SCL_SDA_EXTSUP_HV       0x89
#define GLOBAL_CONFIG_SPAD_ENABLES_REF_0       0xB0
#define GLOBAL_CONFIG_REF_EN_START_SELECT      0xB6

typedef struct { uint8_t tcc, msrc, dss, pre_range, final_range; } seq_enables_t;
typedef struct {
    uint16_t pre_range_vcsel_pclks, final_range_vcsel_pclks;
    uint16_t msrc_dss_tcc_mclks, pre_range_mclks, final_range_mclks;
    uint32_t msrc_dss_tcc_us, pre_range_us, final_range_us;
} seq_timeouts_t;

/* --- Acces I2C --- */
static void wr8(vl53l0x_t *d, uint8_t reg, uint8_t v)
{
    HAL_I2C_Mem_Write(d->hi2c, d->addr << 1, reg, I2C_MEMADD_SIZE_8BIT, &v, 1, 10);
}
static void wr16(vl53l0x_t *d, uint8_t reg, uint16_t v)
{
    uint8_t b[2] = { v >> 8, v & 0xFF };
    HAL_I2C_Mem_Write(d->hi2c, d->addr << 1, reg, I2C_MEMADD_SIZE_8BIT, b, 2, 10);
}
static uint8_t rd8(vl53l0x_t *d, uint8_t reg)
{
    uint8_t v = 0;
    HAL_I2C_Mem_Read(d->hi2c, d->addr << 1, reg, I2C_MEMADD_SIZE_8BIT, &v, 1, 10);
    return v;
}
static uint16_t rd16(vl53l0x_t *d, uint8_t reg)
{
    uint8_t b[2] = { 0, 0 };
    HAL_I2C_Mem_Read(d->hi2c, d->addr << 1, reg, I2C_MEMADD_SIZE_8BIT, b, 2, 10);
    return ((uint16_t)b[0] << 8) | b[1];
}
static void wr_multi(vl53l0x_t *d, uint8_t reg, uint8_t *src, uint8_t n)
{
    HAL_I2C_Mem_Write(d->hi2c, d->addr << 1, reg, I2C_MEMADD_SIZE_8BIT, src, n, 10);
}
static void rd_multi(vl53l0x_t *d, uint8_t reg, uint8_t *dst, uint8_t n)
{
    HAL_I2C_Mem_Read(d->hi2c, d->addr << 1, reg, I2C_MEMADD_SIZE_8BIT, dst, n, 10);
}

/* --- Calculs de timing --- */
#define DECODE_VCSEL(r)  (((r) + 1) << 1)
static uint32_t macro_period_ns(uint16_t pclks) { return ((2304UL * pclks * 1655UL) + 500) / 1000; }
static uint32_t mclks_to_us(uint16_t mclks, uint16_t pclks)
{
    uint32_t mp = macro_period_ns(pclks);
    return ((mclks * mp) + 500) / 1000;
}
static uint32_t us_to_mclks(uint32_t us, uint16_t pclks)
{
    uint32_t mp = macro_period_ns(pclks);
    return ((us * 1000) + (mp / 2)) / mp;
}
static uint16_t decode_timeout(uint16_t r)
{
    return (uint16_t)((r & 0x00FF) << ((r & 0xFF00) >> 8)) + 1;
}
static uint16_t encode_timeout(uint32_t mclks)
{
    uint32_t ls; uint16_t ms = 0;
    if (mclks == 0) return 0;
    ls = mclks - 1;
    while ((ls & 0xFFFFFF00UL) > 0) { ls >>= 1; ms++; }
    return (ms << 8) | (ls & 0xFF);
}

static void get_enables(vl53l0x_t *d, seq_enables_t *e)
{
    uint8_t c = rd8(d, SYSTEM_SEQUENCE_CONFIG);
    e->tcc = (c >> 4) & 1; e->dss = (c >> 3) & 1; e->msrc = (c >> 2) & 1;
    e->pre_range = (c >> 6) & 1; e->final_range = (c >> 7) & 1;
}
static void get_timeouts(vl53l0x_t *d, const seq_enables_t *e, seq_timeouts_t *t)
{
    t->pre_range_vcsel_pclks = DECODE_VCSEL(rd8(d, PRE_RANGE_CONFIG_VCSEL_PERIOD));
    t->msrc_dss_tcc_mclks    = rd8(d, MSRC_CONFIG_TIMEOUT_MACROP) + 1;
    t->msrc_dss_tcc_us       = mclks_to_us(t->msrc_dss_tcc_mclks, t->pre_range_vcsel_pclks);
    t->pre_range_mclks       = decode_timeout(rd16(d, PRE_RANGE_CONFIG_TIMEOUT_MACROP_HI));
    t->pre_range_us          = mclks_to_us(t->pre_range_mclks, t->pre_range_vcsel_pclks);
    t->final_range_vcsel_pclks = DECODE_VCSEL(rd8(d, FINAL_RANGE_CONFIG_VCSEL_PERIOD));
    t->final_range_mclks     = decode_timeout(rd16(d, FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI));
    if (e->pre_range) t->final_range_mclks -= t->pre_range_mclks;
    t->final_range_us        = mclks_to_us(t->final_range_mclks, t->final_range_vcsel_pclks);
}

static uint32_t get_timing_budget(vl53l0x_t *d)
{
    seq_enables_t e; seq_timeouts_t t;
    uint32_t b = 1910 + 960;   /* StartOverhead + EndOverhead */
    get_enables(d, &e); get_timeouts(d, &e, &t);
    if (e.tcc) b += t.msrc_dss_tcc_us + 590;
    if (e.dss) b += 2 * (t.msrc_dss_tcc_us + 690);
    else if (e.msrc) b += t.msrc_dss_tcc_us + 660;
    if (e.pre_range) b += t.pre_range_us + 660;
    if (e.final_range) b += t.final_range_us + 550;
    d->timing_budget_us = b;
    return b;
}

int vl53l0x_set_timing_budget(vl53l0x_t *d, uint32_t budget_us)
{
    seq_enables_t e; seq_timeouts_t t;
    uint32_t used = 1320 + 960;
    if (budget_us < 20000) return -1;
    get_enables(d, &e); get_timeouts(d, &e, &t);
    if (e.tcc) used += t.msrc_dss_tcc_us + 590;
    if (e.dss) used += 2 * (t.msrc_dss_tcc_us + 690);
    else if (e.msrc) used += t.msrc_dss_tcc_us + 660;
    if (e.pre_range) used += t.pre_range_us + 660;
    if (e.final_range) {
        uint32_t mclks;
        used += 550;
        if (used > budget_us) return -1;
        mclks = us_to_mclks(budget_us - used, t.final_range_vcsel_pclks);
        if (e.pre_range) mclks += t.pre_range_mclks;
        wr16(d, FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI, encode_timeout(mclks));
        d->timing_budget_us = budget_us;
    }
    return 0;
}

/* --- Attente avec timeout --- */
#define WAIT_UNTIL(cond)                                              \
    do { uint32_t _t0 = HAL_GetTick();                                \
         while (!(cond)) {                                            \
             if (HAL_GetTick() - _t0 > d->timeout_ms) {               \
                 d->timeout_flag = 1; return -1; } } } while (0)

static int get_spad_info(vl53l0x_t *d, uint8_t *count, uint8_t *is_aperture)
{
    uint8_t tmp;
    wr8(d, 0x80, 0x01); wr8(d, 0xFF, 0x01); wr8(d, 0x00, 0x00);
    wr8(d, 0xFF, 0x06); wr8(d, 0x83, rd8(d, 0x83) | 0x04);
    wr8(d, 0xFF, 0x07); wr8(d, 0x81, 0x01);
    wr8(d, 0x80, 0x01); wr8(d, 0x94, 0x6B); wr8(d, 0x83, 0x00);
    WAIT_UNTIL(rd8(d, 0x83) != 0x00);
    wr8(d, 0x83, 0x01);
    tmp = rd8(d, 0x92);
    *count = tmp & 0x7F;
    *is_aperture = (tmp >> 7) & 0x01;
    wr8(d, 0x81, 0x00); wr8(d, 0xFF, 0x06);
    wr8(d, 0x83, rd8(d, 0x83) & ~0x04);
    wr8(d, 0xFF, 0x01); wr8(d, 0x00, 0x01);
    wr8(d, 0xFF, 0x00); wr8(d, 0x80, 0x00);
    return 0;
}

static int single_ref_calibration(vl53l0x_t *d, uint8_t vhv_init_byte)
{
    wr8(d, SYSRANGE_START, 0x01 | vhv_init_byte);
    WAIT_UNTIL((rd8(d, RESULT_INTERRUPT_STATUS) & 0x07) != 0);
    wr8(d, SYSTEM_INTERRUPT_CLEAR, 0x01);
    wr8(d, SYSRANGE_START, 0x00);
    return 0;
}

/* Reglages de reglage fin fournis par ST (DefaultTuningSettings) */
static const uint8_t tuning[][2] = {
    {0xFF,0x01},{0x00,0x00},{0xFF,0x00},{0x09,0x00},{0x10,0x00},{0x11,0x00},
    {0x24,0x01},{0x25,0xFF},{0x75,0x00},{0xFF,0x01},{0x4E,0x2C},{0x48,0x00},
    {0x30,0x20},{0xFF,0x00},{0x30,0x09},{0x54,0x00},{0x31,0x04},{0x32,0x03},
    {0x40,0x83},{0x46,0x25},{0x60,0x00},{0x27,0x00},{0x50,0x06},{0x51,0x00},
    {0x52,0x96},{0x56,0x08},{0x57,0x30},{0x61,0x00},{0x62,0x00},{0x64,0x00},
    {0x65,0x00},{0x66,0xA0},{0xFF,0x01},{0x22,0x32},{0x47,0x14},{0x49,0xFF},
    {0x4A,0x00},{0xFF,0x00},{0x7A,0x0A},{0x7B,0x00},{0x78,0x21},{0xFF,0x01},
    {0x23,0x34},{0x42,0x00},{0x44,0xFF},{0x45,0x26},{0x46,0x05},{0x40,0x40},
    {0x0E,0x06},{0x20,0x1A},{0x43,0x40},{0xFF,0x00},{0x34,0x03},{0x35,0x44},
    {0xFF,0x01},{0x31,0x04},{0x4B,0x09},{0x4C,0x05},{0x4D,0x04},{0xFF,0x00},
    {0x44,0x00},{0x45,0x20},{0x47,0x08},{0x48,0x28},{0x67,0x00},{0x70,0x04},
    {0x71,0x01},{0x72,0xFE},{0x76,0x00},{0x77,0x00},{0xFF,0x01},{0x0D,0x01},
    {0xFF,0x00},{0x80,0x01},{0x01,0xF8},{0xFF,0x01},{0x8E,0x01},{0x00,0x01},
    {0xFF,0x00},{0x80,0x00},
};

int vl53l0x_init(vl53l0x_t *d, I2C_HandleTypeDef *hi2c, uint8_t addr)
{
    uint8_t spad_count, spad_aperture, ref_map[6], first, enabled = 0;
    uint32_t budget;

    d->hi2c = hi2c; d->addr = addr; d->timeout_ms = 500; d->timeout_flag = 0;

    if (rd8(d, 0xC0) != 0xEE) return -1;          /* mauvais composant */

    /* E/S en 2,8 V */
    wr8(d, VHV_CONFIG_PAD_SCL_SDA_EXTSUP_HV, rd8(d, VHV_CONFIG_PAD_SCL_SDA_EXTSUP_HV) | 0x01);

    /* Mode I2C standard + lecture de stop_variable */
    wr8(d, 0x88, 0x00);
    wr8(d, 0x80, 0x01); wr8(d, 0xFF, 0x01); wr8(d, 0x00, 0x00);
    d->stop_variable = rd8(d, 0x91);
    wr8(d, 0x00, 0x01); wr8(d, 0xFF, 0x00); wr8(d, 0x80, 0x00);

    /* Desactive les limites SIGNAL_RATE_MSRC et PRE_RANGE */
    wr8(d, MSRC_CONFIG_CONTROL, rd8(d, MSRC_CONFIG_CONTROL) | 0x12);
    /* Limite de signal finale : 0,25 MCPS (format 9.7) */
    wr16(d, FINAL_RANGE_MIN_COUNT_RATE_RTN_LIMIT, (uint16_t)(0.25f * (1 << 7)));
    wr8(d, SYSTEM_SEQUENCE_CONFIG, 0xFF);

    /* SPAD de reference */
    if (get_spad_info(d, &spad_count, &spad_aperture) != 0) return -1;
    rd_multi(d, GLOBAL_CONFIG_SPAD_ENABLES_REF_0, ref_map, 6);
    wr8(d, 0xFF, 0x01);
    wr8(d, DYNAMIC_SPAD_REF_EN_START_OFFSET, 0x00);
    wr8(d, DYNAMIC_SPAD_NUM_REQUESTED_REF_SPAD, 0x2C);
    wr8(d, 0xFF, 0x00);
    wr8(d, GLOBAL_CONFIG_REF_EN_START_SELECT, 0xB4);
    first = spad_aperture ? 12 : 0;
    for (uint8_t i = 0; i < 48; i++) {
        if (i < first || enabled == spad_count)
            ref_map[i / 8] &= ~(1 << (i % 8));
        else if ((ref_map[i / 8] >> (i % 8)) & 0x1)
            enabled++;
    }
    wr_multi(d, GLOBAL_CONFIG_SPAD_ENABLES_REF_0, ref_map, 6);

    /* Reglages ST */
    for (uint32_t i = 0; i < sizeof(tuning) / sizeof(tuning[0]); i++)
        wr8(d, tuning[i][0], tuning[i][1]);

    /* Interruption "nouvelle mesure prete", sortie GPIO1 active a l'etat bas */
    wr8(d, SYSTEM_INTERRUPT_CONFIG_GPIO, 0x04);
    wr8(d, GPIO_HV_MUX_ACTIVE_HIGH, rd8(d, GPIO_HV_MUX_ACTIVE_HIGH) & ~0x10);
    wr8(d, SYSTEM_INTERRUPT_CLEAR, 0x01);

    budget = get_timing_budget(d);
    wr8(d, SYSTEM_SEQUENCE_CONFIG, 0xE8);       /* desactive MSRC et TCC */
    vl53l0x_set_timing_budget(d, budget);

    /* Calibrations de reference */
    wr8(d, SYSTEM_SEQUENCE_CONFIG, 0x01);
    if (single_ref_calibration(d, 0x40) != 0) return -1;   /* VHV */
    wr8(d, SYSTEM_SEQUENCE_CONFIG, 0x02);
    if (single_ref_calibration(d, 0x00) != 0) return -1;   /* phase */
    wr8(d, SYSTEM_SEQUENCE_CONFIG, 0xE8);

    return 0;
}

uint16_t vl53l0x_read_mm(vl53l0x_t *d)
{
    uint32_t t0;
    uint16_t mm;

    wr8(d, 0x80, 0x01); wr8(d, 0xFF, 0x01); wr8(d, 0x00, 0x00);
    wr8(d, 0x91, d->stop_variable);
    wr8(d, 0x00, 0x01); wr8(d, 0xFF, 0x00); wr8(d, 0x80, 0x00);
    wr8(d, SYSRANGE_START, 0x01);

    t0 = HAL_GetTick();
    while (rd8(d, SYSRANGE_START) & 0x01)
        if (HAL_GetTick() - t0 > d->timeout_ms) { d->timeout_flag = 1; return VL53L0X_ERROR; }

    t0 = HAL_GetTick();
    while ((rd8(d, RESULT_INTERRUPT_STATUS) & 0x07) == 0)
        if (HAL_GetTick() - t0 > d->timeout_ms) { d->timeout_flag = 1; return VL53L0X_ERROR; }

    mm = rd16(d, RESULT_RANGE_STATUS + 10);
    wr8(d, SYSTEM_INTERRUPT_CLEAR, 0x01);
    return mm;
}

int vl53l0x_set_address(vl53l0x_t *d, uint8_t new_addr)
{
    uint8_t v = new_addr & 0x7F;
    if (HAL_I2C_Mem_Write(d->hi2c, d->addr << 1, 0x8A, I2C_MEMADD_SIZE_8BIT, &v, 1, 10) != HAL_OK)
        return -1;
    d->addr = new_addr & 0x7F;
    return 0;
}
