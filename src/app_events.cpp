#include "app_events.h"
#include "app_config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

static QueueHandle_t queue = NULL;

void events_init()
{
  if (!queue) queue = xQueueCreate(EVENT_QUEUE_LEN, sizeof(AppEvent));
}

bool events_post(EventType type, int32_t arg)
{
  if (!queue) return false;
  AppEvent e = {type, arg};
  return xQueueSend(queue, &e, 0) == pdTRUE;
}

bool events_receive(AppEvent &e)
{
  if (!queue) return false;
  return xQueueReceive(queue, &e, 0) == pdTRUE;
}
