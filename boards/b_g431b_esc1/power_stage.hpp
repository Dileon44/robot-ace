#ifndef __BOARD_POWER_STAGE_HPP
#define __BOARD_POWER_STAGE_HPP

#include "ports/power_stage.hpp"

namespace boards::b_g431b_esc1 {

/*
 * Owns the safe state of the B-G431B-ESC1 gate outputs.
 * PWM generation and duty application are intentionally not implemented yet:
 * this class currently guarantees that all six gate inputs are driven low at
 * startup and can be forced low at any time.
 */
class PowerStage final : public app::ports::IPowerStage {
  public:
	constexpr PowerStage() = default;

	RET_STATE_t Init() override;
	void        Disable() override;

  private:
	bool initialized_ = false;
};

}  // namespace boards::b_g431b_esc1

#endif /* __BOARD_POWER_STAGE_HPP */
