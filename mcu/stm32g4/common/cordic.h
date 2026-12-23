#ifndef __MCU_CORDIC_H
#define __MCU_CORDIC_H

#include "def_types.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

// Initialize CORDIC clock and default precision (6 cycles = 24 iterations).
void Mcu_Cordic_Init(void);

// Select precision in clock cycles (1..15; recommended 3..6 for circular functions).
bool Mcu_Cordic_SetPrecisionCycles(u32 cycles);

// angle_q31 = theta / pi in Q1.31, modulus_q31 in Q1.31 [0, 1).
// Results are m*sin(theta), m*cos(theta) in Q1.31.
void Mcu_Cordic_SinCosQ31(s32 angle_over_pi_q31, s32 modulus_q31, s32* pSinQ31, s32* pCosQ31);

// x_q31, y_q31 in Q1.31 [-1, 1). Results: atan2(y,x)/pi and sqrt(x^2+y^2), Q1.31.
void Mcu_Cordic_Atan2ModulusQ31(s32 x_q31, s32 y_q31, s32* pAngleOverPiQ31,
								s32* pModulusQ31);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __MCU_CORDIC_H */
