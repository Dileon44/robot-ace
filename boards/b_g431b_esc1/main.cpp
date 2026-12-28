#include "main.h"

#include "analog_inputs.hpp"
#include "angle_sensor.hpp"
#include "app.h"
#include "board_hardware.h"
#include "bsp.hpp"
#include "control/control_task.hpp"
#include "cordic_math.hpp"
#include "curr_sens_test.hpp"
#include "current_sense.hpp"
#include "delay.h"
#include "log.h"
#include "log_root.h"
#include "ports/status_port.h"
#include "ports/watchdog_port.h"
#include "power_stage.hpp"
#include "throttle_input.hpp"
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

	const app::control::ControlPorts controlPorts = {
		.powerStage	  = &boards::b_g431b_esc1::PowerStageGet(),
		.currentSense = &boards::b_g431b_esc1::CurrentSenseDev,
		.analogInputs = &boards::b_g431b_esc1::AnalogInputsDev,
		.throttle	  = &boards::b_g431b_esc1::ThrottleInputDev,
		.angleSensor  = &boards::b_g431b_esc1::AngleSensorDev,
		.angleStream  = &boards::b_g431b_esc1::AngleSensorDev.Stream(),
	};
	app::control::AttachPorts(controlPorts);

	App_InitComponents(true, false);
	FreeRTOS_CurrSensTest_InitComponents(true, false);

	Port_Status_Init();
	Delay_Init();
	Log_Init();

	const RET_STATE_t currentSenseRs = boards::b_g431b_esc1::CurrentSenseDev.Init();
	if (currentSenseRs != RET_STATE_SUCCESS) {
		LOG_ERROR("current sense init failed: %s", RetState_GetStr(currentSenseRs));
	}

	const RET_STATE_t throttleRs = boards::b_g431b_esc1::ThrottleInputDev.Init();
	if (throttleRs != RET_STATE_SUCCESS) {
		LOG_ERROR("throttle init failed: %s", RetState_GetStr(throttleRs));
	}

	const RET_STATE_t analogRs = boards::b_g431b_esc1::AnalogInputsDev.Init();
	if (analogRs != RET_STATE_SUCCESS) {
		LOG_ERROR("analog inputs init failed: %s", RetState_GetStr(analogRs));
	}

	boards::b_g431b_esc1::InitModules();
	const RET_STATE_t angleRs = boards::b_g431b_esc1::AngleSensorDev.Init();
	if (angleRs != RET_STATE_SUCCESS) {
		LOG_ERROR("angle sensor init failed: %s", RetState_GetStr(angleRs));
	}

	App_InitComponents(false, true);
	FreeRTOS_CurrSensTest_InitComponents(false, true);
	vTaskStartScheduler();

	for (;;) {
		PANIC();
	}

	return 0;
}

}  // extern "C"
