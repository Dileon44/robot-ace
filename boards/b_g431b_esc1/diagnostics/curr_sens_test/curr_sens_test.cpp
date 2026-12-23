#include "curr_sens_test.hpp"
#include "log.h"
#include "board_hardware.h"

#include <cmath>

#if CURR_SENS_TEST

namespace {

constexpr float Vref_mV							 = 3300.0f;
constexpr float AdcFullScale					 = 4096.0f;
constexpr float Shunt_mOhm						 = 3.0f;
constexpr float AmpGain							 = 64.0f / 7.0f;
constexpr float Lsb_mV							 = Vref_mV / AdcFullScale;
constexpr float Lsb_mA							 = (Lsb_mV / AmpGain) / Shunt_mOhm * 1000.0f;
constexpr u32 CalibSamples						 = 256;
constexpr u32 CalibSpacing_us					 = 10;
constexpr u32 SampleTimeout_us					 = 1000;
constexpr float ZeroMinCount					 = 2200.0f;
constexpr float ZeroMaxCount					 = 2900.0f;
constexpr float ZeroSpreadMax					 = 200.0f;
constexpr float NoiseMaxCounts					 = 5.0f;
constexpr BoardCurrentSensePhase_t TestLowSidePhase	 = BOARD_CURRENT_SENSE_PHASE_U;
constexpr char PhaseName[BOARD_CURRENT_SENSE_PHASE_NUM] = {'U', 'V', 'W'};

struct Stats {
	float mean = 0.0f;
	float m2   = 0.0f;
};

constinit TaskHandle_t CurrSensTestHandle				   = nullptr;
constinit volatile u16 CurrSensRaw[BOARD_CURRENT_SENSE_PHASE_NUM] = {};
constinit volatile u32 CurrSensSampleCnt				   = 0;
constinit float CurrSensOffsets[BOARD_CURRENT_SENSE_PHASE_NUM]	   = {};
constinit float CurrSensStdDev[BOARD_CURRENT_SENSE_PHASE_NUM]	   = {};

void CurrSensClbk(const u16* pRaw, u16 len) {
	for (u16 i = 0; i < len; i++) {
		CurrSensRaw[i] = pRaw[i];
	}
	CurrSensSampleCnt = CurrSensSampleCnt + 1;
}

float RawTo_mV(float raw) {
	return raw * Lsb_mV;
}

float DeltaTo_mA(u16 raw, float offset) {
	return (offset - static_cast<float>(raw)) * Lsb_mA;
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

void DelayUs(u32 us) {
	const u32 startCycles = Mcu_CpuCounter_Get();
	const u32 cycles	  = (SystemCoreClock / FREQ_1_MHZ) * us;
	while ((Mcu_CpuCounter_Get() - startCycles) < cycles) {
	}
}

bool Sample(void) {
	const u32 startCnt	  = CurrSensSampleCnt;
	const u32 startCycles = Mcu_CpuCounter_Get();
	const u32 timeoutCycles = (SystemCoreClock / FREQ_1_MHZ) * SampleTimeout_us;

	BoardCurrentSense_StartConversion();

	while (CurrSensSampleCnt == startCnt) {
		if ((Mcu_CpuCounter_Get() - startCycles) > timeoutCycles) {
			return false;
		}
	}

	return true;
}

bool Calibrate(void) {
	Stats stats[BOARD_CURRENT_SENSE_PHASE_NUM] = {};

	for (u32 i = 0; i < CalibSamples; i++) {
		if (!Sample()) {
			return false;
		}
		for (u32 phase = 0; phase < BOARD_CURRENT_SENSE_PHASE_NUM; phase++) {
			const float x	  = static_cast<float>(CurrSensRaw[phase]);
			const float delta = x - stats[phase].mean;
			stats[phase].mean += delta / static_cast<float>(i + 1U);
			stats[phase].m2 += delta * (x - stats[phase].mean);
		}
		DelayUs(CalibSpacing_us);
	}

	bool ok = true;
	float minOffset = stats[0].mean;
	float maxOffset = stats[0].mean;
	for (u32 phase = 0; phase < BOARD_CURRENT_SENSE_PHASE_NUM; phase++) {
		float variance = stats[phase].m2 / static_cast<float>(CalibSamples - 1U);
		if (variance < 0.0f) {
			variance = 0.0f;
		}
		CurrSensOffsets[phase] = stats[phase].mean;
		CurrSensStdDev[phase]  = std::sqrt(variance);

		if (CurrSensOffsets[phase] < ZeroMinCount || CurrSensOffsets[phase] > ZeroMaxCount) {
			LOG_ERROR("curr sens offset out of range: phase %u = %.2f", phase,
					  static_cast<double>(CurrSensOffsets[phase]));
			ok = false;
		}
		if (CurrSensStdDev[phase] > NoiseMaxCounts) {
			LOG_ERROR("curr sens noise: phase %u sd=%.2f", phase,
					  static_cast<double>(CurrSensStdDev[phase]));
			ok = false;
		}
		if (CurrSensOffsets[phase] < minOffset) {
			minOffset = CurrSensOffsets[phase];
		}
		if (CurrSensOffsets[phase] > maxOffset) {
			maxOffset = CurrSensOffsets[phase];
		}
	}

	if (maxOffset - minOffset > ZeroSpreadMax) {
		LOG_ERROR("curr sens offset spread: %.2f", static_cast<double>(maxOffset - minOffset));
		ok = false;
	}

	return ok;
}

void Process(void* pvParameters) {
	DISCARD_UNUSED(pvParameters);

	vTaskDelay(pdMS_TO_TICKS(2000));

	BoardGate_Init();

	while (!BoardCurrentSense_Init(CurrSensClbk)) {
		LOG_ERROR("curr sens init failed");
		vTaskDelay(pdMS_TO_TICKS(1000));
	}

	vTaskDelay(pdMS_TO_TICKS(5));

	while (!Calibrate()) {
		LOG_ERROR("curr sens calibration failed");
		vTaskDelay(pdMS_TO_TICKS(1000));
	}

	LOG_RAW("curr sens zero: U=%.2f(%.1f mV, sd=%.2f) V=%.2f(%.1f mV, sd=%.2f) "
			"W=%.2f(%.1f mV, sd=%.2f)\r\n",
			static_cast<double>(CurrSensOffsets[BOARD_CURRENT_SENSE_PHASE_U]),
			static_cast<double>(RawTo_mV(CurrSensOffsets[BOARD_CURRENT_SENSE_PHASE_U])),
			static_cast<double>(CurrSensStdDev[BOARD_CURRENT_SENSE_PHASE_U]),
			static_cast<double>(CurrSensOffsets[BOARD_CURRENT_SENSE_PHASE_V]),
			static_cast<double>(RawTo_mV(CurrSensOffsets[BOARD_CURRENT_SENSE_PHASE_V])),
			static_cast<double>(CurrSensStdDev[BOARD_CURRENT_SENSE_PHASE_V]),
			static_cast<double>(CurrSensOffsets[BOARD_CURRENT_SENSE_PHASE_W]),
			static_cast<double>(RawTo_mV(CurrSensOffsets[BOARD_CURRENT_SENSE_PHASE_W])),
			static_cast<double>(CurrSensStdDev[BOARD_CURRENT_SENSE_PHASE_W]));

	BoardGate_AllOff();
	SetTestLowSide(true);
	LOG_RAW("curr sens test: low-side %c ON\r\n", PhaseName[TestLowSidePhase]);

	TickType_t xLastWakeTime = xTaskGetTickCount();
	for (;;) {
		vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(1000));

		if (!Sample()) {
			LOG_ERROR("curr sens conversion timed out");
			continue;
		}

		const u16 rawU	  = CurrSensRaw[BOARD_CURRENT_SENSE_PHASE_U];
		const u16 rawV	  = CurrSensRaw[BOARD_CURRENT_SENSE_PHASE_V];
		const u16 rawW	  = CurrSensRaw[BOARD_CURRENT_SENSE_PHASE_W];
		const float offsetU = CurrSensOffsets[BOARD_CURRENT_SENSE_PHASE_U];
		const float offsetV = CurrSensOffsets[BOARD_CURRENT_SENSE_PHASE_V];
		const float offsetW = CurrSensOffsets[BOARD_CURRENT_SENSE_PHASE_W];

		const float currentU_mA = DeltaTo_mA(rawU, offsetU);
		const float currentV_mA = DeltaTo_mA(rawV, offsetV);
		const float currentW_mA = DeltaTo_mA(rawW, offsetW);

		LOG_RAW(
			"curr: raw %u/%u/%u | d %.2f/%.2f/%.2f | %.1f/%.1f/%.1f mV | "
			"%.1f/%.1f/%.1f mA | sum=%.1f mA\r\n",
			rawU, rawV, rawW, offsetU - static_cast<float>(rawU),
			offsetV - static_cast<float>(rawV), offsetW - static_cast<float>(rawW),
			RawTo_mV(rawU), RawTo_mV(rawV), RawTo_mV(rawW), currentU_mA, currentV_mA,
			currentW_mA, currentU_mA + currentV_mA + currentW_mA);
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
