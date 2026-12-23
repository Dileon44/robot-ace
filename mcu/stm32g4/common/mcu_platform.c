#include "mcu_platform.h"
#include "int.h"
#include "sys.h"
#include "tim.h"
#include "mcu_irq_cfg.h"

/**
 * 4 bits for pre-emption priority,
 * 0 bits for subpriority (for FreeRTOS)
 */
#define NVIC_PRIO_GROUP_0 ((u32)0x00000007)
#define NVIC_PRIO_GROUP_1 ((u32)0x00000006)
#define NVIC_PRIO_GROUP_2 ((u32)0x00000005)
#define NVIC_PRIO_GROUP_3 ((u32)0x00000004)
#define NVIC_PRIO_GROUP_4 ((u32)0x00000003)

void SysPort_IrqOff(void) {
	Mcu_IrqOff();
}

void SysPort_IrqOn(void) {
	Mcu_IrqOn();
}

void Mcu_Stub_CommonClbk(void) {
}

void Mcu_Stub_HardFaultClbk(u32 pcVal) {
	DISCARD_UNUSED(pcVal);
}

static void Mcu_Stub_OsDelayMsClbk(u32 ms) {
	DISCARD_UNUSED(ms);
}

static u32 Mcu_Stub_OsGetMsClbk(void) {
	return 0;
}

static struct {
	Mcu_OsDelayMs_t DelayMs;
	Mcu_OsGetMs_t GetMs;
} OsClbks = {
	Mcu_Stub_OsDelayMsClbk,
	Mcu_Stub_OsGetMsClbk,
};

void Mcu_SetOsCallbacks(Mcu_OsDelayMs_t pDelayMsClbk, Mcu_OsGetMs_t pGetMsClbk) {
	if (pDelayMsClbk)
		OsClbks.DelayMs = pDelayMsClbk;
	if (pGetMsClbk)
		OsClbks.GetMs = pGetMsClbk;
}

void Mcu_OsDelayMs(u32 ms) {
	if (SYS_OS_IS_RUNNING()) {
		OsClbks.DelayMs(ms);
	} else {
		PL_DELAY_MS(ms);
	}
}

u32 Mcu_OsGetMs(void) {
	if (SYS_OS_IS_RUNNING())
		return OsClbks.GetMs();

	return PL_GET_MS_CNT();
}

Mcu_InitState_t Mcu_InitState;
Mcu_ClockInfo_t Mcu_ClockInfo;

bool Mcu_Init(Mcu_HardFaultClbk_t pHardFault_Clbk) {
	HardFault_SetCallback(pHardFault_Clbk);

	NVIC_SetPriorityGrouping(NVIC_PRIO_GROUP_4);

	Sys_MainClock_Config();

	// Flash caches must be enabled after the correct flash latency is set by Sys_MainClock_Config
	LL_FLASH_EnableInstCache();
	LL_FLASH_EnableDataCache();
	LL_FLASH_EnablePrefetch();

	LL_RCC_ClocksTypeDef RCC_Clocks;
	LL_RCC_GetSystemClocksFreq(&RCC_Clocks);
	Mcu_ClockInfo.SYSCLK = RCC_Clocks.SYSCLK_Frequency;
	Mcu_ClockInfo.HCLK	 = RCC_Clocks.HCLK_Frequency;
	Mcu_ClockInfo.APB1	 = RCC_Clocks.PCLK1_Frequency;
	Mcu_ClockInfo.APB2	 = RCC_Clocks.PCLK2_Frequency;
	Mcu_ClockInfo.ADC	 = LL_RCC_GetADCClockFreq(LL_RCC_ADC12_CLKSOURCE);

	Mcu_InitState.Sys = true;
	return Mcu_InitState.Sys;
}

void Mcu_CpuCounter_Init(void) {
	Mcu_InitState.CpuCounter = Sys_CounterCPU_Init();
	Sys_CounterCPU_Init();
}

u32 Mcu_CpuCounter_Get(void) {
	return Sys_CounterCPU_Get();
}

u32* Mcu_GetUidStrAndPtr(char* pDst) {
	return Sys_UID_GetStrAndPtr(pDst);
}

void Mcu_GetCpuStrAndPtr(char* pDst) {
	Sys_CPU_GetStrAndPtr(pDst);
}

u32 Mcu_GetFlashSize(void) {
	return Sys_MCU_GetFlashSize();
}

void Mcu_JumpToAddr(u32 appAddr) {
	u32 appJumpAddr;
	void (*pGoToApp)(void);

	appJumpAddr = *((volatile u32*)(appAddr + 4));
	pGoToApp	= (void (*)(void))appJumpAddr;
	SCB->VTOR	= appAddr;
	__set_MSP(*((volatile u32*)appAddr));  //stack pointer (to RAM) for app on this addr
	pGoToApp();
}

void Mcu_SoftReset(void) {
	Sys_MCU_Reset();
}

const char* Mcu_GetResetFlagStr(void) {
	const char* pTmpStr = Sys_ResetFlag_GetStr();
	Sys_ResetFlag_Clear();

	return pTmpStr;
}

bool Mcu_DelayTimer_Init(Mcu_CommonClbk_t pDelayTimerClbk) {
	Mcu_InitState.DelayMs = TIM_Delay_Init(pDelayTimerClbk);
	Sys_NVIC_SetPrioEnable(TIM_DELAY_IRQ, NVIC_IRQ_PRIO_TIM_DELAY);
	return Mcu_InitState.DelayMs;
}

bool Mcu_DelayTimer_DeInit(void) {
	Mcu_InitState.DelayMs = !TIM_Delay_DeInit();
	Sys_NVIC_Disable(TIM_DELAY_IRQ);
	return !Mcu_InitState.DelayMs;
	return true;
}

void Mcu_DelayTimer_Suspend(void) {
	TIM_Delay_Disable();
}

void Mcu_DelayTimer_Resume(void) {
	TIM_Delay_Enable();
}

u32 Mcu_DelayTimer_GetUs(void) {
	return TIM_Delay_GetCnt();
}

u32 Mcu_DelayTimer_GetMs(void) {
	return TIM_Delay_GetOvrflCnt();
}

void Mcu_Watchdog_Init(void) {
	LL_IWDG_Enable(IWDG);
	LL_IWDG_EnableWriteAccess(IWDG);
	LL_IWDG_SetPrescaler(IWDG, LL_IWDG_PRESCALER_128);
	LL_IWDG_SetReloadCounter(IWDG, 3500);
	while (LL_IWDG_IsReady(IWDG) != 1) {
	}

	LL_IWDG_ReloadCounter(IWDG);
}

void Mcu_Watchdog_Reload(void) {
	LL_IWDG_ReloadCounter(IWDG);
}
