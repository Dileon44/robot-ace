#ifndef __APP_CONTROL_SOURCES_POT_SOURCE_HPP
#define __APP_CONTROL_SOURCES_POT_SOURCE_HPP

#include "control/control_source.hpp"
#include "ports/throttle_input.hpp"

namespace app::control {

class PotControlSource final : public IControlSource {
  public:
	constexpr PotControlSource() = default;

	void Attach(app::ports::IThrottleInput* pThrottle) {
		throttle_ = pThrottle;
	}

	app::domain::ControlSourceId Id() const override {
		return app::domain::ControlSourceId::POT;
	}
	bool IsAvailable() const override {
		return throttle_ != nullptr;
	}
	void OnActivate() override {
	}
	void OnDeactivate() override {
	}
	void Poll(u32 nowMs, app::domain::ControlCommand& out) override;

  private:
	app::ports::IThrottleInput* throttle_ = nullptr;
};

}  // namespace app::control

#endif /* __APP_CONTROL_SOURCES_POT_SOURCE_HPP */
