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
	out.valid = false;
	if (!drivers::encoder::IsAttached()) {
		return RET_STATE_ERROR;
	}

	drivers::encoder::IDriver* sensor = drivers::encoder::GetPtr();
	if (!sensor || !sensor->IsMagnetDetected()) {
		return RET_STATE_ERROR;
	}

	out.radians = sensor->GetAngleDeg() * app::domain::RadiansPerDegree;
	out.valid   = true;
	return RET_STATE_SUCCESS;
}

constinit AngleSensor AngleSensorDev{};

}  // namespace boards::b_g431b_esc1
