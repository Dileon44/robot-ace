#include "adc.h"
#include "sys.h"

#define ADC_1		ADC1
#define ADC_2		ADC2
#define ADC_IRQ_HDL ADC1_2_IRQHandler

#define ADC_CLK_EN()  LL_AHB2_GRP1_EnableClock(LL_AHB2_GRP1_PERIPH_ADC12)
#define ADC_CLK_DIS() LL_AHB2_GRP1_DisableClock(LL_AHB2_GRP1_PERIPH_ADC12)

#define ADC_RES			LL_ADC_RESOLUTION_12B
#define ADC_SAMPLE_TIME LL_ADC_SAMPLINGTIME_12CYCLES_5

#define ADC_1_CURRSENS_U_CH LL_ADC_CHANNEL_VOPAMP1
#define ADC_2_CURRSENS_V_CH LL_ADC_CHANNEL_VOPAMP2
#define ADC_2_CURRSENS_W_CH LL_ADC_CHANNEL_VOPAMP3_ADC2

static BoardCurrentSense_Clbk_t ADC_CurrSens_ConvDoneClbk = NULL;

static void ADC_DelayUs(u32 us) {
	for (u32 waitLoopIndex = (SystemCoreClock / FREQ_1_MHZ) * us; waitLoopIndex != 0;
		 waitLoopIndex--) {
		PL_NOP();
	}
}

static bool ADC_PowerUp(ADC_TypeDef* pAdc) {
	LL_ADC_DisableDeepPowerDown(pAdc);
	LL_ADC_EnableInternalRegulator(pAdc);
	ADC_DelayUs(LL_ADC_DELAY_INTERNAL_REGUL_STAB_US);

	if (LL_ADC_IsEnabled(pAdc)) {
		LL_ADC_INJ_StopConversion(pAdc);
		LL_ADC_Disable(pAdc);
		while (LL_ADC_IsEnabled(pAdc)) {
		}
	}

	LL_ADC_InitTypeDef ADC_InitStruct;
	LL_ADC_StructInit(&ADC_InitStruct);
	ADC_InitStruct.Resolution = ADC_RES;
	if (LL_ADC_Init(pAdc, &ADC_InitStruct) != SUCCESS) {
		PANIC();
		return false;
	}

	return true;
}

static bool ADC_InjSeqInit(ADC_TypeDef* pAdc, u32 seqLen) {
	LL_ADC_INJ_InitTypeDef ADC_InjInitStruct;
	LL_ADC_INJ_StructInit(&ADC_InjInitStruct);
	ADC_InjInitStruct.TriggerSource	= LL_ADC_INJ_TRIG_EXT_TIM1_TRGO2;
	ADC_InjInitStruct.SequencerLength  = seqLen;
	ADC_InjInitStruct.SequencerDiscont = LL_ADC_INJ_SEQ_DISCONT_DISABLE;
	ADC_InjInitStruct.TrigAuto		   = LL_ADC_INJ_TRIG_INDEPENDENT;
	if (LL_ADC_INJ_Init(pAdc, &ADC_InjInitStruct) != SUCCESS) {
		PANIC();
		return false;
	}

	LL_ADC_INJ_SetQueueMode(pAdc, LL_ADC_INJ_QUEUE_DISABLE);

	return true;
}

static void ADC_ChannelInit(ADC_TypeDef* pAdc, u32 rank, u32 channel) {
	LL_ADC_INJ_SetSequencerRanks(pAdc, rank, channel);
	LL_ADC_SetChannelSingleDiff(pAdc, channel, LL_ADC_SINGLE_ENDED);
	LL_ADC_SetChannelSamplingTime(pAdc, channel, ADC_SAMPLE_TIME);
}

static bool ADC_Calibrate(ADC_TypeDef* pAdc) {
	LL_ADC_StartCalibration(pAdc, LL_ADC_SINGLE_ENDED);
	while (LL_ADC_IsCalibrationOnGoing(pAdc)) {
	}

	u32 cpuCyclesPerAdcCycle = (SystemCoreClock / Mcu_ClockInfo.ADC) + 1U;
	for (u32 waitLoopIndex = LL_ADC_DELAY_CALIB_ENABLE_ADC_CYCLES * cpuCyclesPerAdcCycle;
		 waitLoopIndex != 0; waitLoopIndex--) {
		PL_NOP();
	}

	LL_ADC_Enable(pAdc);
	while (!LL_ADC_IsActiveFlag_ADRDY(pAdc)) {
	}

	return true;
}

bool ADC_CurrSens_Init(BoardCurrentSense_Clbk_t pConvDoneClbk) {
	if (!Mcu_InitState.Sys) {
		PANIC();
		return false;
	}

	if (!Mcu_ClockInfo.ADC) {
		PANIC();
		return false;
	}

	ADC_CurrSens_ConvDoneClbk = pConvDoneClbk;

	ADC_CLK_EN();

	if (!ADC_PowerUp(ADC_1) || !ADC_PowerUp(ADC_2)) {
		ADC_CurrSens_DeInit();
		return false;
	}

	LL_ADC_CommonInitTypeDef ADC_CommonInitStruct;
	LL_ADC_CommonStructInit(&ADC_CommonInitStruct);
	ADC_CommonInitStruct.CommonClock = LL_ADC_CLOCK_ASYNC_DIV1;
	if (LL_ADC_CommonInit(__LL_ADC_COMMON_INSTANCE(ADC_1), &ADC_CommonInitStruct) != SUCCESS) {
		PANIC();
		ADC_CurrSens_DeInit();
		return false;
	}

	if (!ADC_InjSeqInit(ADC_1, LL_ADC_INJ_SEQ_SCAN_DISABLE)) {
		ADC_CurrSens_DeInit();
		return false;
	}
	ADC_ChannelInit(ADC_1, LL_ADC_INJ_RANK_1, ADC_1_CURRSENS_U_CH);

	if (!ADC_InjSeqInit(ADC_2, LL_ADC_INJ_SEQ_SCAN_ENABLE_2RANKS)) {
		ADC_CurrSens_DeInit();
		return false;
	}
	ADC_ChannelInit(ADC_2, LL_ADC_INJ_RANK_1, ADC_2_CURRSENS_V_CH);
	ADC_ChannelInit(ADC_2, LL_ADC_INJ_RANK_2, ADC_2_CURRSENS_W_CH);

	ADC_Calibrate(ADC_1);
	ADC_Calibrate(ADC_2);

	// TRGO2/OC4REF falling edge selects one sample point per center-aligned period.
	LL_ADC_INJ_SetTriggerEdge(ADC_1, LL_ADC_INJ_TRIG_EXT_FALLING);
	LL_ADC_INJ_SetTriggerEdge(ADC_2, LL_ADC_INJ_TRIG_EXT_FALLING);

	LL_ADC_ClearFlag_JEOS(ADC_1);
	LL_ADC_ClearFlag_JEOS(ADC_2);
	LL_ADC_EnableIT_JEOS(ADC_2);

	Sys_NVIC_SetPrioEnable(ADC_IRQ, NVIC_IRQ_PRIO_ADC_CURR_SENS);

	// Arm injected sequences for hardware triggers. JADSTART remains set in
	// external-trigger mode, so every TIM1 TRGO2 edge starts a new conversion.
	LL_ADC_INJ_StartConversion(ADC_1);
	LL_ADC_INJ_StartConversion(ADC_2);

	return true;
}

bool ADC_CurrSens_DeInit(void) {
	if (!Mcu_InitState.Sys) {
		PANIC();
		return false;
	}

	Sys_NVIC_Disable(ADC_IRQ);
	LL_ADC_DisableIT_JEOS(ADC_2);

	if (LL_ADC_IsEnabled(ADC_1)) {
		LL_ADC_INJ_StopConversion(ADC_1);
		LL_ADC_Disable(ADC_1);
		while (LL_ADC_IsEnabled(ADC_1)) {
		}
	}
	if (LL_ADC_IsEnabled(ADC_2)) {
		LL_ADC_INJ_StopConversion(ADC_2);
		LL_ADC_Disable(ADC_2);
		while (LL_ADC_IsEnabled(ADC_2)) {
		}
	}

	bool rs = true;
	rs		= rs && (LL_ADC_DeInit(ADC_1) == SUCCESS);
	rs		= rs && (LL_ADC_DeInit(ADC_2) == SUCCESS);

	ADC_CLK_DIS();
	ADC_CurrSens_ConvDoneClbk = NULL;

	return rs;
}

void ADC_IRQ_HDL(void) {
	if (!LL_ADC_IsActiveFlag_JEOS(ADC_2)) {
		return;
	}

	LL_ADC_ClearFlag_JEOS(ADC_1);
	LL_ADC_ClearFlag_JEOS(ADC_2);

	if (!ADC_CurrSens_ConvDoneClbk) {
		return;
	}

	u16 raw[BOARD_CURRENT_SENSE_PHASE_NUM];
	raw[BOARD_CURRENT_SENSE_PHASE_U] = LL_ADC_INJ_ReadConversionData12(ADC_1, LL_ADC_INJ_RANK_1);
	raw[BOARD_CURRENT_SENSE_PHASE_V] = LL_ADC_INJ_ReadConversionData12(ADC_2, LL_ADC_INJ_RANK_1);
	raw[BOARD_CURRENT_SENSE_PHASE_W] = LL_ADC_INJ_ReadConversionData12(ADC_2, LL_ADC_INJ_RANK_2);

	ADC_CurrSens_ConvDoneClbk(raw, BOARD_CURRENT_SENSE_PHASE_NUM);
}
