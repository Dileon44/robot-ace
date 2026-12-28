#ifndef __APP_CONTROL_SOURCE_HPP
#define __APP_CONTROL_SOURCE_HPP

#include "domain/control.hpp"

namespace app::control {

/*
 * Control source produces a normalized command and never touches the power
 * stage. The active source is polled by the CONTROL task once per period.
 */
class IControlSource {
  public:
	virtual app::domain::ControlSourceId Id() const				   = 0;
	virtual bool IsAvailable() const							   = 0;
	virtual void OnActivate()									   = 0;
	virtual void OnDeactivate()									   = 0;
	virtual void Poll(u32 nowMs, app::domain::ControlCommand& out) = 0;

  protected:
	~IControlSource() = default;
};

}  // namespace app::control

#endif /* __APP_CONTROL_SOURCE_HPP */
