#ifndef __MOTOR_IO_HPP
#define __MOTOR_IO_HPP

#include "def_types.h"

/*
 * Board-independent physical I/O contracts for motor control.
 * All quantities are in SI units; conversion from ADC counts/raw angles is
 * owned by the board package.
 */

namespace app::domain {

inline constexpr float Pi                = 3.14159265358979323846f;
inline constexpr float DegreesPerRadian = 180.0f / Pi;
inline constexpr float RadiansPerDegree = Pi / 180.0f;

struct PhaseCurrents {
	float phaseU_A = 0.0f;
	float phaseV_A = 0.0f;
	float phaseW_A = 0.0f;
};

struct AngleSample {
	float radians = 0.0f;
	bool  valid   = false;

	// Derived view for diagnostics/UI; the canonical value is in radians (SI).
	[[nodiscard]] constexpr float Degrees() const {
		return radians * DegreesPerRadian;
	}
};

struct PhaseVoltages {
	float phaseU_V = 0.0f;
	float phaseV_V = 0.0f;
	float phaseW_V = 0.0f;
};

// Normalized high-side switch duty for each half-bridge: 0.0..1.0.
struct PhaseDuties {
	float phaseU = 0.0f;
	float phaseV = 0.0f;
	float phaseW = 0.0f;
};

struct BoardAnalogSample {
	float busVoltage_V  = 0.0f;
	float temperature_C = 0.0f;
	bool  valid         = false;
};

struct BoardCapabilities {
	bool hasAngleSensor     = false;
	bool hasPhaseCurrentSense = false;
};

}  // namespace app::domain

#endif /* __MOTOR_IO_HPP */
