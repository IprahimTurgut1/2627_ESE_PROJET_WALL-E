#include "app_shell.h"

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include "FreeRTOS.h"
#include "task.h"

#include "shell.h"
#include "app.h"
#include "motion.h"
#include "bsp.h"
#include "bsp_uart.h"
#include "bsp_tof.h"
#include "bsp_color.h"
#include "bsp_power.h"
#include "robot_config.h"

#define SHELL_STACK_DEPTH  512

static h_shell_t h_shell;

static const char *color_name(color_t c)
{
    switch (c) {
    case COLOR_RED:   return "rouge";
    case COLOR_BLUE:  return "bleu";
    case COLOR_OTHER: return "autre";
    default:          return "inconnue";
    }
}

/* s : demarrer la mission */
static int sh_start(h_shell_t *h, int argc, char **argv)
{
    (void)h; (void)argc; (void)argv;
    app_post_event((app_event_t){ .type = EVT_START });
    return 0;
}

/* x : arreter, retour en ATTENTE */
static int sh_stop(h_shell_t *h, int argc, char **argv)
{
    (void)h; (void)argc; (void)argv;
    app_post_event((app_event_t){ .type = EVT_STOP });
    return 0;
}

/* e : etat de la machine a etats */
static int sh_state(h_shell_t *h, int argc, char **argv)
{
    (void)h; (void)argc; (void)argv;
    printf("Etat : %s\r\n", app_state_name());
    return 0;
}

/* d : distances des deux ToF */
static int sh_dist(h_shell_t *h, int argc, char **argv)
{
    (void)h; (void)argc; (void)argv;
    uint16_t l, r; bool ok;
    bsp_tof_get(&l, &r, &ok);
    if (!ok) { printf("ToF non initialises\r\n"); return -1; }
    printf("ToF gauche %u mm, droit %u mm\r\n", l, r);
    return 0;
}

/* c : derniere mesure du capteur de couleur (lance une mesure) */
static int sh_color(h_shell_t *h, int argc, char **argv)
{
    (void)h; (void)argc; (void)argv;
    bsp_color_request();
    vTaskDelay(pdMS_TO_TICKS(150));
    bsp_color_info_t ci;
    bsp_color_get_last(&ci);
    printf("Proximite %u | R %u G %u B %u C %u | couleur %s\r\n",
           ci.prox, ci.r, ci.g, ci.b, ci.c, color_name(ci.color));
    return 0;
}

/* b : batterie et chargeur */
static int sh_battery(h_shell_t *h, int argc, char **argv)
{
    (void)h; (void)argc; (void)argv;
    static const char *const chg[] = { "aucune", "precharge", "rapide", "terminee" };
    bsp_power_info_t p;
    bsp_power_get(&p);
    printf("Batterie %u mV, %d mA, %u %% | USB %s | charge %s | defauts 0x%02X\r\n",
           p.vbat_mv, p.current_ma, p.soc, p.usb ? "oui" : "non",
           chg[p.charge_state & 3], p.faults);
    return 0;
}

/* p : position estimee par l'odometrie */
static int sh_pose(h_shell_t *h, int argc, char **argv)
{
    (void)h; (void)argc; (void)argv;
    motion_pose_t p;
    motion_get_pose(&p);
    printf("x %d mm, y %d mm, theta %d deg\r\n",
           (int)p.x_mm, (int)p.y_mm, (int)lrintf(p.theta_rad * 180.0f / (float)M_PI));
    return 0;
}

/* m <v mm/s> <w mrad/s> : vitesse ; m sans argument : arret */
static int sh_motor(h_shell_t *h, int argc, char **argv)
{
    (void)h;
    if (argc < 3) { motion_stop(); printf("Arret\r\n"); return 0; }
    motion_set_speed(atoi(argv[1]), atoi(argv[2]));
    return 0;
}

/* a <mm> : avancer (ou reculer si negatif) */
static int sh_move(h_shell_t *h, int argc, char **argv)
{
    (void)h;
    if (argc < 2) { printf("usage : a <mm>\r\n"); return -1; }
    motion_move(atoi(argv[1]));
    return 0;
}

/* t <deg> : tourner sur place (> 0 vers la gauche) */
static int sh_turn(h_shell_t *h, int argc, char **argv)
{
    (void)h;
    if (argc < 2) { printf("usage : t <deg>\r\n"); return -1; }
    motion_turn(atoi(argv[1]));
    return 0;
}

/* g o | g f | g <deg> : barriere ouverte, fermee, ou angle */
static int sh_gate(h_shell_t *h, int argc, char **argv)
{
    (void)h;
    if (argc < 2) { printf("usage : g o | g f | g <deg>\r\n"); return -1; }
    if (argv[1][0] == 'o')      bsp_servo_set_deg(CFG_BARRIER_OPEN_DEG);
    else if (argv[1][0] == 'f') bsp_servo_set_deg(CFG_BARRIER_CLOSED_DEG);
    else                        bsp_servo_set_deg(atoi(argv[1]));
    return 0;
}

/* n <r> <g> <b> : couleur de l'anneau NeoPixel */
static int sh_neopixel(h_shell_t *h, int argc, char **argv)
{
    (void)h;
    if (argc < 4) { printf("usage : n <r> <g> <b>\r\n"); return -1; }
    bsp_neopixel_set((uint8_t)atoi(argv[1]), (uint8_t)atoi(argv[2]), (uint8_t)atoi(argv[3]));
    return 0;
}

/* k : etat des taches (pile restante, en mots) */
static int sh_tasks(h_shell_t *h, int argc, char **argv)
{
    (void)h; (void)argc; (void)argv;
    printf("Tas libre : %u octets (minimum atteint %u)\r\n",
           (unsigned)xPortGetFreeHeapSize(), (unsigned)xPortGetMinimumEverFreeHeapSize());
    return 0;
}

static void shell_task(void *unused)
{
    (void)unused;
    h_shell.drv.transmit = bsp_uart_transmit;
    h_shell.drv.receive = bsp_uart_receive;

    shell_init(&h_shell);
    shell_add(&h_shell, 's', sh_start,    "Demarrer la mission");
    shell_add(&h_shell, 'x', sh_stop,     "Arreter (retour en ATTENTE)");
    shell_add(&h_shell, 'e', sh_state,    "Etat de la machine a etats");
    shell_add(&h_shell, 'd', sh_dist,     "Distances des deux ToF");
    shell_add(&h_shell, 'c', sh_color,    "Mesure de couleur et proximite");
    shell_add(&h_shell, 'b', sh_battery,  "Batterie et chargeur");
    shell_add(&h_shell, 'p', sh_pose,     "Position (odometrie)");
    shell_add(&h_shell, 'm', sh_motor,    "m <v mm/s> <w mrad/s> : vitesse");
    shell_add(&h_shell, 'a', sh_move,     "a <mm> : avancer");
    shell_add(&h_shell, 't', sh_turn,     "t <deg> : tourner");
    shell_add(&h_shell, 'g', sh_gate,     "g o|f|<deg> : barriere");
    shell_add(&h_shell, 'n', sh_neopixel, "n <r> <g> <b> : NeoPixel");
    shell_add(&h_shell, 'k', sh_tasks,    "Memoire libre");

    shell_run(&h_shell);                  /* ne revient jamais */
}

void app_shell_init(unsigned int task_priority)
{
    BaseType_t ok = xTaskCreate(shell_task, "SHELL", SHELL_STACK_DEPTH, NULL, task_priority, NULL);
    configASSERT(ok == pdPASS);
}
