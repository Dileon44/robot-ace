#ifndef __MCU_PLATFORM_H
#define __MCU_PLATFORM_H

#include "def_macro.h"
#include "def_types.h"
#include "mcu_ll.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#ifndef PL_NOP
#define PL_NOP() __NOP()
#endif /* PL_NOP */

#ifndef PL_SET_BKPT
#define PL_SET_BKPT(v) __BKPT(v)
#endif /* PL_SET_BKPT */

typedef void (*Mcu_CommonClbk_t)(void);
typedef void (*Mcu_HardFaultClbk_t)(u32 pcVal);
typedef void (*Mcu_OsDelayMs_t)(u32 ms);
typedef u32 (*Mcu_OsGetMs_t)(void);

typedef struct {
	bool Sys;
	bool CpuCounter;
	bool DelayMs;
	bool WatchDog;
	bool UsartDebug;
	bool Adc;
	bool Mosfet;
	bool I2cSensor;
} Mcu_InitState_t;

typedef struct {
	u32 P;
	u32 Q;
	u32 R;
} Mcu_PllInfo_t;

typedef struct {
	u32 SYSCLK;
	u32 HCLK;
	u32 APB1;
	u32 APB2;
	Mcu_PllInfo_t PLL;
	u32 ADC;
} Mcu_ClockInfo_t;

extern Mcu_InitState_t Mcu_InitState;
extern Mcu_ClockInfo_t Mcu_ClockInfo;

__STATIC_FORCEINLINE void Mcu_IrqOn(void) {
	__enable_irq();
}

__STATIC_FORCEINLINE void Mcu_IrqOff(void) {
	__disable_irq();
}

void Mcu_Stub_CommonClbk(void);
void Mcu_Stub_HardFaultClbk(u32 pcVal);

bool Mcu_Init(Mcu_HardFaultClbk_t pHardFault_Clbk);
void Mcu_CpuCounter_Init(void);
u32 Mcu_CpuCounter_Get(void);

u32* Mcu_GetUidStrAndPtr(char* pDst);
void Mcu_GetCpuStrAndPtr(char* pDst);
u32 Mcu_GetFlashSize(void);
void Mcu_JumpToAddr(u32 appAddr);
void Mcu_SoftReset(void);
const char* Mcu_GetResetFlagStr(void);

void Mcu_SetOsCallbacks(Mcu_OsDelayMs_t pDelayMsClbk, Mcu_OsGetMs_t pGetMsClbk);
void Mcu_OsDelayMs(u32 ms);
u32 Mcu_OsGetMs(void);

bool Mcu_DelayTimer_Init(Mcu_CommonClbk_t pDelayTimerClbk);
bool Mcu_DelayTimer_DeInit(void);
void Mcu_DelayTimer_Suspend(void);
void Mcu_DelayTimer_Resume(void);
u32 Mcu_DelayTimer_GetUs(void);
u32 Mcu_DelayTimer_GetMs(void);

void Mcu_Watchdog_Init(void);
void Mcu_Watchdog_Reload(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __MCU_PLATFORM_H */
