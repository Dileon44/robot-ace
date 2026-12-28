#include "control/sources/shell_source.hpp"
#include "critical_section.hpp"

namespace app::control {

void ShellControlSource::OnActivate() {
	sys::CriticalSection cs;
	target_		  = 0.0f;
	lastUpdateMs_ = 0U;
	updated_	  = false;
	initialized_  = false;
}

void ShellControlSource::OnDeactivate() {
	sys::CriticalSection cs;
	target_		  = 0.0f;
	lastUpdateMs_ = 0U;
	updated_	  = false;
	initialized_  = false;
}

void ShellControlSource::SetTarget(float target) {
	if (!(target >= 0.0f)) {
		target = 0.0f;
	} else if (target > 1.0f) {
		target = 1.0f;
	}

	sys::CriticalSection cs;
	target_	 = target;
	updated_ = true;
}

void ShellControlSource::Kick() {
	sys::CriticalSection cs;
	updated_ = true;
}

void ShellControlSource::Poll(u32 nowMs, app::domain::ControlCommand& out) {
	out = {};

	sys::CriticalSection cs;
	if (!initialized_) {
		initialized_  = true;
		lastUpdateMs_ = nowMs;
		updated_	  = false;
	}
	if (updated_) {
		lastUpdateMs_ = nowMs;
		updated_	  = false;
	}

	out.target	  = target_;
	out.neutral	  = target_ <= app::domain::ControlNeutralThreshold;
	const u32 age = nowMs - lastUpdateMs_;
	out.valid	  = out.neutral || (age <= app::domain::ControlSourceTimeoutMs);
}

}  // namespace app::control
