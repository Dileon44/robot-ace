#include "analog_inputs.hpp"
#include "adc.h"
#include "analog_config.hpp"
#include "slow_adc_config.hpp"

#include <cmath>

namespace boards::b_g431b_esc1 {

namespace {

constexpr float KelvinOffset = 273.15f;

constexpr float VbusRatio = (variant::VbusDividerRTop_Ohm + variant::VbusDividerRBottom_Ohm) /
							variant::VbusDividerRBottom_Ohm;

}  // namespace

RET_STATE_t AnalogInputs::Init() {
	return ADC_Slow_Init(variant::SlowAdcFrequencyHz) ? RET_STATE_SUCCESS : RET_STATE_ERROR;
}

RET_STATE_t AnalogInputs::Read(app::domain::BoardAnalogSample& out) {
	out = {};

	u16 raw_vbus = 0U;
	u16 raw_temp = 0U;
	u16 raw_pot	 = 0U;
	if (!ADC_Slow_GetRaw(&raw_vbus, &raw_temp, &raw_pot)) {
		return RET_STATE_ERROR;
	}
	DISCARD_UNUSED(raw_pot);

	const float vbus_pin =
		static_cast<float>(raw_vbus) * variant::AdcReferenceVoltage_V / variant::AdcFullScale;
	out.busVoltage_V = vbus_pin * VbusRatio;

	if (raw_temp == 0U) {
		return RET_STATE_ERR_PARAM;
	}

	// +3.3V -> NTC -> ADC node -> series resistor -> GND.
	const float r_ntc = variant::NtcSeriesResistance_Ohm *
						static_cast<float>(variant::AdcFullScale - raw_temp) /
						static_cast<float>(raw_temp);
	if (!(r_ntc > 0.0f)) {
		return RET_STATE_ERR_PARAM;
	}

	const float inv_temperature_k =
		(1.0f / variant::NtcNominalTemperature_K) +
		(std::log(r_ntc / variant::NtcNominalResistance_Ohm) / variant::NtcBeta);
	if (!(inv_temperature_k > 0.0f)) {
		return RET_STATE_ERR_PARAM;
	}

	out.temperature_C = (1.0f / inv_temperature_k) - KelvinOffset;
	out.valid		  = true;
	return RET_STATE_SUCCESS;
}

constinit AnalogInputs AnalogInputsDev{};

}  // namespace boards::b_g431b_esc1
