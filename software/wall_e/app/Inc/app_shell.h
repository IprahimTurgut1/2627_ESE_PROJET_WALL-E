/*
 * app_shell.h -- shell de test et de reglage, sur l'UART du ST-LINK.
 *
 * Repris du shell des TD (rtos_td_shell, version objet du TD6), branche sur
 * bsp_uart : la tache SHELL dort pendant qu'elle attend un caractere.
 * Tapez "h" pour la liste des commandes.
 */
#ifndef APP_SHELL_H
#define APP_SHELL_H

void app_shell_init(unsigned int task_priority);

#endif
