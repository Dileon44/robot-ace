#include "angle_sensor.hpp"
#include "bsp.hpp"
#include "encoder.hpp"

namespace boards::b_g431b_esc1 {

RET_STATE_t AngleSensor::Init() {
	if (!drivers::encoder::IsAttached()) {
		return RET_STATE_ERROR;
	}
	return RET_STATE_SUCCESS;
}

RET_STATE_t AngleSensor::Read(app::domain::AngleSample& out) {
	out = {};
	if (!drivers::encoder::IsAttached()) {
		return RET_STATE_ERROR;
	}

	drivers::encoder::IDriver* sensor = drivers::encoder::GetPtr();
	if (!sensor || !sensor->IsMagnetDetected()) {
		return RET_STATE_ERROR;
	}

	// AS5600 has a 12-bit turn; place it at the top of Q1.31 angle/pi.
	// The signed reinterpretation wraps pi to -pi as expected by CORDIC.
	const u16 raw = sensor->GetRawAngle();
	out.rawCount  = raw;
	out.angle =
		app::domain::NormalizedAngle::FromQ31(static_cast<s32>(static_cast<u32>(raw) << 20U));
	out.valid = true;
	return RET_STATE_SUCCESS;
}

constinit AngleSensor AngleSensorDev{};

}  // namespace boards::b_g431b_esc1
