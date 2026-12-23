#ifndef __MOTOR_IO_HPP
#define __MOTOR_IO_HPP

#include "def_types.h"

/*
 * Board-independent physical I/O contracts for motor control.
 * All quantities are in SI units; conversion from ADC counts/raw angles is
 * owned by the board package.
 */

namespace app::domain {

struct PhaseCurrents {
	float phaseU_A = 0.0f;
	float phaseV_A = 0.0f;
	float phaseW_A = 0.0f;
};

struct AngleSample {
	float radians = 0.0f;
	bool  valid   = false;
};

struct PhaseVoltages {
	float phaseU_V = 0.0f;
	float phaseV_V = 0.0f;
	float phaseW_V = 0.0f;
};

struct BoardCapabilities {
	bool hasAngleSensor     = false;
	bool hasPhaseCurrentSense = false;
};

}  // namespace app::domain

#endif /* __MOTOR_IO_HPP */
