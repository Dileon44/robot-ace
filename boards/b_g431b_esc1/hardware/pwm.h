#ifndef __BOARD_PWM_H
#define __BOARD_PWM_H

#include "def_types.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

typedef struct {
	u32 FrequencyHz;
	u32 PeriodTicks;
	u32 DeadTimeNs;
	u32 DeadTimeTicks;
	u32 Compare[4];
	float MaxDutyFraction;
	bool CounterRunning;
	bool OutputsEnabled;
} BoardPwmStatus_t;

RET_STATE_t BoardPwm_Init(u32 frequency_hz, u32 dead_time_ns, u32 sample_offset_ns,
						  u32 sample_guard_ticks);
RET_STATE_t BoardPwm_SetFrequency(u32 frequency_hz);
RET_STATE_t BoardPwm_SetDuty(float phase_u, float phase_v, float phase_w);
RET_STATE_t BoardPwm_Enable(void);
void BoardPwm_DisableOutputs(void);
void BoardPwm_ForceSafeOff(void);

u32 BoardPwm_GetFrequencyHz(void);
u32 BoardPwm_GetPeriodTicks(void);
u32 BoardPwm_GetDeadTimeNs(void);
float BoardPwm_GetMaxDutyFraction(void);
bool BoardPwm_GetStatus(BoardPwmStatus_t* pStatus);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __BOARD_PWM_H */
