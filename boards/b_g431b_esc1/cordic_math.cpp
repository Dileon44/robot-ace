#include "cordic_math.hpp"
#include "cordic.h"

#include <cmath>
#include <limits>

namespace boards::b_g431b_esc1 {

namespace {

constexpr float Q31Scale = 1.0f / 2147483648.0f;

s32 FloatToQ31(float value) {
	if (value >= 1.0f) {
		return std::numeric_limits<s32>::max();
	}
	if (value <= -1.0f) {
		return std::numeric_limits<s32>::min();
	}
	const float scaled = value * 2147483648.0f;
	if (scaled >= 0.0f) {
		return static_cast<s32>(scaled + 0.5f);
	}
	return static_cast<s32>(scaled - 0.5f);
}

float Q31ToFloat(s32 value) {
	return static_cast<float>(value) * Q31Scale;
}

app::domain::NormalizedAngle AngleFromRadians(float radians) {
	constexpr float Pi	  = app::domain::Pi;
	constexpr float TwoPi = 2.0f * Pi;
	float wrapped		  = radians;
	if (wrapped > Pi) {
		wrapped -= TwoPi;
		if (wrapped > Pi) {
			wrapped = std::remainder(wrapped, TwoPi);
		}
	} else if (wrapped < -Pi) {
		wrapped += TwoPi;
		if (wrapped < -Pi) {
			wrapped = std::remainder(wrapped, TwoPi);
		}
	}
	return app::domain::NormalizedAngle::FromQ31(FloatToQ31(wrapped / Pi));
}

}  // namespace

RET_STATE_t CordicMath::Init() {
	Mcu_Cordic_Init();
	return RET_STATE_SUCCESS;
}

app::math::SinCos CordicMath::SinCos(app::domain::NormalizedAngle angle) {
	s32 sin_q31 = 0;
	s32 cos_q31 = 0;
	Mcu_Cordic_SinCosQ31(angle.q31, std::numeric_limits<s32>::max(), &sin_q31, &cos_q31);
	return {Q31ToFloat(sin_q31), Q31ToFloat(cos_q31)};
}

app::math::SinCos CordicMath::SinCos(float radians) {
	return CordicMath::SinCos(AngleFromRadians(radians));
}

app::math::Polar CordicMath::Atan2Modulus(float y, float x) {
	const float ax		= std::fabs(x);
	const float ay		= std::fabs(y);
	const float max_abs = (ax > ay) ? ax : ay;
	if (!(max_abs > 0.0f)) {
		return {0.0f, 0.0f};
	}

	// Keep normalized magnitude <= 0.7071, safely inside the Q1.31 range.
	const float scale	  = max_abs * 2.0f;
	const float inv_scale = 1.0f / scale;
	s32 angle_q31		  = 0;
	s32 modulus_q31		  = 0;
	Mcu_Cordic_Atan2ModulusQ31(FloatToQ31(x * inv_scale), FloatToQ31(y * inv_scale), &angle_q31,
							   &modulus_q31);

	app::math::Polar out;
	out.angle_rad = Q31ToFloat(angle_q31) * app::domain::Pi;
	out.magnitude = Q31ToFloat(modulus_q31) * scale;
	return out;
}

float CordicMath::Atan2(float y, float x) {
	return Atan2Modulus(y, x).angle_rad;
}

}  // namespace boards::b_g431b_esc1
