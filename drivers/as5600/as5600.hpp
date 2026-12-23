#ifndef __AS5600_HPP
#define __AS5600_HPP

#include "encoder.hpp"

namespace drivers::as5600 {

class As5600 final : public drivers::encoder::IDriver {
public:
	// constexpr and hardware-free: the instance is constant-initialized, so it
	// carries no .init_array entry and nothing runs before Mcu_Init(). All chip
	// access happens in Init(), called from InitModules() out of main().
	constexpr explicit As5600(drivers::encoder::IBus& bus) : bus_(bus) {}

	bool  Init() override;
	bool  DeInit() override;
	void  OnAttached() override;
	void  OnDetached() override;
	u16   GetRawAngle() override;
	u16   GetAngle() override;
	float GetAngleDeg() override;
	u8    GetStatus() override;
	bool  IsMagnetDetected() override;
	u8    GetAGC() override;
	u16   GetMagnitude() override;
	void  SetDirection(bool clockwise) override;

	const char* Name() const override {
		return "as5600";
	}

private:
	// Reads a big-endian 12-bit value from regAddr (high byte first).
	u16 ReadReg12(u8 regAddr);

	drivers::encoder::IBus& bus_;
};


}  // namespace drivers::as5600

#endif /* __AS5600_HPP */
