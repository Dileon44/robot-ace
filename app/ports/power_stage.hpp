#ifndef __APP_PORT_POWER_STAGE_HPP
#define __APP_PORT_POWER_STAGE_HPP

#include "domain/motor_io.hpp"

namespace app::ports {

/*
 * Safe control surface of the three-phase power stage.
 * Responsibilities: safe init/shutdown, complementary PWM enable and duty
 * application, and PWM frequency changes with the actual period owned by the
 * board. High-side duties are normalized to 0.0..1.0; the board enforces
 * hardware limits such as bootstrap recharge.
 */
class IPowerStage {
  public:
	virtual RET_STATE_t Init()                                                     = 0;
	virtual RET_STATE_t Enable()                                                   = 0;
	virtual void        Disable()                                                  = 0;
	virtual RET_STATE_t SetDuty(const app::domain::PhaseDuties& duties)            = 0;
	virtual RET_STATE_t SetPwmFrequency(u32 frequency_hz)                          = 0;

  protected:
	~IPowerStage() = default;
};

}  // namespace app::ports

#endif /* __APP_PORT_POWER_STAGE_HPP */
