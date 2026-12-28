#include "main.h"

#if BENCH_TEST_ENABLE

#include "control/control_task.hpp"
#include "wsh_shell.h"
#include "wsh_shell_cfg.h"

namespace {

constexpr u32 CalibrationWaitMs = 1000U;

void PrintUsageSensor(void) {
	WSH_SHELL_PRINT("usage: sensor status | cal | start [Hz] | stop\r\n");
}

bool ParseU32(const char* pText, u32* pValue) {
	if (!pText || !pValue || pText[0] < '0' || pText[0] > '9') {
		return false;
	}
	char* pEnd				  = nullptr;
	const unsigned long value = strtoul(pText, &pEnd, 10);
	if ((pEnd == pText) || (*pEnd != '\0')) {
		return false;
	}
	*pValue = static_cast<u32>(value);
	return true;
}

void PrintSensorStatus(void) {
	const app::control::TelemetrySnapshot telemetry = app::control::GetTelemetry();

	WSH_SHELL_PRINT("sensor: cycles=%lu analog=%s vbus=%.3f V temp=%.2f C valid=%u\r\n",
					static_cast<unsigned long>(telemetry.cycles),
					RetState_GetStr(telemetry.analogStatus),
					static_cast<double>(telemetry.analog.busVoltage_V),
					static_cast<double>(telemetry.analog.temperature_C),
					static_cast<unsigned>(telemetry.analog.valid));
	WSH_SHELL_PRINT("pot: status=%s raw=%u pos=%.4f valid=%u\r\n",
					RetState_GetStr(telemetry.throttleStatus),
					static_cast<unsigned>(telemetry.throttle.rawCount),
					static_cast<double>(telemetry.throttle.position),
					static_cast<unsigned>(telemetry.throttle.valid));
	WSH_SHELL_PRINT(
		"curr: init=%u cal=%u sample=%s valid=%u raw=%u/%u/%u I=%.3f/%.3f/%.3f A "
		"off=%.1f/%.1f/%.1f sd=%.2f/%.2f/%.2f\r\n",
		static_cast<unsigned>(telemetry.currentSense.initialized),
		static_cast<unsigned>(telemetry.currentSense.calibrated),
		RetState_GetStr(telemetry.currentSampleStatus),
		static_cast<unsigned>(telemetry.currentSampleValid),
		static_cast<unsigned>(telemetry.currentSense.rawCount[0]),
		static_cast<unsigned>(telemetry.currentSense.rawCount[1]),
		static_cast<unsigned>(telemetry.currentSense.rawCount[2]),
		static_cast<double>(telemetry.currents.phaseU_A),
		static_cast<double>(telemetry.currents.phaseV_A),
		static_cast<double>(telemetry.currents.phaseW_A),
		static_cast<double>(telemetry.currentSense.offsetCounts[0]),
		static_cast<double>(telemetry.currentSense.offsetCounts[1]),
		static_cast<double>(telemetry.currentSense.offsetCounts[2]),
		static_cast<double>(telemetry.currentSense.stdDevCounts[0]),
		static_cast<double>(telemetry.currentSense.stdDevCounts[1]),
		static_cast<double>(telemetry.currentSense.stdDevCounts[2]));
	WSH_SHELL_PRINT(
		"angle: status=%s raw=%u seq=%lu ts=%lu deg=%.2f rad=%.4f valid=%u "
		"pub=%lu over=%lu err=%lu rate=%lu enabled=%u\r\n",
		RetState_GetStr(telemetry.angleStatus), static_cast<unsigned>(telemetry.angle.rawCount),
		static_cast<unsigned long>(telemetry.angle.sequence),
		static_cast<unsigned long>(telemetry.angle.timestamp),
		static_cast<double>(telemetry.angle.Degrees()),
		static_cast<double>(telemetry.angle.Radians()),
		static_cast<unsigned>(telemetry.angle.valid),
		static_cast<unsigned long>(telemetry.angleStats.published),
		static_cast<unsigned long>(telemetry.angleStats.overruns),
		static_cast<unsigned long>(telemetry.angleStats.errors),
		static_cast<unsigned long>(telemetry.angleStats.sampleRateHz),
		static_cast<unsigned>(telemetry.angleStats.enabled));
}

WSH_SHELL_RET_STATE_t CmdSensor(const WshShell_Size_t argc, const WshShell_Char_t* pArgv[]) {
	if (argc < 2U) {
		PrintUsageSensor();
		return WSH_SHELL_RET_STATE_ERR_PARAM;
	}

	const char* pSub = pArgv[1];
	if ((strcmp(pSub, "-h") == 0) || (strcmp(pSub, "--help") == 0)) {
		PrintUsageSensor();
		return WSH_SHELL_RET_STATE_SUCCESS;
	}

	if (strcmp(pSub, "status") == 0) {
		if (argc != 2U) {
			PrintUsageSensor();
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}
		PrintSensorStatus();
		return WSH_SHELL_RET_STATE_SUCCESS;
	}

	if (strcmp(pSub, "start") == 0) {
		u32 rateHz = 0U;
		if ((argc == 3U) && !ParseU32(pArgv[2], &rateHz)) {
			PrintUsageSensor();
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}
		if ((argc != 2U) && (argc != 3U)) {
			PrintUsageSensor();
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}
		const RET_STATE_t rs = app::control::StartAngleStream(rateHz);
		WSH_SHELL_PRINT("sensor start: rc=%s rate=%lu\r\n", RetState_GetStr(rs),
						static_cast<unsigned long>(rateHz));
		return (rs == RET_STATE_SUCCESS) ? WSH_SHELL_RET_STATE_SUCCESS : WSH_SHELL_RET_STATE_ERROR;
	}

	if (strcmp(pSub, "stop") == 0) {
		if (argc != 2U) {
			PrintUsageSensor();
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}
		app::control::StopAngleStream();
		WSH_SHELL_PRINT("sensor stop: ok=1\r\n");
		return WSH_SHELL_RET_STATE_SUCCESS;
	}

	if (strcmp(pSub, "cal") == 0) {
		if (argc != 2U) {
			PrintUsageSensor();
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}

		const u32 requestId = app::control::RequestCurrentCalibration();
		if (requestId == 0U) {
			WSH_SHELL_PRINT("sensor cal: rc=%s\r\n", RetState_GetStr(RET_STATE_ERR_BUSY));
			return WSH_SHELL_RET_STATE_ERR_BUSY;
		}

		RET_STATE_t rs = RET_STATE_UNDEF;
		bool done	   = false;
		for (u32 waited = 0U; waited < CalibrationWaitMs; waited++) {
			if (app::control::TryGetCalibrationResult(requestId, rs)) {
				done = true;
				break;
			}
			vTaskDelay(pdMS_TO_TICKS(1));
		}

		if (!done) {
			WSH_SHELL_PRINT("sensor cal: rc=%s\r\n", RetState_GetStr(RET_STATE_ERR_TIMEOUT));
			return WSH_SHELL_RET_STATE_ERR_TIMEOUT;
		}

		const app::control::TelemetrySnapshot telemetry = app::control::GetTelemetry();
		WSH_SHELL_PRINT(
			"sensor cal: rc=%s calibrated=%u offsets=%.1f/%.1f/%.1f "
			"sd=%.2f/%.2f/%.2f\r\n",
			RetState_GetStr(rs), static_cast<unsigned>(telemetry.currentSense.calibrated),
			static_cast<double>(telemetry.currentSense.offsetCounts[0]),
			static_cast<double>(telemetry.currentSense.offsetCounts[1]),
			static_cast<double>(telemetry.currentSense.offsetCounts[2]),
			static_cast<double>(telemetry.currentSense.stdDevCounts[0]),
			static_cast<double>(telemetry.currentSense.stdDevCounts[1]),
			static_cast<double>(telemetry.currentSense.stdDevCounts[2]));
		return (rs == RET_STATE_SUCCESS) ? WSH_SHELL_RET_STATE_SUCCESS : WSH_SHELL_RET_STATE_ERROR;
	}

	PrintUsageSensor();
	return WSH_SHELL_RET_STATE_ERR_PARAM;
}

WSH_SHELL_RET_STATE_t ShellCmdSensor(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
									 const WshShell_Char_t* pArgv[], void* pShellCtx) {
	DISCARD_UNUSED(pcCmd);
	DISCARD_UNUSED(pShellCtx);
	if ((argc > 0U) && !pArgv) {
		return WSH_SHELL_RET_STATE_ERR_PARAM;
	}
	return CmdSensor(argc, pArgv);
}

enum SensorOptId {
	SensorOptDef,
	SensorOptHelp,
	SensorOptEnd,
	SensorOptCount,
};

const WshShellOption_t SensorOptions[SensorOptCount] = {
	{SensorOptDef, WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_ANY, "Sensor telemetry")},
	{SensorOptHelp, WSH_SHELL_OPT_HELP()},
	{SensorOptEnd, WSH_SHELL_OPT_END()},
};

}  // namespace

extern "C" {

extern const WshShellCmd_t Shell_SensorCmd = {
	.Name	 = "sensor",
	.Descr	 = "Bench sensor telemetry (status/cal)",
	.Groups	 = WSH_SHELL_CMD_GROUP_SERVICE,
	.Options = SensorOptions,
	.OptNum	 = SensorOptCount,
	.Handler = ShellCmdSensor,
};

}  // extern "C"

#endif /* BENCH_TEST_ENABLE */
