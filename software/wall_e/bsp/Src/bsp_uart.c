#include "bsp_uart.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "usart.h"

static SemaphoreHandle_t tx_mutex;
static SemaphoreHandle_t rx_done;

void bsp_uart_init(void)
{
    tx_mutex = xSemaphoreCreateMutex();
    rx_done = xSemaphoreCreateBinary();
    configASSERT(tx_mutex != NULL && rx_done != NULL);
}

static int scheduler_running(void)
{
    return xTaskGetSchedulerState() == taskSCHEDULER_RUNNING;
}

uint8_t bsp_uart_transmit(const char *data, uint16_t size)
{
    int locked = scheduler_running();
    if (locked) xSemaphoreTake(tx_mutex, portMAX_DELAY);
    HAL_UART_Transmit(&huart2, (const uint8_t *)data, size, HAL_MAX_DELAY);
    if (locked) xSemaphoreGive(tx_mutex);
    return 0;
}

uint8_t bsp_uart_receive(char *data, uint16_t size)
{
    if (HAL_UART_Receive_IT(&huart2, (uint8_t *)data, size) != HAL_OK) {
        return 1;
    }
    xSemaphoreTake(rx_done, portMAX_DELAY);
    return 0;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
        BaseType_t woken = pdFALSE;
        xSemaphoreGiveFromISR(rx_done, &woken);
        portYIELD_FROM_ISR(woken);
    }
}

/* Redirection de printf (newlib appelle _write) */
int _write(int file, char *ptr, int len)
{
    (void)file;
    bsp_uart_transmit(ptr, (uint16_t)len);
    return len;
}
