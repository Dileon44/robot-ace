#include "control/sources/pot_source.hpp"

namespace app::control {

void PotControlSource::Poll(u32 nowMs, app::domain::ControlCommand& out) {
	(void)nowMs;
	out = {};

	if (!throttle_) {
		return;
	}

	app::domain::ThrottleSample sample{};
	const RET_STATE_t rs = throttle_->Read(sample);
	out.valid			 = (rs == RET_STATE_SUCCESS) && sample.valid;
	if (!out.valid) {
		return;
	}

	out.target	= sample.position;
	out.neutral = sample.position <= app::domain::ControlNeutralThreshold;
}

}  // namespace app::control
