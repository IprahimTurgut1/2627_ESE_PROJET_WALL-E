#include "bsp_i2c.h"

#include "FreeRTOS.h"
#include "semphr.h"

static SemaphoreHandle_t bus_mutex[2];

void bsp_i2c_init(void)
{
    for (int i = 0; i < 2; i++) {
        bus_mutex[i] = xSemaphoreCreateMutex();
        configASSERT(bus_mutex[i] != NULL);
    }
}

bool bsp_i2c_lock(bsp_i2c_bus_t bus, uint32_t timeout_ms)
{
    TickType_t t = (timeout_ms == UINT32_MAX) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    return xSemaphoreTake(bus_mutex[bus], t) == pdTRUE;
}

void bsp_i2c_unlock(bsp_i2c_bus_t bus)
{
    xSemaphoreGive(bus_mutex[bus]);
}
