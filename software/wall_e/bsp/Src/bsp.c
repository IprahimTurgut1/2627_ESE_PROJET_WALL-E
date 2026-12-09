/*
 * bsp.c -- partie non bloquante de la carte.
 * Les handles (htim2, htim3, htim4, htim8) sont ceux generes par CubeMX.
 */
#include "bsp.h"

#include "main.h"
#include "tim.h"

#include "robot_config.h"
#include "drv8833.h"
#include "neopixel.h"
#include "bsp_power.h"

/* Moteur gauche = moteur A (ENCODEUR_A, codeur sur TIM3)
 * Moteur droit  = moteur B (ENCODEUR_B, codeur sur TIM2) */
#define MOTOR_LEFT   DRV8833_MOTOR_A
#define MOTOR_RIGHT  DRV8833_MOTOR_B

static const uint32_t pwm_channels[4] = { TIM_CHANNEL_1, TIM_CHANNEL_2, TIM_CHANNEL_3, TIM_CHANNEL_4 };

static void motor_pwm(uint8_t channel, uint32_t compare)
{
    __HAL_TIM_SET_COMPARE(&htim8, pwm_channels[channel & 3], compare);
}

static void motor_sleep(bool awake)
{
    HAL_GPIO_WritePin(MOT_nSLEEP_GPIO_Port, MOT_nSLEEP_Pin, awake ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static bool motor_fault(void)
{
    return HAL_GPIO_ReadPin(MOT_nFAULT_GPIO_Port, MOT_nFAULT_Pin) == GPIO_PIN_RESET;
}

static drv8833_t motors = {
    .set_pwm = motor_pwm,
    .set_sleep = motor_sleep,
    .read_fault = motor_fault,
    .period = 0,
};

static uint16_t enc_last[2];

void bsp_init(void)
{
    /* Moteurs : PWM a 20 kHz sur TIM8 (ARR = 8499) */
    motors.period = __HAL_TIM_GET_AUTORELOAD(&htim8) + 1;
    for (int i = 0; i < 4; i++) {
        HAL_TIM_PWM_Start(&htim8, pwm_channels[i]);
    }
    drv8833_init(&motors);
    drv8833_enable(&motors, true);

    /* Codeurs */
    HAL_TIM_Encoder_Start(&htim3, TIM_CHANNEL_ALL);
    HAL_TIM_Encoder_Start(&htim2, TIM_CHANNEL_ALL);
    enc_last[BSP_WHEEL_LEFT]  = (uint16_t)__HAL_TIM_GET_COUNTER(&htim3);
    enc_last[BSP_WHEEL_RIGHT] = (uint16_t)__HAL_TIM_GET_COUNTER(&htim2);

    /* Servomoteur : TIM4, 1 tick = 1 us, periode 20 ms */
    HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_1);
    bsp_servo_set_deg(CFG_BARRIER_OPEN_DEG);

    /* NeoPixel */
    np_init();
    bsp_neopixel_set(0, 0, 0);
}

uint32_t bsp_get_tick_ms(void)
{
    return HAL_GetTick();
}

void bsp_led_status(bool on)
{
    HAL_GPIO_WritePin(LED_STATUS_GPIO_Port, LED_STATUS_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void bsp_led_status_toggle(void)
{
    HAL_GPIO_TogglePin(LED_STATUS_GPIO_Port, LED_STATUS_Pin);
}

void bsp_servo_set_deg(int32_t deg)
{
    if (deg < 0)   deg = 0;
    if (deg > 180) deg = 180;
    __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_1, (uint32_t)(1000 + (deg * 1000) / 180));
}

void bsp_motor_enable(bool on)
{
    drv8833_enable(&motors, on);
}

void bsp_motor_set(bsp_wheel_t wheel, int32_t duty)
{
    if (wheel == BSP_WHEEL_LEFT) {
        drv8833_set(&motors, MOTOR_LEFT, CFG_MOTOR_LEFT_INVERT ? -duty : duty);
    } else {
        drv8833_set(&motors, MOTOR_RIGHT, CFG_MOTOR_RIGHT_INVERT ? -duty : duty);
    }
}

bool bsp_motor_fault(void)
{
    return drv8833_fault(&motors);
}

int32_t bsp_encoder_read_delta(bsp_wheel_t wheel)
{
    TIM_HandleTypeDef *h = (wheel == BSP_WHEEL_LEFT) ? &htim3 : &htim2;
    uint16_t now = (uint16_t)__HAL_TIM_GET_COUNTER(h);
    int32_t delta = (int16_t)(uint16_t)(now - enc_last[wheel]);   /* sur au debordement */
    enc_last[wheel] = now;
    int invert = (wheel == BSP_WHEEL_LEFT) ? CFG_ENCODER_LEFT_INVERT : CFG_ENCODER_RIGHT_INVERT;
    return invert ? -delta : delta;
}

void bsp_neopixel_set(uint8_t r, uint8_t g, uint8_t b)
{
    np_led_set_all_RGB(r, g, b);
    np_led_render();
}

/* Interruptions externes : CHG_INT (PB10) reveille la tache energie */
void HAL_GPIO_EXTI_Callback(uint16_t pin)
{
    if (pin == CHG_INT_Pin) {
        bsp_power_notify_from_isr();
    }
}
