/*
 * bsp_color.h -- tache de l'APDS-9960 (I2C2), place au fond du logement en U.
 *
 * Deux usages, commandes par notification (ne bloquent jamais l'appelant) :
 *   bsp_color_watch(true) : surveillance de la proximite toutes les 50 ms ;
 *                           EVT_CAN_INSIDE quand une canette entre dans le U.
 *   bsp_color_request()   : lecture des canaux RGBC ; EVT_COLOR en retour
 *                           (rouge, bleu, autre ou inconnue).
 * Meme schema que la tache d'affichage du TD4.
 */
#ifndef BSP_COLOR_H
#define BSP_COLOR_H

#include <stdbool.h>
#include <stdint.h>
#include "events.h"

typedef struct {
    uint8_t prox;
    uint16_t r, g, b, c;
    color_t color;
} bsp_color_info_t;

void bsp_color_init(unsigned int task_priority);
void bsp_color_watch(bool on);
void bsp_color_request(void);

/* Pour le shell : derniere mesure faite par la tache. */
void bsp_color_get_last(bsp_color_info_t *info);

#endif
