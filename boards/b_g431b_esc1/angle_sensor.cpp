#include "angle_sensor.hpp"
#include "as5600_bus.hpp"
#include "bsp.hpp"
#include "critical_section.hpp"
#include "encoder.hpp"
#include "encoder_config.hpp"
#include "encoder_timer.h"
#include "i2c.h"
#include "mcu_platform.h"

namespace boards::b_g431b_esc1 {

RET_STATE_t AngleSensor::Init() {
	if (!drivers::encoder::IsAttached()) {
		initialized_ = false;
		return RET_STATE_ERROR;
	}

	engine_.Init(&AngleSensor::StartTransport, &AngleSensor::AbortTransport, nullptr,
				 &AngleSensor::PublishRaw, &AngleSensor::NoteOverrun, &AngleSensor::NoteError,
				 this);
	stream_.SetStreamState(false, 0U);
	initialized_ = true;
	streaming_	 = false;
	return RET_STATE_SUCCESS;
}

RET_STATE_t AngleSensor::Start(u32 sample_rate_hz) {
	if (!initialized_) {
		return RET_STATE_ERROR;
	}
	if (sample_rate_hz == 0U) {
		sample_rate_hz = variant::EncoderStreamDefaultRateHz;
	}
	if ((sample_rate_hz < variant::EncoderStreamMinRateHz) ||
		(sample_rate_hz > variant::EncoderStreamMaxRateHz)) {
		return RET_STATE_ERR_PARAM;
	}

	sys::CriticalSection cs;
	EncoderTimer_Stop();
	I2C_Sensor_AbortAsync();
	engine_.Init(&AngleSensor::StartTransport, &AngleSensor::AbortTransport, nullptr,
				 &AngleSensor::PublishRaw, &AngleSensor::NoteOverrun, &AngleSensor::NoteError,
				 this);

	if (!EncoderTimer_Start(sample_rate_hz, &AngleSensor::TimerCallback, this)) {
		engine_.Reset();
		stream_.SetStreamState(false, 0U);
		streaming_ = false;
		return RET_STATE_ERROR;
	}

	stream_.SetStreamState(true, sample_rate_hz);
	streaming_ = true;
	return RET_STATE_SUCCESS;
}

void AngleSensor::Stop() {
	if (!initialized_) {
		return;
	}

	sys::CriticalSection cs;
	EncoderTimer_Stop();
	I2C_Sensor_AbortAsync();
	engine_.Reset();
	stream_.SetStreamState(false, 0U);
	streaming_ = false;
}

void AngleSensor::GetStats(app::domain::AngleStreamStats& out) const {
	stream_.GetStats(out);
}

bool AngleSensor::StartTransport(void* pCtx, const drivers::encoder::StreamRequest& request,
								 void (*pDone)(void*, RET_STATE_t), void* pDoneCtx) {
	DISCARD_UNUSED(pCtx);
	if (!request.txData || (request.txLen == 0U) || !request.rxData || (request.rxLen == 0U)) {
		return false;
	}
	return I2C_Sensor_StartReadAsync(As5600BusDev.Address(), request.txData[0], request.rxData,
									 request.rxLen, pDone, pDoneCtx);
}

void AngleSensor::AbortTransport(void* pCtx) {
	DISCARD_UNUSED(pCtx);
	I2C_Sensor_AbortAsync();
}

void AngleSensor::PublishRaw(void* pCtx, const drivers::encoder::RawAngleSample& sample,
							 u32 timestamp) {
	AngleSensor* self = static_cast<AngleSensor*>(pCtx);
	app::domain::AngleFrame frame{};
	frame.rawCount	= sample.rawCount;
	frame.status	= sample.status;
	frame.timestamp = timestamp;
	frame.angle		= app::domain::NormalizedAngle::FromQ31(
		static_cast<s32>(static_cast<u32>(sample.rawCount) << 20U));
	frame.valid = sample.valid;

	self->stream_.Publish(frame);
	if (!sample.valid) {
		self->stream_.NoteError();
	}
}

void AngleSensor::NoteOverrun(void* pCtx) {
	static_cast<AngleSensor*>(pCtx)->stream_.NoteOverrun();
}

void AngleSensor::NoteError(void* pCtx, RET_STATE_t rs) {
	DISCARD_UNUSED(rs);
	static_cast<AngleSensor*>(pCtx)->stream_.NoteError();
}

void AngleSensor::TimerCallback(void* pCtx, u32 timestamp) {
	static_cast<AngleSensor*>(pCtx)->OnTimerTick(timestamp);
}

void AngleSensor::OnTimerTick(u32 timestamp) {
	engine_.OnTick(timestamp);
}

constinit AngleSensor AngleSensorDev{};

}  // namespace boards::b_g431b_esc1
