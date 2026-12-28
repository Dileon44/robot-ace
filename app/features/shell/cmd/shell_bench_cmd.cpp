#include "main.h"

#if BENCH_TEST_ENABLE

#include "control/control_task.hpp"
#include "ports/bench_port.h"
#include "wsh_shell.h"
#include "wsh_shell_cfg.h"

namespace {

constexpr u32 BenchDeadmanMs = 500U;

TimerHandle_t BenchDeadmanTimer = nullptr;
volatile bool BenchDeadmanArmed = false;

void PrintUsagePwm(void) {
	WSH_SHELL_PRINT(
		"usage: pwm status | freq <Hz> | duty <u_permille> <v_permille> <w_permille> | "
		"enable | disable | safe\r\n");
}

void PrintUsageBench(void) {
	WSH_SHELL_PRINT("usage: bench info | kick | fault\r\n");
}

void PrintPwmStatus(const char* pPrefix) {
	Port_BenchPwmStatus_t status = {};
	Port_Bench_GetPwmStatus(&status);
	WSH_SHELL_PRINT(
		"%s: en=%u init=%u duty_cfg=%u freq=%u arr=%u dtg=%u dtg_ns=%u ccr1=%u ccr2=%u ccr3=%u "
		"ccr4=%u max_duty=%.4f counter=%u moe=%u deadman=%u\r\n",
		pPrefix, static_cast<unsigned>(status.Enabled), static_cast<unsigned>(status.Initialized),
		static_cast<unsigned>(status.DutyConfigured), status.FrequencyHz, status.PeriodTicks,
		status.DeadTimeTicks, status.DeadTimeNs, status.Ccr[0], status.Ccr[1], status.Ccr[2],
		status.Ccr[3], static_cast<double>(status.MaxDutyFraction),
		static_cast<unsigned>(status.CounterRunning), static_cast<unsigned>(status.OutputsEnabled),
		static_cast<unsigned>(BenchDeadmanArmed));
}

void BenchDeadmanCallback(TimerHandle_t xTimer) {
	DISCARD_UNUSED(xTimer);
	BenchDeadmanArmed = false;
	Port_Bench_ForceSafeOff();
}

bool EnsureDeadmanTimer(void) {
	if (!BenchDeadmanTimer) {
		BenchDeadmanTimer = xTimerCreate("bench-deadman", pdMS_TO_TICKS(BenchDeadmanMs), pdFALSE,
										 nullptr, BenchDeadmanCallback);
	}
	return BenchDeadmanTimer != nullptr;
}

bool ArmDeadman(void) {
	if (!EnsureDeadmanTimer()) {
		return false;
	}
	BenchDeadmanArmed = true;
	if (xTimerStart(BenchDeadmanTimer, 0) != pdPASS) {
		BenchDeadmanArmed = false;
		return false;
	}
	return true;
}

void StopDeadman(void) {
	BenchDeadmanArmed = false;
	if (BenchDeadmanTimer) {
		(void)xTimerStop(BenchDeadmanTimer, 0);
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

bool ParsePermille(const char* pText, u16* pValue) {
	u32 value = 0U;
	if (!ParseU32(pText, &value) || (value > 1000U)) {
		return false;
	}
	*pValue = static_cast<u16>(value);
	return true;
}

WSH_SHELL_RET_STATE_t CmdPwm(const WshShell_Size_t argc, const WshShell_Char_t* pArgv[]) {
	if (argc < 2U) {
		PrintUsagePwm();
		return WSH_SHELL_RET_STATE_ERR_PARAM;
	}

	const char* pSub = pArgv[1];
	if ((strcmp(pSub, "-h") == 0) || (strcmp(pSub, "--help") == 0)) {
		PrintUsagePwm();
		return WSH_SHELL_RET_STATE_SUCCESS;
	}

	if (strcmp(pSub, "status") == 0) {
		if (argc != 2U) {
			PrintUsagePwm();
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}
		PrintPwmStatus("pwm status");
		return WSH_SHELL_RET_STATE_SUCCESS;
	}

	if (strcmp(pSub, "freq") == 0) {
		u32 frequencyHz = 0U;
		if ((argc != 3U) || !ParseU32(pArgv[2], &frequencyHz)) {
			WSH_SHELL_PRINT("pwm freq: rc=%s\r\n", RetState_GetStr(RET_STATE_ERR_PARAM));
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}
		const RET_STATE_t rs = Port_Bench_SetPwmFrequency(frequencyHz);
		if (rs == RET_STATE_SUCCESS) {
			PrintPwmStatus("pwm freq");
			return WSH_SHELL_RET_STATE_SUCCESS;
		}
		WSH_SHELL_PRINT("pwm freq: rc=%s\r\n", RetState_GetStr(rs));
		return WSH_SHELL_RET_STATE_ERROR;
	}

	if (strcmp(pSub, "duty") == 0) {
		u16 u = 0U;
		u16 v = 0U;
		u16 w = 0U;
		if ((argc != 5U) || !ParsePermille(pArgv[2], &u) || !ParsePermille(pArgv[3], &v) ||
			!ParsePermille(pArgv[4], &w)) {
			WSH_SHELL_PRINT("pwm duty: rc=%s\r\n", RetState_GetStr(RET_STATE_ERR_PARAM));
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}
		const float dutyU	 = static_cast<float>(u) / 1000.0f;
		const float dutyV	 = static_cast<float>(v) / 1000.0f;
		const float dutyW	 = static_cast<float>(w) / 1000.0f;
		const RET_STATE_t rs = Port_Bench_SetPwmDuty(dutyU, dutyV, dutyW);
		if (rs == RET_STATE_SUCCESS) {
			PrintPwmStatus("pwm duty");
			return WSH_SHELL_RET_STATE_SUCCESS;
		}
		WSH_SHELL_PRINT("pwm duty: rc=%s\r\n", RetState_GetStr(rs));
		return WSH_SHELL_RET_STATE_ERROR;
	}

	if (strcmp(pSub, "enable") == 0) {
		if (argc != 2U) {
			PrintUsagePwm();
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}
		if (!ArmDeadman()) {
			WSH_SHELL_PRINT("pwm enable: rc=%s\r\n", RetState_GetStr(RET_STATE_ERROR));
			return WSH_SHELL_RET_STATE_ERROR;
		}
		const RET_STATE_t rs = Port_Bench_EnablePwm();
		if (rs != RET_STATE_SUCCESS) {
			StopDeadman();
			WSH_SHELL_PRINT("pwm enable: rc=%s\r\n", RetState_GetStr(rs));
			return WSH_SHELL_RET_STATE_ERROR;
		}
		PrintPwmStatus("pwm enable");
		return WSH_SHELL_RET_STATE_SUCCESS;
	}

	if (strcmp(pSub, "disable") == 0) {
		if (argc != 2U) {
			PrintUsagePwm();
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}
		StopDeadman();
		Port_Bench_DisablePwm();
		PrintPwmStatus("pwm disable");
		return WSH_SHELL_RET_STATE_SUCCESS;
	}

	if (strcmp(pSub, "safe") == 0) {
		if (argc != 2U) {
			PrintUsagePwm();
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}
		StopDeadman();
		Port_Bench_ForceSafeOff();
		PrintPwmStatus("pwm safe");
		return WSH_SHELL_RET_STATE_SUCCESS;
	}

	PrintUsagePwm();
	return WSH_SHELL_RET_STATE_ERR_PARAM;
}

WSH_SHELL_RET_STATE_t CmdBench(const WshShell_Size_t argc, const WshShell_Char_t* pArgv[]) {
	if (argc < 2U) {
		PrintUsageBench();
		return WSH_SHELL_RET_STATE_ERR_PARAM;
	}

	const char* pSub = pArgv[1];
	if ((strcmp(pSub, "-h") == 0) || (strcmp(pSub, "--help") == 0)) {
		PrintUsageBench();
		return WSH_SHELL_RET_STATE_SUCCESS;
	}

	if (strcmp(pSub, "info") == 0) {
		if (argc != 2U) {
			PrintUsageBench();
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}
		Port_BenchPwmStatus_t status = {};
		Port_Bench_GetPwmStatus(&status);
		WSH_SHELL_PRINT(
			"bench info: fw=%s tag=%s hash=%s branch=%s deadman_ms=%u pwm_init=%u "
			"pwm_en=%u\r\n",
			FW_PROJECT, FW_TAG, FW_GIT_HASH, FW_GIT_BRANCH, static_cast<unsigned>(BenchDeadmanMs),
			static_cast<unsigned>(status.Initialized), static_cast<unsigned>(status.Enabled));
		return WSH_SHELL_RET_STATE_SUCCESS;
	}

	if (strcmp(pSub, "kick") == 0) {
		if (argc != 2U) {
			PrintUsageBench();
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}
		Port_BenchPwmStatus_t status = {};
		Port_Bench_GetPwmStatus(&status);
		if (!status.Enabled) {
			StopDeadman();
			WSH_SHELL_PRINT("bench kick: ok=1 deadman=0\r\n");
			return WSH_SHELL_RET_STATE_SUCCESS;
		}
		if (!ArmDeadman()) {
			WSH_SHELL_PRINT("bench kick: ok=0 deadman=0\r\n");
			return WSH_SHELL_RET_STATE_ERROR;
		}
		WSH_SHELL_PRINT("bench kick: ok=1 deadman=1\r\n");
		return WSH_SHELL_RET_STATE_SUCCESS;
	}

	if (strcmp(pSub, "fault") == 0) {
		if (argc != 2U) {
			PrintUsageBench();
			return WSH_SHELL_RET_STATE_ERR_PARAM;
		}
		StopDeadman();
		Port_Bench_ForceSafeOff();
		(void)app::control::RequestControlExternalFault();
		WSH_SHELL_PRINT("bench fault: ok=1\r\n");
		return WSH_SHELL_RET_STATE_SUCCESS;
	}

	PrintUsageBench();
	return WSH_SHELL_RET_STATE_ERR_PARAM;
}

WSH_SHELL_RET_STATE_t ShellCmdPwm(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
								  const WshShell_Char_t* pArgv[], void* pShellCtx) {
	DISCARD_UNUSED(pcCmd);
	DISCARD_UNUSED(pShellCtx);
	if ((argc > 0U) && !pArgv) {
		return WSH_SHELL_RET_STATE_ERR_PARAM;
	}
	return CmdPwm(argc, pArgv);
}

WSH_SHELL_RET_STATE_t ShellCmdBench(const WshShellCmd_t* pcCmd, WshShell_Size_t argc,
									const WshShell_Char_t* pArgv[], void* pShellCtx) {
	DISCARD_UNUSED(pcCmd);
	DISCARD_UNUSED(pShellCtx);
	if ((argc > 0U) && !pArgv) {
		return WSH_SHELL_RET_STATE_ERR_PARAM;
	}
	return CmdBench(argc, pArgv);
}

enum PwmOptId {
	PwmOptDef,
	PwmOptHelp,
	PwmOptEnd,
	PwmOptCount,
};

enum BenchOptId {
	BenchOptDef,
	BenchOptHelp,
	BenchOptEnd,
	BenchOptCount,
};

const WshShellOption_t PwmOptions[PwmOptCount] = {
	{PwmOptDef, WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_ANY, "Bench PWM control")},
	{PwmOptHelp, WSH_SHELL_OPT_HELP()},
	{PwmOptEnd, WSH_SHELL_OPT_END()},
};

const WshShellOption_t BenchOptions[BenchOptCount] = {
	{BenchOptDef, WSH_SHELL_OPT_NO(WSH_SHELL_OPT_ACCESS_ANY, "Bench service")},
	{BenchOptHelp, WSH_SHELL_OPT_HELP()},
	{BenchOptEnd, WSH_SHELL_OPT_END()},
};

}  // namespace

extern "C" {

extern const WshShellCmd_t Shell_PwmCmd = {
	.Name	 = "pwm",
	.Descr	 = "Bench PWM control (status/freq/duty/enable/disable/safe)",
	.Groups	 = WSH_SHELL_CMD_GROUP_SERVICE,
	.Options = PwmOptions,
	.OptNum	 = PwmOptCount,
	.Handler = ShellCmdPwm,
};

extern const WshShellCmd_t Shell_BenchCmd = {
	.Name	 = "bench",
	.Descr	 = "Bench service (info/kick/fault)",
	.Groups	 = WSH_SHELL_CMD_GROUP_SERVICE,
	.Options = BenchOptions,
	.OptNum	 = BenchOptCount,
	.Handler = ShellCmdBench,
};

}  // extern "C"

#endif /* BENCH_TEST_ENABLE */
