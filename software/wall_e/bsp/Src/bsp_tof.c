#include "bsp_tof.h"

#include <stdio.h>
#include <stdlib.h>

#include "FreeRTOS.h"
#include "task.h"

#include "main.h"
#include "i2c.h"

#include "app.h"
#include "bsp_i2c.h"
#include "robot_config.h"
#include "vl53l0x.h"

#define TOF_STACK_DEPTH   384
#define TOF_LEFT_ADDR     0x30          /* nouvelle adresse du capteur gauche */

enum { LEFT = 0, RIGHT = 1 };

static vl53l0x_t tof[2];
static volatile uint16_t last_mm[2] = { 0xFFFF, 0xFFFF };
static volatile bool tof_ready = false;

static void tof_task(void *unused);

void bsp_tof_init(unsigned int task_priority)
{
    BaseType_t ok = xTaskCreate(tof_task, "TOF", TOF_STACK_DEPTH, NULL, task_priority, NULL);
    configASSERT(ok == pdPASS);
}

void bsp_tof_get(uint16_t *left_mm, uint16_t *right_mm, bool *ready)
{
    *left_mm = last_mm[LEFT];
    *right_mm = last_mm[RIGHT];
    *ready = tof_ready;
}

/* Les deux capteurs demarrent a l'adresse 0x29 : on les met tous deux en
 * reset, on reveille le gauche et on lui donne 0x30, puis on reveille le
 * droit, qui garde 0x29. */
static bool tof_setup(void)
{
    bool ok = true;

    HAL_GPIO_WritePin(TOF_L_XSHUT_GPIO_Port, TOF_L_XSHUT_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(TOF_R_XSHUT_GPIO_Port, TOF_R_XSHUT_Pin, GPIO_PIN_RESET);
    vTaskDelay(pdMS_TO_TICKS(10));

    HAL_GPIO_WritePin(TOF_L_XSHUT_GPIO_Port, TOF_L_XSHUT_Pin, GPIO_PIN_SET);
    vTaskDelay(pdMS_TO_TICKS(5));
    bsp_i2c_lock(BSP_I2C_SENSORS, UINT32_MAX);
    tof[LEFT].hi2c = &hi2c2;
    tof[LEFT].addr = VL53L0X_ADDR_DEFAULT;
    ok &= (vl53l0x_set_address(&tof[LEFT], TOF_LEFT_ADDR) == 0);
    ok &= (vl53l0x_init(&tof[LEFT], &hi2c2, TOF_LEFT_ADDR) == 0);
    ok &= (vl53l0x_set_timing_budget(&tof[LEFT], CFG_TOF_BUDGET_US) == 0);
    bsp_i2c_unlock(BSP_I2C_SENSORS);

    HAL_GPIO_WritePin(TOF_R_XSHUT_GPIO_Port, TOF_R_XSHUT_Pin, GPIO_PIN_SET);
    vTaskDelay(pdMS_TO_TICKS(5));
    bsp_i2c_lock(BSP_I2C_SENSORS, UINT32_MAX);
    ok &= (vl53l0x_init(&tof[RIGHT], &hi2c2, VL53L0X_ADDR_DEFAULT) == 0);
    ok &= (vl53l0x_set_timing_budget(&tof[RIGHT], CFG_TOF_BUDGET_US) == 0);
    bsp_i2c_unlock(BSP_I2C_SENSORS);

    return ok;
}

static uint16_t tof_read(int side)
{
    bsp_i2c_lock(BSP_I2C_SENSORS, UINT32_MAX);
    uint16_t mm = vl53l0x_read_mm(&tof[side]);        /* bloque ~20 ms : permis ici */
    bsp_i2c_unlock(BSP_I2C_SENSORS);
    return mm;
}

static void tof_task(void *unused)
{
    (void)unused;
    bool can_seen = false;
    bool edge = false;

    tof_ready = tof_setup();
    printf("TOF : %s\r\n", tof_ready ? "deux capteurs prets (0x30 et 0x29)" : "ECHEC d'initialisation");
    if (!tof_ready) {
        vTaskDelete(NULL);
    }

    TickType_t last = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&last, pdMS_TO_TICKS(CFG_TOF_PERIOD_MS));

        uint16_t l = tof_read(LEFT);
        uint16_t r = tof_read(RIGHT);
        if (l == VL53L0X_ERROR || r == VL53L0X_ERROR) {
            continue;
        }
        last_mm[LEFT] = l;
        last_mm[RIGHT] = r;
        app_post_event((app_event_t){ .type = EVT_TOF, .data = TOF_PACK(l, r) });

        /* Canette : les deux capteurs voient un objet proche, a la meme distance */
        bool seen = (l < CFG_CAN_SEEN_MM) && (r < CFG_CAN_SEEN_MM)
                    && (abs((int)l - (int)r) < CFG_CAN_ALIGN_TOL_MM);
        if (seen && !can_seen) {
            app_post_event((app_event_t){ .type = EVT_CAN_SEEN });
        }
        can_seen = seen;

        /* Bord : un des capteurs ne voit plus la table */
        bool now_edge = (l > CFG_EDGE_MM) || (r > CFG_EDGE_MM);
        if (now_edge && !edge) {
            app_post_event((app_event_t){ .type = EVT_EDGE });
        }
        edge = now_edge;
    }
}
