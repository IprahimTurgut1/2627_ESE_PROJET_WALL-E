/*
 * strategy.h -- machine a etats du robot (voir le README).
 *
 * Le robot fait entrer une canette dans le logement en U a l'avant et lit sa
 * couleur avec l'APDS-9960 place au fond du U :
 *   - rouge ou bleue : le servomoteur ferme la barriere, le robot amene la
 *     canette dans la zone de sa couleur, ouvre la barriere et recule ;
 *   - autre couleur : c'est un obstacle, le robot recule et s'ecarte.
 * Meme forme que time_bomb du TD4 : une structure d'etat et une fonction
 * handle_event appelee par l'objet actif pour chaque evenement.
 */
#ifndef STRATEGY_H
#define STRATEGY_H

#include <stdint.h>
#include "events.h"
#include "app_timers.h"

typedef enum {
    ST_INIT,
    ST_ATTENTE,
    ST_RECHERCHE,         /* tourne, puis avance un peu, pour trouver une canette */
    ST_APPROCHE,          /* avance en se recentrant, la canette entre dans le U */
    ST_IDENTIFICATION,    /* lit la couleur, barriere encore ouverte */
    ST_CAPTURE,           /* ferme la barriere (rouge ou bleue) */
    ST_TRANSPORT,         /* va vers la zone de la couleur */
    ST_LIBERATION,        /* ouvre la barriere */
    ST_RECUL,             /* recule et tourne, la canette reste dans la zone */
    ST_REJET,             /* canette d'une autre couleur : recule et tourne */
    ST_EVITEMENT,         /* bord de table ou obstacle pendant le transport */
    ST_BATTERIE_FAIBLE,
    ST_ERREUR,
    ST_COUNT
} strategy_state_t;

typedef struct {
    strategy_state_t state;
    strategy_state_t resume_state;  /* etat a reprendre apres EVITEMENT */
    uint8_t step;                   /* sous-etape (recul / rotation, rotation / avance) */
    uint8_t move_id;                /* mouvement attendu (EVT_MOVE_DONE) */
    color_t can_color;
    uint16_t tof_left, tof_right;   /* dernieres distances */
    app_timers_t *timers;
} strategy_t;

void strategy_init(strategy_t *s, app_timers_t *timers);
void strategy_start(strategy_t *s);
void strategy_handle_event(strategy_t *s, const app_event_t *evt);
const char *strategy_state_name(strategy_state_t st);

#endif /* STRATEGY_H */
