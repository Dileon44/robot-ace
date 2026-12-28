#include "app.h"
#include "control/control_task.h"
#include "health_check.h"
#include "log_root.h"
#include "shell_root.h"
#include "watchdog.h"

void App_InitComponents(bool resources, bool tasks) {
#if !DEBUG_ENABLE
	FreeRTOS_WatchDog_InitComponents(resources, tasks);
#endif /* DEBUG_ENABLE */
	FreeRTOS_Control_InitComponents(resources, tasks);
	FreeRTOS_HealthCheck_InitComponents(resources, tasks);
	FreeRTOS_LogSend_InitComponents(resources, tasks);
	FreeRTOS_ShellRoot_InitComponents(resources, tasks);
}
