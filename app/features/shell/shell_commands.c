#include "shell_commands.h"

extern const WshShellCmd_t Shell_ResetCmd;
extern const WshShellCmd_t Shell_DebugLogCmd;
#if BENCH_TEST_ENABLE
extern const WshShellCmd_t Shell_PwmCmd;
extern const WshShellCmd_t Shell_BenchCmd;
extern const WshShellCmd_t Shell_SensorCmd;
extern const WshShellCmd_t Shell_CtrlCmd;
#endif /* BENCH_TEST_ENABLE */

static const WshShellCmd_t* Shell_CmdTable[] = {
	&Shell_ResetCmd,
	&Shell_DebugLogCmd,
#if BENCH_TEST_ENABLE
	&Shell_PwmCmd,
	&Shell_BenchCmd,
	&Shell_SensorCmd,
	&Shell_CtrlCmd,
#endif /* BENCH_TEST_ENABLE */
};

bool Shell_Commands_Init(WshShell_t* pShell) {
	return WshShellRetState_TranslateToProject(
		WshShellCmd_Attach(&(pShell->Commands), Shell_CmdTable, NUM_ELEMENTS(Shell_CmdTable)));
}
