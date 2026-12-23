#ifndef __APP_PORT_LOG_TRANSPORT_H
#define __APP_PORT_LOG_TRANSPORT_H

#include "def_types.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

typedef void (*Port_LogClbk_t)(void);

void        Port_Log_Init(u8* pTxBuff, u16 txLen, Port_LogClbk_t pTxClbk, u8* pRxBuff,
						  u16 rxLen, Port_LogClbk_t pRxClbk);
void        Port_Log_EnableTx(void);
void        Port_Log_EnableRx(void);
void        Port_Log_DisableTx(void);
void        Port_Log_DisableRx(void);
void        Port_Log_SetDataLengthTx(u32 len);
void        Port_Log_SetDataLengthRx(u32 len);
u32         Port_Log_GetDataLengthTx(void);
u32         Port_Log_GetDataLengthRx(void);
u8          Port_Log_GetRxByte(void);
RET_STATE_t Port_Log_TxData(u8* pBuff, u16 size);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __APP_PORT_LOG_TRANSPORT_H */
