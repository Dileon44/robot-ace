#ifndef __BOARD_ANALOG_CONFIG_HPP
#define __BOARD_ANALOG_CONFIG_HPP

#include "def_types.h"

namespace boards::b_g431b_esc1::variant {

/* --------------------------------------------------------------------------
 * B-G431B-ESC1 r0c0 current measurement chain
 *
 * Schematic: MB1419, sheets "SHUNT RESISTOR" and "SHUNT SENSING CIRCUIT".
 * Full derivation: doc/software/math/opamp_calc.md.
 *
 * One phase is measured on a low-side shunt. The shunt voltage is scaled by
 * an external resistor network before the STM32G4 internal OPAMP:
 *
 *   Vshunt+ -- R67(1.5k) --+-- VINP0
 *                          |
 *                +3.3V -- R64(22k) --+-- GND
 *                                    |
 *                                  R80(2.2k)
 *
 *   Vshunt- (GND) --------------------- VINM0
 *
 * The OPAMP works as a PGA with gain 16:
 *   Vout = Voffset + (PGA gain) * VINP0.
 *
 * The resistor network attenuates the shunt voltage by Rth / (R67 + Rth),
 * where Rth = R64 || R80. Therefore the total voltage gain is:
 *   G_total = PGA_gain * Rth / (R67 + Rth) = 16 * (4/7) = 64/7.
 * -------------------------------------------------------------------------- */

inline constexpr float AdcReferenceVoltage_V = 3.3f;
inline constexpr float AdcFullScale			 = 4096.0f;
inline constexpr float ShuntResistance_Ohm	 = 0.003f;

// Internal OPAMP PGA setting: LL_OPAMP_PGA_GAIN_16_OR_MINUS_15 in opamp.c.
inline constexpr float OpampPgaGain = 16.0f;

// External bias/attenuation network around each OPAMP input.
inline constexpr float BiasDividerRTop_Ohm		 = 22000.0f;  // R64: +3.3V -> VINP node
inline constexpr float BiasDividerRBottom_Ohm	 = 2200.0f;	  // R80: VINP node -> GND
inline constexpr float InputSeriesResistance_Ohm = 1500.0f;	  // R67: Vshunt+ -> VINP node

inline constexpr float BiasTheveninResistance_Ohm =
	(BiasDividerRTop_Ohm * BiasDividerRBottom_Ohm) / (BiasDividerRTop_Ohm + BiasDividerRBottom_Ohm);

inline constexpr float ShuntToOpampInputRatio =
	BiasTheveninResistance_Ohm / (InputSeriesResistance_Ohm + BiasTheveninResistance_Ohm);

// Vout change per volt across the shunt: (64/7) V/V.
inline constexpr float CurrentSenseVoltageGain = OpampPgaGain * ShuntToOpampInputRatio;

// Zero-offset calibration and plausibility limits, in ADC counts.
inline constexpr u32 CalibrationSamples	   = 256U;
inline constexpr u32 CalibrationSpacing_us = 10U;
inline constexpr u32 SampleTimeout_us	   = 1000U;
inline constexpr float ZeroMinCount		   = 2200.0f;
inline constexpr float ZeroMaxCount		   = 2900.0f;
inline constexpr float ZeroSpreadMax	   = 200.0f;
inline constexpr float NoiseMaxCounts	   = 5.0f;

// Fast overcurrent trip threshold. This is intentionally low for first
// instrumented motor bring-up; it is configurable from the control API.
inline constexpr float OvercurrentTrip_A = 2.0f;

}  // namespace boards::b_g431b_esc1::variant

#endif /* __BOARD_ANALOG_CONFIG_HPP */
