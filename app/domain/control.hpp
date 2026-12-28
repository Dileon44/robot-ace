#ifndef __APP_DOMAIN_CONTROL_HPP
#define __APP_DOMAIN_CONTROL_HPP

#include "def_types.h"

namespace app::domain {

enum class ControlSourceId : u8 {
	NONE = 0,
	SHELL,
	POT,
	CAN,
};

enum class ControlState : u8 {
	IDLE = 0,
	ARMED,
	STOPPING,
	FAULT,
};

enum class ControlFault : u8 {
	NONE = 0,
	SOURCE_LOST,
};

struct ControlCommand {
	float target = 0.0f;  // normalized 0.0..1.0
	bool valid	 = false;
	bool neutral = true;
};

struct ControlStatus {
	ControlState state			  = ControlState::IDLE;
	ControlSourceId activeSource  = ControlSourceId::NONE;
	ControlSourceId pendingSource = ControlSourceId::NONE;
	ControlFault fault			  = ControlFault::NONE;
	bool inputLocked			  = false;
	bool sourceValid			  = false;
	bool neutral				  = true;
	bool neutralHeld			  = false;
	bool armReady				  = false;
	bool hasPendingSource		  = false;
	float target				  = 0.0f;
	float appliedTarget			  = 0.0f;
};

// Safety and timing policy of the control supervisor.
inline constexpr float ControlNeutralThreshold = 0.02f;
inline constexpr u32 ControlSafeStartHoldMs	   = 500U;
inline constexpr u32 ControlSourceTimeoutMs	   = 500U;
inline constexpr u32 ControlRampTimeMs		   = 200U;

}  // namespace app::domain

#endif /* __APP_DOMAIN_CONTROL_HPP */
