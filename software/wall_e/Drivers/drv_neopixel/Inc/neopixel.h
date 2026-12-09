/*
 * neopixel.h -- anneau NeoPixel WS2812B sur TIM15_CH1 (PB14) avec DMA.
 *
 * Repris du driver neopixel.c des TD (drv_bidule), adapte a notre carte :
 * TIM15 au lieu de TIM2, tampon DMA en demi-mots (configuration CubeMX du
 * canal DMA1_Channel1 : HALFWORD), periode fixee a 1,25 us a l'initialisation.
 */
#ifndef NEOPIXEL_H
#define NEOPIXEL_H

#include <stdint.h>

#define NP_NUM_PIXELS  12          /* nombre de LED de l'anneau : a adapter */

void np_init(void);
void np_led_set_RGB(uint8_t index, uint8_t r, uint8_t g, uint8_t b);
void np_led_set_all_RGB(uint8_t r, uint8_t g, uint8_t b);
void np_led_render(void);

#endif
