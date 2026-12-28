#ifndef __APP_CONTROL_SOURCES_SHELL_SOURCE_HPP
#define __APP_CONTROL_SOURCES_SHELL_SOURCE_HPP

#include "control/control_source.hpp"

namespace app::control {

/*
 * Shell/UART control source. Commands arrive from the shell task and are
 * latched here; the CONTROL task polls it. A non-zero target requires
 * periodic refresh (SetTarget or Kick) within ControlSourceTimeoutMs; a
 * neutral zero command is always considered safe and valid.
 */
class ShellControlSource final : public IControlSource {
  public:
	constexpr ShellControlSource() = default;

	app::domain::ControlSourceId Id() const override {
		return app::domain::ControlSourceId::SHELL;
	}
	bool IsAvailable() const override {
		return true;
	}
	void OnActivate() override;
	void OnDeactivate() override;
	void Poll(u32 nowMs, app::domain::ControlCommand& out) override;

	void SetTarget(float target);
	void Kick();

  private:
	float target_	  = 0.0f;
	u32 lastUpdateMs_ = 0U;
	bool updated_	  = false;
	bool initialized_ = false;
};

}  // namespace app::control

#endif /* __APP_CONTROL_SOURCES_SHELL_SOURCE_HPP */
