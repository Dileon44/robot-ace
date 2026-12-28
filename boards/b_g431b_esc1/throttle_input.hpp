#ifndef __BOARD_THROTTLE_INPUT_HPP
#define __BOARD_THROTTLE_INPUT_HPP

#include "ports/throttle_input.hpp"

namespace boards::b_g431b_esc1 {

class ThrottleInput final : public app::ports::IThrottleInput {
  public:
	constexpr ThrottleInput() = default;

	RET_STATE_t Init() override;
	RET_STATE_t Read(app::domain::ThrottleSample& out) override;
};

extern ThrottleInput ThrottleInputDev;

}  // namespace boards::b_g431b_esc1

#endif /* __BOARD_THROTTLE_INPUT_HPP */
