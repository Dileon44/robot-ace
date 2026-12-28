#include "current_sense.hpp"
#include "analog_config.hpp"
#include "board_hardware.h"
#include "def_macro.h"
#include "mcu_platform.h"

#include <cmath>

namespace boards::b_g431b_esc1 {

namespace {

// ADC transfer: count -> volts at the ADC input.
constexpr float AdcVoltsPerCount = variant::AdcReferenceVoltage_V / variant::AdcFullScale;

// Current-sense transfer: amperes -> volts at the ADC input.
// Vout = I * Rshunt * CurrentSenseVoltageGain.
constexpr float SenseVoltsPerAmpere =
	variant::ShuntResistance_Ohm * variant::CurrentSenseVoltageGain;

// Combined ADC current scale:
// I = (offset - raw) * AdcVoltsPerCount / SenseVoltsPerAmpere.
constexpr float AmperePerCount = AdcVoltsPerCount / SenseVoltsPerAmpere;

struct Stats {
	float mean = 0.0f;
	float m2   = 0.0f;
};

}  // namespace

CurrentSense* CurrentSense::active_ = nullptr;

void CurrentSense::ConversionCallback(const u16* pRaw, u16 len) {
	if (active_) {
		active_->OnConversion(pRaw, len);
	}
}

void CurrentSense::OnConversion(const u16* pRaw, u16 len) {
	const u16 count = (len < 3U) ? len : 3U;
	for (u16 i = 0; i < count; i++) {
		raw_[i] = pRaw[i];
	}
	sampleCount_ = sampleCount_ + 1U;

	// Fast hardware trip: runs in the ADC current-sense ISR. If calibrated,
	// compare each phase against the trip threshold and force the power stage
	// off immediately; the supervisor sees the latched flag on its next tick.
	if (!calibrated_ || overcurrentTrip_) {
		return;
	}

	for (u32 phase = 0U; phase < count; phase++) {
		const float current =
			(calibration_.offsetCounts[phase] - static_cast<float>(raw_[phase])) * AmperePerCount;
		const float absCurrent = (current < 0.0f) ? -current : current;
		if (absCurrent > overcurrentTrip_A_) {
			overcurrentPhase_ = static_cast<u8>(phase);
			overcurrentTrip_  = true;
			Board_ForceSafeState();
			break;
		}
	}
}

RET_STATE_t CurrentSense::Init() {
	if (active_ && active_ != this) {
		return RET_STATE_ERR_BUSY;
	}

	active_ = this;
	if (!BoardCurrentSense_Init(&CurrentSense::ConversionCallback)) {
		active_		 = nullptr;
		initialized_ = false;
		calibrated_	 = false;
		return RET_STATE_ERROR;
	}

	initialized_	  = true;
	calibrated_		  = false;
	overcurrentTrip_  = false;
	overcurrentPhase_ = 0U;
	sampleCount_	  = 0U;
	return RET_STATE_SUCCESS;
}

void CurrentSense::DelayUs(u32 us) {
	const u32 startCycles = Mcu_CpuCounter_Get();
	const u32 cycles	  = (SystemCoreClock / FREQ_1_MHZ) * us;
	while ((Mcu_CpuCounter_Get() - startCycles) < cycles) {
	}
}

bool CurrentSense::WaitForSample() {
	const u32 startCount	= sampleCount_;
	const u32 startCycles	= Mcu_CpuCounter_Get();
	const u32 timeoutCycles = (SystemCoreClock / FREQ_1_MHZ) * variant::SampleTimeout_us;

	while (sampleCount_ == startCount) {
		if ((Mcu_CpuCounter_Get() - startCycles) > timeoutCycles) {
			return false;
		}
	}
	return true;
}

bool CurrentSense::SampleRaw() {
	if (!initialized_) {
		return false;
	}
	return WaitForSample();
}

RET_STATE_t CurrentSense::Calibrate() {
	if (!initialized_) {
		return RET_STATE_ERROR;
	}

	calibrated_	   = false;
	Stats stats[3] = {};

	for (u32 i = 0; i < variant::CalibrationSamples; i++) {
		if (!SampleRaw()) {
			return RET_STATE_ERR_TIMEOUT;
		}
		for (u32 phase = 0; phase < 3U; phase++) {
			const float x	  = static_cast<float>(raw_[phase]);
			const float delta = x - stats[phase].mean;
			stats[phase].mean += delta / static_cast<float>(i + 1U);
			stats[phase].m2 += delta * (x - stats[phase].mean);
		}
		DelayUs(variant::CalibrationSpacing_us);
	}

	bool ok			= true;
	float minOffset = stats[0].mean;
	float maxOffset = stats[0].mean;

	for (u32 phase = 0; phase < 3U; phase++) {
		float variance = stats[phase].m2 / static_cast<float>(variant::CalibrationSamples - 1U);
		if (variance < 0.0f) {
			variance = 0.0f;
		}

		calibration_.offsetCounts[phase] = stats[phase].mean;
		calibration_.stdDevCounts[phase] = std::sqrt(variance);

		if (calibration_.offsetCounts[phase] < variant::ZeroMinCount ||
			calibration_.offsetCounts[phase] > variant::ZeroMaxCount) {
			ok = false;
		}
		if (calibration_.stdDevCounts[phase] > variant::NoiseMaxCounts) {
			ok = false;
		}
		if (calibration_.offsetCounts[phase] < minOffset) {
			minOffset = calibration_.offsetCounts[phase];
		}
		if (calibration_.offsetCounts[phase] > maxOffset) {
			maxOffset = calibration_.offsetCounts[phase];
		}
	}

	if ((maxOffset - minOffset) > variant::ZeroSpreadMax) {
		ok = false;
	}

	calibrated_ = ok;
	return ok ? RET_STATE_SUCCESS : RET_STATE_ERROR;
}

RET_STATE_t CurrentSense::Sample(app::domain::PhaseCurrents& out) {
	if (!initialized_ || !calibrated_) {
		return RET_STATE_ERR_EMPTY;
	}
	if (!SampleRaw()) {
		return RET_STATE_ERR_TIMEOUT;
	}

	out.phaseU_A = (calibration_.offsetCounts[0] - static_cast<float>(raw_[0])) * AmperePerCount;
	out.phaseV_A = (calibration_.offsetCounts[1] - static_cast<float>(raw_[1])) * AmperePerCount;
	out.phaseW_A = (calibration_.offsetCounts[2] - static_cast<float>(raw_[2])) * AmperePerCount;
	return RET_STATE_SUCCESS;
}

void CurrentSense::GetInfo(app::domain::CurrentSenseInfo& out) const {
	out					  = {};
	out.initialized		  = initialized_;
	out.calibrated		  = calibrated_;
	out.overcurrentTrip	  = overcurrentTrip_;
	out.overcurrentPhase  = overcurrentPhase_;
	out.overcurrentTrip_A = overcurrentTrip_A_;
	for (u32 phase = 0U; phase < 3U; phase++) {
		out.rawCount[phase]		= raw_[phase];
		out.offsetCounts[phase] = calibration_.offsetCounts[phase];
		out.stdDevCounts[phase] = calibration_.stdDevCounts[phase];
	}
}

void CurrentSense::ClearFault() {
	overcurrentTrip_  = false;
	overcurrentPhase_ = 0U;
}

void CurrentSense::SetOvercurrentTrip(float current_A) {
	if (!(current_A > 0.0f)) {
		return;
	}
	if (current_A > 30.0f) {
		current_A = 30.0f;
	}
	overcurrentTrip_A_ = current_A;
}

u16 CurrentSense::GetRawCount(u32 phase) const {
	if (phase >= 3U) {
		return 0U;
	}
	return raw_[phase];
}

constinit CurrentSense CurrentSenseDev{};

}  // namespace boards::b_g431b_esc1
