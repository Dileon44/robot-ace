#ifndef __APP_PORT_POWER_STAGE_HPP
#define __APP_PORT_POWER_STAGE_HPP

#include "def_types.h"

namespace app::ports {

/*
 * Safe control surface of the power stage.
 * Duty application will be added together with the PWM implementation;
 * this contract currently covers initialization and forced shutdown only.
 */
class IPowerStage {
  public:
	virtual RET_STATE_t Init()    = 0;
	virtual void        Disable() = 0;

  protected:
	~IPowerStage() = default;
};

}  // namespace app::ports

#endif /* __APP_PORT_POWER_STAGE_HPP */
