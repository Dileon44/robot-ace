#include "angle_sensor.hpp"
#include "bsp.hpp"
#include "encoder.hpp"
#include "mcu_platform.h"

namespace boards::b_g431b_esc1 {

RET_STATE_t AngleSensor::Init() {
	initialized_ = drivers::encoder::IsAttached();
	stream_.SetStreamState(false, 0U);
	return initialized_ ? RET_STATE_SUCCESS : RET_STATE_ERROR;
}

RET_STATE_t AngleSensor::Read(app::domain::AngleFrame& out) {
	out = {};
	if (!initialized_) {
		return RET_STATE_ERROR;
	}

	drivers::encoder::IDriver* sensor = drivers::encoder::GetPtr();
	if (!sensor || !sensor->IsMagnetDetected()) {
		stream_.NoteError();
		return RET_STATE_ERROR;
	}

	// AS5600 has a 12-bit turn; place it at the top of Q1.31 angle/pi.
	// The signed reinterpretation wraps pi to -pi as expected by CORDIC.
	const u16 raw = sensor->GetRawAngle();
	app::domain::AngleFrame frame{};
	frame.rawCount	= raw;
	frame.timestamp = Mcu_CpuCounter_Get();
	frame.angle =
		app::domain::NormalizedAngle::FromQ31(static_cast<s32>(static_cast<u32>(raw) << 20U));
	frame.valid = true;

	stream_.Publish(frame);
	stream_.GetLatest(out);
	return RET_STATE_SUCCESS;
}

void AngleSensor::GetStats(app::domain::AngleStreamStats& out) const {
	stream_.GetStats(out);
}

RET_STATE_t AngleSensor::Start(u32 sample_rate_hz) {
	DISCARD_UNUSED(sample_rate_hz);
	// Hardware streaming producer is added in the next stage.
	return RET_STATE_ERR_EMPTY;
}

void AngleSensor::Stop() {
	stream_.SetStreamState(false, 0U);
}

constinit AngleSensor AngleSensorDev{};

}  // namespace boards::b_g431b_esc1
