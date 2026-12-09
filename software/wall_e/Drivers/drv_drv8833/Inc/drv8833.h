/*
 * drv8833.h -- pilote du pont en H double DRV8833.
 *
 * Le driver ne connait ni la HAL ni FreeRTOS : la BSP lui fournit trois
 * fonctions (ecrire un rapport cyclique, piloter nSLEEP, lire nFAULT), comme
 * le transport des drivers du TD.
 *
 * Commande d'un moteur (fast decay) :
 *   avance : xIN1 = PWM, xIN2 = 0
 *   recule : xIN1 = 0,   xIN2 = PWM
 */
#ifndef DRV8833_H
#define DRV8833_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { DRV8833_MOTOR_A = 0, DRV8833_MOTOR_B = 1 } drv8833_motor_t;

/* Voies PWM : 0 = AIN1, 1 = AIN2, 2 = BIN1, 3 = BIN2 */
typedef void (*drv8833_set_pwm_t)(uint8_t channel, uint32_t compare);
typedef void (*drv8833_set_sleep_t)(bool awake);
typedef bool (*drv8833_read_fault_t)(void);        /* true = defaut (nFAULT a 0) */

typedef struct {
    drv8833_set_pwm_t    set_pwm;
    drv8833_set_sleep_t  set_sleep;
    drv8833_read_fault_t read_fault;
    uint32_t             period;                    /* ARR + 1 du timer PWM */
} drv8833_t;

void drv8833_init(drv8833_t *dev);
void drv8833_enable(drv8833_t *dev, bool on);
void drv8833_set(drv8833_t *dev, drv8833_motor_t motor, int32_t duty_permille);  /* -1000..1000 */
bool drv8833_fault(drv8833_t *dev);

#endif
