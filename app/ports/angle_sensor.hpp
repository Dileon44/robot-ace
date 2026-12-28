#ifndef __APP_PORT_ANGLE_SENSOR_HPP
#define __APP_PORT_ANGLE_SENSOR_HPP

#include "domain/angle_stream.hpp"

namespace app::ports {

/*
 * Angle-sensor service contract. Acquisition is asynchronous: the board owns
 * the timer/transport producer and the application consumes timestamped frames
 * from the shared stream buffer. Read() is kept as an explicit slow diagnostic
 * path until the hardware streaming path is enabled.
 */
class IAngleSensor {
  public:
	virtual RET_STATE_t Init()										= 0;
	virtual RET_STATE_t Read(app::domain::AngleFrame& out)			= 0;
	virtual void GetStats(app::domain::AngleStreamStats& out) const = 0;
	virtual RET_STATE_t Start(u32 sample_rate_hz)					= 0;
	virtual void Stop()												= 0;

  protected:
	~IAngleSensor() = default;
};

}  // namespace app::ports

#endif /* __APP_PORT_ANGLE_SENSOR_HPP */
