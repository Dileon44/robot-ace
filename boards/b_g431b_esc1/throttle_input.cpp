#include "throttle_input.hpp"
#include "adc.h"
#include "gpio.h"
#include "slow_adc_config.hpp"

namespace boards::b_g431b_esc1 {

RET_STATE_t ThrottleInput::Init() {
	GPIO_Pot_Init();
	return ADC_Slow_Init(variant::SlowAdcFrequencyHz) ? RET_STATE_SUCCESS : RET_STATE_ERROR;
}

RET_STATE_t ThrottleInput::Read(app::domain::ThrottleSample& out) {
	out = {};

	u16 raw_vbus = 0U;
	u16 raw_temp = 0U;
	u16 raw_pot	 = 0U;
	if (!ADC_Slow_GetRaw(&raw_vbus, &raw_temp, &raw_pot)) {
		return RET_STATE_ERROR;
	}
	DISCARD_UNUSED(raw_vbus);
	DISCARD_UNUSED(raw_temp);

	out.rawCount   = raw_pot;
	float position = static_cast<float>(raw_pot) / variant::PotFullScaleCount;
	if (position < 0.0f) {
		position = 0.0f;
	} else if (position > 1.0f) {
		position = 1.0f;
	}
	out.position = position;
	out.valid	 = true;
	return RET_STATE_SUCCESS;
}

constinit ThrottleInput ThrottleInputDev{};

}  // namespace boards::b_g431b_esc1
