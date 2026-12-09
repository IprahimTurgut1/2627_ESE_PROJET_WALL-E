/*
 * bq27220.h -- pilote de la jauge de batterie BQ27220 (I2C, adresse 0x55).
 *
 * Lecture des commandes standard (mots de 16 bits, poids faible en premier).
 * La precision du pourcentage depend de la configuration de la jauge
 * (capacite nominale, tension de fin de decharge) : par defaut, elle est
 * reglee pour une batterie generique.
 */
#ifndef BQ27220_H
#define BQ27220_H

#include <stdint.h>
#include "stm32g4xx_hal.h"

#define BQ27220_ADDR   0x55        /* adresse 7 bits */

typedef struct {
    I2C_HandleTypeDef *hi2c;
} bq27220_t;

int      bq27220_init(bq27220_t *dev, I2C_HandleTypeDef *hi2c);   /* 0 si la jauge repond */
uint16_t bq27220_voltage_mv(bq27220_t *dev);                      /* 0 si erreur */
int16_t  bq27220_current_ma(bq27220_t *dev);                      /* > 0 en charge */
uint8_t  bq27220_soc_percent(bq27220_t *dev);                     /* 0xFF si erreur */
int16_t  bq27220_temperature_dc(bq27220_t *dev);                  /* dixiemes de degre C */

#endif
