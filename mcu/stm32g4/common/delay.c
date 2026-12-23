#include "delay.h"
#include "mcu_platform.h"

volatile static u32 MilliSecAfterStart = 0;

static void Delay_TimIntCallback(void) {
	//HAL_IncTick();
	MilliSecAfterStart++;
}

bool Delay_Init(void) {
	return Mcu_DelayTimer_Init(Delay_TimIntCallback);
}

bool Delay_DeInit(void) {
	return Mcu_DelayTimer_DeInit();
}

void Delay_WaitTime_MilliSec(u32 ms) {
	u32 startTime = Delay_TimeMilliSec_Get();
	while ((Delay_TimeMilliSec_Get() - startTime) < ms) {
	}
}

void Delay_WaitTime_MicroSec(u32 us) {
	u32 startTime = Delay_TimeMicroSec_Get();
	while ((Delay_TimeMicroSec_Get() - startTime) < us) {
	}
}

u32 Delay_TimeMilliSec_Get(void) {
	return MilliSecAfterStart;
}

u32 Delay_TimeMicroSec_Get(void) {
	//one u32 value can hold ~1.19 of an hour
	u32 us = Mcu_DelayTimer_GetUs();
	return (u32)(MilliSecAfterStart) * (u32)1000 + us;
}

double Delay_TimeAccurate_Get(void) {
	return (double)MilliSecAfterStart + (double)Mcu_DelayTimer_GetUs() * 0.001;
}

void Delay_SuspendTimer(void) {
	Mcu_DelayTimer_Suspend();
}

void Delay_ResumeTimer(void) {
	Mcu_DelayTimer_Resume();
}
