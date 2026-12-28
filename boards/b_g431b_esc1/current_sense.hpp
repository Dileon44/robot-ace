#ifndef __BOARD_CURRENT_SENSE_HPP
#define __BOARD_CURRENT_SENSE_HPP

#include "analog_config.hpp"
#include "ports/current_sense.hpp"

namespace boards::b_g431b_esc1 {

class CurrentSense final : public app::ports::ICurrentSense {
  public:
	struct CalibrationInfo {
		float offsetCounts[3] = {};
		float stdDevCounts[3] = {};
	};

	constexpr CurrentSense() = default;

	RET_STATE_t Init() override;
	RET_STATE_t Calibrate() override;
	RET_STATE_t Sample(app::domain::PhaseCurrents& out) override;
	void GetInfo(app::domain::CurrentSenseInfo& out) const override;
	void ClearFault() override;
	void SetOvercurrentTrip(float current_A) override;

	bool IsCalibrated() const {
		return calibrated_;
	}
	bool IsOvercurrentTripped() const {
		return overcurrentTrip_;
	}
	const CalibrationInfo& GetCalibrationInfo() const {
		return calibration_;
	}
	u16 GetRawCount(u32 phase) const;

  private:
	static void ConversionCallback(const u16* pRaw, u16 len);
	void OnConversion(const u16* pRaw, u16 len);
	bool SampleRaw();
	bool WaitForSample();
	static void DelayUs(u32 us);

	static CurrentSense* active_;

	volatile u16 raw_[3]			  = {};
	volatile u32 sampleCount_		  = 0U;
	volatile bool overcurrentTrip_	  = false;
	volatile u8 overcurrentPhase_	  = 0U;
	volatile float overcurrentTrip_A_ = variant::OvercurrentTrip_A;
	CalibrationInfo calibration_	  = {};
	bool calibrated_				  = false;
	bool initialized_				  = false;
};

extern CurrentSense CurrentSenseDev;

}  // namespace boards::b_g431b_esc1

#endif /* __BOARD_CURRENT_SENSE_HPP */
