#ifndef __APP_MATH_TRIG_HPP
#define __APP_MATH_TRIG_HPP

#include "domain/motor_io.hpp"

#include <cmath>
#include <concepts>
#include <type_traits>

namespace app::math {

struct SinCos {
	float sine   = 0.0f;
	float cosine = 0.0f;
};

struct Polar {
	float angle_rad  = 0.0f;
	float magnitude  = 0.0f;
};

/*
 * Software floating-point backend. Used on the host and as the reference
 * implementation for hardware math backends.
 */
class FloatMath {
  public:
	static SinCos SinCos(float radians) {
		return {std::sin(radians), std::cos(radians)};
	}

	static app::math::SinCos SinCos(app::domain::NormalizedAngle angle) {
		return app::math::FloatMath::SinCos(angle.Radians());
	}

	static Polar Atan2Modulus(float y, float x) {
		return {std::atan2(y, x), std::sqrt(x * x + y * y)};
	}

	static float Atan2(float y, float x) {
		return std::atan2(y, x);
	}
};

/*
 * Compile-time math provider contract. MotorCore/app algorithms are templated
 * on this interface; the board chooses the concrete backend in the composition
 * root. No virtual calls are needed on the FOC path.
 */
template <class M>
concept TrigBackend = requires(app::domain::NormalizedAngle angle, float radians, float y,
							   float x) {
	{ M::SinCos(angle) } -> std::same_as<SinCos>;
	{ M::SinCos(radians) } -> std::same_as<SinCos>;
	{ M::Atan2Modulus(y, x) } -> std::same_as<Polar>;
	{ M::Atan2(y, x) } -> std::same_as<float>;
};

}  // namespace app::math

#endif /* __APP_MATH_TRIG_HPP */
