#include "angle_sensor.hpp"
#include "bsp.hpp"
#include "encoder.hpp"

namespace boards::b_g431b_esc1 {

namespace {

constexpr float DegreesToRadians = 0.01745329251994329577f;

}  // namespace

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

	out.radians = sensor->GetAngleDeg() * DegreesToRadians;
	out.valid   = true;
	return RET_STATE_SUCCESS;
}

constinit AngleSensor AngleSensorDev{};

}  // namespace boards::b_g431b_esc1
