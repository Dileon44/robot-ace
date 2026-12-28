#ifndef __BOARD_ANGLE_SENSOR_HPP
#define __BOARD_ANGLE_SENSOR_HPP

#include "domain/angle_stream.hpp"
#include "ports/angle_sensor.hpp"

namespace boards::b_g431b_esc1 {

class AngleSensor final : public app::ports::IAngleSensor {
  public:
	constexpr AngleSensor() = default;

	RET_STATE_t Init() override;
	RET_STATE_t Read(app::domain::AngleFrame& out) override;
	void GetStats(app::domain::AngleStreamStats& out) const override;
	RET_STATE_t Start(u32 sample_rate_hz) override;
	void Stop() override;

	const app::domain::AngleStreamBuffer& Stream() const {
		return stream_;
	}

  private:
	app::domain::AngleStreamBuffer stream_{};
	bool initialized_ = false;
};

extern AngleSensor AngleSensorDev;

}  // namespace boards::b_g431b_esc1

#endif /* __BOARD_ANGLE_SENSOR_HPP */
