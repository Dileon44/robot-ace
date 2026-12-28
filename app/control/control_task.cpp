#include "control/control_task.hpp"
#include "control/control_supervisor.hpp"
#include "control/control_task.h"
#include "control/sources/can_source.hpp"
#include "control/sources/pot_source.hpp"
#include "control/sources/shell_source.hpp"
#include "critical_section.hpp"
#include "main.h"

namespace app::control {

namespace {

constinit ControlPorts Ports{};
constinit TelemetrySnapshot Telemetry{};
constinit ShellControlSource ShellSource{};
constinit PotControlSource PotSource{};
constinit CanControlSource CanSource{};
constinit ControlSupervisor Supervisor{};
constinit TaskHandle_t ControlHandle			 = nullptr;
constinit volatile bool CalibrationPending		 = false;
constinit volatile bool CalibrationBusy			 = false;
constinit volatile u32 CalibrationRequestId		 = 0U;
constinit volatile u32 CalibrationCompletedId	 = 0U;
constinit volatile RET_STATE_t CalibrationStatus = RET_STATE_UNDEF;

void vTask_Control(void* pvParameters) {
	DISCARD_UNUSED(pvParameters);

	TickType_t xLastWakeTime = xTaskGetTickCount();
	u32 cycle				 = 0U;
	app::domain::AngleFrame lastAngle{};
	RET_STATE_t lastAngleStatus = RET_STATE_UNDEF;

	if (Ports.angleSensor) {
		const RET_STATE_t rs = Ports.angleSensor->Start(0U);
		if (rs != RET_STATE_SUCCESS) {
			lastAngleStatus = rs;
		}
	}

	for (;;) {
		vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(1));

		bool processCalibration = false;
		u32 calibrationId		= 0U;
		{
			sys::CriticalSection cs;
			if (CalibrationPending) {
				CalibrationPending = false;
				processCalibration = true;
				calibrationId	   = CalibrationRequestId;
			}
		}

		RET_STATE_t calibrationResult = RET_STATE_ERROR;
		if (processCalibration) {
			if (Ports.currentSense) {
				calibrationResult = Ports.currentSense->Calibrate();
			}
			// Calibration blocks for several milliseconds; do not try to catch up.
			xLastWakeTime = xTaskGetTickCount();
		}

		const u32 nowMs = static_cast<u32>(xTaskGetTickCount());
		Supervisor.Update(nowMs);
		if ((static_cast<u32>(xTaskGetTickCount()) - nowMs) > 2U) {
			// Startup calibration blocks for several milliseconds; do not catch up.
			xLastWakeTime = xTaskGetTickCount();
		}

		TelemetrySnapshot next{};
		next.cycles = ++cycle;

		if (Ports.analogInputs) {
			next.analogStatus = Ports.analogInputs->Read(next.analog);
		}
		if (Ports.throttle) {
			next.throttleStatus = Ports.throttle->Read(next.throttle);
		}
		if (Ports.currentSense) {
			Ports.currentSense->GetInfo(next.currentSense);
			if (next.currentSense.calibrated) {
				next.currentSampleStatus = Ports.currentSense->Sample(next.currents);
				next.currentSampleValid	 = (next.currentSampleStatus == RET_STATE_SUCCESS);
			} else {
				next.currentSampleStatus = RET_STATE_ERR_EMPTY;
			}
		}

		if (Ports.angleStream) {
			app::domain::AngleFrame frame{};
			const bool valid = Ports.angleStream->GetLatest(frame);
			lastAngle		 = frame;
			if (valid) {
				lastAngleStatus = RET_STATE_SUCCESS;
			} else if (frame.sequence != 0U) {
				lastAngleStatus = RET_STATE_ERROR;
			} else {
				lastAngleStatus = RET_STATE_ERR_EMPTY;
			}
		}
		if (Ports.angleSensor) {
			Ports.angleSensor->GetStats(next.angleStats);
		}
		next.angle		 = lastAngle;
		next.angleStatus = lastAngleStatus;
		next.control	 = Supervisor.GetStatus();

		{
			sys::CriticalSection cs;
			Telemetry = next;
			if (processCalibration) {
				CalibrationStatus	   = calibrationResult;
				CalibrationCompletedId = calibrationId;
				CalibrationBusy		   = false;
			}
		}
	}
}

}  // namespace

void AttachPorts(const ControlPorts& ports) {
	Ports = ports;
	PotSource.Attach(ports.throttle);
	Supervisor.Attach(&ShellSource, &PotSource, &CanSource, ports.powerStage, ports.currentSense,
					  ports.analogInputs);
}

TelemetrySnapshot GetTelemetry() {
	sys::CriticalSection cs;
	return Telemetry;
}

RET_STATE_t StartAngleStream(u32 sample_rate_hz) {
	if (!Ports.angleSensor) {
		return RET_STATE_ERROR;
	}
	return Ports.angleSensor->Start(sample_rate_hz);
}

void StopAngleStream() {
	if (Ports.angleSensor) {
		Ports.angleSensor->Stop();
	}
}

RET_STATE_t RequestControlSource(app::domain::ControlSourceId source) {
	return Supervisor.RequestSource(source);
}

RET_STATE_t RequestControlArm() {
	return Supervisor.RequestArm();
}

RET_STATE_t RequestControlStop() {
	return Supervisor.RequestStop();
}

RET_STATE_t RequestControlFaultReset() {
	return Supervisor.RequestResetFault();
}

RET_STATE_t RequestControlExternalFault() {
	return Supervisor.RequestExternalFault();
}

RET_STATE_t SetControlOvercurrentTrip(float current_A) {
	return Supervisor.SetOvercurrentTrip(current_A);
}

void SetControlInputLock(bool locked) {
	Supervisor.SetInputLock(locked);
}

void SetShellControlTarget(float target) {
	ShellSource.SetTarget(target);
}

void KickShellControlSource() {
	ShellSource.Kick();
}

app::domain::ControlStatus GetControlStatus() {
	return Supervisor.GetStatus();
}

u32 RequestCurrentCalibration() {
	sys::CriticalSection cs;
	if (!Ports.currentSense || CalibrationBusy) {
		return 0U;
	}

	CalibrationBusy		 = true;
	CalibrationPending	 = true;
	CalibrationRequestId = static_cast<u32>(CalibrationRequestId + 1U);
	return CalibrationRequestId;
}

bool TryGetCalibrationResult(u32 requestId, RET_STATE_t& status) {
	sys::CriticalSection cs;
	if ((requestId == 0U) || (CalibrationCompletedId != requestId)) {
		return false;
	}

	status = CalibrationStatus;
	return true;
}

void InitComponents(bool resources, bool tasks) {
	DISCARD_UNUSED(resources);

	if (tasks && !ControlHandle) {
		const BaseType_t rs = xTaskCreate(vTask_Control, "control-loop", CONTROL_TASK_STACK, NULL,
										  CONTROL_TASK_PRIORITY, &ControlHandle);
		if (rs != pdPASS) {
			PANIC();
		}
	}
}

}  // namespace app::control

extern "C" void FreeRTOS_Control_InitComponents(bool resources, bool tasks) {
	app::control::InitComponents(resources, tasks);
}
