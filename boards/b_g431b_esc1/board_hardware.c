#include "board_hardware.h"
#include "adc.h"
#include "dma.h"
#include "gpio.h"
#include "i2c.h"
#include "opamp.h"
#include "usart.h"
#include "pwm.h"

void BoardDebug_Init(u8* pTxBuff, u16 TxBuffLen, BoardDebug_TxClbk_t pTxClbk, u8* pRxBuff,
				   u16 RxBuffLen, BoardDebug_RxClbk_t pRxClbk) {
	GPIO_Debug_Init();

	USART_Debug_Init(pRxClbk);
	USART_Debug_Irq_Enable();

	DMA_Debug_Init_Tx((void*)USART_Debug_GetUSART(), pTxBuff, TxBuffLen, pTxClbk);
	DMA_Debug_Init_Rx((void*)USART_Debug_GetUSART(), pRxBuff, RxBuffLen, pRxClbk);
	DMA_Debug_Irq_Enable();
}

RET_STATE_t BoardDebug_TxData(u8* pBuff, u16 size) {
	return USART_Debug_TxData(pBuff, size, BOARD_DEBUG_DEFAULT_TIMEOUT_MS);
}

void BoardDebug_EnableTx(void) {
	DMA_Debug_Enable_Tx();
}

void BoardDebug_EnableRx(void) {
	DMA_Debug_Enable_Rx();
}

void BoardDebug_DisableTx(void) {
	DMA_Debug_Disable_Tx();
}

void BoardDebug_DisableRx(void) {
	DMA_Debug_Disable_Rx();
}

void BoardDebug_SetDataLengthRx(u32 NbData) {
	DMA_Debug_SetDataLengthRx(NbData);
}

void BoardDebug_SetDataLengthTx(u32 NbData) {
	DMA_Debug_SetDataLengthTx(NbData);
}

u32 BoardDebug_GetDataLengthTx(void) {
	return DMA_Debug_GetDataLengthTx();
}

u32 BoardDebug_GetDataLengthRx(void) {
	return DMA_Debug_GetDataLengthRx();
}

u8 BoardDebug_GetRxByte(void) {
	return USART_Debug_GetRxByte();
}

void BoardLed_Init(void) {
	GPIO_Led_Init();
}

void BoardLed_Set(void) {
	GPIO_Led_Set();
}

void BoardLed_Reset(void) {
	GPIO_Led_Reset();
}

void BoardLed_Toggle(void) {
	GPIO_Led_Toggle();
}

bool BoardCurrentSense_Init(BoardCurrentSense_Clbk_t pConvDoneClbk) {
	if (!Mcu_InitState.Sys) {
		PANIC();
		return false;
	}

	if (Mcu_InitState.Adc) {
		return true;
	}

	GPIO_CurrSens_Init();

	if (!OPAMP_CurrSens_Init()) {
		Mcu_InitState.Adc = false;
		return false;
	}

	Mcu_InitState.Adc = ADC_CurrSens_Init(pConvDoneClbk);
	if (!Mcu_InitState.Adc) {
		OPAMP_CurrSens_DeInit();
	}

	return Mcu_InitState.Adc;
}

bool BoardCurrentSense_DeInit(void) {
	if (!Mcu_InitState.Adc) {
		return true;
	}

	bool rs		  = ADC_CurrSens_DeInit();
	rs			  = OPAMP_CurrSens_DeInit() && rs;
	Mcu_InitState.Adc = false;

	return rs;
}

void BoardCurrentSense_StartConversion(void) {
	if (Mcu_InitState.Adc) {
		ADC_CurrSens_StartConv();
	}
}

bool BoardEncoder_Init(void) {
	GPIO_Encoder_Init();
	Mcu_InitState.I2cSensor = I2C_Sensor_Init();
	return Mcu_InitState.I2cSensor;
}

bool BoardEncoder_DeInit(void) {
	Mcu_InitState.I2cSensor = !I2C_Sensor_DeInit();
	GPIO_Encoder_DeInit();
	return !Mcu_InitState.I2cSensor;
}

void BoardEncoder_SetDirection(bool clockwise) {
	GPIO_Encoder_Dir_Set(clockwise);
}

RET_STATE_t BoardEncoder_I2cRead(u8 devAddr, u8 wordAddr, u8* pData, u16 len) {
	return I2C_Sensor_Read(devAddr, wordAddr, pData, len);
}

RET_STATE_t BoardEncoder_I2cWrite(u8 devAddr, u8 wordAddr, const u8* pData, u16 len) {
	return I2C_Sensor_Write(devAddr, wordAddr, pData, len);
}

void BoardGate_Init(void) {
	GPIO_Mosfet_Init();
	Mcu_InitState.Mosfet = true;
}

void BoardGate_DeInit(void) {
	GPIO_Mosfet_DeInit();
	Mcu_InitState.Mosfet = false;
}

void BoardGate_AllOff(void) {
	GPIO_Mosfet_AllOff();
}

void Board_ForceSafeState(void) {
	BoardGate_AllOff();
	BoardPwm_ForceSafeOff();
}

void BoardGate_UHighSet(bool on) {
	GPIO_Mosfet_UH_Set(on);
}

void BoardGate_ULowSet(bool on) {
	GPIO_Mosfet_UL_Set(on);
}

void BoardGate_VHighSet(bool on) {
	GPIO_Mosfet_VH_Set(on);
}

void BoardGate_VLowSet(bool on) {
	GPIO_Mosfet_VL_Set(on);
}

void BoardGate_WHighSet(bool on) {
	GPIO_Mosfet_WH_Set(on);
}

void BoardGate_WLowSet(bool on) {
	GPIO_Mosfet_WL_Set(on);
}
