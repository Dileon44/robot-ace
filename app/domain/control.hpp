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
	INIT = 0,
	SELF_TEST,
	WAIT_POWER,
	CALIBRATING,
	READY,
	ARMED,
	STOPPING,
	FAULT,
};

enum class ControlFault : u8 {
	NONE = 0,
	SOURCE_LOST,
	SENSOR_INVALID,
	SUPPLY_INVALID,
	CALIBRATION_FAILED,
	OVER_CURRENT,
	OVER_VOLTAGE,
	UNDER_VOLTAGE,
	OVER_TEMPERATURE,
	EXTERNAL_FAULT,
};

struct ControlCommand {
	float target = 0.0f;  // normalized 0.0..1.0
	bool valid	 = false;
	bool neutral = true;
};

// Initial compile-time motor profile; later stages extend it with calibrated
// values and persistence.
struct MotorProfile {
	u8 polePairs				 = 1U;
	bool directionReversed		 = false;
	u32 maxElectricalFrequencyHz = 20U;
	float maxModulation			 = 0.1f;
	float maxPhaseCurrent_A		 = 1.0f;
	float overcurrentTrip_A		 = 10.0f;
};

inline constexpr MotorProfile DefaultMotorProfile{};

struct ControlStatus {
	ControlState state			  = ControlState::INIT;
	ControlSourceId activeSource  = ControlSourceId::NONE;
	ControlSourceId pendingSource = ControlSourceId::NONE;
	ControlFault fault			  = ControlFault::NONE;
	bool inputLocked			  = false;
	bool sourceValid			  = false;
	bool neutral				  = true;
	bool neutralHeld			  = false;
	bool armReady				  = false;
	bool hasPendingSource		  = false;
	bool calibrated				  = false;
	bool supplyValid			  = false;
	bool supplyStable			  = false;
	float busVoltage_V			  = 0.0f;
	float temperature_C			  = 0.0f;
	float target				  = 0.0f;
	float appliedTarget			  = 0.0f;
	MotorProfile profile{};
};

// Safety and timing policy of the control supervisor.
inline constexpr float ControlNeutralThreshold = 0.02f;
inline constexpr u32 ControlSafeStartHoldMs	   = 500U;
inline constexpr u32 ControlSourceTimeoutMs	   = 500U;
inline constexpr u32 ControlRampTimeMs		   = 200U;

inline constexpr float ControlMinBusVoltage_V  = 8.0f;
inline constexpr float ControlMaxBusVoltage_V  = 30.0f;
inline constexpr float ControlMinOvercurrent_A = 0.1f;
inline constexpr float ControlMaxOvercurrent_A = 30.0f;
inline constexpr float ControlMinTemperature_C = -40.0f;
inline constexpr float ControlMaxTemperature_C = 125.0f;
inline constexpr u32 ControlSupplyStableMs	   = 100U;

}  // namespace app::domain

#endif /* __APP_DOMAIN_CONTROL_HPP */
