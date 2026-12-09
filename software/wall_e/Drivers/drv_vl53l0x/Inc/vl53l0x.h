/**
 * vl53l0x.h - Driver allege du capteur de distance VL53L0X (STM32 HAL)
 * Portage C de la sequence d'initialisation de la bibliotheque Pololu
 * (elle-meme issue de l'API ST STSW-IMG005).
 */
#ifndef VL53L0X_H
#define VL53L0X_H

#include "stm32g4xx_hal.h"
#include <stdint.h>

#define VL53L0X_ADDR_DEFAULT  0x29      /* adresse 7 bits */
#define VL53L0X_OUT_OF_RANGE  8190      /* valeur renvoyee hors portee */
#define VL53L0X_ERROR         0xFFFF    /* timeout ou erreur I2C */

typedef struct {
    I2C_HandleTypeDef *hi2c;
    uint8_t  addr;              /* adresse 7 bits */
    uint8_t  stop_variable;
    uint32_t timing_budget_us;
    uint32_t timeout_ms;
    uint8_t  timeout_flag;
} vl53l0x_t;

/* Initialise le capteur. Retourne 0 si OK, -1 sinon. */
int      vl53l0x_init(vl53l0x_t *dev, I2C_HandleTypeDef *hi2c, uint8_t addr);

/* Change l'adresse I2C (7 bits) du capteur. A faire capteur par capteur,
 * les autres etant maintenus en reset par leur broche XSHUT. 0 si OK. */
int      vl53l0x_set_address(vl53l0x_t *dev, uint8_t new_addr);

/* Duree d'une mesure en us (20000 min). 33000 par defaut, 200000 = plus precis. */
int      vl53l0x_set_timing_budget(vl53l0x_t *dev, uint32_t budget_us);

/* Mesure unique bloquante. Retourne la distance en mm,
 * VL53L0X_OUT_OF_RANGE (>= 8190) si rien devant, VL53L0X_ERROR en cas d'erreur. */
uint16_t vl53l0x_read_mm(vl53l0x_t *dev);

#endif
