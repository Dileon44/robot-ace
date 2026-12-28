#include "control/control_supervisor.hpp"
#include "critical_section.hpp"

namespace app::control {

namespace {

constexpr float TargetEpsilon = 0.0001f;

}  // namespace

void ControlSupervisor::Attach(IControlSource* pShell, IControlSource* pPot, IControlSource* pCan,
							   app::ports::IPowerStage* pPowerStage) {
	shellSource_ = pShell;
	potSource_	 = pPot;
	canSource_	 = pCan;
	powerStage_	 = pPowerStage;

	state_			  = app::domain::ControlState::IDLE;
	activeSource_	  = app::domain::ControlSourceId::NONE;
	pendingSource_	  = app::domain::ControlSourceId::NONE;
	fault_			  = app::domain::ControlFault::NONE;
	pendingFault_	  = app::domain::ControlFault::NONE;
	hasPendingSource_ = false;
	inputLocked_	  = false;
	neutralTracking_  = false;
	neutralHeld_	  = false;
	hasLastUpdateMs_  = false;
	neutralSinceMs_	  = 0U;
	lastUpdateMs_	  = 0U;
	appliedTarget_	  = 0.0f;

	sourceRequested_	 = false;
	requestedSource_	 = app::domain::ControlSourceId::NONE;
	armRequested_		 = false;
	stopRequested_		 = false;
	resetRequested_		 = false;
	lockChangeRequested_ = false;
	lockValue_			 = false;
	status_				 = {};
}

IControlSource* ControlSupervisor::FindSource(app::domain::ControlSourceId source) const {
	switch (source) {
		case app::domain::ControlSourceId::SHELL:
			return shellSource_;
		case app::domain::ControlSourceId::POT:
			return potSource_;
		case app::domain::ControlSourceId::CAN:
			return canSource_;
		case app::domain::ControlSourceId::NONE:
		default:
			return nullptr;
	}
}

RET_STATE_t ControlSupervisor::RequestSource(app::domain::ControlSourceId source) {
	if (source != app::domain::ControlSourceId::NONE) {
		IControlSource* pSource = FindSource(source);
		if (!pSource || !pSource->IsAvailable()) {
			return RET_STATE_ERR_PARAM;
		}
	}

	sys::CriticalSection cs;
	sourceRequested_ = true;
	requestedSource_ = source;
	return RET_STATE_SUCCESS;
}

RET_STATE_t ControlSupervisor::RequestArm() {
	sys::CriticalSection cs;
	armRequested_ = true;
	return RET_STATE_SUCCESS;
}

RET_STATE_t ControlSupervisor::RequestStop() {
	sys::CriticalSection cs;
	stopRequested_ = true;
	return RET_STATE_SUCCESS;
}

RET_STATE_t ControlSupervisor::RequestResetFault() {
	sys::CriticalSection cs;
	resetRequested_ = true;
	return RET_STATE_SUCCESS;
}

void ControlSupervisor::SetInputLock(bool locked) {
	sys::CriticalSection cs;
	lockChangeRequested_ = true;
	lockValue_			 = locked;
}

app::domain::ControlStatus ControlSupervisor::GetStatus() const {
	sys::CriticalSection cs;
	return status_;
}

void ControlSupervisor::StopPowerStage() {
	if (powerStage_) {
		powerStage_->Disable();
	}
}

void ControlSupervisor::SwitchToPendingSource() {
	if (activeSource_ != app::domain::ControlSourceId::NONE) {
		IControlSource* pOld = FindSource(activeSource_);
		if (pOld) {
			pOld->OnDeactivate();
		}
	}

	activeSource_	  = pendingSource_;
	pendingSource_	  = app::domain::ControlSourceId::NONE;
	hasPendingSource_ = false;
	if (activeSource_ != app::domain::ControlSourceId::NONE) {
		IControlSource* pNew = FindSource(activeSource_);
		if (pNew) {
			pNew->OnActivate();
		}
	}

	neutralTracking_ = false;
	neutralHeld_	 = false;
	StopPowerStage();
}

void ControlSupervisor::BeginStopping(app::domain::ControlFault fault) {
	if (state_ == app::domain::ControlState::ARMED) {
		state_		  = app::domain::ControlState::STOPPING;
		pendingFault_ = fault;
	}
}

float ControlSupervisor::MoveTowards(float value, float target, float step) {
	if (value < target) {
		value += step;
		if (value > target) {
			value = target;
		}
	} else if (value > target) {
		value -= step;
		if (value < target) {
			value = target;
		}
	}
	if (value < 0.0f) {
		value = 0.0f;
	} else if (value > 1.0f) {
		value = 1.0f;
	}
	return value;
}

void ControlSupervisor::Update(u32 nowMs) {
	bool sourceRequested						 = false;
	app::domain::ControlSourceId requestedSource = app::domain::ControlSourceId::NONE;
	bool armRequested							 = false;
	bool stopRequested							 = false;
	bool resetRequested							 = false;
	bool lockChanged							 = false;
	bool lockValue								 = false;

	{
		sys::CriticalSection cs;
		sourceRequested		 = sourceRequested_;
		requestedSource		 = requestedSource_;
		sourceRequested_	 = false;
		armRequested		 = armRequested_;
		armRequested_		 = false;
		stopRequested		 = stopRequested_;
		stopRequested_		 = false;
		resetRequested		 = resetRequested_;
		resetRequested_		 = false;
		lockChanged			 = lockChangeRequested_;
		lockValue			 = lockValue_;
		lockChangeRequested_ = false;
	}

	if (lockChanged) {
		inputLocked_ = lockValue;
		if (inputLocked_ && (state_ == app::domain::ControlState::ARMED)) {
			BeginStopping(app::domain::ControlFault::NONE);
		}
	}

	if (sourceRequested) {
		if ((requestedSource == app::domain::ControlSourceId::NONE) ||
			(FindSource(requestedSource) && FindSource(requestedSource)->IsAvailable())) {
			pendingSource_	  = requestedSource;
			hasPendingSource_ = true;
		}
	}

	if (hasPendingSource_ && ((state_ == app::domain::ControlState::IDLE) ||
							  (state_ == app::domain::ControlState::FAULT))) {
		SwitchToPendingSource();
	} else if (hasPendingSource_ && (state_ == app::domain::ControlState::ARMED)) {
		BeginStopping(app::domain::ControlFault::NONE);
	}

	app::domain::ControlCommand command{};
	if (activeSource_ != app::domain::ControlSourceId::NONE) {
		IControlSource* pSource = FindSource(activeSource_);
		if (pSource) {
			pSource->Poll(nowMs, command);
		}
	}

	if (command.valid && command.neutral) {
		if (!neutralTracking_) {
			neutralTracking_ = true;
			neutralSinceMs_	 = nowMs;
		}
		neutralHeld_ = ((nowMs - neutralSinceMs_) >= app::domain::ControlSafeStartHoldMs);
	} else {
		neutralTracking_ = false;
		neutralHeld_	 = false;
	}

	u32 dtMs = 1U;
	if (hasLastUpdateMs_) {
		dtMs = nowMs - lastUpdateMs_;
		if (dtMs > 100U) {
			dtMs = 100U;
		}
	}
	if (dtMs == 0U) {
		dtMs = 1U;
	}
	lastUpdateMs_	 = nowMs;
	hasLastUpdateMs_ = true;
	const float step =
		static_cast<float>(dtMs) / static_cast<float>(app::domain::ControlRampTimeMs);

	switch (state_) {
		case app::domain::ControlState::IDLE:
			appliedTarget_ = 0.0f;
			if (stopRequested) {
				StopPowerStage();
			}
			if (armRequested && !stopRequested && !inputLocked_ &&
				(activeSource_ != app::domain::ControlSourceId::NONE) && command.valid &&
				command.neutral && neutralHeld_) {
				state_		   = app::domain::ControlState::ARMED;
				appliedTarget_ = 0.0f;
			}
			break;

		case app::domain::ControlState::ARMED:
			if (inputLocked_ || stopRequested) {
				BeginStopping(app::domain::ControlFault::NONE);
			} else if (!command.valid) {
				BeginStopping(app::domain::ControlFault::SOURCE_LOST);
			} else {
				appliedTarget_ = MoveTowards(appliedTarget_, command.target, step);
			}
			break;

		case app::domain::ControlState::STOPPING:
			appliedTarget_ = MoveTowards(appliedTarget_, 0.0f, step);
			if (appliedTarget_ <= TargetEpsilon) {
				appliedTarget_ = 0.0f;
				StopPowerStage();
				if (hasPendingSource_) {
					SwitchToPendingSource();
				}
				if (pendingFault_ != app::domain::ControlFault::NONE) {
					fault_		  = pendingFault_;
					pendingFault_ = app::domain::ControlFault::NONE;
					state_		  = app::domain::ControlState::FAULT;
				} else {
					state_ = app::domain::ControlState::IDLE;
				}
			}
			break;

		case app::domain::ControlState::FAULT:
			appliedTarget_ = 0.0f;
			if (resetRequested && !inputLocked_ &&
				(activeSource_ != app::domain::ControlSourceId::NONE) && command.valid &&
				command.neutral) {
				fault_ = app::domain::ControlFault::NONE;
				state_ = app::domain::ControlState::IDLE;
			}
			break;

		default:
			state_		   = app::domain::ControlState::IDLE;
			appliedTarget_ = 0.0f;
			break;
	}

	app::domain::ControlStatus next{};
	next.state			  = state_;
	next.activeSource	  = activeSource_;
	next.pendingSource	  = hasPendingSource_ ? pendingSource_ : app::domain::ControlSourceId::NONE;
	next.fault			  = fault_;
	next.inputLocked	  = inputLocked_;
	next.sourceValid	  = command.valid;
	next.neutral		  = command.valid && command.neutral;
	next.neutralHeld	  = neutralHeld_;
	next.hasPendingSource = hasPendingSource_;
	next.target			  = command.valid ? command.target : 0.0f;
	next.appliedTarget	  = appliedTarget_;
	next.armReady = (state_ == app::domain::ControlState::IDLE) && !inputLocked_ &&
					(activeSource_ != app::domain::ControlSourceId::NONE) && command.valid &&
					command.neutral && neutralHeld_;

	{
		sys::CriticalSection cs;
		status_ = next;
	}
}

}  // namespace app::control
