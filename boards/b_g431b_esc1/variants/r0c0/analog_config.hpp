#ifndef __BOARD_ANALOG_CONFIG_HPP
#define __BOARD_ANALOG_CONFIG_HPP

#include "def_types.h"

namespace boards::b_g431b_esc1::variant {

// B-G431B-ESC1 r0c0 current measurement chain.
inline constexpr float AdcReferenceVoltage_V = 3.3f;
inline constexpr float AdcFullScale          = 4096.0f;
inline constexpr float ShuntResistance_Ohm   = 0.003f;
inline constexpr float AmplifierGain         = 64.0f / 7.0f;

// Zero-offset calibration and plausibility limits, in ADC counts.
inline constexpr u32 CalibrationSamples     = 256U;
inline constexpr u32 CalibrationSpacing_us  = 10U;
inline constexpr u32 SampleTimeout_us       = 1000U;
inline constexpr float ZeroMinCount         = 2200.0f;
inline constexpr float ZeroMaxCount         = 2900.0f;
inline constexpr float ZeroSpreadMax        = 200.0f;
inline constexpr float NoiseMaxCounts       = 5.0f;

}  // namespace boards::b_g431b_esc1::variant

#endif /* __BOARD_ANALOG_CONFIG_HPP */
