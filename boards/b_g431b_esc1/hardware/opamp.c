#include "opamp.h"

#define OPAMP_CURR_SENS_U OPAMP1
#define OPAMP_CURR_SENS_V OPAMP2
#define OPAMP_CURR_SENS_W OPAMP3

#define OPAMP_STARTUP_US 20U

static bool OPAMP_InitSingle(OPAMP_TypeDef* pOpamp) {
	LL_OPAMP_InitTypeDef OPAMP_InitStruct;
	LL_OPAMP_StructInit(&OPAMP_InitStruct);

	OPAMP_InitStruct.PowerMode		   = LL_OPAMP_POWERMODE_NORMALSPEED;
	OPAMP_InitStruct.FunctionalMode	   = LL_OPAMP_MODE_PGA_IO0_BIAS;
	OPAMP_InitStruct.InputNonInverting = LL_OPAMP_INPUT_NONINVERT_IO0;
	// Must stay IO0: LL_OPAMP_Init ORs this into VM_SEL together with FunctionalMode.
	OPAMP_InitStruct.InputInverting = LL_OPAMP_INPUT_INVERT_IO0;

	if (LL_OPAMP_Init(pOpamp, &OPAMP_InitStruct) != SUCCESS) {
		PANIC();
		return false;
	}

	LL_OPAMP_SetInputsMuxMode(pOpamp, LL_OPAMP_INPUT_MUX_DISABLE);
	// Must match variant::OpampPgaGain in analog_config.hpp (currently 16).
	LL_OPAMP_SetPGAGain(pOpamp, LL_OPAMP_PGA_GAIN_16_OR_MINUS_15);
	LL_OPAMP_SetTrimmingMode(pOpamp, LL_OPAMP_TRIMMING_FACTORY);
	LL_OPAMP_SetInternalOutput(pOpamp, LL_OPAMP_INTERNAL_OUPUT_ENABLED);
	LL_OPAMP_Enable(pOpamp);

	return true;
}

bool OPAMP_CurrSens_Init(void) {
	if (!Mcu_InitState.Sys) {
		PANIC();
		return false;
	}

	if (!OPAMP_InitSingle(OPAMP_CURR_SENS_U)) {
		return false;
	}
	if (!OPAMP_InitSingle(OPAMP_CURR_SENS_V)) {
		OPAMP_CurrSens_DeInit();
		return false;
	}
	if (!OPAMP_InitSingle(OPAMP_CURR_SENS_W)) {
		OPAMP_CurrSens_DeInit();
		return false;
	}

	for (u32 waitLoopIndex = (SystemCoreClock / FREQ_1_MHZ) * OPAMP_STARTUP_US;
		 waitLoopIndex != 0; waitLoopIndex--) {
		PL_NOP();
	}

	return true;
}

bool OPAMP_CurrSens_DeInit(void) {
	if (!Mcu_InitState.Sys) {
		PANIC();
		return false;
	}

	LL_OPAMP_Disable(OPAMP_CURR_SENS_U);
	LL_OPAMP_Disable(OPAMP_CURR_SENS_V);
	LL_OPAMP_Disable(OPAMP_CURR_SENS_W);

	bool rs	 = true;
	rs		 = rs && (LL_OPAMP_DeInit(OPAMP_CURR_SENS_U) == SUCCESS);
	rs		 = rs && (LL_OPAMP_DeInit(OPAMP_CURR_SENS_V) == SUCCESS);
	rs		 = rs && (LL_OPAMP_DeInit(OPAMP_CURR_SENS_W) == SUCCESS);

	return rs;
}
