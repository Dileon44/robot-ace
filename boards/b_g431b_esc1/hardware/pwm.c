#include "pwm.h"
#include "board_hardware.h"
#include "board_variant.h"
#include "gpio.h"
#include "mcu_ll.h"
#include "mcu_platform.h"

#include <math.h>

#define PWM_TIMER	TIM1
#define PWM_MAX_ARR 0xFFFFU

static u32 TimerClockHz		 = 0U;
static u32 PeriodTicks		 = 0U;
static u32 FrequencyHz		 = 0U;
static u32 DeadTimeNs		 = 0U;
static u32 SampleOffsetTicks = 0U;
static u32 DeadTimeTicks	 = 0U;
static u32 SampleGuardTicks	 = 0U;
static float PhaseDuty[3]	 = {0.5f, 0.5f, 0.5f};
static bool PwmInitialized	 = false;

static u32 Pwm_TimerClockHz(void) {
	const u32 apb2 = Mcu_ClockInfo.APB2;
	if (LL_RCC_GetAPB2Prescaler() == LL_RCC_APB2_DIV_1) {
		return apb2;
	}
	return apb2 * 2U;
}

// Convert DTG[7:0] to the deadtime duration in units of t_DTS.
static u32 Pwm_DtgDurationTicks(u32 dtg) {
	if ((dtg & 0x80U) == 0U) {
		return dtg;
	}
	if ((dtg & 0xC0U) == 0x80U) {
		return (64U + (dtg & 0x3FU)) * 2U;
	}
	if ((dtg & 0xE0U) == 0xC0U) {
		return (32U + (dtg & 0x1FU)) * 8U;
	}
	return (32U + (dtg & 0x1FU)) * 16U;
}

// Pick the smallest DTG code whose deadtime is not shorter than requested.
static u8 Pwm_EncodeDeadTime(u32 timer_clock_hz, u32 dead_time_ns) {
	const u64 requested = (u64)dead_time_ns * (u64)timer_clock_hz;
	for (u32 dtg = 0U; dtg <= 0xFFU; dtg++) {
		const u64 actual = (u64)Pwm_DtgDurationTicks(dtg) * 1000000000ULL;
		if (actual >= requested) {
			return (u8)dtg;
		}
	}
	return 0xFFU;
}

static bool Pwm_CalcPeriod(u32 timer_clock_hz, u32 frequency_hz, u32* arr_out, u32* actual_hz_out) {
	if ((frequency_hz == 0U) || !arr_out || !actual_hz_out) {
		return false;
	}

	// Center-aligned PWM: f = timer_clock / (2 * ARR).
	const u64 denom = 2ULL * (u64)frequency_hz;
	const u64 arr64 = ((u64)timer_clock_hz + (u64)frequency_hz) / denom;
	if ((arr64 < 1ULL) || (arr64 > (u64)PWM_MAX_ARR)) {
		return false;
	}

	const u32 arr  = (u32)arr64;
	*arr_out	   = arr;
	*actual_hz_out = timer_clock_hz / (2U * arr);
	return true;
}

static u32 Pwm_DutyToCompare(float duty, u32 arr) {
	if (!(duty > 0.0f)) {
		return 0U;
	}
	if (duty > 1.0f) {
		duty = 1.0f;
	}
	const float scaled = duty * (float)arr;
	u32 ccr			   = (u32)(scaled + 0.5f);
	if (ccr > arr) {
		ccr = arr;
	}
	return ccr;
}

static void Pwm_WriteComparePreload(void) {
	LL_TIM_OC_SetCompareCH1(PWM_TIMER, Pwm_DutyToCompare(PhaseDuty[0], PeriodTicks));
	LL_TIM_OC_SetCompareCH2(PWM_TIMER, Pwm_DutyToCompare(PhaseDuty[1], PeriodTicks));
	LL_TIM_OC_SetCompareCH3(PWM_TIMER, Pwm_DutyToCompare(PhaseDuty[2], PeriodTicks));
}

static u32 Pwm_SampleCompareValue(void) {
	if (PeriodTicks <= (SampleOffsetTicks + 1U)) {
		return 1U;
	}
	return PeriodTicks - SampleOffsetTicks;
}

static void Pwm_WritePeriodAndCompare(void) {
	LL_TIM_DisableUpdateEvent(PWM_TIMER);
	LL_TIM_SetAutoReload(PWM_TIMER, PeriodTicks);
	Pwm_WriteComparePreload();
	LL_TIM_OC_SetCompareCH4(PWM_TIMER, Pwm_SampleCompareValue());
	LL_TIM_EnableUpdateEvent(PWM_TIMER);

	if (!LL_TIM_IsEnabledCounter(PWM_TIMER)) {
		LL_TIM_GenerateEvent_UPDATE(PWM_TIMER);
	}
}

RET_STATE_t BoardPwm_Init(u32 frequency_hz, u32 dead_time_ns, u32 sample_offset_ns,
						  u32 sample_guard_ticks) {
	if (PwmInitialized) {
		BoardPwm_ForceSafeOff();
	}

	// Keep the gate pins actively low until TIM1 outputs are configured safe.
	BoardGate_Init();
	BoardGate_AllOff();

	TimerClockHz = Pwm_TimerClockHz();
	if ((TimerClockHz == 0U) || (dead_time_ns == 0U) || (sample_offset_ns == 0U)) {
		return RET_STATE_ERR_PARAM;
	}

	u32 actual_hz = 0U;
	u32 arr		  = 0U;
	if (!Pwm_CalcPeriod(TimerClockHz, frequency_hz, &arr, &actual_hz)) {
		return RET_STATE_ERR_PARAM;
	}

	FrequencyHz		 = actual_hz;
	PeriodTicks		 = arr;
	DeadTimeNs		 = dead_time_ns;
	SampleGuardTicks = sample_guard_ticks;
	SampleOffsetTicks =
		(u32)(((u64)sample_offset_ns * TimerClockHz + 999999999ULL) / 1000000000ULL);
	if (SampleOffsetTicks == 0U) {
		SampleOffsetTicks = 1U;
	}
	PhaseDuty[0] = 0.5f;
	PhaseDuty[1] = 0.5f;
	PhaseDuty[2] = 0.5f;

	LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_TIM1);
	LL_TIM_DeInit(PWM_TIMER);

	LL_TIM_InitTypeDef time_base;
	LL_TIM_StructInit(&time_base);
	time_base.Prescaler			= 0U;
	time_base.CounterMode		= LL_TIM_COUNTERMODE_CENTER_DOWN;
	time_base.Autoreload		= PeriodTicks;
	time_base.ClockDivision		= LL_TIM_CLOCKDIVISION_DIV1;
	time_base.RepetitionCounter = 0U;
	if (LL_TIM_Init(PWM_TIMER, &time_base) != SUCCESS) {
		return RET_STATE_ERROR;
	}
	LL_TIM_EnableARRPreload(PWM_TIMER);

	const u32 channels[3]	= {LL_TIM_CHANNEL_CH1, LL_TIM_CHANNEL_CH2, LL_TIM_CHANNEL_CH3};
	const u32 channels_n[3] = {LL_TIM_CHANNEL_CH1N, LL_TIM_CHANNEL_CH2N, LL_TIM_CHANNEL_CH3N};
	for (u32 i = 0U; i < 3U; i++) {
		LL_TIM_OC_SetMode(PWM_TIMER, channels[i], LL_TIM_OCMODE_FORCED_INACTIVE);
		LL_TIM_OC_EnablePreload(PWM_TIMER, channels[i]);
		LL_TIM_OC_SetPolarity(PWM_TIMER, channels[i], LL_TIM_OCPOLARITY_HIGH);
		LL_TIM_OC_SetPolarity(PWM_TIMER, channels_n[i], LL_TIM_OCPOLARITY_HIGH);
		LL_TIM_OC_SetIdleState(PWM_TIMER, channels[i], LL_TIM_OCIDLESTATE_LOW);
		LL_TIM_OC_SetIdleState(PWM_TIMER, channels_n[i], LL_TIM_OCIDLESTATE_LOW);
	}

	LL_TIM_BDTR_InitTypeDef bdtr;
	LL_TIM_BDTR_StructInit(&bdtr);
	bdtr.OSSRState		 = LL_TIM_OSSR_ENABLE;
	bdtr.OSSIState		 = LL_TIM_OSSI_ENABLE;
	bdtr.LockLevel		 = LL_TIM_LOCKLEVEL_OFF;
	const u8 dtg		 = Pwm_EncodeDeadTime(TimerClockHz, DeadTimeNs);
	DeadTimeTicks		 = Pwm_DtgDurationTicks(dtg);
	bdtr.DeadTime		 = dtg;
	bdtr.BreakState		 = LL_TIM_BREAK_DISABLE;
	bdtr.Break2State	 = LL_TIM_BREAK2_DISABLE;
	bdtr.AutomaticOutput = LL_TIM_AUTOMATICOUTPUT_DISABLE;
	LL_TIM_BDTR_Init(PWM_TIMER, &bdtr);

	// Keep the main outputs forced low and disable complementary outputs while idle.
	// CH4 has no output pin; its OC4REF drives TRGO2 for the ADC trigger.
	LL_TIM_OC_SetMode(PWM_TIMER, LL_TIM_CHANNEL_CH4, LL_TIM_OCMODE_PWM1);
	LL_TIM_OC_EnablePreload(PWM_TIMER, LL_TIM_CHANNEL_CH4);
	LL_TIM_SetTriggerOutput2(PWM_TIMER, LL_TIM_TRGO2_OC4);

	LL_TIM_CC_EnableChannel(PWM_TIMER,
							LL_TIM_CHANNEL_CH1 | LL_TIM_CHANNEL_CH2 | LL_TIM_CHANNEL_CH3);
	LL_TIM_CC_DisableChannel(PWM_TIMER,
							 LL_TIM_CHANNEL_CH1N | LL_TIM_CHANNEL_CH2N | LL_TIM_CHANNEL_CH3N);
	// MOE stays enabled while phase outputs are forced inactive so that
	// OC4REF/TRGO2 can trigger the ADC without any gate pulses.
	LL_TIM_EnableAllOutputs(PWM_TIMER);
	Pwm_WritePeriodAndCompare();

	// Only now switch pins to TIM1 alternate functions; outputs are forced low.
	GPIO_Pwm_Init();

	// Keep the counter running with all outputs forced off so the ADC trigger
	// and current calibration can work while the power stage is disabled.
	LL_TIM_EnableCounter(PWM_TIMER);

	PwmInitialized = true;
	return RET_STATE_SUCCESS;
}

RET_STATE_t BoardPwm_SetFrequency(u32 frequency_hz) {
	if (!PwmInitialized) {
		return RET_STATE_ERROR;
	}

	u32 actual_hz = 0U;
	u32 arr		  = 0U;
	if (!Pwm_CalcPeriod(TimerClockHz, frequency_hz, &arr, &actual_hz)) {
		return RET_STATE_ERR_PARAM;
	}

	FrequencyHz = actual_hz;
	PeriodTicks = arr;
	Pwm_WritePeriodAndCompare();
	return RET_STATE_SUCCESS;
}

RET_STATE_t BoardPwm_SetDuty(float phase_u, float phase_v, float phase_w) {
	if (!PwmInitialized) {
		return RET_STATE_ERROR;
	}
	const float duties[3] = {phase_u, phase_v, phase_w};
	for (u32 i = 0U; i < 3U; i++) {
		if (isnan(duties[i]) || isinf(duties[i]) || (duties[i] < 0.0f) || (duties[i] > 1.0f)) {
			return RET_STATE_ERR_PARAM;
		}
		PhaseDuty[i] = duties[i];
	}

	LL_TIM_DisableUpdateEvent(PWM_TIMER);
	Pwm_WriteComparePreload();
	LL_TIM_EnableUpdateEvent(PWM_TIMER);
	if (!LL_TIM_IsEnabledCounter(PWM_TIMER)) {
		LL_TIM_GenerateEvent_UPDATE(PWM_TIMER);
	}
	return RET_STATE_SUCCESS;
}

RET_STATE_t BoardPwm_Enable(void) {
	if (!PwmInitialized) {
		return RET_STATE_ERROR;
	}

	LL_TIM_DisableAllOutputs(PWM_TIMER);
	LL_TIM_DisableCounter(PWM_TIMER);

	LL_TIM_OC_SetMode(PWM_TIMER, LL_TIM_CHANNEL_CH1, LL_TIM_OCMODE_PWM1);
	LL_TIM_OC_SetMode(PWM_TIMER, LL_TIM_CHANNEL_CH2, LL_TIM_OCMODE_PWM1);
	LL_TIM_OC_SetMode(PWM_TIMER, LL_TIM_CHANNEL_CH3, LL_TIM_OCMODE_PWM1);
	LL_TIM_GenerateEvent_COM(PWM_TIMER);

	LL_TIM_CC_EnableChannel(PWM_TIMER, LL_TIM_CHANNEL_CH1 | LL_TIM_CHANNEL_CH2 |
										   LL_TIM_CHANNEL_CH3 | LL_TIM_CHANNEL_CH1N |
										   LL_TIM_CHANNEL_CH2N | LL_TIM_CHANNEL_CH3N);

	LL_TIM_SetCounter(PWM_TIMER, 0U);
	LL_TIM_GenerateEvent_UPDATE(PWM_TIMER);
	LL_TIM_EnableAllOutputs(PWM_TIMER);
	LL_TIM_EnableCounter(PWM_TIMER);
	return RET_STATE_SUCCESS;
}

void BoardPwm_DisableOutputs(void) {
	if (!PwmInitialized) {
		return;
	}

	// Cut outputs first (idle low via OSSI), then force both outputs of every
	// leg inactive. Re-enable MOE only while all outputs are forced inactive so
	// the counter/ADC trigger remains available without gate pulses.
	LL_TIM_DisableAllOutputs(PWM_TIMER);
	LL_TIM_OC_SetMode(PWM_TIMER, LL_TIM_CHANNEL_CH1, LL_TIM_OCMODE_FORCED_INACTIVE);
	LL_TIM_OC_SetMode(PWM_TIMER, LL_TIM_CHANNEL_CH2, LL_TIM_OCMODE_FORCED_INACTIVE);
	LL_TIM_OC_SetMode(PWM_TIMER, LL_TIM_CHANNEL_CH3, LL_TIM_OCMODE_FORCED_INACTIVE);
	LL_TIM_CC_EnableChannel(PWM_TIMER,
							LL_TIM_CHANNEL_CH1 | LL_TIM_CHANNEL_CH2 | LL_TIM_CHANNEL_CH3);
	LL_TIM_CC_DisableChannel(PWM_TIMER,
							 LL_TIM_CHANNEL_CH1N | LL_TIM_CHANNEL_CH2N | LL_TIM_CHANNEL_CH3N);
	LL_TIM_GenerateEvent_COM(PWM_TIMER);
	LL_TIM_EnableAllOutputs(PWM_TIMER);
}

void BoardPwm_ForceSafeOff(void) {
	if (!PwmInitialized) {
		return;
	}

	// Cut outputs immediately, force both outputs of every leg inactive and
	// stop the timer completely for a fault-safe state.
	LL_TIM_DisableAllOutputs(PWM_TIMER);
	LL_TIM_OC_SetMode(PWM_TIMER, LL_TIM_CHANNEL_CH1, LL_TIM_OCMODE_FORCED_INACTIVE);
	LL_TIM_OC_SetMode(PWM_TIMER, LL_TIM_CHANNEL_CH2, LL_TIM_OCMODE_FORCED_INACTIVE);
	LL_TIM_OC_SetMode(PWM_TIMER, LL_TIM_CHANNEL_CH3, LL_TIM_OCMODE_FORCED_INACTIVE);
	LL_TIM_CC_EnableChannel(PWM_TIMER,
							LL_TIM_CHANNEL_CH1 | LL_TIM_CHANNEL_CH2 | LL_TIM_CHANNEL_CH3);
	LL_TIM_CC_DisableChannel(PWM_TIMER,
							 LL_TIM_CHANNEL_CH1N | LL_TIM_CHANNEL_CH2N | LL_TIM_CHANNEL_CH3N);
	LL_TIM_GenerateEvent_COM(PWM_TIMER);
	LL_TIM_DisableCounter(PWM_TIMER);
}

u32 BoardPwm_GetFrequencyHz(void) {
	return FrequencyHz;
}

u32 BoardPwm_GetPeriodTicks(void) {
	return PeriodTicks;
}

u32 BoardPwm_GetDeadTimeNs(void) {
	return DeadTimeNs;
}

float BoardPwm_GetMaxDutyFraction(void) {
	if ((PeriodTicks == 0U) || !PwmInitialized) {
		return 0.0f;
	}
	const u32 reserve = SampleOffsetTicks + DeadTimeTicks + SampleGuardTicks;
	if (PeriodTicks <= reserve + 1U) {
		return 0.0f;
	}
	const u32 max_compare = PeriodTicks - reserve;
	return (float)max_compare / (float)PeriodTicks;
}

bool BoardPwm_GetStatus(BoardPwmStatus_t* pStatus) {
	if (!pStatus) {
		return false;
	}

	*pStatus		 = (BoardPwmStatus_t){};
	pStatus->FrequencyHz	 = FrequencyHz;
	pStatus->PeriodTicks	 = PeriodTicks;
	pStatus->DeadTimeTicks	 = DeadTimeTicks;
	if (TimerClockHz != 0U) {
		pStatus->DeadTimeNs = (u32)(((u64)DeadTimeTicks * 1000000000ULL + TimerClockHz / 2U) /
									TimerClockHz);
	} else {
		pStatus->DeadTimeNs = DeadTimeNs;
	}
	pStatus->MaxDutyFraction = BoardPwm_GetMaxDutyFraction();
	if (!PwmInitialized) {
		return false;
	}

	pStatus->Compare[0] = LL_TIM_OC_GetCompareCH1(PWM_TIMER);
	pStatus->Compare[1] = LL_TIM_OC_GetCompareCH2(PWM_TIMER);
	pStatus->Compare[2] = LL_TIM_OC_GetCompareCH3(PWM_TIMER);
	pStatus->Compare[3] = LL_TIM_OC_GetCompareCH4(PWM_TIMER);
	pStatus->CounterRunning = LL_TIM_IsEnabledCounter(PWM_TIMER) != 0U;
	pStatus->OutputsEnabled = LL_TIM_IsEnabledAllOutputs(PWM_TIMER) != 0U;
	return true;
}
