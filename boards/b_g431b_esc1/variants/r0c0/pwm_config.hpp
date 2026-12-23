#ifndef __BOARD_PWM_CONFIG_HPP
#define __BOARD_PWM_CONFIG_HPP

#include "def_types.h"

namespace boards::b_g431b_esc1::variant {

// TIM1 center-aligned 3-phase PWM defaults for B-G431B-ESC1 r0c0.
inline constexpr u32 DefaultPwmFrequencyHz = 20000U;
inline constexpr u32 MinPwmFrequencyHz     = 4000U;
inline constexpr u32 MaxPwmFrequencyHz     = 40000U;

// L6387ED gate-drive interlock plus timer deadtime; validated on the board.
inline constexpr u32 PwmDeadTimeNs = 500U;

// VESC default is 0.95; high frequencies get a lower dynamic cap in pwm.c
// to preserve deadtime + shunt-sampling window.
inline constexpr float MaxDutyFraction = 0.95f;

// ADC current-sampling trigger point before the PWM top (low-side zero vector).
inline constexpr u32 PwmSampleOffsetNs = 500U;

// Extra timer ticks kept between low-side turn-on and the ADC trigger.
inline constexpr u32 PwmSampleGuardTicks = 20U;

}  // namespace boards::b_g431b_esc1::variant

#endif /* __BOARD_PWM_CONFIG_HPP */
