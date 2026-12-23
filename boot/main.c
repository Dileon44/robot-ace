#include "main.h"
#include "mcu_platform.h"

#if DEBUG_ENABLE
#warning DEBUG_ENABLE
#endif

int main(void) {
	// Mcu_JumpToAddr();
}

void ErrorHandler(const char* pFile, int line) {
	DISCARD_UNUSED(pFile);
	DISCARD_UNUSED(line);

	Mcu_IrqOff();
	PL_SET_BKPT();
	while (1)
		;
}
