#include "bsp_power.h"

#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"

#include "i2c.h"

#include "app.h"
#include "bsp_i2c.h"
#include "robot_config.h"
#include "bq25896.h"
#include "bq27220.h"

#define POWER_PERIOD_MS     1000
#define POWER_STACK_DEPTH   384
#define BOOST_FAULT_BIT     0x40

static TaskHandle_t power_task_handle;
static bq25896_t charger;
static bq27220_t gauge;
static bsp_power_info_t info;

static void power_task(void *unused);

void bsp_power_init(unsigned int task_priority)
{
    BaseType_t ok = xTaskCreate(power_task, "POWER", POWER_STACK_DEPTH, NULL, task_priority, &power_task_handle);
    configASSERT(ok == pdPASS);
}

void bsp_power_notify_from_isr(void)
{
    if (power_task_handle == NULL) return;
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(power_task_handle, &woken);
    portYIELD_FROM_ISR(woken);
}

void bsp_power_get(bsp_power_info_t *out)
{
    taskENTER_CRITICAL();
    *out = info;
    taskEXIT_CRITICAL();
}

static void power_task(void *unused)
{
    (void)unused;
    int last_soc = -1;
    int last_usb = -1;
    bool boost_fault_sent = false;

    bsp_i2c_lock(BSP_I2C_POWER, UINT32_MAX);
    info.charger_ok = (bq25896_init(&charger, &hi2c1) == 0);
    if (info.charger_ok) {
        bq25896_set_otg(&charger, true);          /* +5V_USB disponible sur batterie */
        bq25896_kick_watchdog(&charger);
    }
    info.gauge_ok = (bq27220_init(&gauge, &hi2c1) == 0);
    bsp_i2c_unlock(BSP_I2C_POWER);
    printf("POWER : chargeur %s, jauge %s\r\n",
           info.charger_ok ? "pret" : "absent", info.gauge_ok ? "prete" : "absente");

    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(POWER_PERIOD_MS));   /* periode ou CHG_INT */

        bq25896_status_t st = {0};
        uint16_t mv = 0;
        int16_t ma = 0;
        uint8_t soc = 0xFF;

        bsp_i2c_lock(BSP_I2C_POWER, UINT32_MAX);
        if (info.charger_ok) {
            bq25896_kick_watchdog(&charger);
            bq25896_set_otg(&charger, true);
            bq25896_read_status(&charger, &st);
        }
        if (info.gauge_ok) {
            mv = bq27220_voltage_mv(&gauge);
            ma = bq27220_current_ma(&gauge);
            soc = bq27220_soc_percent(&gauge);
        }
        bsp_i2c_unlock(BSP_I2C_POWER);

        /* CHG_PG (PB15, nomme CHG_PGB15 dans le .ioc) : actif bas quand une source USB valide est presente */
        bool usb = (HAL_GPIO_ReadPin(CHG_PGB15_GPIO_Port, CHG_PGB15_Pin) == GPIO_PIN_RESET) || st.power_good;

        taskENTER_CRITICAL();
        info.usb = usb;
        info.charge_state = (uint8_t)st.chg;
        info.faults = st.faults;
        info.vbat_mv = mv;
        info.current_ma = ma;
        info.soc = soc;
        taskEXIT_CRITICAL();

        if ((int)usb != last_usb) {
            last_usb = usb;
            app_post_event((app_event_t){ .type = EVT_USB, .data = usb });
        }

        /* Charge : seulement si une batterie est vraiment branchee */
        if (soc != 0xFF && mv > CFG_BATTERY_PRESENT_MV && (int)soc != last_soc) {
            last_soc = soc;
            app_post_event((app_event_t){ .type = EVT_BATTERY, .data = soc });
        }

        /* Defaut du boost sur batterie : plus de +5V_USB pour les moteurs */
        if (!usb && (st.faults & BOOST_FAULT_BIT) && !boost_fault_sent) {
            boost_fault_sent = true;
            app_post_event((app_event_t){ .type = EVT_FAULT, .data = FAULT_CHARGER });
        }
    }
}
