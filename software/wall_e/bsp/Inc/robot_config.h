/*
 * robot_config.h -- tous les parametres a regler sur le robot, au meme endroit.
 *
 * Les valeurs ci-dessous sont des valeurs de depart. Chacune se mesure ou se
 * regle sur la table avec les commandes du shell (voir app_shell.c).
 */
#ifndef ROBOT_CONFIG_H
#define ROBOT_CONFIG_H

/* ---- Mecanique (a mesurer) ------------------------------------------------ */
#define CFG_TICKS_PER_MM          10.0f    /* impulsions codeur par mm de roue */
#define CFG_WHEEL_BASE_MM         140.0f   /* entraxe des deux roues */
#define CFG_MOTOR_RIGHT_INVERT    1        /* moteur droit monte en miroir */
#define CFG_ENCODER_RIGHT_INVERT  1        /* codeur droit monte en miroir */
#define CFG_MOTOR_LEFT_INVERT     0
#define CFG_ENCODER_LEFT_INVERT   0

/* ---- Asservissement de vitesse (motion) ----------------------------------- */
#define CFG_SPEED_MAX_MM_S        400.0f   /* vitesse a 100 % de PWM (feedforward) */
#define CFG_PI_KP                 1.5f     /* permille par mm/s d'erreur */
#define CFG_PI_KI                 8.0f     /* permille par mm d'erreur integree */
#define CFG_MOVE_SPEED_MM_S       150.0f   /* vitesse des deplacements en ligne droite */
#define CFG_TURN_SPEED_MRAD_S     1500.0f  /* vitesse des rotations sur place */

/* ---- Barriere (servomoteur, impulsion de 1 a 2 ms) ------------------------ */
#define CFG_BARRIER_OPEN_DEG      90
#define CFG_BARRIER_CLOSED_DEG    0
#define CFG_BARRIER_MOVE_MS       500      /* temps de manoeuvre */

/* ---- Capteurs de distance (inclines vers l'avant et vers le bas) ----------
 * Sur une table vide, les deux ToF voient la table a environ TABLE_MM.
 *  - une canette devant le robot donne une distance plus courte ;
 *  - au bord de la table, la distance devient beaucoup plus longue. */
#define CFG_TOF_PERIOD_MS         50
#define CFG_TOF_BUDGET_US         20000    /* duree d'une mesure */
#define CFG_CAN_SEEN_MM           170      /* en dessous : objet devant */
#define CFG_CAN_ALIGN_TOL_MM      40       /* |gauche - droite| : canette centree */
#define CFG_EDGE_MM               300      /* au-dessus : bord de la table */

/* ---- Capteur de couleur, au fond du logement en U ------------------------- */
#define CFG_PROX_CAN_INSIDE       50       /* proximite : canette au fond du U */
#define CFG_COLOR_RED_PCT         38.0f    /* part du rouge pour une canette rouge */
#define CFG_COLOR_BLUE_PCT        35.0f    /* part du bleu pour une canette bleue */
#define CFG_COLOR_MIN_CLEAR       20       /* lumiere minimale pour decider */

/* ---- Energie --------------------------------------------------------------- */
#define CFG_BATTERY_LOW_PCT       15
#define CFG_BATTERY_PRESENT_MV    2500     /* en dessous : pas de batterie */

/* ---- Strategie ------------------------------------------------------------- */
#define CFG_SEARCH_TURN_MS        6000     /* rotation avant d'avancer un peu */
#define CFG_SEARCH_STEP_MM        250      /* avance entre deux rotations */
#define CFG_APPROACH_SPEED_MM_S   120.0f
#define CFG_APPROACH_K_ALIGN      8.0f     /* mrad/s par mm d'ecart gauche-droite */
#define CFG_APPROACH_TIMEOUT_MS   8000
#define CFG_COLOR_TIMEOUT_MS      1000
#define CFG_BACKUP_MM             150      /* recul apres depot ou rejet */
#define CFG_ESCAPE_DEG            120      /* rotation apres un recul */

/* Zones de depot, en mm, dans le repere de depart du robot
 * (x vers l'avant, y vers la gauche, origine au point de depart). */
#define CFG_ZONE_RED_X_MM         600.0f
#define CFG_ZONE_RED_Y_MM         400.0f
#define CFG_ZONE_BLUE_X_MM        600.0f
#define CFG_ZONE_BLUE_Y_MM        -400.0f
#define CFG_ZONE_STOP_MM          50.0f    /* on s'arrete un peu avant le centre */
#define CFG_ZONE_RADIUS_MM        150.0f   /* dans ce rayon : canettes deja deposees, ignorees */
#define CFG_ZONE_NEAR_MM          250.0f   /* bord de table vu a moins de cette distance de la
                                              zone : on considere la zone atteinte */

/* Pendant le transport, une canette vue devant est un obstacle. Mettre 0 si
 * les ToF voient la canette capturee dans le U (a verifier une fois la
 * mecanique montee). */
#define CFG_TRANSPORT_AVOID_CANS  1

#endif /* ROBOT_CONFIG_H */
