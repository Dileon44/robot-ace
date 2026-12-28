#ifndef __APP_PORT_CURRENT_SENSE_HPP
#define __APP_PORT_CURRENT_SENSE_HPP

#include "domain/motor_io.hpp"

namespace app::ports {

/*
 * Slow control surface for phase-current measurement: initialization,
 * zero-offset calibration and a fresh physical sample.
 * A future FOC fast path may use a concrete board sampler directly to avoid
 * virtual dispatch; this port is for configuration and diagnostic services.
 */
class ICurrentSense {
  public:
	virtual RET_STATE_t Init()									   = 0;
	virtual RET_STATE_t Calibrate()								   = 0;
	virtual RET_STATE_t Sample(app::domain::PhaseCurrents& out)	   = 0;
	virtual void GetInfo(app::domain::CurrentSenseInfo& out) const = 0;
	virtual void ClearFault()									   = 0;
	virtual void SetOvercurrentTrip(float current_A)			   = 0;

  protected:
	~ICurrentSense() = default;
};

}  // namespace app::ports

#endif /* __APP_PORT_CURRENT_SENSE_HPP */
