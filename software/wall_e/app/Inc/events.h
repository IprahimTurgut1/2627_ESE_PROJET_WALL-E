/*
 * events.h -- evenements recus par l'objet actif app.
 *
 * Meme principe que le TD4 : un evenement = un type + une donnee 32 bits.
 * Les taches de la BSP, la tache motion, les timers et le shell postent ces
 * evenements ; l'app les traite un par un, jusqu'au bout, sans jamais bloquer.
 */
#ifndef APP_EVENTS_H
#define APP_EVENTS_H

#include <stdint.h>

typedef enum {
    EVT_TIMER,          /* data : identifiant du timer (app_timers) */
    EVT_START,          /* shell : commande "s" */
    EVT_STOP,           /* shell : commande "x" */
    EVT_TOF,            /* data : TOF_PACK(gauche, droite) en mm */
    EVT_CAN_SEEN,       /* bsp_tof : canette centree devant (gauche ~ droite) */
    EVT_EDGE,           /* bsp_tof : bord de la table */
    EVT_CAN_INSIDE,     /* bsp_color : canette au fond du logement en U */
    EVT_COLOR,          /* bsp_color, data : color_t */
    EVT_MOVE_DONE,      /* motion : deplacement ou rotation termine */
    EVT_BATTERY,        /* bsp_power, data : charge en % */
    EVT_USB,            /* bsp_power, data : 1 USB branche, 0 debranche */
    EVT_FAULT,          /* data : fault_source_t */
} app_event_type_t;

typedef struct {
    app_event_type_t type;
    int32_t data;
} app_event_t;

/* EVT_TOF : distance gauche dans les 16 bits de poids fort, droite dans les
 * 16 bits de poids faible. */
#define TOF_PACK(left_mm, right_mm) \
    ((int32_t)(((uint32_t)(left_mm) << 16) | ((uint32_t)(right_mm) & 0xFFFFu)))
#define TOF_LEFT_MM(data)   ((uint16_t)(((uint32_t)(data) >> 16) & 0xFFFFu))
#define TOF_RIGHT_MM(data)  ((uint16_t)((uint32_t)(data) & 0xFFFFu))

/* Seules les canettes rouges et bleues sont ramassees. */
typedef enum { COLOR_UNKNOWN = 0, COLOR_RED, COLOR_BLUE, COLOR_OTHER } color_t;

typedef enum { FAULT_MOTOR = 1, FAULT_CHARGER = 2 } fault_source_t;

#endif /* APP_EVENTS_H */
