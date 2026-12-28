#include "main.h"

#if BENCH_TEST_ENABLE

#include "control/control_task.hpp"
#include "wsh_shell.h"
#include "wsh_shell_cfg.h"

namespace {

constexpr u32 ControlRequestWaitMs = 2U;

const char* StateName(app::domain::ControlState state) {
	switch (state) {
		case app::domain::ControlState::INIT:
			return "init";
		case app::domain::ControlState::SELF_TEST:
			return "self_test";
		case app::domain::ControlState::WAIT_POWER:
			return "wait_power";
		case app::domain::ControlState::CALIBRATING:
			return "calibrating";
		case app::domain::ControlState::READY:
			return "ready";
		case app::domain::ControlState::ARMED:
			return "armed";
		case app::domain::ControlState::STOPPING:
			return "stopping";
		case app::domain::ControlState::FAULT:
			return "fault";
		default:
			return "unknown";
	}
}

const char* SourceName(app::domain::ControlSourceId source) {
	switch (source) {
		case app::domain::ControlSourceId::NONE:
			return "none";
		case app::domain::ControlSourceId::SHELL:
			return "shell";
		case app::domain::ControlSourceId::POT:
			return "pot";
		case app::domain::ControlSourceId::CAN:
			return "can";
		default:
			return "unknown";
	}
}

const char* FaultName(app::domain::ControlFault fault) {
	switch (fault) {
		case app::domain::ControlFault::NONE:
			return "none";
		case app::domain::ControlFault::SOURCE_LOST:
			return "source_lost";
		case app::domain::ControlFault::SENSOR_INVALID:
			return "sensor_invalid";
		case app::domain::ControlFault::SUPPLY_INVALID:
			return "supply_invalid";
		case app::domain::ControlFault::CALIBRATION_FAILED:
			return "calibration_failed";
		case app::domain::ControlFault::OVER_CURRENT:
			return "over_current";
		case app::domain::ControlFault::OVER_VOLTAGE:
			return "over_voltage";
		case app::domain::ControlFault::UNDER_VOLTAGE:
			return "under_voltage";
		case app::domain::ControlFault::OVER_TEMPERATURE:
			return "over_temperature";
		case app::domain::ControlFault::EXTERNAL_FAULT:
			return "external_fault";
		default:
			return "unknown";
	}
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

bool ParseSourceId(const char* pText, app::domain::ControlSourceId& out) {
	if (!pText) {
		return false;
	}
	if (strcmp(pText, "none") == 0) {
		out = app::domain::ControlSourceId::NONE;
	} else if (strcmp(pText, "shell") == 0) {
		out = app::domain::ControlSourceId::SHELL;
	} else if (strcmp(pText, "pot") == 0) {
		out = app::domain::ControlSourceId::POT;
	} else if (strcmp(pText, "can") == 0) {
		out = app::domain::ControlSourceId::CAN;
	} else {
		return false;
	}
	return true;
}

void PrintControlStatus(void) {
	const app::domain::ControlStatus status = app::control::GetControlStatus();
	WSH_SHELL_PRINT(
		"ctrl: state=%s source=%s pending=%s fault=%s locked=%u valid=%u neutral=%u "
		"neutral_held=%u cal=%u supply_ok=%u supply_stable=%u vbus=%.2f temp=%.1f arm_ready=%u "
		"target=%.4f applied=%.4f\r\n",
		StateName(status.state), SourceName(status.activeSource), SourceName(status.pendingSource),
		FaultName(status.fault), static_cast<unsigned>(status.inputLocked),
		static_cast<unsigned>(status.sourceValid), static_cast<unsigned>(status.neutral),
		static_cast<unsigned>(status.neutralHeld), static_cast<unsigned>(status.calibrated),
		static_cast<unsigned>(status.supplyValid), static_cast<unsigned>(status.supplyStable),
		static_cast<double>(status.busVoltage_V), static_cast<double>(status.temperature_C),
		static_cast<unsigned>(status.armReady), static_cast<double>(status.target),
		static_cast<double>(status.appliedTarget));
	WSH_SHELL_PRINT(
		"ctrl-profile: poles=%u dir=%s fmax=%lu modmax=%.3f imax=%.2f oc_trip=%.2fA\r\n",
		static_cast<unsigned>(status.profile.polePairs),
		status.profile.directionReversed ? "reversed" : "normal",
		static_cast<unsigned long>(status.profile.maxElectricalFrequencyHz),
		static_cast<double>(status.profile.maxModulation),
		static_cast<double>(status.profile.maxPhaseCurrent_A),
		static_cast<double>(status.profile.overcurrentTrip_A));
}

void WaitControlUpdate(void) {
	vTaskDelay(pdMS_TO_TICKS(ControlRequestWaitMs));
}

enum CtrlOptId {
	CtrlOptHelp,
	CtrlOptInfo,
	CtrlOptSource,
	CtrlOptTarget,
	CtrlOptArm,
	CtrlOptStop,
	CtrlOptReset,
	CtrlOptKick,
	CtrlOptOcTrip,
	CtrlOptEnd,
	CtrlOptCount,
};

const WshShellOption_t CtrlOptions[CtrlOptCount] = {
	{CtrlOptHelp, WSH_SHELL_OPT_HELP()},
	{CtrlOptInfo, WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_ANY, "-i", "--info",
										 "Print control supervisor status")},
	{CtrlOptSource, WSH_SHELL_OPT_STR(WSH_SHELL_OPT_ACCESS_ANY, "-s", "--source",
									  "Select source: none|shell|pot|can")},
	{CtrlOptTarget, WSH_SHELL_OPT_INT(WSH_SHELL_OPT_ACCESS_ANY, "-t", "--target",
									  "Set shell target, 0..1000 permille")},
	{CtrlOptArm, WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_ANY, "-a", "--arm",
										"Arm motor from active source")},
	{CtrlOptStop,
	 WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_ANY, "-x", "--stop", "Stop motor / disarm")},
	{CtrlOptReset,
	 WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_ANY, "-r", "--reset", "Reset latched fault")},
	{CtrlOptKick, WSH_SHELL_OPT_WO_PARAM(WSH_SHELL_OPT_ACCESS_ANY, "-k", "--kick",
										 "Refresh shell source watchdog")},
	{CtrlOptOcTrip, WSH_SHELL_OPT_INT(WSH_SHELL_OPT_ACCESS_ANY, "-o", "--oc-trip",
									  "Set overcurrent trip threshold, mA")},
	{CtrlOptEnd, WSH_SHELL_OPT_END()},
};

WSH_SHELL_RET_STATE_t CmdCtrl(const WshShellCmd_t* pcCmd, const WshShell_Size_t argc,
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
			case CtrlOptHelp:
				WshShellCmd_PrintOptionsOverview(pcCmd);
				return WSH_SHELL_RET_STATE_SUCCESS;

			case CtrlOptInfo:
				PrintControlStatus();
				break;

			case CtrlOptSource: {
				if ((optCtx.TokenPos + 1U) >= argc) {
					WSH_SHELL_PRINT("ctrl: option --source requires a value\r\n");
					return WSH_SHELL_RET_STATE_ERR_PARAM;
				}
				app::domain::ControlSourceId source = app::domain::ControlSourceId::NONE;
				if (!ParseSourceId(pArgv[optCtx.TokenPos + 1U], source)) {
					WSH_SHELL_PRINT("ctrl: invalid source (expected none|shell|pot|can)\r\n");
					return WSH_SHELL_RET_STATE_ERR_PARAM;
				}
				const RET_STATE_t rs = app::control::RequestControlSource(source);
				if (rs != RET_STATE_SUCCESS) {
					WSH_SHELL_PRINT("ctrl source: rc=%s\r\n", RetState_GetStr(rs));
					return WSH_SHELL_RET_STATE_ERROR;
				}
				WaitControlUpdate();
				PrintControlStatus();
				break;
			}

			case CtrlOptTarget: {
				if ((optCtx.TokenPos + 1U) >= argc) {
					WSH_SHELL_PRINT("ctrl: option --target requires a value in permille\r\n");
					return WSH_SHELL_RET_STATE_ERR_PARAM;
				}
				u32 permille = 0U;
				if (!ParseU32(pArgv[optCtx.TokenPos + 1U], &permille) || (permille > 1000U)) {
					WSH_SHELL_PRINT("ctrl: invalid target (expected 0..1000)\r\n");
					return WSH_SHELL_RET_STATE_ERR_PARAM;
				}
				app::control::SetShellControlTarget(static_cast<float>(permille) / 1000.0f);
				WaitControlUpdate();
				PrintControlStatus();
				break;
			}

			case CtrlOptArm: {
				const RET_STATE_t rs = app::control::RequestControlArm();
				WSH_SHELL_PRINT("ctrl arm: rc=%s\r\n", RetState_GetStr(rs));
				WaitControlUpdate();
				PrintControlStatus();
				break;
			}

			case CtrlOptStop: {
				const RET_STATE_t rs = app::control::RequestControlStop();
				WSH_SHELL_PRINT("ctrl stop: rc=%s\r\n", RetState_GetStr(rs));
				WaitControlUpdate();
				PrintControlStatus();
				break;
			}

			case CtrlOptReset: {
				const RET_STATE_t rs = app::control::RequestControlFaultReset();
				WSH_SHELL_PRINT("ctrl reset: rc=%s\r\n", RetState_GetStr(rs));
				WaitControlUpdate();
				PrintControlStatus();
				break;
			}

			case CtrlOptKick: {
				app::control::KickShellControlSource();
				WaitControlUpdate();
				PrintControlStatus();
				break;
			}

			case CtrlOptOcTrip: {
				if ((optCtx.TokenPos + 1U) >= argc) {
					WSH_SHELL_PRINT("ctrl: option --oc-trip requires a value in mA\r\n");
					return WSH_SHELL_RET_STATE_ERR_PARAM;
				}
				u32 milliAmps = 0U;
				if (!ParseU32(pArgv[optCtx.TokenPos + 1U], &milliAmps)) {
					WSH_SHELL_PRINT("ctrl: invalid oc-trip value\r\n");
					return WSH_SHELL_RET_STATE_ERR_PARAM;
				}
				const RET_STATE_t rs = app::control::SetControlOvercurrentTrip(
					static_cast<float>(milliAmps) / 1000.0f);
				WSH_SHELL_PRINT("ctrl oc-trip: rc=%s set=%lu mA\r\n", RetState_GetStr(rs),
								static_cast<unsigned long>(milliAmps));
				if (rs != RET_STATE_SUCCESS) {
					return WSH_SHELL_RET_STATE_ERROR;
				}
				WaitControlUpdate();
				PrintControlStatus();
				break;
			}

			default:
				return WSH_SHELL_RET_STATE_ERROR;
		}
	}

	return WSH_SHELL_RET_STATE_SUCCESS;
}

WSH_SHELL_RET_STATE_t ShellCmdCtrl(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
								   const WshShell_Char_t* pArgv[], void* pShellCtx) {
	return CmdCtrl(pcCmd, argc, pArgv, pShellCtx);
}

}  // namespace

extern "C" {

extern const WshShellCmd_t Shell_CtrlCmd = {
	.Name	 = "ctrl",
	.Descr	 = "Control source and supervisor control",
	.Groups	 = WSH_SHELL_CMD_GROUP_SERVICE,
	.Options = CtrlOptions,
	.OptNum	 = CtrlOptCount,
	.Handler = ShellCmdCtrl,
};

}  // extern "C"

#endif /* BENCH_TEST_ENABLE */
