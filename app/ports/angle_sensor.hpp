#ifndef __APP_PORT_ANGLE_SENSOR_HPP
#define __APP_PORT_ANGLE_SENSOR_HPP

#include "domain/motor_io.hpp"

namespace app::ports {

/*
 * Slow angle-sensor service contract. Returns a physical angle in radians and
 * a validity flag set from the sensor's own status information.
 */
class IAngleSensor {
  public:
	virtual RET_STATE_t Init()                                  = 0;
	virtual RET_STATE_t Read(app::domain::AngleSample& out)     = 0;

  protected:
	~IAngleSensor() = default;
};

}  // namespace app::ports

#endif /* __APP_PORT_ANGLE_SENSOR_HPP */
