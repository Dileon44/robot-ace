#ifndef __BOARD_SLOW_ADC_CONFIG_HPP
#define __BOARD_SLOW_ADC_CONFIG_HPP

#include "def_types.h"

namespace boards::b_g431b_esc1::variant {

// Regular ADC scan frequency for VBUS, temperature and potentiometer.
inline constexpr u32 SlowAdcFrequencyHz = 1000U;

// Potentiometer wiper is ratiometric to 3.3 V; 12-bit ADC code 4095 is 1.0.
inline constexpr float PotFullScaleCount = 4095.0f;

// VBUS_SENS: R68 169k from VBUS to ADC, R76 18k from ADC to GND.
inline constexpr float VbusDividerRTop_Ohm	  = 169000.0f;
inline constexpr float VbusDividerRBottom_Ohm = 18000.0f;

// Temperature feedback: +3.3V -> 10k NTC -> ADC -> 4.7k -> GND.
inline constexpr float NtcNominalResistance_Ohm = 10000.0f;
inline constexpr float NtcSeriesResistance_Ohm	= 4700.0f;
inline constexpr float NtcNominalTemperature_K	= 298.15f;
inline constexpr float NtcBeta					= 3380.0f;

}  // namespace boards::b_g431b_esc1::variant

#endif /* __BOARD_SLOW_ADC_CONFIG_HPP */
