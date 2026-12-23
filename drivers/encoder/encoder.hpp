#ifndef __ENCODER_HPP
#define __ENCODER_HPP

#include "module.hpp"
#include "def_types.h"

/* ============================================================================
 * Abstract encoder module
 *
 * Replaces the hand-written vtable structs (EncoderM_Interface_t / EncoderM_t):
 * the compiler now builds the dispatch table, and `override` makes a mismatched
 * signature a compile error instead of a NULL entry found at runtime.
 *
 * Init/DeInit/Name/OnAttached come from IModule, so boards::b_g431b_esc1::InitModules() can bring this
 * module up through the same generic loop as every other one.
 * ============================================================================ */

namespace drivers::encoder {

/* --------------------------------------------------------------------------
 * Transport — how a driver reaches its chip.
 * Implementations live in the board package and call its hardware functions.
 * -------------------------------------------------------------------------- */
class IBus : public drivers::IModuleBus {
  public:
	virtual RET_STATE_t Read(u8 regAddr, u8* pData, u16 len)        = 0;
	virtual RET_STATE_t Write(u8 regAddr, const u8* pData, u16 len) = 0;
	virtual void        SetDirection(bool clockwise)                = 0;
	virtual void        DelayMs(u32 ms)                             = 0;
	virtual u8          Address() const                             = 0;

  protected:
	~IBus() = default;
};

/* --------------------------------------------------------------------------
 * Chip driver — implemented in <chip>/<chip>.cpp
 * -------------------------------------------------------------------------- */
class IDriver : public drivers::IModule {
  public:
	virtual u16   GetRawAngle()                = 0;
	virtual u16   GetAngle()                   = 0;
	virtual float GetAngleDeg()                = 0;
	virtual u8    GetStatus()                  = 0;
	virtual bool  IsMagnetDetected()           = 0;
	virtual u8    GetAGC()                     = 0;
	virtual u16   GetMagnitude()               = 0;
	virtual void  SetDirection(bool clockwise) = 0;

  protected:
	~IDriver() = default;
};

/* --------------------------------------------------------------------------
 * Typed access to the attached driver.
 *
 * The slot is filled from the driver's OnAttached(), where the concrete type is
 * still known — that is why no cast or RTTI is needed to get IDriver* back out
 * of the type-erased BSP module table.
 * -------------------------------------------------------------------------- */
void SetDriver(IDriver& driver);  // internal: call only from IDriver::OnAttached()
void ClearDriver();                // internal: call only from IDriver::OnDetached()

bool IsAttached();

// PANIC() and nullptr when nothing is attached — caller must check.
IDriver* GetPtr();

}  // namespace drivers::encoder

#endif /* __ENCODER_HPP */
