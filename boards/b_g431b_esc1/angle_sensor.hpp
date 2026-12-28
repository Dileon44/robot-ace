#ifndef __BOARD_ANGLE_SENSOR_HPP
#define __BOARD_ANGLE_SENSOR_HPP

#include "as5600_fast.hpp"
#include "domain/angle_stream.hpp"
#include "ports/angle_sensor.hpp"
#include "stream_engine.hpp"

namespace boards::b_g431b_esc1 {

class AngleSensor final : public app::ports::IAngleSensor {
  public:
	constexpr AngleSensor() = default;

	RET_STATE_t Init() override;
	RET_STATE_t Start(u32 sample_rate_hz) override;
	void Stop() override;
	void GetStats(app::domain::AngleStreamStats& out) const override;

	const app::domain::AngleStreamBuffer& Stream() const {
		return stream_;
	}

  private:
	static bool StartTransport(void* pCtx, const drivers::encoder::StreamRequest& request,
							   void (*pDone)(void*, RET_STATE_t), void* pDoneCtx);
	static void AbortTransport(void* pCtx);
	static void PublishRaw(void* pCtx, const drivers::encoder::RawAngleSample& sample,
						   u32 timestamp);
	static void NoteOverrun(void* pCtx);
	static void NoteError(void* pCtx, RET_STATE_t rs);
	static void TimerCallback(void* pCtx, u32 timestamp);

	void OnTimerTick(u32 timestamp);

	app::domain::AngleStreamBuffer stream_{};
	drivers::encoder::StreamEngine<drivers::as5600::FastCodec> engine_{};
	bool initialized_ = false;
	bool streaming_	  = false;
};

extern AngleSensor AngleSensorDev;

}  // namespace boards::b_g431b_esc1

#endif /* __BOARD_ANGLE_SENSOR_HPP */
