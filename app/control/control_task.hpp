#ifndef __APP_CONTROL_TASK_HPP
#define __APP_CONTROL_TASK_HPP

#include "def_types.h"
#include "domain/control.hpp"
#include "domain/motor_io.hpp"
#include "ports/analog_inputs.hpp"
#include "ports/angle_sensor.hpp"
#include "ports/current_sense.hpp"
#include "ports/power_stage.hpp"
#include "ports/throttle_input.hpp"

namespace app::control {

struct ControlPorts {
	app::ports::IPowerStage* powerStage				  = nullptr;
	app::ports::ICurrentSense* currentSense			  = nullptr;
	app::ports::IAnalogInputs* analogInputs			  = nullptr;
	app::ports::IThrottleInput* throttle			  = nullptr;
	app::ports::IAngleSensor* angleSensor			  = nullptr;
	const app::domain::AngleStreamBuffer* angleStream = nullptr;
};

struct TelemetrySnapshot {
	app::domain::BoardAnalogSample analog{};
	app::domain::ThrottleSample throttle{};
	app::domain::PhaseCurrents currents{};
	app::domain::CurrentSenseInfo currentSense{};
	app::domain::AngleFrame angle{};
	app::domain::AngleStreamStats angleStats{};
	app::domain::ControlStatus control{};

	RET_STATE_t analogStatus		= RET_STATE_UNDEF;
	RET_STATE_t throttleStatus		= RET_STATE_UNDEF;
	RET_STATE_t currentSampleStatus = RET_STATE_UNDEF;
	RET_STATE_t angleStatus			= RET_STATE_UNDEF;
	bool currentSampleValid			= false;
	u32 cycles						= 0U;
};

// Called by the board composition root before the scheduler starts.
void AttachPorts(const ControlPorts& ports);

TelemetrySnapshot GetTelemetry();

RET_STATE_t StartAngleStream(u32 sample_rate_hz);
void StopAngleStream();

RET_STATE_t RequestControlSource(app::domain::ControlSourceId source);
RET_STATE_t RequestControlArm();
RET_STATE_t RequestControlStop();
RET_STATE_t RequestControlFaultReset();
RET_STATE_t RequestControlExternalFault();
RET_STATE_t SetControlOvercurrentTrip(float current_A);
void SetControlInputLock(bool locked);
void SetShellControlTarget(float target);
void KickShellControlSource();
app::domain::ControlStatus GetControlStatus();

// Returns a non-zero request id, or 0 when calibration is already running
// or the current-sense port is unavailable.
u32 RequestCurrentCalibration();
bool TryGetCalibrationResult(u32 requestId, RET_STATE_t& status);

}  // namespace app::control

#endif /* __APP_CONTROL_TASK_HPP */
