#ifndef __GPIO_H
#define __GPIO_H

#include "board_hardware.h"
#include "main.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

void GPIO_Debug_Init(void);

void GPIO_Led_Init(void);
void GPIO_Led_Set(void);
void GPIO_Led_Reset(void);
void GPIO_Led_Toggle(void);

void GPIO_Encoder_Init(void);
void GPIO_Encoder_DeInit(void);
void GPIO_Encoder_Dir_Set(bool clockwise);

void GPIO_Pwm_Init(void);

void GPIO_Mosfet_Init(void);
void GPIO_Mosfet_DeInit(void);
void GPIO_Mosfet_AllOff(void);
void GPIO_Mosfet_UH_Set(bool on);
void GPIO_Mosfet_UL_Set(bool on);
void GPIO_Mosfet_VH_Set(bool on);
void GPIO_Mosfet_VL_Set(bool on);
void GPIO_Mosfet_WH_Set(bool on);
void GPIO_Mosfet_WL_Set(bool on);

void GPIO_CurrSens_Init(void);
void GPIO_Pot_Init(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __GPIO_H */