#ifndef __ADC_H
#define __ADC_H

#include "main.h"
#include "platform.h"

#define ADC_IRQ ADC1_2_IRQn

bool ADC_CurrSens_Init(Pl_CurrSens_Clbk_t pConvDoneClbk);
bool ADC_CurrSens_DeInit(void);
void ADC_CurrSens_StartConv(void);

#endif /* __ADC_H */
