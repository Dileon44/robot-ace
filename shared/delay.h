#ifndef __DELAY_H
#define __DELAY_H

#include "def_types.h"

#define DELAY_MAX_TIME 0xFFFFFFFFU

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

bool Delay_Init(void);
bool Delay_DeInit(void);
void Delay_WaitTime_MilliSec(u32 ms);
void Delay_WaitTime_MicroSec(u32 us);
u32 Delay_TimeMilliSec_Get(void);
u32 Delay_TimeMicroSec_Get(void);
double Delay_TimeAccurate_Get(void);
void Delay_SuspendTimer(void);
void Delay_ResumeTimer(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __DELAY_H */
