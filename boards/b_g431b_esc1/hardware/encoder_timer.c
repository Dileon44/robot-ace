#include "encoder_timer.h"
#include "mcu_platform.h"
#include "sys.h"

#define ENCODER_TIMER		   TIM3
#define ENCODER_TIMER_IRQ	   TIM3_IRQn
#define ENCODER_TIMER_IRQ_HDL TIM3_IRQHandler
#define ENCODER_TIMER_CLK_EN() LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_TIM3)
#define ENCODER_TIMER_CLK_DIS() LL_APB1_GRP1_DisableClock(LL_APB1_GRP1_PERIPH_TIM3)

static volatile bool EncoderTimerRunning = false;
static EncoderTimer_Clbk_t EncoderTimerClbk = NULL;
static void* EncoderTimerCtx = NULL;

bool EncoderTimer_Start(u32 frequency_hz, EncoderTimer_Clbk_t pClbk, void* pCtx) {
	if ((frequency_hz == 0U) || !pClbk || (frequency_hz > FREQ_1_MHZ)) {
		return false;
	}

	const u32 apb1		  = Mcu_ClockInfo.APB1;
	const u32 timer_clock = (LL_RCC_GetAPB1Prescaler() == LL_RCC_APB1_DIV_1) ? apb1 : (apb1 * 2U);
	if (timer_clock < FREQ_1_MHZ) {
		return false;
	}

	EncoderTimer_Stop();
	EncoderTimerClbk = pClbk;
	EncoderTimerCtx	 = pCtx;

	ENCODER_TIMER_CLK_EN();
	LL_TIM_DeInit(ENCODER_TIMER);

	const u32 prescaler = (timer_clock / FREQ_1_MHZ) - 1U;
	const u32 period	= (FREQ_1_MHZ / frequency_hz) - 1U;
	if ((prescaler == 0U) || (period == 0U)) {
		return false;
	}

	LL_TIM_InitTypeDef tb;
	LL_TIM_StructInit(&tb);
	tb.Prescaler		 = prescaler;
	tb.CounterMode		 = LL_TIM_COUNTERMODE_UP;
	tb.Autoreload		 = period;
	tb.ClockDivision	 = LL_TIM_CLOCKDIVISION_DIV1;
	tb.RepetitionCounter = 0U;
	if (LL_TIM_Init(ENCODER_TIMER, &tb) != SUCCESS) {
		return false;
	}

	LL_TIM_ClearFlag_UPDATE(ENCODER_TIMER);
	LL_TIM_EnableIT_UPDATE(ENCODER_TIMER);
	Sys_NVIC_SetPrioEnable(ENCODER_TIMER_IRQ, NVIC_IRQ_PRIO_ENCODER_STREAM);
	LL_TIM_EnableCounter(ENCODER_TIMER);
	EncoderTimerRunning = true;
	return true;
}

void EncoderTimer_Stop(void) {
	ENCODER_TIMER_CLK_EN();
	LL_TIM_DisableCounter(ENCODER_TIMER);
	LL_TIM_DisableIT_UPDATE(ENCODER_TIMER);
	LL_TIM_ClearFlag_UPDATE(ENCODER_TIMER);
	EncoderTimerRunning = false;
}

bool EncoderTimer_IsRunning(void) {
	return EncoderTimerRunning;
}

void ENCODER_TIMER_IRQ_HDL(void) {
	if (LL_TIM_IsActiveFlag_UPDATE(ENCODER_TIMER)) {
		LL_TIM_ClearFlag_UPDATE(ENCODER_TIMER);
		if (EncoderTimerRunning && EncoderTimerClbk) {
			EncoderTimerClbk(EncoderTimerCtx, Mcu_CpuCounter_Get());
		}
	}
}
