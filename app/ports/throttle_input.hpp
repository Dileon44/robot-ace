#ifndef __APP_PORT_THROTTLE_INPUT_HPP
#define __APP_PORT_THROTTLE_INPUT_HPP

#include "domain/motor_io.hpp"

namespace app::ports {

/*
 * Slow control input: potentiometer position normalized to 0.0..1.0.
 * Raw ADC conversion belongs to the board package; filtering, deadband and
 * plausibility checks are application-level policy.
 */
class IThrottleInput {
  public:
	virtual RET_STATE_t Init()								   = 0;
	virtual RET_STATE_t Read(app::domain::ThrottleSample& out) = 0;

  protected:
	~IThrottleInput() = default;
};

}  // namespace app::ports

#endif /* __APP_PORT_THROTTLE_INPUT_HPP */
