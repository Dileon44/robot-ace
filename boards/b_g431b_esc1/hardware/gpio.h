#ifndef __GPIO_H
#define __GPIO_H

#include "main.h"
#include "board_hardware.h"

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

#endif /* __GPIO_H */