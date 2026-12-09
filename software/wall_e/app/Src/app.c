/*
 * app.c -- objet actif de strategie (singleton), meme structure que le TD4.
 */
#include "app.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include "app_timers.h"
#include "strategy.h"

#define APP_TASK_STACK_DEPTH   384     /* en mots de 32 bits */
#define APP_EVENT_QUEUE_LENGTH 32

typedef struct {
    TaskHandle_t task;
    QueueHandle_t events;       /* file privee de l'objet actif */
    app_timers_t timers;
    strategy_t strategy;        /* machine a etats du robot */
} app_t;

static app_t app;               /* singleton */

static void app_task(void *unused);

void app_init(unsigned int task_priority)
{
    app_timers_init(&app.timers);
    strategy_init(&app.strategy, &app.timers);

    app.events = xQueueCreate(APP_EVENT_QUEUE_LENGTH, sizeof(app_event_t));
    configASSERT(app.events != NULL);

    BaseType_t ok = xTaskCreate(app_task, "APP", APP_TASK_STACK_DEPTH, NULL, task_priority, &app.task);
    configASSERT(ok == pdPASS);
}

bool app_post_event(app_event_t evt)
{
    if (app.events == NULL) return false;
    return xQueueSend(app.events, &evt, 0) == pdPASS;
}

bool app_post_event_from_isr(app_event_t evt)
{
    if (app.events == NULL) return false;
    BaseType_t woken = pdFALSE;
    BaseType_t ok = xQueueSendFromISR(app.events, &evt, &woken);
    portYIELD_FROM_ISR(woken);
    return ok == pdPASS;
}

const char *app_state_name(void)
{
    return strategy_state_name(app.strategy.state);
}

/* Seul point de blocage de l'objet actif : xQueueReceive */
static void app_task(void *unused)
{
    (void)unused;
    app_event_t evt;

    strategy_start(&app.strategy);                   /* action d'entree de INIT */
    for (;;) {
        xQueueReceive(app.events, &evt, portMAX_DELAY);
        strategy_handle_event(&app.strategy, &evt);  /* traite jusqu'au bout */
    }
}
