#include "power_stage.hpp"
#include "board_hardware.h"

namespace boards::b_g431b_esc1 {

RET_STATE_t PowerStage::Init() {
	BoardGate_Init();
	BoardGate_AllOff();
	initialized_ = true;
	return RET_STATE_SUCCESS;
}

void PowerStage::Disable() {
	Board_ForceSafeState();
}

}  // namespace boards::b_g431b_esc1
