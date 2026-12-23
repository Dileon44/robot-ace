#include "cordic.h"
#include "mcu_ll.h"

static u32 CordicPrecision = LL_CORDIC_PRECISION_6CYCLES;

static const u32 PrecisionTable[16] = {
	0U,
	LL_CORDIC_PRECISION_1CYCLE,
	LL_CORDIC_PRECISION_2CYCLES,
	LL_CORDIC_PRECISION_3CYCLES,
	LL_CORDIC_PRECISION_4CYCLES,
	LL_CORDIC_PRECISION_5CYCLES,
	LL_CORDIC_PRECISION_6CYCLES,
	LL_CORDIC_PRECISION_7CYCLES,
	LL_CORDIC_PRECISION_8CYCLES,
	LL_CORDIC_PRECISION_9CYCLES,
	LL_CORDIC_PRECISION_10CYCLES,
	LL_CORDIC_PRECISION_11CYCLES,
	LL_CORDIC_PRECISION_12CYCLES,
	LL_CORDIC_PRECISION_13CYCLES,
	LL_CORDIC_PRECISION_14CYCLES,
	LL_CORDIC_PRECISION_15CYCLES,
};

void Mcu_Cordic_Init(void) {
	LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_CORDIC);
	CordicPrecision = LL_CORDIC_PRECISION_6CYCLES;
}

bool Mcu_Cordic_SetPrecisionCycles(u32 cycles) {
	if ((cycles < 1U) || (cycles > 15U)) {
		return false;
	}
	CordicPrecision = PrecisionTable[cycles];
	return true;
}

void Mcu_Cordic_SinCosQ31(s32 angle_over_pi_q31, s32 modulus_q31, s32* pSinQ31, s32* pCosQ31) {
	LL_CORDIC_Config(CORDIC, LL_CORDIC_FUNCTION_SINE, CordicPrecision, LL_CORDIC_SCALE_0,
					 LL_CORDIC_NBWRITE_2, LL_CORDIC_NBREAD_2, LL_CORDIC_INSIZE_32BITS,
					 LL_CORDIC_OUTSIZE_32BITS);
	LL_CORDIC_WriteData(CORDIC, (u32)angle_over_pi_q31);
	LL_CORDIC_WriteData(CORDIC, (u32)modulus_q31);

	// Reading RDATA stalls until the result is ready; RES1=sin, RES2=cos.
	const s32 sine = (s32)LL_CORDIC_ReadData(CORDIC);
	const s32 cosine = (s32)LL_CORDIC_ReadData(CORDIC);
	if (pSinQ31) {
		*pSinQ31 = sine;
	}
	if (pCosQ31) {
		*pCosQ31 = cosine;
	}
}

void Mcu_Cordic_Atan2ModulusQ31(s32 x_q31, s32 y_q31, s32* pAngleOverPiQ31,
								s32* pModulusQ31) {
	LL_CORDIC_Config(CORDIC, LL_CORDIC_FUNCTION_PHASE, CordicPrecision, LL_CORDIC_SCALE_0,
					 LL_CORDIC_NBWRITE_2, LL_CORDIC_NBREAD_2, LL_CORDIC_INSIZE_32BITS,
					 LL_CORDIC_OUTSIZE_32BITS);
	LL_CORDIC_WriteData(CORDIC, (u32)x_q31);
	LL_CORDIC_WriteData(CORDIC, (u32)y_q31);

	// RES1=atan2(y,x)/pi, RES2=modulus.
	const s32 angle = (s32)LL_CORDIC_ReadData(CORDIC);
	const s32 modulus = (s32)LL_CORDIC_ReadData(CORDIC);
	if (pAngleOverPiQ31) {
		*pAngleOverPiQ31 = angle;
	}
	if (pModulusQ31) {
		*pModulusQ31 = modulus;
	}
}
