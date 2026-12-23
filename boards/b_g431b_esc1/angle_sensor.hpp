#ifndef __BOARD_ANGLE_SENSOR_HPP
#define __BOARD_ANGLE_SENSOR_HPP

#include "ports/angle_sensor.hpp"

namespace boards::b_g431b_esc1 {

class AngleSensor final : public app::ports::IAngleSensor {
  public:
	constexpr AngleSensor() = default;

	RET_STATE_t Init() override;
	RET_STATE_t Read(app::domain::AngleSample& out) override;
};

extern AngleSensor AngleSensorDev;

}  // namespace boards::b_g431b_esc1

#endif /* __BOARD_ANGLE_SENSOR_HPP */
