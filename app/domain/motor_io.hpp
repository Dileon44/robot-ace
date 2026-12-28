#ifndef __MOTOR_IO_HPP
#define __MOTOR_IO_HPP

#include "def_types.h"

/*
 * Board-independent physical I/O contracts for motor control.
 * All quantities are in SI units; conversion from ADC counts/raw angles is
 * owned by the board package.
 */

namespace app::domain {

inline constexpr float Pi				= 3.14159265358979323846f;
inline constexpr float DegreesPerRadian = 180.0f / Pi;
inline constexpr float RadiansPerDegree = Pi / 180.0f;

struct PhaseCurrents {
	float phaseU_A = 0.0f;
	float phaseV_A = 0.0f;
	float phaseW_A = 0.0f;
};

inline constexpr float RadiansPerQ31 = Pi / 2147483648.0f;
inline constexpr float DegreesPerQ31 = 180.0f / 2147483648.0f;

/*
 * Normalized angle: signed Q1.31 value of angle/pi in [-1, 1), i.e. [-pi, pi).
 * A full 2*pi turn wraps modulo 2^32, so addition/multiplication by pole pairs
 * naturally performs angle wrapping.
 */
struct NormalizedAngle {
	s32 q31 = 0;

	static constexpr NormalizedAngle FromQ31(s32 value) {
		return {value};
	}

	[[nodiscard]] constexpr float Radians() const {
		return static_cast<float>(q31) * RadiansPerQ31;
	}

	[[nodiscard]] constexpr float Degrees() const {
		return static_cast<float>(q31) * DegreesPerQ31;
	}
};

struct AngleSample {
	NormalizedAngle angle{};
	u16 rawCount = 0;
	bool valid	 = false;

	[[nodiscard]] float Radians() const {
		return angle.Radians();
	}

	[[nodiscard]] float Degrees() const {
		return angle.Degrees();
	}
};

// Normalized throttle position 0.0..1.0; rawCount is kept for bench diagnostics.
struct ThrottleSample {
	float position = 0.0f;
	u16 rawCount   = 0;
	bool valid	   = false;
};

struct CurrentSenseInfo {
	bool initialized	  = false;
	bool calibrated		  = false;
	u16 rawCount[3]		  = {};
	float offsetCounts[3] = {};
	float stdDevCounts[3] = {};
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
	float busVoltage_V	= 0.0f;
	float temperature_C = 0.0f;
	bool valid			= false;
};

struct BoardCapabilities {
	bool hasAngleSensor		  = false;
	bool hasPhaseCurrentSense = false;
};

}  // namespace app::domain

#endif /* __MOTOR_IO_HPP */
