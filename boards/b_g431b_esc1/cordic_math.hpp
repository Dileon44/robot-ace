#ifndef __BOARD_CORDIC_MATH_HPP
#define __BOARD_CORDIC_MATH_HPP

#include "domain/motor_io.hpp"
#include "math/trig.hpp"
#include "def_types.h"

namespace boards::b_g431b_esc1 {

/*
 * Hardware math backend using the STM32G4 CORDIC coprocessor.
 * Implements the app::math::TrigBackend contract without virtual dispatch.
 * NormalizedAngle maps directly to the CORDIC Q1.31 angle/pi input.
 */
class CordicMath {
  public:
	static RET_STATE_t Init();

	static app::math::SinCos SinCos(app::domain::NormalizedAngle angle);
	static app::math::SinCos SinCos(float radians);
	static app::math::Polar  Atan2Modulus(float y, float x);
	static float             Atan2(float y, float x);
};

static_assert(app::math::TrigBackend<CordicMath>);

}  // namespace boards::b_g431b_esc1

#endif /* __BOARD_CORDIC_MATH_HPP */
