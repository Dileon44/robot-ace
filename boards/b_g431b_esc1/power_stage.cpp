#include "power_stage.hpp"
#include "board_hardware.h"
#include "pwm.h"
#include "pwm_config.hpp"

#include <cmath>

namespace boards::b_g431b_esc1 {

RET_STATE_t PowerStage::Init() {
	BoardGate_Init();
	BoardGate_AllOff();

	const RET_STATE_t rs = BoardPwm_Init(variant::DefaultPwmFrequencyHz, variant::PwmDeadTimeNs,
										 variant::PwmSampleOffsetNs, variant::PwmSampleGuardTicks);
	if (rs != RET_STATE_SUCCESS) {
		initialized_	= false;
		dutyConfigured_ = false;
		enabled_		= false;
		return rs;
	}

	initialized_	= true;
	dutyConfigured_ = false;
	enabled_		= false;
	return RET_STATE_SUCCESS;
}

RET_STATE_t PowerStage::Enable() {
	if (!initialized_) {
		return RET_STATE_ERROR;
	}
	if (!dutyConfigured_) {
		return RET_STATE_ERR_EMPTY;
	}
	const RET_STATE_t rs = BoardPwm_Enable();
	if (rs == RET_STATE_SUCCESS) {
		enabled_ = true;
	}
	return rs;
}

void PowerStage::Disable() {
	BoardPwm_DisableOutputs();
	enabled_ = false;
}

RET_STATE_t PowerStage::SetDuty(const app::domain::PhaseDuties& duties) {
	if (!initialized_) {
		return RET_STATE_ERROR;
	}

	const float board_max = BoardPwm_GetMaxDutyFraction();
	const float max_duty =
		(board_max < variant::MaxDutyFraction) ? board_max : variant::MaxDutyFraction;
	const float in[3] = {duties.phaseU, duties.phaseV, duties.phaseW};
	float out[3]	  = {};
	for (u32 i = 0U; i < 3U; i++) {
		if (std::isnan(in[i]) || std::isinf(in[i])) {
			return RET_STATE_ERR_PARAM;
		}
		// High-side duty is bounded by bootstrap and low-side sampling window.
		if (in[i] < 0.0f) {
			out[i] = 0.0f;
		} else if (in[i] > max_duty) {
			out[i] = max_duty;
		} else {
			out[i] = in[i];
		}
	}

	const RET_STATE_t rs = BoardPwm_SetDuty(out[0], out[1], out[2]);
	if (rs == RET_STATE_SUCCESS) {
		dutyConfigured_ = true;
	}
	return rs;
}

RET_STATE_t PowerStage::SetPwmFrequency(u32 frequency_hz) {
	if (!initialized_) {
		return RET_STATE_ERROR;
	}
	if ((frequency_hz < variant::MinPwmFrequencyHz) ||
		(frequency_hz > variant::MaxPwmFrequencyHz)) {
		return RET_STATE_ERR_PARAM;
	}
	return BoardPwm_SetFrequency(frequency_hz);
}

u32 PowerStage::GetPwmFrequencyHz() const {
	return BoardPwm_GetFrequencyHz();
}

PowerStage::Status PowerStage::GetStatus() const {
	BoardPwmStatus_t pwmStatus = {};
	BoardPwm_GetStatus(&pwmStatus);

	Status status	  = {};
	status.initialized = initialized_;
	status.dutyConfigured = dutyConfigured_;
	status.enabled		= enabled_;
	status.counterRunning = pwmStatus.CounterRunning;
	status.outputsEnabled = pwmStatus.OutputsEnabled;
	status.frequencyHz	 = pwmStatus.FrequencyHz;
	status.periodTicks	 = pwmStatus.PeriodTicks;
	status.deadTimeNs	 = pwmStatus.DeadTimeNs;
	status.deadTimeTicks = pwmStatus.DeadTimeTicks;
	for (u32 i = 0U; i < 4U; i++) {
		status.ccr[i] = pwmStatus.Compare[i];
	}
	const float boardMax = pwmStatus.MaxDutyFraction;
	status.maxDuty		 = (boardMax < variant::MaxDutyFraction) ? boardMax
															: variant::MaxDutyFraction;
	return status;
}

void PowerStage::ForceSafeOff() {
	Board_ForceSafeState();
	enabled_ = false;
}

}  // namespace boards::b_g431b_esc1
