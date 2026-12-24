#ifndef __APP_PORT_BENCH_H
#define __APP_PORT_BENCH_H

#include "def_types.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

typedef struct {
	bool Initialized;
	bool DutyConfigured;
	bool Enabled;
	bool CounterRunning;
	bool OutputsEnabled;
	u32 FrequencyHz;
	u32 PeriodTicks;
	u32 DeadTimeNs;
	u32 DeadTimeTicks;
	u32 Ccr[4];
	float MaxDutyFraction;
} Port_BenchPwmStatus_t;

bool Port_Bench_GetPwmStatus(Port_BenchPwmStatus_t* pStatus);
RET_STATE_t Port_Bench_SetPwmFrequency(u32 frequencyHz);
RET_STATE_t Port_Bench_SetPwmDuty(float phaseU, float phaseV, float phaseW);
RET_STATE_t Port_Bench_EnablePwm(void);
void Port_Bench_DisablePwm(void);
void Port_Bench_ForceSafeOff(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __APP_PORT_BENCH_H */
