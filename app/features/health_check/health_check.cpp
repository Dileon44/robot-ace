#include "health_check.h"
#include "delay.h"
#include "log.h"
#include "ports/status_port.h"

#if HEALTH_CHECK

#if DEBUG_ENABLE
#define LOCAL_LOG_PRINT_ENABLE 0
#endif /* DEBUG_ENABLE */

#if LOCAL_LOG_PRINT_ENABLE
#warning LOCAL_LOG_PRINT_ENABLE
#define LOCAL_LOG_PRINT LOG_DEBUG
#else /* DEBUG_ENABLE */
#define LOCAL_LOG_PRINT(_f_, ...)
#endif /* DEBUG_ENABLE */

static TaskHandle_t HealthCheck_Handle;

static void vTask_HealthCheck_Process(void* pvParameters) {
	TickType_t xLastWakeTime = xTaskGetTickCount();
	for (;;) {
		vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(1000));

		Port_Status_Toggle();
	}
}

void FreeRTOS_HealthCheck_InitComponents(bool resources, bool tasks) {
	if (resources) {
	}

	if (tasks) {
		xTaskCreate(vTask_HealthCheck_Process, "health-check-process", HEALTH_CHECK_TASK_STACK,
					NULL, HEALTH_CHECK_TASK_PRIORITY, &HealthCheck_Handle);
	}
}

#else /* HEALTH_CHECK */

void FreeRTOS_HealthCheck_InitComponents(bool resources, bool tasks) {
}

#endif /* HEALTH_CHECK */
