#ifndef __APP_CONTROL_SOURCES_CAN_SOURCE_HPP
#define __APP_CONTROL_SOURCES_CAN_SOURCE_HPP

#include "control/control_source.hpp"

namespace app::control {

/*
 * CAN control source placeholder. The real CAN transport/protocol is added
 * together with the CAN hardware; it will feed the same ControlCommand
 * contract without touching PowerStage directly.
 */
class CanControlSource final : public IControlSource {
  public:
	constexpr CanControlSource() = default;

	app::domain::ControlSourceId Id() const override {
		return app::domain::ControlSourceId::CAN;
	}
	bool IsAvailable() const override {
		return false;
	}
	void OnActivate() override {
	}
	void OnDeactivate() override {
	}
	void Poll(u32 nowMs, app::domain::ControlCommand& out) override {
		(void)nowMs;
		out			= {};
		out.neutral = true;
	}
};

}  // namespace app::control

#endif /* __APP_CONTROL_SOURCES_CAN_SOURCE_HPP */
