/*
 * bsp_power.h -- tache energie (I2C1) : chargeur BQ25896 et jauge BQ27220.
 *
 * Toutes les secondes, ou des que le chargeur leve CHG_INT :
 *   - relance le watchdog du BQ25896 et garde le boost OTG autorise
 *     (+5V_USB pour les moteurs et le servo quand on est sur batterie) ;
 *   - lit la charge de la batterie et la presence de l'USB ;
 *   - poste EVT_BATTERY et EVT_USB a l'app quand ils changent.
 */
#ifndef BSP_POWER_H
#define BSP_POWER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool charger_ok, gauge_ok;
    bool usb;                       /* USB branche (Power Good) */
    uint8_t charge_state;           /* 0 aucune, 1 precharge, 2 rapide, 3 terminee */
    uint8_t faults;                 /* REG0C du BQ25896 */
    uint16_t vbat_mv;               /* mesure de la jauge */
    int16_t current_ma;
    uint8_t soc;                    /* % */
} bsp_power_info_t;

void bsp_power_init(unsigned int task_priority);
void bsp_power_notify_from_isr(void);
void bsp_power_get(bsp_power_info_t *info);

#endif
