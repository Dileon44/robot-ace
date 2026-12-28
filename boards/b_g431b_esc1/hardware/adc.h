#ifndef __ADC_H
#define __ADC_H

#include "board_hardware.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

bool ADC_CurrSens_Init(BoardCurrentSense_Clbk_t pConvDoneClbk);
bool ADC_CurrSens_DeInit(void);

bool ADC_Slow_Init(u32 frequency_hz);
bool ADC_Slow_GetRaw(u16* pVbusRaw, u16* pTemperatureRaw, u16* pPotRaw);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __ADC_H */
