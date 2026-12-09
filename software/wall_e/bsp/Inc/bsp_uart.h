/*
 * bsp_uart.h -- UART du ST-LINK (USART2, PA2/PA3, 115200 bauds).
 *
 * - printf est redirige ici (_write), protege par un mutex : plusieurs taches
 *   peuvent ecrire sans melanger leurs lignes ;
 * - la reception se fait par interruption : la tache qui attend un caractere
 *   dort sur un semaphore au lieu de scruter l'UART.
 */
#ifndef BSP_UART_H
#define BSP_UART_H

#include <stdint.h>

void bsp_uart_init(void);
uint8_t bsp_uart_transmit(const char *data, uint16_t size);
uint8_t bsp_uart_receive(char *data, uint16_t size);   /* bloque la tache appelante */

#endif
