#ifndef __APP_CONTROL_SUPERVISOR_HPP
#define __APP_CONTROL_SUPERVISOR_HPP

#include "control/control_source.hpp"
#include "domain/control.hpp"
#include "ports/power_stage.hpp"

namespace app::control {

/*
 * Owns the active control source, arming, safe source switching and the
 * supervisor fault latch. Update() is called from the CONTROL task; shell/CAN
 * tasks only post thread-safe requests.
 */
class ControlSupervisor {
  public:
	constexpr ControlSupervisor() = default;

	void Attach(IControlSource* pShell, IControlSource* pPot, IControlSource* pCan,
				app::ports::IPowerStage* pPowerStage);

	RET_STATE_t RequestSource(app::domain::ControlSourceId source);
	RET_STATE_t RequestArm();
	RET_STATE_t RequestStop();
	RET_STATE_t RequestResetFault();
	void SetInputLock(bool locked);

	void Update(u32 nowMs);
	app::domain::ControlStatus GetStatus() const;

  private:
	IControlSource* FindSource(app::domain::ControlSourceId source) const;
	void SwitchToPendingSource();
	void BeginStopping(app::domain::ControlFault fault);
	void StopPowerStage();
	static float MoveTowards(float value, float target, float step);

	IControlSource* shellSource_		 = nullptr;
	IControlSource* potSource_			 = nullptr;
	IControlSource* canSource_			 = nullptr;
	app::ports::IPowerStage* powerStage_ = nullptr;

	app::domain::ControlState state_			= app::domain::ControlState::IDLE;
	app::domain::ControlSourceId activeSource_	= app::domain::ControlSourceId::NONE;
	app::domain::ControlSourceId pendingSource_ = app::domain::ControlSourceId::NONE;
	app::domain::ControlFault fault_			= app::domain::ControlFault::NONE;
	app::domain::ControlFault pendingFault_		= app::domain::ControlFault::NONE;

	bool hasPendingSource_ = false;
	bool inputLocked_	   = false;
	bool neutralTracking_  = false;
	bool neutralHeld_	   = false;
	bool hasLastUpdateMs_  = false;
	u32 neutralSinceMs_	   = 0U;
	u32 lastUpdateMs_	   = 0U;
	float appliedTarget_   = 0.0f;

	// Requests and published status are shared with shell/CAN contexts.
	volatile bool sourceRequested_						   = false;
	volatile app::domain::ControlSourceId requestedSource_ = app::domain::ControlSourceId::NONE;
	volatile bool armRequested_							   = false;
	volatile bool stopRequested_						   = false;
	volatile bool resetRequested_						   = false;
	volatile bool lockChangeRequested_					   = false;
	volatile bool lockValue_							   = false;
	app::domain::ControlStatus status_{};
};

}  // namespace app::control

#endif /* __APP_CONTROL_SUPERVISOR_HPP */
