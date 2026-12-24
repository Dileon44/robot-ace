#include "ports/bench_port.h"
#include "power_stage.hpp"

namespace {

namespace board = boards::b_g431b_esc1;

}  // namespace

extern "C" {

bool Port_Bench_GetPwmStatus(Port_BenchPwmStatus_t* pStatus) {
	if (!pStatus) {
		return false;
	}

	const board::PowerStage::Status status = board::PowerStageGet().GetStatus();
	pStatus->Initialized	 = status.initialized;
	pStatus->DutyConfigured = status.dutyConfigured;
	pStatus->Enabled		 = status.enabled;
	pStatus->CounterRunning = status.counterRunning;
	pStatus->OutputsEnabled = status.outputsEnabled;
	pStatus->FrequencyHz	 = status.frequencyHz;
	pStatus->PeriodTicks	 = status.periodTicks;
	pStatus->DeadTimeNs		 = status.deadTimeNs;
	pStatus->DeadTimeTicks	 = status.deadTimeTicks;
	for (u32 i = 0U; i < 4U; i++) {
		pStatus->Ccr[i] = status.ccr[i];
	}
	pStatus->MaxDutyFraction = status.maxDuty;
	return true;
}

RET_STATE_t Port_Bench_SetPwmFrequency(u32 frequencyHz) {
	return board::PowerStageGet().SetPwmFrequency(frequencyHz);
}

RET_STATE_t Port_Bench_SetPwmDuty(float phaseU, float phaseV, float phaseW) {
	const app::domain::PhaseDuties duties = {
		.phaseU = phaseU,
		.phaseV = phaseV,
		.phaseW = phaseW,
	};
	return board::PowerStageGet().SetDuty(duties);
}

RET_STATE_t Port_Bench_EnablePwm(void) {
	return board::PowerStageGet().Enable();
}

void Port_Bench_DisablePwm(void) {
	board::PowerStageGet().Disable();
}

void Port_Bench_ForceSafeOff(void) {
	board::PowerStageGet().ForceSafeOff();
}

}  // extern "C"
