#ifndef __APP_PORT_ANALOG_INPUTS_HPP
#define __APP_PORT_ANALOG_INPUTS_HPP

#include "domain/motor_io.hpp"

namespace app::ports {

/*
 * Slow board analog telemetry: DC bus voltage and board temperature.
 * Updated by timer-triggered regular ADC + DMA; safe to read from tasks.
 */
class IAnalogInputs {
  public:
	virtual RET_STATE_t Init()                                  = 0;
	virtual RET_STATE_t Read(app::domain::BoardAnalogSample& out) = 0;

  protected:
	~IAnalogInputs() = default;
};

}  // namespace app::ports

#endif /* __APP_PORT_ANALOG_INPUTS_HPP */
