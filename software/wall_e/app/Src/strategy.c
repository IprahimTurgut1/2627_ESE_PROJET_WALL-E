/*
 * strategy.c -- machine a etats du robot.
 *
 * Regles :
 *  - une transition passe toujours par strategy_enter(), qui execute
 *    l'action d'entree du nouvel etat ;
 *  - les evenements de securite sont traites avant ceux de la mission ;
 *  - chaque temporisation a son propre timer : un EVT_TIMER en retard
 *    (deja dans la file) ne peut pas declencher la mauvaise transition ;
 *  - aucun appel bloquant ici (on est dans la tache de l'objet actif).
 *
 * Notation du cours : evenement [garde] / action.
 */
#include "strategy.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "bsp.h"
#include "bsp_color.h"
#include "motion.h"
#include "robot_config.h"

/* Un timer par usage (APP_TIMER_COUNT = 4) */
#define T_SEARCH    0       /* RECHERCHE : fin de la rotation */
#define T_APPROACH  1       /* APPROCHE  : canette perdue */
#define T_COLOR     2       /* IDENTIFICATION : pas de reponse du capteur */
#define T_BARRIER   3       /* CAPTURE, LIBERATION : manoeuvre de la barriere */

static const char *const names[ST_COUNT] = {
    "INIT", "ATTENTE", "RECHERCHE", "APPROCHE", "IDENTIFICATION", "CAPTURE",
    "TRANSPORT", "LIBERATION", "RECUL", "REJET", "EVITEMENT", "BATTERIE_FAIBLE", "ERREUR",
};

const char *strategy_state_name(strategy_state_t st)
{
    return (st < ST_COUNT) ? names[st] : "?";
}

static void strategy_enter(strategy_t *s, strategy_state_t next);

static void barrier_open(void)  { bsp_servo_set_deg(CFG_BARRIER_OPEN_DEG); }
static void barrier_close(void) { bsp_servo_set_deg(CFG_BARRIER_CLOSED_DEG); }

static void timer_start(strategy_t *s, int id, uint32_t ms)
{
    app_timer_start(s->timers, id, bsp_get_tick_ms() + ms);
}

static void timers_stop(strategy_t *s)
{
    for (int i = 0; i < APP_TIMER_COUNT; i++) {
        app_timer_stop(s->timers, i);
    }
}

static bool is_timer(const app_event_t *evt, int id)
{
    return evt->type == EVT_TIMER && evt->data == id;
}

static bool is_wanted(color_t c)
{
    return c == COLOR_RED || c == COLOR_BLUE;
}

/* Etats ou le robot avance : un bord de table devant est dangereux */
static bool is_moving_state(strategy_state_t st)
{
    return st == ST_RECHERCHE || st == ST_APPROCHE || st == ST_TRANSPORT;
}

/* Deplacements : on retient le numero du mouvement attendu */
static void move(strategy_t *s, int32_t mm)   { s->move_id = motion_move(mm); }
static void turn(strategy_t *s, int32_t deg)  { s->move_id = motion_turn(deg); }

static bool is_move_done(const strategy_t *s, const app_event_t *evt)
{
    return evt->type == EVT_MOVE_DONE && evt->data == s->move_id;
}

/* Distance du robot au centre d'une zone */
static float zone_distance(color_t c)
{
    motion_pose_t p;
    motion_get_pose(&p);
    float zx = (c == COLOR_RED) ? CFG_ZONE_RED_X_MM : CFG_ZONE_BLUE_X_MM;
    float zy = (c == COLOR_RED) ? CFG_ZONE_RED_Y_MM : CFG_ZONE_BLUE_Y_MM;
    return sqrtf((zx - p.x_mm) * (zx - p.x_mm) + (zy - p.y_mm) * (zy - p.y_mm));
}

/* Garde [hors des zones] : une canette vue dans une zone est deja deposee */
static bool outside_zones(void)
{
    return zone_distance(COLOR_RED) > CFG_ZONE_RADIUS_MM
        && zone_distance(COLOR_BLUE) > CFG_ZONE_RADIUS_MM;
}

/* Couleur de l'anneau NeoPixel selon l'etat */
static void show_state(strategy_state_t st)
{
    switch (st) {
    case ST_ATTENTE:         bsp_neopixel_set(0, 0, 40);   break;   /* bleu faible */
    case ST_RECHERCHE:
    case ST_APPROCHE:        bsp_neopixel_set(0, 40, 0);   break;   /* vert */
    case ST_IDENTIFICATION:
    case ST_CAPTURE:
    case ST_TRANSPORT:
    case ST_LIBERATION:
    case ST_RECUL:           bsp_neopixel_set(40, 40, 0);  break;   /* jaune */
    case ST_REJET:
    case ST_EVITEMENT:       bsp_neopixel_set(40, 10, 0);  break;   /* orange */
    case ST_BATTERIE_FAIBLE:
    case ST_ERREUR:          bsp_neopixel_set(60, 0, 0);   break;   /* rouge */
    default:                 bsp_neopixel_set(0, 0, 0);    break;
    }
}

/* TRANSPORT : rotation vers la zone de la couleur, puis ligne droite.
 * La position vient de l'odometrie (motion), origine au point de depart. */
static void transport_step(strategy_t *s)
{
    motion_pose_t p;
    motion_get_pose(&p);
    float zx = (s->can_color == COLOR_RED) ? CFG_ZONE_RED_X_MM : CFG_ZONE_BLUE_X_MM;
    float zy = (s->can_color == COLOR_RED) ? CFG_ZONE_RED_Y_MM : CFG_ZONE_BLUE_Y_MM;
    float dx = zx - p.x_mm, dy = zy - p.y_mm;

    if (s->step == 0) {
        float a = atan2f(dy, dx) - p.theta_rad;
        while (a >  (float)M_PI) a -= 2.0f * (float)M_PI;
        while (a < -(float)M_PI) a += 2.0f * (float)M_PI;
        int32_t deg = (int32_t)lrintf(a * 180.0f / (float)M_PI);
        if (abs(deg) < 3) {
            s->step = 1;               /* deja dans l'axe : on avance directement */
        } else {
            turn(s, deg);
            return;
        }
    }
    float d = sqrtf(dx * dx + dy * dy) - CFG_ZONE_STOP_MM;
    move(s, d > 1.0f ? (int32_t)d : 1);
}

/* Actions d'entree : ce que fait le robot en arrivant dans un etat */
static void strategy_enter(strategy_t *s, strategy_state_t next)
{
    if (next != s->state) {
        printf("[APP] %s -> %s\r\n", strategy_state_name(s->state), strategy_state_name(next));
    }
    s->state = next;
    s->step = 0;
    s->move_id = 0;
    timers_stop(s);
    show_state(next);

    switch (next) {
    case ST_INIT:
        barrier_open();
        motion_stop();
        bsp_color_watch(false);
        strategy_enter(s, ST_ATTENTE);
        break;

    case ST_ATTENTE:
        motion_stop();
        barrier_open();
        bsp_color_watch(false);
        bsp_led_status(true);
        break;

    case ST_RECHERCHE:
        s->can_color = COLOR_UNKNOWN;
        barrier_open();
        bsp_led_status(false);
        motion_set_speed(0, 800);                      /* rotation sur place, mrad/s */
        timer_start(s, T_SEARCH, CFG_SEARCH_TURN_MS);
        break;

    case ST_APPROCHE:
        bsp_color_watch(true);                         /* proximite au fond du U */
        motion_set_speed((int32_t)CFG_APPROACH_SPEED_MM_S, 0);
        timer_start(s, T_APPROACH, CFG_APPROACH_TIMEOUT_MS);
        break;

    case ST_IDENTIFICATION:
        bsp_color_watch(false);
        motion_stop();
        bsp_color_request();                           /* reponse : EVT_COLOR */
        timer_start(s, T_COLOR, CFG_COLOR_TIMEOUT_MS);
        break;

    case ST_CAPTURE:
        barrier_close();
        timer_start(s, T_BARRIER, CFG_BARRIER_MOVE_MS);
        break;

    case ST_TRANSPORT:
        transport_step(s);
        break;

    case ST_LIBERATION:
        motion_stop();
        barrier_open();
        timer_start(s, T_BARRIER, CFG_BARRIER_MOVE_MS);
        break;

    case ST_RECUL:
    case ST_REJET:
    case ST_EVITEMENT:
        bsp_color_watch(false);
        move(s, -CFG_BACKUP_MM);
        break;

    case ST_BATTERIE_FAIBLE:
    case ST_ERREUR:
        bsp_color_watch(false);
        motion_stop();
        bsp_motor_enable(false);
        barrier_open();
        break;

    default:
        break;
    }
}

void strategy_init(strategy_t *s, app_timers_t *timers)
{
    s->state = ST_INIT;
    s->resume_state = ST_RECHERCHE;
    s->step = 0;
    s->can_color = COLOR_UNKNOWN;
    s->tof_left = s->tof_right = 0xFFFF;
    s->timers = timers;
}

void strategy_start(strategy_t *s)
{
    strategy_enter(s, ST_INIT);
}

/* Evenements valables dans (presque) tous les etats, traites en premier.
 * Renvoie true si l'evenement a ete consomme. */
static bool strategy_safety(strategy_t *s, const app_event_t *evt)
{
    switch (evt->type) {
    case EVT_FAULT:                                      /* EVT_FAULT / tout couper */
        if (s->state != ST_ERREUR) {
            printf("[APP] defaut %s\r\n", evt->data == FAULT_MOTOR ? "moteurs (nFAULT)" : "chargeur (boost)");
            strategy_enter(s, ST_ERREUR);
        }
        return true;

    case EVT_BATTERY:                                    /* EVT_BATTERY [charge < 15 %] */
        if (evt->data < CFG_BATTERY_LOW_PCT && s->state != ST_ERREUR
            && s->state != ST_BATTERIE_FAIBLE) {
            strategy_enter(s, ST_BATTERIE_FAIBLE);
            return true;
        }
        return false;

    case EVT_STOP:                                       /* shell : retour en ATTENTE */
        if (s->state != ST_ERREUR) {
            bsp_motor_enable(true);
            strategy_enter(s, ST_ATTENTE);
        }
        return true;

    case EVT_TOF:                                        /* memoriser les distances */
        s->tof_left = TOF_LEFT_MM(evt->data);
        s->tof_right = TOF_RIGHT_MM(evt->data);
        return false;

    case EVT_EDGE:                                       /* EVT_EDGE [en mouvement] */
        if (!is_moving_state(s->state)) {
            return false;
        }
        /* EVT_EDGE [transport, zone proche] : la zone est au bord, on depose */
        if (s->state == ST_TRANSPORT && zone_distance(s->can_color) < CFG_ZONE_NEAR_MM) {
            strategy_enter(s, ST_LIBERATION);
            return true;
        }
        /* Apres l'evitement, seul le transport reprend ; sinon on recherche */
        s->resume_state = (s->state == ST_TRANSPORT) ? ST_TRANSPORT : ST_RECHERCHE;
        strategy_enter(s, ST_EVITEMENT);
        return true;

    default:
        return false;
    }
}

void strategy_handle_event(strategy_t *s, const app_event_t *evt)
{
    if (strategy_safety(s, evt)) {
        return;
    }

    switch (s->state) {
    case ST_INIT:
        break;

    case ST_ATTENTE:
        if (evt->type == EVT_START) {
            motion_reset_pose();                         /* point de depart = origine */
            strategy_enter(s, ST_RECHERCHE);
        }
        break;

    case ST_RECHERCHE:
        if (evt->type == EVT_CAN_SEEN && outside_zones()) {   /* EVT_CAN_SEEN [hors des zones] */
            strategy_enter(s, ST_APPROCHE);
        } else if (is_timer(evt, T_SEARCH)) {            /* rien vu : on avance un peu */
            s->step = 1;
            move(s, CFG_SEARCH_STEP_MM);
        } else if (is_move_done(s, evt) && s->step == 1) {
            s->step = 0;                                 /* et on tourne a nouveau */
            motion_set_speed(0, 800);
            timer_start(s, T_SEARCH, CFG_SEARCH_TURN_MS);
        }
        break;

    case ST_APPROCHE:
        if (evt->type == EVT_TOF) {                      /* EVT_TOF / se recentrer */
            int32_t err = (int32_t)s->tof_right - (int32_t)s->tof_left;
            if (s->tof_left < CFG_EDGE_MM && s->tof_right < CFG_EDGE_MM) {
                motion_set_speed((int32_t)CFG_APPROACH_SPEED_MM_S,
                                 (int32_t)(CFG_APPROACH_K_ALIGN * err));
            }
        } else if (evt->type == EVT_CAN_INSIDE) {
            strategy_enter(s, ST_IDENTIFICATION);
        } else if (is_timer(evt, T_APPROACH)) {
            strategy_enter(s, ST_RECHERCHE);             /* canette perdue */
        }
        break;

    case ST_IDENTIFICATION:
        if (evt->type == EVT_COLOR) {
            s->can_color = (color_t)evt->data;
            printf("[APP] couleur : %s\r\n", s->can_color == COLOR_RED ? "rouge" :
                   s->can_color == COLOR_BLUE ? "bleu" : s->can_color == COLOR_OTHER ? "autre" : "inconnue");
            /* EVT_COLOR [rouge ou bleu] / fermer ; EVT_COLOR [autre] / reculer */
            strategy_enter(s, is_wanted(s->can_color) ? ST_CAPTURE : ST_REJET);
        } else if (is_timer(evt, T_COLOR)) {
            strategy_enter(s, ST_REJET);
        }
        break;

    case ST_CAPTURE:
        if (is_timer(evt, T_BARRIER)) {                  /* barriere fermee */
            strategy_enter(s, ST_TRANSPORT);
        }
        break;

    case ST_TRANSPORT:
        if (evt->type == EVT_CAN_SEEN && CFG_TRANSPORT_AVOID_CANS
            && zone_distance(s->can_color) > CFG_ZONE_RADIUS_MM) {   /* canette devant : obstacle */
            s->resume_state = ST_TRANSPORT;
            strategy_enter(s, ST_EVITEMENT);
        } else if (is_move_done(s, evt)) {
            if (s->step == 0) {                          /* [rotation terminee] / avancer */
                s->step = 1;
                transport_step(s);
            } else {                                     /* [arrivee] */
                strategy_enter(s, ST_LIBERATION);
            }
        }
        break;

    case ST_LIBERATION:
        if (is_timer(evt, T_BARRIER)) {                  /* barriere ouverte */
            strategy_enter(s, ST_RECUL);
        }
        break;

    case ST_RECUL:
    case ST_REJET:
    case ST_EVITEMENT:
        if (is_move_done(s, evt)) {
            if (s->step == 0) {                          /* [recul termine] / tourner */
                s->step = 1;
                turn(s, CFG_ESCAPE_DEG);
            } else if (s->state == ST_EVITEMENT) {       /* [rotation terminee] */
                strategy_enter(s, s->resume_state);
            } else {
                strategy_enter(s, ST_RECHERCHE);
            }
        }
        break;

    case ST_BATTERIE_FAIBLE:
        if ((evt->type == EVT_USB && evt->data == 1)     /* EVT_USB [branche] */
            || (evt->type == EVT_BATTERY && evt->data >= CFG_BATTERY_LOW_PCT + 5)) {
            bsp_motor_enable(true);
            strategy_enter(s, ST_ATTENTE);
        }
        break;

    case ST_ERREUR:
    default:
        break;                                           /* sortie par reset */
    }
}
