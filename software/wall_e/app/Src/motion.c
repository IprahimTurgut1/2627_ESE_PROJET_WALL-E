/*
 * motion.c -- tache MOTION (priorite la plus haute, periode 10 ms).
 */
#include "motion.h"

#include <math.h>

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include "app.h"
#include "bsp.h"
#include "robot_config.h"

#define MOTION_PERIOD_MS        10
#define MOTION_DT_S             (MOTION_PERIOD_MS / 1000.0f)
#define MOTION_STACK_DEPTH      384
#define MOTION_QUEUE_LENGTH     4
#define FAULT_TICKS             3        /* 30 ms de nFAULT bas = defaut */
#define INTEG_LIMIT             500.0f   /* anti-emballement de l'integrale */

typedef enum { CMD_STOP, CMD_SPEED, CMD_MOVE, CMD_TURN, CMD_RESET_POSE } motion_cmd_type_t;

typedef struct {
    motion_cmd_type_t type;
    int32_t a;
    int32_t b;
    uint8_t id;                  /* numero du mouvement (MOVE, TURN) */
} motion_cmd_t;

typedef struct {
    TaskHandle_t task;
    QueueHandle_t cmds;
    motion_cmd_type_t mode;
    float v_set, w_set;          /* consignes : mm/s et rad/s */
    float target;                /* MOVE : mm a parcourir ; TURN : rad a tourner */
    float done;                  /* chemin deja parcouru (mm ou rad) */
    float integ[2];              /* integrales du PI, une par roue */
    uint8_t move_id;             /* mouvement en cours */
    uint8_t next_id;
    motion_pose_t pose;
} motion_t;

static motion_t motion;          /* singleton */

static void motion_task(void *unused);

static bool motion_post(motion_cmd_type_t type, int32_t a, int32_t b)
{
    motion_cmd_t cmd = { .type = type, .a = a, .b = b };
    return xQueueSend(motion.cmds, &cmd, 0) == pdPASS;
}

/* MOVE et TURN : numero unique, meme si le shell et l'app commandent */
static uint8_t motion_post_move(motion_cmd_type_t type, int32_t a)
{
    taskENTER_CRITICAL();
    if (++motion.next_id == 0) motion.next_id = 1;
    uint8_t id = motion.next_id;
    taskEXIT_CRITICAL();
    motion_cmd_t cmd = { .type = type, .a = a, .id = id };
    return (xQueueSend(motion.cmds, &cmd, 0) == pdPASS) ? id : 0;
}

void motion_init(unsigned int task_priority)
{
    motion.mode = CMD_STOP;
    motion.cmds = xQueueCreate(MOTION_QUEUE_LENGTH, sizeof(motion_cmd_t));
    configASSERT(motion.cmds != NULL);
    BaseType_t ok = xTaskCreate(motion_task, "MOTION", MOTION_STACK_DEPTH, NULL, task_priority, &motion.task);
    configASSERT(ok == pdPASS);
}

bool motion_set_speed(int32_t v, int32_t w) { return motion_post(CMD_SPEED, v, w); }
uint8_t motion_move(int32_t mm)             { return motion_post_move(CMD_MOVE, mm); }
uint8_t motion_turn(int32_t deg)            { return motion_post_move(CMD_TURN, deg); }
bool motion_stop(void)                      { return motion_post(CMD_STOP, 0, 0); }
bool motion_reset_pose(void)                { return motion_post(CMD_RESET_POSE, 0, 0); }

void motion_get_pose(motion_pose_t *pose)
{
    taskENTER_CRITICAL();
    *pose = motion.pose;
    taskEXIT_CRITICAL();
}

static void apply_cmd(const motion_cmd_t *cmd)
{
    if (cmd->type == CMD_RESET_POSE) {
        taskENTER_CRITICAL();
        motion.pose = (motion_pose_t){ 0 };
        taskEXIT_CRITICAL();
        return;
    }
    motion.mode = cmd->type;
    motion.move_id = cmd->id;
    motion.done = 0;
    motion.integ[0] = motion.integ[1] = 0;
    switch (cmd->type) {
    case CMD_STOP:
        motion.v_set = 0; motion.w_set = 0;
        break;
    case CMD_SPEED:
        motion.v_set = (float)cmd->a;
        motion.w_set = cmd->b / 1000.0f;
        break;
    case CMD_MOVE:
        motion.target = fabsf((float)cmd->a);
        motion.v_set = (cmd->a >= 0) ? CFG_MOVE_SPEED_MM_S : -CFG_MOVE_SPEED_MM_S;
        motion.w_set = 0;
        break;
    case CMD_TURN:
        motion.target = fabsf(cmd->a * (float)M_PI / 180.0f);
        motion.v_set = 0;
        motion.w_set = ((cmd->a >= 0) ? CFG_TURN_SPEED_MRAD_S : -CFG_TURN_SPEED_MRAD_S) / 1000.0f;
        break;
    default:
        break;
    }
}

/* PI de vitesse d'une roue, avec anticipation (feedforward) */
static int32_t wheel_pi(int wheel, float v_ref, float v_meas)
{
    float err = v_ref - v_meas;
    motion.integ[wheel] += err * MOTION_DT_S;
    if (motion.integ[wheel] >  INTEG_LIMIT) motion.integ[wheel] =  INTEG_LIMIT;
    if (motion.integ[wheel] < -INTEG_LIMIT) motion.integ[wheel] = -INTEG_LIMIT;
    float u = 1000.0f * v_ref / CFG_SPEED_MAX_MM_S + CFG_PI_KP * err + CFG_PI_KI * motion.integ[wheel];
    if (u > 1000.0f)  u = 1000.0f;
    if (u < -1000.0f) u = -1000.0f;
    return (int32_t)u;
}

static void motion_task(void *unused)
{
    (void)unused;
    motion_cmd_t cmd;
    int fault_count = 0;
    bool fault_sent = false;
    TickType_t last = xTaskGetTickCount();

    for (;;) {
        vTaskDelayUntil(&last, pdMS_TO_TICKS(MOTION_PERIOD_MS));

        while (xQueueReceive(motion.cmds, &cmd, 0) == pdPASS) {
            apply_cmd(&cmd);                   /* la derniere consigne gagne */
        }

        /* Mesures : codeurs -> mm parcourus par chaque roue */
        float dl = bsp_encoder_read_delta(BSP_WHEEL_LEFT)  / CFG_TICKS_PER_MM;
        float dr = bsp_encoder_read_delta(BSP_WHEEL_RIGHT) / CFG_TICKS_PER_MM;
        float ds = 0.5f * (dl + dr);
        float dth = (dr - dl) / CFG_WHEEL_BASE_MM;

        /* Odometrie */
        taskENTER_CRITICAL();
        float th_mid = motion.pose.theta_rad + 0.5f * dth;
        motion.pose.x_mm += ds * cosf(th_mid);
        motion.pose.y_mm += ds * sinf(th_mid);
        motion.pose.theta_rad += dth;
        if (motion.pose.theta_rad >  (float)M_PI) motion.pose.theta_rad -= 2.0f * (float)M_PI;
        if (motion.pose.theta_rad < -(float)M_PI) motion.pose.theta_rad += 2.0f * (float)M_PI;
        taskEXIT_CRITICAL();

        /* Fin de deplacement ou de rotation */
        if (motion.mode == CMD_MOVE || motion.mode == CMD_TURN) {
            motion.done += (motion.mode == CMD_MOVE) ? fabsf(ds) : fabsf(dth);
            if (motion.done >= motion.target) {
                uint8_t id = motion.move_id;
                apply_cmd(&(motion_cmd_t){ .type = CMD_STOP });
                app_post_event((app_event_t){ .type = EVT_MOVE_DONE, .data = id });
            }
        }

        /* Commande des roues */
        if (motion.mode == CMD_STOP) {
            bsp_motor_set(BSP_WHEEL_LEFT, 0);
            bsp_motor_set(BSP_WHEEL_RIGHT, 0);
        } else {
            float half = 0.5f * motion.w_set * CFG_WHEEL_BASE_MM;
            bsp_motor_set(BSP_WHEEL_LEFT,  wheel_pi(0, motion.v_set - half, dl / MOTION_DT_S));
            bsp_motor_set(BSP_WHEEL_RIGHT, wheel_pi(1, motion.v_set + half, dr / MOTION_DT_S));
        }

        /* Surveillance du DRV8833 */
        fault_count = bsp_motor_fault() ? fault_count + 1 : 0;
        if (fault_count >= FAULT_TICKS && !fault_sent) {
            fault_sent = true;
            app_post_event((app_event_t){ .type = EVT_FAULT, .data = FAULT_MOTOR });
        }
    }
}
