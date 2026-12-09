/*
 * bsp_tof.h -- tache d'acquisition des deux VL53L0X (I2C2).
 *
 * Une mesure dure environ 20 ms : l'objet actif ne peut pas l'attendre.
 * Cette tache attend a sa place, puis poste a l'app :
 *   EVT_TOF      a chaque cycle (distances gauche et droite) ;
 *   EVT_CAN_SEEN quand une canette apparait, centree devant le robot ;
 *   EVT_EDGE     quand un capteur voit le vide (bord de la table).
 * Comme le debounce du TD, la tache ne signale que les changements.
 */
#ifndef BSP_TOF_H
#define BSP_TOF_H

#include <stdbool.h>
#include <stdint.h>

void bsp_tof_init(unsigned int task_priority);

/* Dernieres distances (mm), pour le shell. ready = false si echec d'init. */
void bsp_tof_get(uint16_t *left_mm, uint16_t *right_mm, bool *ready);

#endif
