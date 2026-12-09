/*
 * motion.h -- asservissement des deux moteurs et odometrie.
 *
 * Tache periodique (10 ms) : elle lit les codeurs, met a jour la position
 * (x, y, theta), calcule un correcteur PI de vitesse par roue et commande
 * le DRV8833. Ses consignes arrivent par une file : les fonctions ci-dessous
 * ne bloquent jamais et peuvent etre appelees depuis l'objet actif.
 * A la fin d'un deplacement ou d'une rotation, elle poste EVT_MOVE_DONE.
 * Elle surveille aussi nFAULT et poste EVT_FAULT en cas de defaut.
 */
#ifndef MOTION_H
#define MOTION_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float x_mm, y_mm, theta_rad;     /* repere de depart : x devant, y a gauche */
} motion_pose_t;

void motion_init(unsigned int task_priority);

/* motion_move et motion_turn renvoient un numero de mouvement (1..255, 0 si
 * la file est pleine). EVT_MOVE_DONE porte ce numero dans data : l'app ne
 * reagit qu'a la fin du mouvement qu'elle attend. */
bool    motion_set_speed(int32_t v_mm_s, int32_t w_mrad_s); /* vitesse continue */
uint8_t motion_move(int32_t distance_mm);                   /* ligne droite, signe = sens */
uint8_t motion_turn(int32_t angle_deg);                     /* > 0 : vers la gauche */
bool motion_stop(void);
bool motion_reset_pose(void);                              /* origine = position actuelle */

void motion_get_pose(motion_pose_t *pose);

#endif /* MOTION_H */
