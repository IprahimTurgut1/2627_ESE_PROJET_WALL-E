/*
 * bq25896.h -- pilote du chargeur de batterie BQ25896 (I2C, adresse 0x6B).
 *
 * Fonctions utiles au robot :
 *   - relancer le watchdog I2C (sinon, au bout de 40 s, le BQ25896 revient
 *     a sa configuration par defaut) ;
 *   - autoriser le boost OTG, qui fournit le +5V_USB sur batterie ;
 *   - lire l'etat de charge, les defauts et la tension batterie (ADC interne).
 */
#ifndef BQ25896_H
#define BQ25896_H

#include <stdbool.h>
#include <stdint.h>
#include "stm32g4xx_hal.h"

#define BQ25896_ADDR   0x6B        /* adresse 7 bits */

typedef enum {
    BQ25896_CHG_NONE = 0,          /* pas de charge */
    BQ25896_CHG_PRE  = 1,          /* precharge */
    BQ25896_CHG_FAST = 2,          /* charge rapide */
    BQ25896_CHG_DONE = 3,          /* charge terminee */
} bq25896_chg_t;

typedef struct {
    bq25896_chg_t chg;
    bool power_good;               /* source d'entree valide */
    uint8_t vbus_stat;             /* REG0B[7:5] */
    uint8_t faults;                /* REG0C : 0 si aucun defaut */
} bq25896_status_t;

typedef struct {
    I2C_HandleTypeDef *hi2c;
    uint8_t part_number;           /* REG14[5:3] */
} bq25896_t;

int  bq25896_init(bq25896_t *dev, I2C_HandleTypeDef *hi2c);          /* 0 si OK */
int  bq25896_kick_watchdog(bq25896_t *dev);
int  bq25896_set_otg(bq25896_t *dev, bool on);
int  bq25896_set_charge_current(bq25896_t *dev, uint16_t ma);       /* 0..5056 mA, pas de 64 mA */
int  bq25896_read_status(bq25896_t *dev, bq25896_status_t *st);
uint16_t bq25896_read_vbat_mv(bq25896_t *dev);                      /* 0 si erreur */

#endif
