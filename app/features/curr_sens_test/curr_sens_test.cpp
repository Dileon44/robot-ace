#include "curr_sens_test.hpp"
#include "log.h"
#include "platform.h"

#if CURR_SENS_TEST

namespace {

constexpr float Vref_mV		   = 3300.0f;
constexpr float AdcFullScale   = 4096.0f;
constexpr float Shunt_mOhm	   = 3.0f;
constexpr float AmpGain		   = 64.0f / 7.0f;
constexpr float Lsb_mV		   = Vref_mV / AdcFullScale;
constexpr float Lsb_mA		   = (Lsb_mV / AmpGain) / Shunt_mOhm * 1000.0f;
constexpr u32 CalibSamples	   = 64;
constexpr u32 SampleTimeout_ms = 10;
constexpr u16 ZeroMinCount	   = 2200;
constexpr u16 ZeroMaxCount	   = 2900;
constexpr u16 ZeroSpreadMax	   = 200;

constinit TaskHandle_t CurrSensTestHandle				   = nullptr;
constinit volatile u16 CurrSensRaw[PL_CURR_SENS_PHASE_NUM] = {};
constinit volatile u32 CurrSensSampleCnt				   = 0;
constinit u16 CurrSensOffsets[PL_CURR_SENS_PHASE_NUM]	   = {};

void CurrSensClbk(const u16* pRaw, u16 len) {
	for (u16 i = 0; i < len; i++) {
		CurrSensRaw[i] = pRaw[i];
	}
	CurrSensSampleCnt = CurrSensSampleCnt + 1;
}

float RawTo_mV(u16 raw) {
	return static_cast<float>(raw) * Lsb_mV;
}

float DeltaTo_mA(u16 raw, u16 offset) {
	return (static_cast<float>(offset) - static_cast<float>(raw)) * Lsb_mA;
}

bool Sample(void) {
	const u32 startCnt = CurrSensSampleCnt;
	Pl_CurrSens_StartConv();

	for (u32 waitMs = 0; waitMs < SampleTimeout_ms; waitMs++) {
		vTaskDelay(pdMS_TO_TICKS(1));
		if (CurrSensSampleCnt != startCnt) {
			return true;
		}
	}

	return false;
}

bool Calibrate(void) {
	u32 acc[PL_CURR_SENS_PHASE_NUM] = {};
	u32 taken						= 0;

	for (u32 i = 0; i < CalibSamples; i++) {
		if (!Sample()) {
			continue;
		}
		for (u32 phase = 0; phase < PL_CURR_SENS_PHASE_NUM; phase++) {
			acc[phase] += CurrSensRaw[phase];
		}
		taken++;
	}

	if (!taken) {
		return false;
	}

	for (u32 phase = 0; phase < PL_CURR_SENS_PHASE_NUM; phase++) {
		CurrSensOffsets[phase] = static_cast<u16>((acc[phase] + taken / 2) / taken);
	}

	return true;
}

void Process(void* pvParameters) {
	DISCARD_UNUSED(pvParameters);

	vTaskDelay(pdMS_TO_TICKS(2000));

	Pl_Mosfet_Init();

	while (!Pl_CurrSens_Init(CurrSensClbk)) {
		LOG_ERROR("curr sens init failed");
		vTaskDelay(pdMS_TO_TICKS(1000));
	}

	while (!Calibrate()) {
		LOG_ERROR("curr sens calibration failed");
		vTaskDelay(pdMS_TO_TICKS(1000));
	}

	u16 minOffset = CurrSensOffsets[0];
	u16 maxOffset = CurrSensOffsets[0];
	for (u32 phase = 0; phase < PL_CURR_SENS_PHASE_NUM; phase++) {
		if (CurrSensOffsets[phase] < ZeroMinCount || CurrSensOffsets[phase] > ZeroMaxCount) {
			LOG_WARNING("curr sens offset out of range: phase %u = %u", phase,
						CurrSensOffsets[phase]);
		}
		if (CurrSensOffsets[phase] < minOffset) {
			minOffset = CurrSensOffsets[phase];
		}
		if (CurrSensOffsets[phase] > maxOffset) {
			maxOffset = CurrSensOffsets[phase];
		}
	}
	if (maxOffset - minOffset > ZeroSpreadMax) {
		LOG_WARNING("curr sens offset spread: %u", maxOffset - minOffset);
	}

	LOG_RAW("curr sens zero: U=%u(%.1f mV) V=%u(%.1f mV) W=%u(%.1f mV)\r\n",
			CurrSensOffsets[PL_CURR_SENS_PHASE_U], RawTo_mV(CurrSensOffsets[PL_CURR_SENS_PHASE_U]),
			CurrSensOffsets[PL_CURR_SENS_PHASE_V], RawTo_mV(CurrSensOffsets[PL_CURR_SENS_PHASE_V]),
			CurrSensOffsets[PL_CURR_SENS_PHASE_W], RawTo_mV(CurrSensOffsets[PL_CURR_SENS_PHASE_W]));

	TickType_t xLastWakeTime = xTaskGetTickCount();
	for (;;) {
		vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(1000));

		if (!Sample()) {
			LOG_ERROR("curr sens conversion timed out");
			continue;
		}

		const u16 rawU	  = CurrSensRaw[PL_CURR_SENS_PHASE_U];
		const u16 rawV	  = CurrSensRaw[PL_CURR_SENS_PHASE_V];
		const u16 rawW	  = CurrSensRaw[PL_CURR_SENS_PHASE_W];
		const u16 offsetU = CurrSensOffsets[PL_CURR_SENS_PHASE_U];
		const u16 offsetV = CurrSensOffsets[PL_CURR_SENS_PHASE_V];
		const u16 offsetW = CurrSensOffsets[PL_CURR_SENS_PHASE_W];

		const float currentU_mA = DeltaTo_mA(rawU, offsetU);
		const float currentV_mA = DeltaTo_mA(rawV, offsetV);
		const float currentW_mA = DeltaTo_mA(rawW, offsetW);

		LOG_RAW(
			"curr: raw %u/%u/%u | d %d/%d/%d | %.1f/%.1f/%.1f mV | "
			"%.1f/%.1f/%.1f mA | sum=%.1f mA\r\n",
			rawU, rawV, rawW, static_cast<int>(offsetU) - static_cast<int>(rawU),
			static_cast<int>(offsetV) - static_cast<int>(rawV),
			static_cast<int>(offsetW) - static_cast<int>(rawW), RawTo_mV(rawU), RawTo_mV(rawV),
			RawTo_mV(rawW), currentU_mA, currentV_mA, currentW_mA,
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
