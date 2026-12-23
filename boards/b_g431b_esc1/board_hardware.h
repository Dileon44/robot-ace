#ifndef __BOARD_HARDWARE_H
#define __BOARD_HARDWARE_H

#include "mcu_platform.h"
#include "board_irq_cfg.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#define BOARD_DEBUG_DEFAULT_TIMEOUT_MS 50

typedef enum { GPIO_RST, GPIO_SET, GPIO_REV } GPIO_ACTION_t;

typedef enum {
	BOARD_CURRENT_SENSE_PHASE_U = 0,
	BOARD_CURRENT_SENSE_PHASE_V,
	BOARD_CURRENT_SENSE_PHASE_W,
	BOARD_CURRENT_SENSE_PHASE_NUM,
} BoardCurrentSensePhase_t;

typedef void (*BoardDebug_TxClbk_t)(void);
typedef void (*BoardDebug_RxClbk_t)(void);
typedef void (*BoardCurrentSense_Clbk_t)(const u16* pRaw, u16 len);

void BoardDebug_Init(u8* pTxBuff, u16 TxBuffLen, BoardDebug_TxClbk_t pTxClbk, u8* pRxBuff,
				   u16 RxBuffLen, BoardDebug_RxClbk_t pRxClbk);
void BoardDebug_EnableTx(void);
void BoardDebug_EnableRx(void);
void BoardDebug_DisableTx(void);
void BoardDebug_DisableRx(void);
void BoardDebug_SetDataLengthTx(u32 NbData);
void BoardDebug_SetDataLengthRx(u32 NbData);
u32 BoardDebug_GetDataLengthTx(void);
u32 BoardDebug_GetDataLengthRx(void);
u8 BoardDebug_GetRxByte(void);
RET_STATE_t BoardDebug_TxData(u8* pBuff, u16 size);

void BoardLed_Init(void);
void BoardLed_Set(void);
void BoardLed_Reset(void);
void BoardLed_Toggle(void);

bool BoardCurrentSense_Init(BoardCurrentSense_Clbk_t pConvDoneClbk);
bool BoardCurrentSense_DeInit(void);
void BoardCurrentSense_StartConversion(void);

bool BoardEncoder_Init(void);
bool BoardEncoder_DeInit(void);
void BoardEncoder_SetDirection(bool clockwise);
RET_STATE_t BoardEncoder_I2cRead(u8 devAddr, u8 wordAddr, u8* pData, u16 len);
RET_STATE_t BoardEncoder_I2cWrite(u8 devAddr, u8 wordAddr, const u8* pData, u16 len);

void BoardGate_Init(void);
void BoardGate_DeInit(void);
void BoardGate_AllOff(void);

// Minimal fail-safe action callable from a fault/PANIC context: no logs,
// no locks, only direct writes that force the power stage off.
void Board_ForceSafeState(void);
void BoardGate_UHighSet(bool on);
void BoardGate_ULowSet(bool on);
void BoardGate_VHighSet(bool on);
void BoardGate_VLowSet(bool on);
void BoardGate_WHighSet(bool on);
void BoardGate_WLowSet(bool on);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __BOARD_HARDWARE_H */
