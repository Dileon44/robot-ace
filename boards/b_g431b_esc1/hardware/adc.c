#include "adc.h"
#include "board_variant.h"
#include "sys.h"

#define ADC_1		ADC1
#define ADC_2		ADC2
#define ADC_IRQ		ADC1_2_IRQn
#define ADC_IRQ_HDL ADC1_2_IRQHandler

#define ADC_CLK_EN()  LL_AHB2_GRP1_EnableClock(LL_AHB2_GRP1_PERIPH_ADC12)
#define ADC_CLK_DIS() LL_AHB2_GRP1_DisableClock(LL_AHB2_GRP1_PERIPH_ADC12)

#define ADC_RES				 LL_ADC_RESOLUTION_12B
#define ADC_SAMPLE_TIME		 LL_ADC_SAMPLINGTIME_12CYCLES_5
#define ADC_SLOW_SAMPLE_TIME LL_ADC_SAMPLINGTIME_47CYCLES_5

#define ADC_1_CURRSENS_U_CH LL_ADC_CHANNEL_VOPAMP1
#define ADC_2_CURRSENS_V_CH LL_ADC_CHANNEL_VOPAMP2
#define ADC_2_CURRSENS_W_CH LL_ADC_CHANNEL_VOPAMP3_ADC2

#define ADC_1_VBUS_CH LL_ADC_CHANNEL_1
#define ADC_1_TEMP_CH LL_ADC_CHANNEL_5
#define ADC_1_POT_CH  POT_ADC_CHANNEL

#define SLOW_ADC_DMA			DMA1
#define SLOW_ADC_DMA_CHANNEL	LL_DMA_CHANNEL_3
#define SLOW_ADC_TIMER			TIM7
#define SLOW_ADC_TIMER_CLK_EN() LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_TIM7)

static BoardCurrentSense_Clbk_t ADC_CurrSens_ConvDoneClbk = NULL;
static volatile u16 SlowAdcRaw[3]						  = {0, 0, 0};
static bool AdcCommonInitialized						  = false;
static bool SlowAdcInitialized							  = false;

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
	ADC_InjInitStruct.TriggerSource	   = LL_ADC_INJ_TRIG_EXT_TIM1_TRGO2;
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

static void ADC_RegularSeqInit(void) {
	LL_ADC_REG_SetTriggerSource(ADC_1, LL_ADC_REG_TRIG_EXT_TIM7_TRGO);
	LL_ADC_REG_SetContinuousMode(ADC_1, LL_ADC_REG_CONV_SINGLE);
	LL_ADC_REG_SetSequencerLength(ADC_1, LL_ADC_REG_SEQ_SCAN_ENABLE_3RANKS);
	LL_ADC_REG_SetSequencerRanks(ADC_1, LL_ADC_REG_RANK_1, ADC_1_VBUS_CH);
	LL_ADC_SetChannelSingleDiff(ADC_1, ADC_1_VBUS_CH, LL_ADC_SINGLE_ENDED);
	LL_ADC_SetChannelSamplingTime(ADC_1, ADC_1_VBUS_CH, ADC_SLOW_SAMPLE_TIME);
	LL_ADC_REG_SetSequencerRanks(ADC_1, LL_ADC_REG_RANK_2, ADC_1_TEMP_CH);
	LL_ADC_SetChannelSingleDiff(ADC_1, ADC_1_TEMP_CH, LL_ADC_SINGLE_ENDED);
	LL_ADC_SetChannelSamplingTime(ADC_1, ADC_1_TEMP_CH, ADC_SLOW_SAMPLE_TIME);
	LL_ADC_REG_SetSequencerRanks(ADC_1, LL_ADC_REG_RANK_3, ADC_1_POT_CH);
	LL_ADC_SetChannelSingleDiff(ADC_1, ADC_1_POT_CH, LL_ADC_SINGLE_ENDED);
	LL_ADC_SetChannelSamplingTime(ADC_1, ADC_1_POT_CH, ADC_SLOW_SAMPLE_TIME);
	LL_ADC_REG_SetDMATransfer(ADC_1, LL_ADC_REG_DMA_TRANSFER_UNLIMITED);
	LL_ADC_REG_SetOverrun(ADC_1, LL_ADC_REG_OVR_DATA_OVERWRITTEN);
}

static bool ADC_CommonInit(void) {
	if (AdcCommonInitialized) {
		return true;
	}

	if (!Mcu_InitState.Sys) {
		PANIC();
		return false;
	}
	if (!Mcu_ClockInfo.ADC) {
		PANIC();
		return false;
	}

	ADC_CLK_EN();

	if (!ADC_PowerUp(ADC_1) || !ADC_PowerUp(ADC_2)) {
		return false;
	}

	LL_ADC_CommonInitTypeDef ADC_CommonInitStruct;
	LL_ADC_CommonStructInit(&ADC_CommonInitStruct);
	ADC_CommonInitStruct.CommonClock = LL_ADC_CLOCK_ASYNC_DIV1;
	if (LL_ADC_CommonInit(__LL_ADC_COMMON_INSTANCE(ADC_1), &ADC_CommonInitStruct) != SUCCESS) {
		PANIC();
		return false;
	}

	if (!ADC_InjSeqInit(ADC_1, LL_ADC_INJ_SEQ_SCAN_DISABLE)) {
		return false;
	}
	ADC_ChannelInit(ADC_1, LL_ADC_INJ_RANK_1, ADC_1_CURRSENS_U_CH);

	if (!ADC_InjSeqInit(ADC_2, LL_ADC_INJ_SEQ_SCAN_ENABLE_2RANKS)) {
		return false;
	}
	ADC_ChannelInit(ADC_2, LL_ADC_INJ_RANK_1, ADC_2_CURRSENS_V_CH);
	ADC_ChannelInit(ADC_2, LL_ADC_INJ_RANK_2, ADC_2_CURRSENS_W_CH);

	ADC_RegularSeqInit();

	ADC_Calibrate(ADC_1);
	ADC_Calibrate(ADC_2);

	// TRGO2/OC4REF falling edge selects one sample point per center-aligned period.
	LL_ADC_INJ_SetTriggerEdge(ADC_1, LL_ADC_INJ_TRIG_EXT_FALLING);
	LL_ADC_INJ_SetTriggerEdge(ADC_2, LL_ADC_INJ_TRIG_EXT_FALLING);

	LL_ADC_ClearFlag_JEOS(ADC_1);
	LL_ADC_ClearFlag_JEOS(ADC_2);

	AdcCommonInitialized = true;
	return true;
}

static bool ADC_SlowDmaInit(void) {
	LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_DMAMUX1);
	LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_DMA1);

	LL_DMA_InitTypeDef dma;
	LL_DMA_StructInit(&dma);
	dma.PeriphOrM2MSrcAddress  = LL_ADC_DMA_GetRegAddr(ADC_1, LL_ADC_DMA_REG_REGULAR_DATA);
	dma.MemoryOrM2MDstAddress  = (u32)SlowAdcRaw;
	dma.Direction			   = LL_DMA_DIRECTION_PERIPH_TO_MEMORY;
	dma.Mode				   = LL_DMA_MODE_CIRCULAR;
	dma.PeriphOrM2MSrcIncMode  = LL_DMA_PERIPH_NOINCREMENT;
	dma.MemoryOrM2MDstIncMode  = LL_DMA_MEMORY_INCREMENT;
	dma.PeriphOrM2MSrcDataSize = LL_DMA_PDATAALIGN_HALFWORD;
	dma.MemoryOrM2MDstDataSize = LL_DMA_MDATAALIGN_HALFWORD;
	dma.NbData				   = 3U;
	dma.PeriphRequest		   = LL_DMAMUX_REQ_ADC1;
	dma.Priority			   = LL_DMA_PRIORITY_LOW;
	if (LL_DMA_Init(SLOW_ADC_DMA, SLOW_ADC_DMA_CHANNEL, &dma) != SUCCESS) {
		return false;
	}
	LL_DMA_EnableChannel(SLOW_ADC_DMA, SLOW_ADC_DMA_CHANNEL);
	return true;
}

static bool ADC_SlowTimerInit(u32 frequency_hz) {
	if ((frequency_hz == 0U) || (frequency_hz > FREQ_1_MHZ)) {
		return false;
	}

	const u32 apb1		  = Mcu_ClockInfo.APB1;
	const u32 timer_clock = (LL_RCC_GetAPB1Prescaler() == LL_RCC_APB1_DIV_1) ? apb1 : (apb1 * 2U);
	if (timer_clock < FREQ_1_MHZ) {
		return false;
	}

	SLOW_ADC_TIMER_CLK_EN();
	LL_TIM_DeInit(SLOW_ADC_TIMER);

	LL_TIM_InitTypeDef tb;
	LL_TIM_StructInit(&tb);
	tb.Prescaler		 = (timer_clock / FREQ_1_MHZ) - 1U;
	tb.CounterMode		 = LL_TIM_COUNTERMODE_UP;
	tb.Autoreload		 = (FREQ_1_MHZ / frequency_hz) - 1U;
	tb.ClockDivision	 = LL_TIM_CLOCKDIVISION_DIV1;
	tb.RepetitionCounter = 0U;
	if (LL_TIM_Init(SLOW_ADC_TIMER, &tb) != SUCCESS) {
		return false;
	}
	LL_TIM_SetTriggerOutput(SLOW_ADC_TIMER, LL_TIM_TRGO_UPDATE);
	LL_TIM_EnableCounter(SLOW_ADC_TIMER);
	return true;
}

bool ADC_CurrSens_Init(BoardCurrentSense_Clbk_t pConvDoneClbk) {
	ADC_CurrSens_ConvDoneClbk = pConvDoneClbk;
	if (!ADC_CommonInit()) {
		return false;
	}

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
	Sys_NVIC_Disable(ADC_IRQ);
	LL_ADC_DisableIT_JEOS(ADC_2);

	if (LL_ADC_IsEnabled(ADC_1)) {
		LL_ADC_INJ_StopConversion(ADC_1);
	}
	if (LL_ADC_IsEnabled(ADC_2)) {
		LL_ADC_INJ_StopConversion(ADC_2);
	}

	ADC_CurrSens_ConvDoneClbk = NULL;
	if (!SlowAdcInitialized) {
		if (LL_ADC_IsEnabled(ADC_1)) {
			LL_ADC_Disable(ADC_1);
			while (LL_ADC_IsEnabled(ADC_1)) {
			}
		}
		if (LL_ADC_IsEnabled(ADC_2)) {
			LL_ADC_Disable(ADC_2);
			while (LL_ADC_IsEnabled(ADC_2)) {
			}
		}
		bool rs = true;
		rs		= rs && (LL_ADC_DeInit(ADC_1) == SUCCESS);
		rs		= rs && (LL_ADC_DeInit(ADC_2) == SUCCESS);
		ADC_CLK_DIS();
		AdcCommonInitialized = false;
		return rs;
	}
	return true;
}

bool ADC_Slow_Init(u32 frequency_hz) {
	if (SlowAdcInitialized) {
		return true;
	}
	if (!ADC_CommonInit()) {
		return false;
	}
	if (!ADC_SlowDmaInit()) {
		return false;
	}
	if (!ADC_SlowTimerInit(frequency_hz)) {
		return false;
	}

	LL_ADC_REG_StartConversion(ADC_1);
	SlowAdcInitialized = true;
	return true;
}

bool ADC_Slow_GetRaw(u16* pVbusRaw, u16* pTemperatureRaw, u16* pPotRaw) {
	if (!SlowAdcInitialized || !pVbusRaw || !pTemperatureRaw || !pPotRaw) {
		return false;
	}
	*pVbusRaw		 = SlowAdcRaw[0];
	*pTemperatureRaw = SlowAdcRaw[1];
	*pPotRaw		 = SlowAdcRaw[2];
	return true;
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
