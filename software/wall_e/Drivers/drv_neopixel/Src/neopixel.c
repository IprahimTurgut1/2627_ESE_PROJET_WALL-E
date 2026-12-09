/*
 * neopixel.c -- d'apres le driver neopixel.c du TD (drv_bidule).
 *
 * Un bit WS2812B dure 1,25 us = 212,5 periodes de 170 MHz : ARR = 212.
 *   bit 1 : 0,8 us a l'etat haut -> 135
 *   bit 0 : 0,4 us a l'etat haut -> 67
 * Le tampon DMA contient deux LED (2 x 24 bits) : pendant que le DMA envoie
 * une moitie, les callbacks remplissent l'autre.
 */
#include "neopixel.h"

#include "main.h"
#include "tim.h"
#include "dma.h"

extern DMA_HandleTypeDef hdma_tim15_ch1;

#define NP_TIM        htim15
#define NP_CHANNEL    TIM_CHANNEL_1
#define NP_ARR        212
#define PWM_HI        135
#define PWM_LO        67

#define NUM_BPP       3
#define NUM_BYTES     (NUM_BPP * NP_NUM_PIXELS)
#define WR_BUF_LEN    (NUM_BPP * 8 * 2)

static uint8_t rgb_arr[NUM_BYTES];
static uint16_t wr_buf[WR_BUF_LEN];
static volatile uint_fast8_t wr_buf_p = 0;

static inline uint8_t scale8(uint8_t x, uint8_t scale)
{
    return ((uint16_t)x * scale) >> 8;
}

static inline uint16_t bit_pwm(uint8_t byte, uint8_t i)
{
    return ((byte << i) & 0x80) ? PWM_HI : PWM_LO;
}

static void fill_led(uint16_t *dst, uint_fast8_t led)
{
    for (uint_fast8_t i = 0; i < 8; ++i) {
        dst[i]      = bit_pwm(rgb_arr[3 * led],     i);
        dst[i + 8]  = bit_pwm(rgb_arr[3 * led + 1], i);
        dst[i + 16] = bit_pwm(rgb_arr[3 * led + 2], i);
    }
}

void np_init(void)
{
    __HAL_TIM_SET_AUTORELOAD(&NP_TIM, NP_ARR);
    __HAL_TIM_SET_PRESCALER(&NP_TIM, 0);
    np_led_set_all_RGB(0, 0, 0);
}

void np_led_set_RGB(uint8_t index, uint8_t r, uint8_t g, uint8_t b)
{
    if (index >= NP_NUM_PIXELS) return;
    rgb_arr[3 * index]     = scale8(g, 0xB0);   /* ordre GRB */
    rgb_arr[3 * index + 1] = r;
    rgb_arr[3 * index + 2] = scale8(b, 0xF0);
}

void np_led_set_all_RGB(uint8_t r, uint8_t g, uint8_t b)
{
    for (uint_fast8_t i = 0; i < NP_NUM_PIXELS; ++i) {
        np_led_set_RGB(i, r, g, b);
    }
}

void np_led_render(void)
{
    if (wr_buf_p != 0 || hdma_tim15_ch1.State != HAL_DMA_STATE_READY) {
        /* Transfert en cours : on l'annule, le rendu suivant repartira propre */
        for (uint_fast8_t i = 0; i < WR_BUF_LEN; ++i) wr_buf[i] = 0;
        wr_buf_p = 0;
        HAL_TIM_PWM_Stop_DMA(&NP_TIM, NP_CHANNEL);
        return;
    }
    fill_led(&wr_buf[0], 0);
    if (NP_NUM_PIXELS > 1) {
        fill_led(&wr_buf[WR_BUF_LEN / 2], 1);
    }
    wr_buf_p = 2;
    HAL_TIM_PWM_Start_DMA(&NP_TIM, NP_CHANNEL, (uint32_t *)wr_buf, WR_BUF_LEN);
}

void HAL_TIM_PWM_PulseFinishedHalfCpltCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance != TIM15) return;
    if (wr_buf_p < NP_NUM_PIXELS) {
        fill_led(&wr_buf[0], wr_buf_p);
        wr_buf_p++;
    } else if (wr_buf_p < NP_NUM_PIXELS + 2) {
        for (uint_fast8_t i = 0; i < WR_BUF_LEN / 2; ++i) wr_buf[i] = 0;   /* reset */
        wr_buf_p++;
    }
}

void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance != TIM15) return;
    if (wr_buf_p < NP_NUM_PIXELS) {
        fill_led(&wr_buf[WR_BUF_LEN / 2], wr_buf_p);
        wr_buf_p++;
    } else if (wr_buf_p < NP_NUM_PIXELS + 2) {
        for (uint_fast8_t i = WR_BUF_LEN / 2; i < WR_BUF_LEN; ++i) wr_buf[i] = 0;
        wr_buf_p++;
    } else {
        wr_buf_p = 0;
        HAL_TIM_PWM_Stop_DMA(&NP_TIM, NP_CHANNEL);
    }
}
