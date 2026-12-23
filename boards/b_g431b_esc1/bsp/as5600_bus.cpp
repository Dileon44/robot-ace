#include "as5600_bus.hpp"
#include "board_hardware.h"
#include "delay.h"

namespace boards::b_g431b_esc1 {

bool As5600Bus::Init() {
	bool isEncoderInit = BoardEncoder_Init();
	BoardEncoder_SetDirection(false); /* default: clockwise */
	return isEncoderInit;
}

bool As5600Bus::DeInit() {
	return BoardEncoder_DeInit();
}

RET_STATE_t As5600Bus::Read(u8 regAddr, u8* pData, u16 len) {
	return BoardEncoder_I2cRead(I2C_ADDR, regAddr, pData, len);
}

RET_STATE_t As5600Bus::Write(u8 regAddr, const u8* pData, u16 len) {
	return BoardEncoder_I2cWrite(I2C_ADDR, regAddr, pData, len);
}

void As5600Bus::SetDirection(bool clockwise) {
	BoardEncoder_SetDirection(clockwise);
}

void As5600Bus::DelayMs(u32 ms) {
	Delay_WaitTime_MilliSec(ms);
}

/* Constant-initialized: no .init_array entry, nothing touches hardware before main() */
constinit As5600Bus As5600BusDev{};

}  // namespace boards::b_g431b_esc1
