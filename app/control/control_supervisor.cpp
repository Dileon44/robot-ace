#include "control/control_supervisor.hpp"
#include "critical_section.hpp"

namespace app::control {

namespace {

constexpr float TargetEpsilon = 0.0001f;

}  // namespace

void ControlSupervisor::Attach(IControlSource* pShell, IControlSource* pPot, IControlSource* pCan,
							   app::ports::IPowerStage* pPowerStage,
							   app::ports::ICurrentSense* pCurrentSense,
							   app::ports::IAnalogInputs* pAnalogInputs) {
	shellSource_  = pShell;
	potSource_	  = pPot;
	canSource_	  = pCan;
	powerStage_	  = pPowerStage;
	currentSense_ = pCurrentSense;
	analogInputs_ = pAnalogInputs;
	profile_	  = app::domain::DefaultMotorProfile;

	state_				= app::domain::ControlState::INIT;
	activeSource_		= app::domain::ControlSourceId::NONE;
	pendingSource_		= app::domain::ControlSourceId::NONE;
	fault_				= app::domain::ControlFault::NONE;
	pendingFault_		= app::domain::ControlFault::NONE;
	hasPendingSource_	= false;
	inputLocked_		= false;
	neutralTracking_	= false;
	neutralHeld_		= false;
	hasLastUpdateMs_	= false;
	analogValid_		= false;
	temperatureValid_	= false;
	supplyValid_		= false;
	supplyStable_		= false;
	supplyTracking_		= false;
	currentInitialized_ = false;
	calibrated_			= false;
	currentOvercurrent_ = false;
	neutralSinceMs_		= 0U;
	supplyValidSinceMs_ = 0U;
	lastUpdateMs_		= 0U;
	busVoltage_V_		= 0.0f;
	temperature_C_		= 0.0f;
	appliedTarget_		= 0.0f;

	if (currentSense_) {
		currentSense_->SetOvercurrentTrip(profile_.overcurrentTrip_A);
	}

	sourceRequested_		= false;
	requestedSource_		= app::domain::ControlSourceId::NONE;
	armRequested_			= false;
	stopRequested_			= false;
	resetRequested_			= false;
	externalFaultRequested_ = false;
	lockChangeRequested_	= false;
	lockValue_				= false;
	ocTripChangeRequested_	= false;
	ocTripValue_			= 0.0f;
	status_					= {};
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

RET_STATE_t ControlSupervisor::RequestExternalFault() {
	sys::CriticalSection cs;
	externalFaultRequested_ = true;
	return RET_STATE_SUCCESS;
}

RET_STATE_t ControlSupervisor::SetOvercurrentTrip(float current_A) {
	if (!(current_A >= app::domain::ControlMinOvercurrent_A) ||
		(current_A > app::domain::ControlMaxOvercurrent_A)) {
		return RET_STATE_ERR_PARAM;
	}
	sys::CriticalSection cs;
	ocTripChangeRequested_ = true;
	ocTripValue_		   = current_A;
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

void ControlSupervisor::EnterFault(app::domain::ControlFault fault) {
	state_		   = app::domain::ControlState::FAULT;
	fault_		   = fault;
	pendingFault_  = app::domain::ControlFault::NONE;
	appliedTarget_ = 0.0f;
	if (powerStage_) {
		powerStage_->ForceSafeOff();
	}
}

void ControlSupervisor::RefreshEnvironment(u32 nowMs) {
	analogValid_		= false;
	temperatureValid_	= false;
	supplyValid_		= false;
	currentInitialized_ = false;
	calibrated_			= false;
	currentOvercurrent_ = false;

	if (currentSense_) {
		app::domain::CurrentSenseInfo info{};
		currentSense_->GetInfo(info);
		currentInitialized_ = info.initialized;
		calibrated_			= info.calibrated;
		currentOvercurrent_ = info.overcurrentTrip;
	}

	if (analogInputs_) {
		app::domain::BoardAnalogSample sample{};
		const RET_STATE_t rs = analogInputs_->Read(sample);
		if ((rs == RET_STATE_SUCCESS) && sample.valid) {
			analogValid_	  = true;
			busVoltage_V_	  = sample.busVoltage_V;
			temperature_C_	  = sample.temperature_C;
			temperatureValid_ = (temperature_C_ >= app::domain::ControlMinTemperature_C) &&
								(temperature_C_ <= app::domain::ControlMaxTemperature_C);
			supplyValid_	  = temperatureValid_ &&
								(busVoltage_V_ >= app::domain::ControlMinBusVoltage_V) &&
								(busVoltage_V_ <= app::domain::ControlMaxBusVoltage_V);
		}
	}

	if (supplyValid_) {
		if (!supplyTracking_) {
			supplyTracking_		= true;
			supplyValidSinceMs_ = nowMs;
		}
		supplyStable_ = ((nowMs - supplyValidSinceMs_) >= app::domain::ControlSupplyStableMs);
	} else {
		supplyTracking_ = false;
		supplyStable_	= false;
	}
}

bool ControlSupervisor::RunSelfTest(u32 nowMs) {
	RefreshEnvironment(nowMs);

	if (!analogInputs_ || !analogValid_) {
		EnterFault(app::domain::ControlFault::SENSOR_INVALID);
		return false;
	}
	if (!temperatureValid_) {
		EnterFault((temperature_C_ > app::domain::ControlMaxTemperature_C)
					   ? app::domain::ControlFault::OVER_TEMPERATURE
					   : app::domain::ControlFault::SENSOR_INVALID);
		return false;
	}
	if (!currentSense_ || !currentInitialized_) {
		EnterFault(app::domain::ControlFault::SENSOR_INVALID);
		return false;
	}
	return true;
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
	bool externalFaultRequested					 = false;
	bool lockChanged							 = false;
	bool lockValue								 = false;
	bool ocTripChange							 = false;
	float ocTripValue							 = 0.0f;

	{
		sys::CriticalSection cs;
		sourceRequested			= sourceRequested_;
		requestedSource			= requestedSource_;
		sourceRequested_		= false;
		armRequested			= armRequested_;
		armRequested_			= false;
		stopRequested			= stopRequested_;
		stopRequested_			= false;
		resetRequested			= resetRequested_;
		resetRequested_			= false;
		externalFaultRequested	= externalFaultRequested_;
		externalFaultRequested_ = false;
		lockChanged				= lockChangeRequested_;
		lockValue				= lockValue_;
		lockChangeRequested_	= false;
		ocTripChange			= ocTripChangeRequested_;
		ocTripValue				= ocTripValue_;
		ocTripChangeRequested_	= false;
	}

	if (ocTripChange) {
		profile_.overcurrentTrip_A = ocTripValue;
		if (currentSense_) {
			currentSense_->SetOvercurrentTrip(ocTripValue);
		}
	}

	if (externalFaultRequested && (state_ != app::domain::ControlState::FAULT)) {
		EnterFault(app::domain::ControlFault::EXTERNAL_FAULT);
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

	if (hasPendingSource_ && (state_ != app::domain::ControlState::ARMED) &&
		(state_ != app::domain::ControlState::STOPPING)) {
		SwitchToPendingSource();
	} else if (hasPendingSource_ && (state_ == app::domain::ControlState::ARMED)) {
		BeginStopping(app::domain::ControlFault::NONE);
	}

	RefreshEnvironment(nowMs);

	if (currentOvercurrent_ && (state_ != app::domain::ControlState::FAULT)) {
		EnterFault(app::domain::ControlFault::OVER_CURRENT);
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

	if (state_ == app::domain::ControlState::INIT) {
		state_ = app::domain::ControlState::SELF_TEST;
	}

	switch (state_) {
		case app::domain::ControlState::SELF_TEST:
			if (RunSelfTest(nowMs)) {
				if (supplyStable_) {
					state_ = app::domain::ControlState::CALIBRATING;
				} else {
					state_ = app::domain::ControlState::WAIT_POWER;
				}
			}
			break;

		case app::domain::ControlState::WAIT_POWER:
			if (!analogValid_) {
				EnterFault(app::domain::ControlFault::SENSOR_INVALID);
				break;
			}
			if (!temperatureValid_) {
				EnterFault((temperature_C_ > app::domain::ControlMaxTemperature_C)
							   ? app::domain::ControlFault::OVER_TEMPERATURE
							   : app::domain::ControlFault::SENSOR_INVALID);
				break;
			}
			if (!currentSense_ || !currentInitialized_) {
				EnterFault(app::domain::ControlFault::SENSOR_INVALID);
				break;
			}
			if (supplyStable_) {
				state_ = app::domain::ControlState::CALIBRATING;
			}
			break;

		case app::domain::ControlState::CALIBRATING:
			StopPowerStage();
			if (!supplyStable_) {
				state_ = app::domain::ControlState::WAIT_POWER;
				break;
			}
			if (currentSense_) {
				const RET_STATE_t rs = currentSense_->Calibrate();
				RefreshEnvironment(nowMs);
				if ((rs == RET_STATE_SUCCESS) && calibrated_) {
					state_ = supplyStable_ ? app::domain::ControlState::READY
										   : app::domain::ControlState::WAIT_POWER;
				} else {
					EnterFault(app::domain::ControlFault::CALIBRATION_FAILED);
				}
			} else {
				EnterFault(app::domain::ControlFault::CALIBRATION_FAILED);
			}
			break;

		case app::domain::ControlState::READY:
			appliedTarget_ = 0.0f;
			if (stopRequested) {
				StopPowerStage();
			}
			if (armRequested && !stopRequested && !inputLocked_ &&
				(activeSource_ != app::domain::ControlSourceId::NONE) && command.valid &&
				command.neutral && neutralHeld_ && analogValid_ && supplyStable_ && calibrated_) {
				state_		   = app::domain::ControlState::ARMED;
				appliedTarget_ = 0.0f;
			}
			break;

		case app::domain::ControlState::ARMED:
			if (inputLocked_ || stopRequested) {
				BeginStopping(app::domain::ControlFault::NONE);
			} else if (!command.valid) {
				BeginStopping(app::domain::ControlFault::SOURCE_LOST);
			} else if (!analogValid_) {
				BeginStopping(app::domain::ControlFault::SENSOR_INVALID);
			} else if (!temperatureValid_) {
				BeginStopping((temperature_C_ > app::domain::ControlMaxTemperature_C)
								  ? app::domain::ControlFault::OVER_TEMPERATURE
								  : app::domain::ControlFault::SENSOR_INVALID);
			} else if (!calibrated_) {
				BeginStopping(app::domain::ControlFault::CALIBRATION_FAILED);
			} else if (!supplyValid_) {
				if (busVoltage_V_ > app::domain::ControlMaxBusVoltage_V) {
					BeginStopping(app::domain::ControlFault::OVER_VOLTAGE);
				} else if (busVoltage_V_ < app::domain::ControlMinBusVoltage_V) {
					BeginStopping(app::domain::ControlFault::UNDER_VOLTAGE);
				} else {
					BeginStopping(app::domain::ControlFault::SUPPLY_INVALID);
				}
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
					state_ = app::domain::ControlState::READY;
				}
			}
			break;

		case app::domain::ControlState::FAULT:
			appliedTarget_ = 0.0f;
			if (resetRequested && !inputLocked_) {
				bool initOk = true;
				if (powerStage_) {
					initOk = (powerStage_->Init() == RET_STATE_SUCCESS);
				}
				if (initOk) {
					if (currentSense_) {
						currentSense_->ClearFault();
					}
					currentOvercurrent_ = false;
					fault_				= app::domain::ControlFault::NONE;
					pendingFault_		= app::domain::ControlFault::NONE;
					state_				= app::domain::ControlState::INIT;
				}
			}
			break;

		default:
			state_		   = app::domain::ControlState::INIT;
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
	next.calibrated		  = calibrated_;
	next.supplyValid	  = supplyValid_;
	next.supplyStable	  = supplyStable_;
	next.busVoltage_V	  = busVoltage_V_;
	next.temperature_C	  = temperature_C_;
	next.target			  = command.valid ? command.target : 0.0f;
	next.appliedTarget	  = appliedTarget_;
	next.profile		  = profile_;
	next.armReady = (state_ == app::domain::ControlState::READY) && !inputLocked_ &&
					(activeSource_ != app::domain::ControlSourceId::NONE) && command.valid &&
					command.neutral && neutralHeld_ && analogValid_ && supplyStable_ && calibrated_;

	{
		sys::CriticalSection cs;
		status_ = next;
	}
}

}  // namespace app::control
