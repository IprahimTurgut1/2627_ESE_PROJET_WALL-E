/*
 * bsp_i2c.h -- un mutex par bus I2C.
 *
 * I2C1 : chargeur BQ25896 et jauge BQ27220 (tache POWER).
 * I2C2 : deux VL53L0X et APDS-9960 (taches TOF et COLOR, et le shell).
 * Toute transaction se fait entre bsp_i2c_lock() et bsp_i2c_unlock()
 * (cours RTOS, session 03 : mutex avec heritage de priorite).
 */
#ifndef BSP_I2C_H
#define BSP_I2C_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { BSP_I2C_POWER = 0, BSP_I2C_SENSORS = 1 } bsp_i2c_bus_t;

void bsp_i2c_init(void);
bool bsp_i2c_lock(bsp_i2c_bus_t bus, uint32_t timeout_ms);
void bsp_i2c_unlock(bsp_i2c_bus_t bus);

#endif
