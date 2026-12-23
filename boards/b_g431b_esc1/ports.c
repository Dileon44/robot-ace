#include "board_hardware.h"
#include "ports/log_port.h"
#include "ports/status_port.h"
#include "ports/system_port.h"
#include "ports/watchdog_port.h"

void Port_System_Reset(void) {
	Mcu_SoftReset();
}

u32 Port_System_GetCpuCounter(void) {
	return Mcu_CpuCounter_Get();
}

u32* Port_System_GetUidStr(char* pDst) {
	return Mcu_GetUidStrAndPtr(pDst);
}

void Port_System_GetCpuStr(char* pDst) {
	Mcu_GetCpuStrAndPtr(pDst);
}

u32 Port_System_GetFlashSize(void) {
	return Mcu_GetFlashSize();
}

const char* Port_System_GetResetFlagStr(void) {
	return Mcu_GetResetFlagStr();
}

void Port_System_GetClocks(Port_SystemClocks_t* pClocks) {
	if (!pClocks) {
		return;
	}
	pClocks->Sysclk = Mcu_ClockInfo.SYSCLK;
	pClocks->Hclk	= Mcu_ClockInfo.HCLK;
	pClocks->Apb1	= Mcu_ClockInfo.APB1;
	pClocks->Apb2	= Mcu_ClockInfo.APB2;
}

void Port_Log_Init(u8* pTxBuff, u16 txLen, Port_LogClbk_t pTxClbk, u8* pRxBuff, u16 rxLen,
				   Port_LogClbk_t pRxClbk) {
	BoardDebug_Init(pTxBuff, txLen, pTxClbk, pRxBuff, rxLen, pRxClbk);
}

void Port_Log_EnableTx(void) {
	BoardDebug_EnableTx();
}

void Port_Log_EnableRx(void) {
	BoardDebug_EnableRx();
}

void Port_Log_DisableTx(void) {
	BoardDebug_DisableTx();
}

void Port_Log_DisableRx(void) {
	BoardDebug_DisableRx();
}

void Port_Log_SetDataLengthTx(u32 len) {
	BoardDebug_SetDataLengthTx(len);
}

void Port_Log_SetDataLengthRx(u32 len) {
	BoardDebug_SetDataLengthRx(len);
}

u32 Port_Log_GetDataLengthTx(void) {
	return BoardDebug_GetDataLengthTx();
}

u32 Port_Log_GetDataLengthRx(void) {
	return BoardDebug_GetDataLengthRx();
}

u8 Port_Log_GetRxByte(void) {
	return BoardDebug_GetRxByte();
}

RET_STATE_t Port_Log_TxData(u8* pBuff, u16 size) {
	return BoardDebug_TxData(pBuff, size);
}

void Port_Status_Init(void) {
	BoardLed_Init();
}

void Port_Status_Toggle(void) {
	BoardLed_Toggle();
}

void Port_Watchdog_Init(void) {
	Mcu_Watchdog_Init();
}

void Port_Watchdog_Reload(void) {
	Mcu_Watchdog_Reload();
}
