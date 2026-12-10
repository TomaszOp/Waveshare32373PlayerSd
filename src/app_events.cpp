// Kolejka zdarzen do UI - implementacja (opis w app_events.h).
// Event queue to the UI - implementation (see app_events.h).

#include "app_events.h"
#include "app_config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

static QueueHandle_t queue = NULL;

// Tworzy kolejke FreeRTOS na EVENT_QUEUE_LEN zdarzen (tylko raz).
// Creates the FreeRTOS queue for EVENT_QUEUE_LEN events (only once).
void events_init()
{
  if (!queue) queue = xQueueCreate(EVENT_QUEUE_LEN, sizeof(AppEvent));
}

// Wstawia zdarzenie do kolejki bez czekania.
// Puts an event into the queue without waiting.
bool events_post(EventType type, int32_t arg)
{
  if (!queue) return false;
  AppEvent e = {type, arg};
  return xQueueSend(queue, &e, 0) == pdTRUE;
}

// Pobiera zdarzenie z kolejki bez czekania.
// Takes an event from the queue without waiting.
bool events_receive(AppEvent &e)
{
  if (!queue) return false;
  return xQueueReceive(queue, &e, 0) == pdTRUE;
}
