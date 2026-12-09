#include "bsp_color.h"

#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"

#include "i2c.h"

#include "app.h"
#include "bsp_i2c.h"
#include "robot_config.h"
#include "apds9960.h"

#define COLOR_STACK_DEPTH   384
#define WATCH_PERIOD_MS     50
#define MEASURE_TRIES       20           /* 20 x 5 ms pour obtenir une mesure */

#define CMD_WATCH_ON        (1u << 0)
#define CMD_WATCH_OFF       (1u << 1)
#define CMD_MEASURE         (1u << 2)

static TaskHandle_t color_task_handle;
static APDS9960_Handle_t apds;
static bsp_color_info_t last;

static void color_task(void *unused);

void bsp_color_init(unsigned int task_priority)
{
    BaseType_t ok = xTaskCreate(color_task, "COLOR", COLOR_STACK_DEPTH, NULL, task_priority, &color_task_handle);
    configASSERT(ok == pdPASS);
}

void bsp_color_watch(bool on)
{
    xTaskNotify(color_task_handle, on ? CMD_WATCH_ON : CMD_WATCH_OFF, eSetBits);
}

void bsp_color_request(void)
{
    xTaskNotify(color_task_handle, CMD_MEASURE, eSetBits);
}

void bsp_color_get_last(bsp_color_info_t *info)
{
    taskENTER_CRITICAL();
    *info = last;
    taskEXIT_CRITICAL();
}

/* Meme configuration que le test de l'equipe (projet Capteur ADA3595) */
static bool apds_setup(void)
{
    bsp_i2c_lock(BSP_I2C_SENSORS, UINT32_MAX);
    bool ok = APDS9960_Begin(&apds, &hi2c2, 10, APDS9960_AGAIN_4X);
    if (ok) {
        APDS9960_SetProxPulse(&apds, APDS9960_PPULSELEN_16US, 8);
        APDS9960_SetProxGain(&apds, APDS9960_PGAIN_8X);
        APDS9960_EnableProximity(&apds, true);
        APDS9960_EnableColor(&apds, true);
    }
    bsp_i2c_unlock(BSP_I2C_SENSORS);
    return ok;
}

static uint8_t prox_read(void)
{
    bsp_i2c_lock(BSP_I2C_SENSORS, UINT32_MAX);
    uint8_t p = APDS9960_ReadProximity(&apds);
    bsp_i2c_unlock(BSP_I2C_SENSORS);
    return p;
}

/* Couleur dominante, avec les seuils du test de l'equipe */
static color_t classify(uint16_t r, uint16_t g, uint16_t b, uint16_t c)
{
    uint32_t total = (uint32_t)r + g + b;
    if (c < CFG_COLOR_MIN_CLEAR || total == 0) {
        return COLOR_UNKNOWN;
    }
    float rp = 100.0f * r / total;
    float gp = 100.0f * g / total;
    float bp = 100.0f * b / total;
    if (rp > gp && rp > bp && rp > CFG_COLOR_RED_PCT)  return COLOR_RED;
    if (bp > rp && bp > gp && bp > CFG_COLOR_BLUE_PCT) return COLOR_BLUE;
    return COLOR_OTHER;
}

static color_t color_measure(void)
{
    uint16_t r = 0, g = 0, b = 0, c = 0;
    bool ready = false;

    for (int i = 0; i < MEASURE_TRIES && !ready; i++) {
        bsp_i2c_lock(BSP_I2C_SENSORS, UINT32_MAX);
        ready = APDS9960_ColorDataReady(&apds);
        if (ready) {
            APDS9960_GetColorData(&apds, &r, &g, &b, &c);
        }
        bsp_i2c_unlock(BSP_I2C_SENSORS);
        if (!ready) {
            vTaskDelay(pdMS_TO_TICKS(5));      /* on libere le bus entre deux essais */
        }
    }
    color_t col = ready ? classify(r, g, b, c) : COLOR_UNKNOWN;

    taskENTER_CRITICAL();
    last.r = r; last.g = g; last.b = b; last.c = c; last.color = col;
    taskEXIT_CRITICAL();
    return col;
}

static void color_task(void *unused)
{
    (void)unused;
    bool watching = false;
    bool ok = apds_setup();
    printf("COLOR : APDS-9960 %s\r\n", ok ? "pret" : "ECHEC d'initialisation");

    for (;;) {
        /* En surveillance : reveil toutes les 50 ms ; sinon attente d'une commande */
        uint32_t cmd = 0;
        TickType_t wait = watching ? pdMS_TO_TICKS(WATCH_PERIOD_MS) : portMAX_DELAY;
        xTaskNotifyWait(0, 0xFFFFFFFFu, &cmd, wait);

        if (cmd & CMD_WATCH_ON)  watching = true;
        if (cmd & CMD_WATCH_OFF) watching = false;

        if (cmd & CMD_MEASURE) {
            color_t col = ok ? color_measure() : COLOR_UNKNOWN;
            app_post_event((app_event_t){ .type = EVT_COLOR, .data = col });
        }

        if (watching && ok) {
            uint8_t p = prox_read();
            last.prox = p;
            if (p > CFG_PROX_CAN_INSIDE) {
                watching = false;               /* un seul evenement par canette */
                app_post_event((app_event_t){ .type = EVT_CAN_INSIDE });
            }
        }
    }
}
