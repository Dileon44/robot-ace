#ifndef __ENCODER_TIMER_H
#define __ENCODER_TIMER_H

#include "board_hardware.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

typedef void (*EncoderTimer_Clbk_t)(void* pCtx, u32 timestamp);

bool EncoderTimer_Start(u32 frequency_hz, EncoderTimer_Clbk_t pClbk, void* pCtx);
void EncoderTimer_Stop(void);
bool EncoderTimer_IsRunning(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __ENCODER_TIMER_H */
