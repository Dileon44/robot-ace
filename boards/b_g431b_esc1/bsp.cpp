#include "bsp.hpp"
#include "log.h"
#include "module.hpp"

#if BSP_CFG_USE_ENCODER
#include "as5600.hpp"
#include "as5600_bus.hpp"
#endif /* BSP_CFG_USE_ENCODER */

namespace boards::b_g431b_esc1 {

namespace {

/* ============================================================================
 * Hardware selection point.
 *
 * One row per BSP module: which driver and which transport. Array order is init
 * order. Adding a module means adding a row and an include — InitModules() below
 * never changes.
 *
 * Fields are typed as IModule* / IModuleBus*, so plugging in a class that does
 * not implement the full contract is a compile error rather than a half-filled
 * vtable struct discovered at runtime.
 *
 * const: the table lives in .rodata (Flash), not in RAM.
 * ============================================================================ */
#if BSP_CFG_USE_ENCODER
constinit drivers::as5600::As5600 As5600Dev{As5600BusDev};
#endif /* BSP_CFG_USE_ENCODER */

constinit const drivers::ModuleEntry Bsp_Modules[] = {
#if BSP_CFG_USE_ENCODER
	{
		.module = &As5600Dev,
		.bus	= &As5600BusDev,
	},
#endif /* BSP_CFG_USE_ENCODER */
};

}  // namespace

RET_STATE_t InitModules() {
	LOG_RAW_NL("\r\nBSP attaching:");

	RET_STATE_t rs = RET_STATE_SUCCESS;

	for (const drivers::ModuleEntry& entry : Bsp_Modules) {
		// Keep going after a failure: every module must reach a defined state so
		// the board is never left half-initialized.
		if (drivers::AttachModule(entry) != RET_STATE_SUCCESS) {
			rs = RET_STATE_ERROR;
		}
	}

	return rs;
}

RET_STATE_t DeInitModules() {
	RET_STATE_t rs = RET_STATE_SUCCESS;

	for (const drivers::ModuleEntry& entry : Bsp_Modules) {
		if (drivers::DetachModule(entry) != RET_STATE_SUCCESS) {
			rs = RET_STATE_ERROR;
		}
	}

	return rs;
}

}  // namespace boards::b_g431b_esc1
