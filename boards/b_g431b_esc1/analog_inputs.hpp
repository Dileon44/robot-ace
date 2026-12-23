#ifndef __BOARD_ANALOG_INPUTS_HPP
#define __BOARD_ANALOG_INPUTS_HPP

#include "ports/analog_inputs.hpp"

namespace boards::b_g431b_esc1 {

class AnalogInputs final : public app::ports::IAnalogInputs {
  public:
	constexpr AnalogInputs() = default;

	RET_STATE_t Init() override;
	RET_STATE_t Read(app::domain::BoardAnalogSample& out) override;
};

extern AnalogInputs AnalogInputsDev;

}  // namespace boards::b_g431b_esc1

#endif /* __BOARD_ANALOG_INPUTS_HPP */
