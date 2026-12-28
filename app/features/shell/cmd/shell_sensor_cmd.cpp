#include "main.h"

#if BENCH_TEST_ENABLE

#include "control/control_task.hpp"
#include "wsh_shell.h"
#include "wsh_shell_cfg.h"

namespace {

constexpr u32 CalibrationWaitMs = 1000U;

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
		"curr: init=%u cal=%u oc=%u oc_phase=%u trip=%.2fA sample=%s valid=%u "
		"raw=%u/%u/%u I=%.3f/%.3f/%.3f A off=%.1f/%.1f/%.1f sd=%.2f/%.2f/%.2f\r\n",
		static_cast<unsigned>(telemetry.currentSense.initialized),
		static_cast<unsigned>(telemetry.currentSense.calibrated),
		static_cast<unsigned>(telemetry.currentSense.overcurrentTrip),
		static_cast<unsigned>(telemetry.currentSense.overcurrentPhase),
		static_cast<double>(telemetry.currentSense.overcurrentTrip_A),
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

bool CalibrateCurrents(void) {
	const u32 requestId = app::control::RequestCurrentCalibration();
	if (requestId == 0U) {
		WSH_SHELL_PRINT("sensor cal: rc=%s\r\n", RetState_GetStr(RET_STATE_ERR_BUSY));
		return false;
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
		return false;
	}

	const app::control::TelemetrySnapshot telemetry = app::control::GetTelemetry();
	WSH_SHELL_PRINT("sensor cal: rc=%s calibrated=%u offsets=%.1f/%.1f/%.1f sd=%.2f/%.2f/%.2f\r\n",
					RetState_GetStr(rs), static_cast<unsigned>(telemetry.currentSense.calibrated),
					static_cast<double>(telemetry.currentSense.offsetCounts[0]),
					static_cast<double>(telemetry.currentSense.offsetCounts[1]),
					static_cast<double>(telemetry.currentSense.offsetCounts[2]),
					static_cast<double>(telemetry.currentSense.stdDevCounts[0]),
					static_cast<double>(telemetry.currentSense.stdDevCounts[1]),
					static_cast<double>(telemetry.currentSense.stdDevCounts[2]));
	return (rs == RET_STATE_SUCCESS);
}

enum SensorOptId {
	SensorOptHelp,
	SensorOptStatus,
	SensorOptCal,
	SensorOptRate,
	SensorOptStop,
	SensorOptEnd,
	SensorOptCount,
};

const WshShellOption_t SensorOptions[SensorOptCount] = {
	{SensorOptHelp, WSH_SHELL_OPT_HELP()},
	{SensorOptStatus,
	 WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_ANY, "-s", "--status", "Print sensor telemetry")},
	{SensorOptCal, WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_ANY, "-c", "--cal",
										  "Calibrate current-sense zero offsets")},
	{SensorOptRate, WSH_SHELL_OPT_INT(WSH_SHELL_OPT_ACCESS_ANY, "-r", "--rate",
									  "Start angle stream, Hz (0 = default)")},
	{SensorOptStop,
	 WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_ANY, "-x", "--stop", "Stop angle stream")},
	{SensorOptEnd, WSH_SHELL_OPT_END()},
};

WSH_SHELL_RET_STATE_t CmdSensor(const WshShellCmd_t* pcCmd, const WshShell_Size_t argc,
								const WshShell_Char_t* pArgv[], void* pShellCtx) {
	if ((argc > 0U) && !pArgv) {
		return WSH_SHELL_RET_STATE_ERR_PARAM;
	}
	if (!pcCmd || !pShellCtx) {
		return WSH_SHELL_RET_STATE_ERROR;
	}

	if (argc < 2U) {
		WshShellCmd_PrintOptionsOverview(pcCmd);
		return WSH_SHELL_RET_STATE_SUCCESS;
	}

	WshShell_t* pParentShell = static_cast<WshShell_t*>(pShellCtx);
	for (WshShell_Size_t tokenPos = 0; tokenPos < argc;) {
		WshShellOption_Ctx_t optCtx =
			WshShellCmd_ParseOpt(pcCmd, argc, pArgv, pParentShell->CurrUser->Rights, &tokenPos);
		if (!optCtx.Option) {
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}

		switch (optCtx.Option->ID) {
			case SensorOptHelp:
				WshShellCmd_PrintOptionsOverview(pcCmd);
				return WSH_SHELL_RET_STATE_SUCCESS;

			case SensorOptStatus:
				PrintSensorStatus();
				break;

			case SensorOptCal:
				if (!CalibrateCurrents()) {
					return WSH_SHELL_RET_STATE_ERROR;
				}
				break;

			case SensorOptRate: {
				if ((optCtx.TokenPos + 1U) >= argc) {
					WSH_SHELL_PRINT("sensor: option --rate requires a value in Hz\r\n");
					return WSH_SHELL_RET_STATE_ERR_PARAM;
				}
				u32 rateHz = 0U;
				if (!ParseU32(pArgv[optCtx.TokenPos + 1U], &rateHz)) {
					WSH_SHELL_PRINT("sensor: invalid rate\r\n");
					return WSH_SHELL_RET_STATE_ERR_PARAM;
				}
				const RET_STATE_t rs = app::control::StartAngleStream(rateHz);
				WSH_SHELL_PRINT("sensor rate: rc=%s req=%lu\r\n", RetState_GetStr(rs),
								static_cast<unsigned long>(rateHz));
				if (rs != RET_STATE_SUCCESS) {
					return WSH_SHELL_RET_STATE_ERROR;
				}
				break;
			}

			case SensorOptStop:
				app::control::StopAngleStream();
				WSH_SHELL_PRINT("sensor stop: ok=1\r\n");
				break;

			default:
				return WSH_SHELL_RET_STATE_ERROR;
		}
	}

	return WSH_SHELL_RET_STATE_SUCCESS;
}

WSH_SHELL_RET_STATE_t ShellCmdSensor(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
									 const WshShell_Char_t* pArgv[], void* pShellCtx) {
	return CmdSensor(pcCmd, argc, pArgv, pShellCtx);
}

}  // namespace

extern "C" {

extern const WshShellCmd_t Shell_SensorCmd = {
	.Name	 = "sensor",
	.Descr	 = "Sensor telemetry and angle stream control",
	.Groups	 = WSH_SHELL_CMD_GROUP_SERVICE,
	.Options = SensorOptions,
	.OptNum	 = SensorOptCount,
	.Handler = ShellCmdSensor,
};

}  // extern "C"

#endif /* BENCH_TEST_ENABLE */
