#ifndef __BOARD_POWER_STAGE_HPP
#define __BOARD_POWER_STAGE_HPP

#include "ports/power_stage.hpp"

namespace boards::b_g431b_esc1 {

/*
 * Owns TIM1 complementary PWM and the safe state of the B-G431B-ESC1 gate
 * outputs. The timer is configured center-aligned with hardware deadtime;
 * outputs stay forced inactive until Enable() is called with a duty command.
 */
class PowerStage final : public app::ports::IPowerStage {
  public:
	struct Status {
		bool initialized	= false;
		bool dutyConfigured = false;
		bool enabled		= false;
		bool counterRunning = false;
		bool outputsEnabled = false;
		u32 frequencyHz		= 0U;
		u32 periodTicks		= 0U;
		u32 deadTimeNs		= 0U;
		u32 deadTimeTicks	= 0U;
		u32 ccr[4]			= {};
		float maxDuty		= 0.0f;
	};

	constexpr PowerStage() = default;

	RET_STATE_t Init() override;
	RET_STATE_t Enable() override;
	void Disable() override;
	void ForceSafeOff() override;
	RET_STATE_t SetDuty(const app::domain::PhaseDuties& duties) override;
	RET_STATE_t SetPwmFrequency(u32 frequency_hz) override;

	u32 GetPwmFrequencyHz() const;
	Status GetStatus() const;

  private:
	bool initialized_	 = false;
	bool dutyConfigured_ = false;
	bool enabled_		 = false;
};

PowerStage& PowerStageGet();

}  // namespace boards::b_g431b_esc1

#endif /* __BOARD_POWER_STAGE_HPP */
