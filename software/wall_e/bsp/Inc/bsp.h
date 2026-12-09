/*
 * bsp.h -- fonctions de la carte qui ne bloquent pas (pas de tache) :
 * LED STATUS, servomoteur de la barriere, moteurs, codeurs, NeoPixel, temps.
 *
 * Les peripheriques lents ont leur propre module BSP avec sa tache :
 * bsp_tof, bsp_color et bsp_power.
 *
 * Brochage : LED STATUS PA5 | servo PB6 (TIM4_CH1) | moteurs PC6..PC9
 * (TIM8_CH1..4) | codeur A PA6/PA7 (TIM3) | codeur B PA0/PA1 (TIM2) |
 * nSLEEP PC10 | nFAULT PC11 | NeoPixel PB14 (TIM15_CH1 + DMA).
 */
#ifndef BSP_H
#define BSP_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { BSP_WHEEL_LEFT = 0, BSP_WHEEL_RIGHT = 1 } bsp_wheel_t;

void bsp_init(void);

uint32_t bsp_get_tick_ms(void);

void bsp_led_status(bool on);
void bsp_led_status_toggle(void);

void bsp_servo_set_deg(int32_t deg);              /* 0..180 deg -> 1..2 ms */

void bsp_motor_enable(bool on);                   /* nSLEEP du DRV8833 */
void bsp_motor_set(bsp_wheel_t wheel, int32_t duty_permille);   /* -1000..1000 */
bool bsp_motor_fault(void);                       /* true si nFAULT est a 0 */

int32_t bsp_encoder_read_delta(bsp_wheel_t wheel); /* impulsions depuis le dernier appel */

void bsp_neopixel_set(uint8_t r, uint8_t g, uint8_t b);   /* tout l'anneau */

#endif /* BSP_H */
