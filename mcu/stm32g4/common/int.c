#include "int.h"

static Mcu_HardFaultClbk_t HardFault_Clbk = Mcu_Stub_HardFaultClbk;

void HardFault_SetCallback(Mcu_HardFaultClbk_t pHardFault_Clbk) {
	ASSIGN_NOT_NULL_VAL_TO_PTR(HardFault_Clbk, pHardFault_Clbk);
}

static void Fault_Halt(void) {
	Mcu_IrqOff();
	while (true) {
	}
}

static void Fault_NotifyAndHalt(u32 pcVal) {
	HardFault_Clbk(pcVal);
	Fault_Halt();
}

void NMI_Handler(void) {
	Fault_NotifyAndHalt(0U);
}

void HardFault_Handler(void) {
	struct {
		u32 r0;
		u32 r1;
		u32 r2;
		u32 r3;
		u32 r12;
		u32 lr;
		u32 pc;
		u32 psr;
	}* stack_ptr;

	asm("TST lr, #4 \n"
		"ITE EQ \n"
		"MRSEQ %[ptr], MSP  \n"
		"MRSNE %[ptr], PSP  \n"
		: [ptr] "=r"(stack_ptr));

	Fault_NotifyAndHalt(stack_ptr->pc);
}

void MemManage_Handler(void) {
	Fault_NotifyAndHalt(0U);
}

void BusFault_Handler(void) {
	Fault_NotifyAndHalt(0U);
}

void UsageFault_Handler(void) {
	Fault_NotifyAndHalt(0U);
}

void DebugMon_Handler(void) {
	while (1)
		;
}

/*
void SVC_Handler(void) {
	//RTOS
}

void PendSV_Handler(void) {
	//RTOS
}

void SysTick_Handler(void) {
	//RTOS
}
*/
