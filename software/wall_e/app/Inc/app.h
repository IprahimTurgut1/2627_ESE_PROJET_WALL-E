/*
 * app.h -- objet actif principal : la strategie du robot.
 *
 * Repris du TD4 : app_init cree la file privee et la tache ; la priorite est
 * choisie par le main.
 */
#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include "events.h"

void app_init(unsigned int task_priority);

/* Seuls points d'entree vers la file de l'app. Ne bloquent jamais
 * (timeout 0) : renvoient false si la file est pleine. */
bool app_post_event(app_event_t evt);
bool app_post_event_from_isr(app_event_t evt);

/* Pour le shell : nom de l'etat courant */
const char *app_state_name(void);

#endif /* APP_H */
