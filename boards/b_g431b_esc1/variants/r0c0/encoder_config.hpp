#ifndef __BOARD_ENCODER_CONFIG_HPP
#define __BOARD_ENCODER_CONFIG_HPP

#include "def_types.h"

namespace boards::b_g431b_esc1::variant {

// AS5600 streaming read rate. 2 kHz (500 us) is the default; 3.3 kHz (300 us)
// was verified to work on this sensor and can be selected at runtime for bench checks.
inline constexpr u32 EncoderStreamDefaultRateHz = 2000U;
inline constexpr u32 EncoderStreamMinRateHz		= 100U;
inline constexpr u32 EncoderStreamMaxRateHz		= 5000U;

}  // namespace boards::b_g431b_esc1::variant

#endif /* __BOARD_ENCODER_CONFIG_HPP */
