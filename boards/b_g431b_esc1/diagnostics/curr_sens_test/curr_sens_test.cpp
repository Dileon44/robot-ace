#include "curr_sens_test.hpp"
#include "analog_config.hpp"
#include "board_hardware.h"
#include "current_sense.hpp"
#include "log.h"

#if CURR_SENS_TEST

namespace {

namespace board = boards::b_g431b_esc1;

constexpr BoardCurrentSensePhase_t TestLowSidePhase       = BOARD_CURRENT_SENSE_PHASE_U;
constexpr char                     PhaseName[3]          = {'U', 'V', 'W'};

constinit TaskHandle_t CurrSensTestHandle = nullptr;

float RawTo_mV(float raw) {
	return raw * board::variant::AdcReferenceVoltage_V / board::variant::AdcFullScale;
}

void SetTestLowSide(bool on) {
	switch (TestLowSidePhase) {
		case BOARD_CURRENT_SENSE_PHASE_U:
			BoardGate_ULowSet(on);
			break;
		case BOARD_CURRENT_SENSE_PHASE_V:
			BoardGate_VLowSet(on);
			break;
		case BOARD_CURRENT_SENSE_PHASE_W:
			BoardGate_WLowSet(on);
			break;
		default:
			break;
	}
}

void Process(void* pvParameters) {
	DISCARD_UNUSED(pvParameters);

	vTaskDelay(pdMS_TO_TICKS(2000));

	BoardGate_Init();

	RET_STATE_t rs = RET_STATE_UNDEF;
	while ((rs = board::CurrentSenseDev.Init()) != RET_STATE_SUCCESS) {
		LOG_ERROR("curr sens init failed: %s", RetState_GetStr(rs));
		vTaskDelay(pdMS_TO_TICKS(1000));
	}

	vTaskDelay(pdMS_TO_TICKS(5));

	while ((rs = board::CurrentSenseDev.Calibrate()) != RET_STATE_SUCCESS) {
		LOG_ERROR("curr sens calibration failed: %s", RetState_GetStr(rs));
		vTaskDelay(pdMS_TO_TICKS(1000));
	}

	const auto& calib = board::CurrentSenseDev.GetCalibrationInfo();
	LOG_RAW("curr sens zero: U=%.2f(%.1f mV, sd=%.2f) V=%.2f(%.1f mV, sd=%.2f) "
			"W=%.2f(%.1f mV, sd=%.2f)\r\n",
			static_cast<double>(calib.offsetCounts[0]),
			static_cast<double>(RawTo_mV(calib.offsetCounts[0])),
			static_cast<double>(calib.stdDevCounts[0]),
			static_cast<double>(calib.offsetCounts[1]),
			static_cast<double>(RawTo_mV(calib.offsetCounts[1])),
			static_cast<double>(calib.stdDevCounts[1]),
			static_cast<double>(calib.offsetCounts[2]),
			static_cast<double>(RawTo_mV(calib.offsetCounts[2])),
			static_cast<double>(calib.stdDevCounts[2]));

	BoardGate_AllOff();
	SetTestLowSide(true);
	LOG_RAW("curr sens test: low-side %c ON\r\n", PhaseName[TestLowSidePhase]);

	TickType_t xLastWakeTime = xTaskGetTickCount();
	for (;;) {
		vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(1000));

		app::domain::PhaseCurrents currents = {};
		rs = board::CurrentSenseDev.Sample(currents);
		if (rs != RET_STATE_SUCCESS) {
			LOG_ERROR("curr sens conversion failed: %s", RetState_GetStr(rs));
			continue;
		}

		const u16 rawU = board::CurrentSenseDev.GetRawCount(0);
		const u16 rawV = board::CurrentSenseDev.GetRawCount(1);
		const u16 rawW = board::CurrentSenseDev.GetRawCount(2);

		const float currentU_mA = currents.phaseU_A * 1000.0f;
		const float currentV_mA = currents.phaseV_A * 1000.0f;
		const float currentW_mA = currents.phaseW_A * 1000.0f;

		LOG_RAW(
			"curr: raw %u/%u/%u | d %.2f/%.2f/%.2f | %.1f/%.1f/%.1f mV | "
			"%.1f/%.1f/%.1f mA | sum=%.1f mA\r\n",
			rawU, rawV, rawW,
			calib.offsetCounts[0] - static_cast<float>(rawU),
			calib.offsetCounts[1] - static_cast<float>(rawV),
			calib.offsetCounts[2] - static_cast<float>(rawW),
			RawTo_mV(rawU), RawTo_mV(rawV), RawTo_mV(rawW),
			currentU_mA, currentV_mA, currentW_mA,
			currentU_mA + currentV_mA + currentW_mA);
	}
}

}  // namespace

extern "C" void FreeRTOS_CurrSensTest_InitComponents(bool resources, bool tasks) {
	DISCARD_UNUSED(resources);

	if (tasks && !CurrSensTestHandle) {
		xTaskCreate(Process, "curr-sens-test", CURR_SENS_TEST_TASK_STACK, NULL,
					CURR_SENS_TEST_TASK_PRIORITY, &CurrSensTestHandle);
	}
}

#else /* CURR_SENS_TEST */

extern "C" void FreeRTOS_CurrSensTest_InitComponents(bool resources, bool tasks) {
	DISCARD_UNUSED(resources);
	DISCARD_UNUSED(tasks);
}

#endif /* CURR_SENS_TEST */
