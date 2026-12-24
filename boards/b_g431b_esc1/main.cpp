#include "main.h"

#include "app.h"
#include "board_hardware.h"
#include "bsp.hpp"
#include "cordic_math.hpp"
#include "curr_sens_test.hpp"
#include "delay.h"
#include "log_root.h"
#include "ports/status_port.h"
#include "ports/watchdog_port.h"
#include "power_stage.hpp"
#include "watchdog.h"

constinit boards::b_g431b_esc1::PowerStage PowerStageDev{};

namespace boards::b_g431b_esc1 {

PowerStage& PowerStageGet() {
	return PowerStageDev;
}

}  // namespace boards::b_g431b_esc1

extern "C" {

void HardFault_Clbk(u32 pcVal) {
	DISCARD_UNUSED(pcVal);
	Board_ForceSafeState();
}

void ErrorHandler(const char* pFile, int line) {
	DISCARD_UNUSED(pFile);
	DISCARD_UNUSED(line);

	Mcu_IrqOff();
	Board_ForceSafeState();
	PL_SET_BKPT();
	while (true) {
	}
}

void assert_failed(uint8_t* file, uint32_t line) {
	DISCARD_UNUSED(file);
	DISCARD_UNUSED(line);
	PANIC();
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char* pcTaskName) {
	DISCARD_UNUSED(xTask);
	ErrorHandler(pcTaskName, 0);
}

static void Main_OsDelayMs(u32 ms) {
	vTaskDelay(ms);
}

static u32 Main_OsGetMs(void) {
	return xTaskGetTickCount();
}

int main(void) {
	Mcu_SetOsCallbacks(Main_OsDelayMs, Main_OsGetMs);

#if !DEBUG_ENABLE
	WatchDog_Init();
#endif /* DEBUG_ENABLE */

	Mcu_Init(HardFault_Clbk);
	boards::b_g431b_esc1::CordicMath::Init();
	PowerStageDev.Init();
	Mcu_CpuCounter_Init();

	App_InitComponents(true, false);
	FreeRTOS_CurrSensTest_InitComponents(true, false);

	Port_Status_Init();
	Delay_Init();
	Log_Init();
	boards::b_g431b_esc1::InitModules();

	App_InitComponents(false, true);
	FreeRTOS_CurrSensTest_InitComponents(false, true);
	vTaskStartScheduler();

	for (;;) {
		PANIC();
	}

	return 0;
}

}  // extern "C"
