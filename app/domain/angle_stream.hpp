#ifndef __APP_DOMAIN_ANGLE_STREAM_HPP
#define __APP_DOMAIN_ANGLE_STREAM_HPP

#include "def_types.h"
#include "domain/motor_io.hpp"

namespace app::domain {

/*
 * Timestamped angle frame produced by the board streaming acquisition path.
 * timestamp is captured at the sampling trigger in board timebase units;
 * sequence identifies the frame and makes dropped samples observable.
 */
struct AngleFrame {
	NormalizedAngle angle{};
	u16 rawCount  = 0;
	u32 timestamp = 0;
	u32 sequence  = 0;
	u8 status	  = 0;
	bool valid	  = false;

	[[nodiscard]] float Radians() const {
		return angle.Radians();
	}

	[[nodiscard]] float Degrees() const {
		return angle.Degrees();
	}
};

struct AngleStreamStats {
	u32 published	  = 0;
	u32 overruns	  = 0;
	u32 errors		  = 0;
	u32 lastSequence  = 0;
	u32 lastTimestamp = 0;
	u8 lastStatus	  = 0;
	bool enabled	  = false;
	u32 sampleRateHz  = 0;
};

/*
 * Single-writer / multi-reader snapshot of the latest angle frame.
 * The writer is the board acquisition ISR; readers are the CONTROL task and,
 * later, the fast FOC loop. GetLatest is inlined and does not use locks,
 * virtual calls or heap, so it is safe on the fast path.
 */
class AngleStreamBuffer {
  public:
	void Publish(const AngleFrame& frame) {
		const u32 next = (active_ + 1U) & 1U;
		slots_[next]   = frame;

		const u32 seq		  = published_ + 1U;
		slots_[next].sequence = seq;

		CompilerBarrier();
		active_ = next;

		published_	   = seq;
		lastSequence_  = seq;
		lastTimestamp_ = frame.timestamp;
		lastStatus_	   = frame.status;
	}

	bool GetLatest(AngleFrame& out) const {
		const u32 index = active_;
		out				= slots_[index];
		return out.valid;
	}

	void GetStats(AngleStreamStats& out) const {
		out.published	  = published_;
		out.overruns	  = overruns_;
		out.errors		  = errors_;
		out.lastSequence  = lastSequence_;
		out.lastTimestamp = lastTimestamp_;
		out.lastStatus	  = lastStatus_;
		out.enabled		  = enabled_;
		out.sampleRateHz  = sampleRateHz_;
	}

	void NoteOverrun() {
		overruns_ = overruns_ + 1U;
	}

	void NoteError() {
		errors_ = errors_ + 1U;
	}

	void SetStreamState(bool enabled, u32 sampleRateHz) {
		enabled_	  = enabled;
		sampleRateHz_ = sampleRateHz;
	}

	u32 PublishedCount() const {
		return published_;
	}

  private:
	static void CompilerBarrier() {
		__asm__ volatile("" ::: "memory");
	}

	AngleFrame slots_[2]{};
	volatile u32 active_ = 0U;

	volatile u32 published_ = 0U;
	volatile u32 overruns_	= 0U;
	volatile u32 errors_	= 0U;

	volatile u32 lastSequence_	= 0U;
	volatile u32 lastTimestamp_ = 0U;
	volatile u8 lastStatus_		= 0U;

	volatile bool enabled_	   = false;
	volatile u32 sampleRateHz_ = 0U;
};

}  // namespace app::domain

#endif /* __APP_DOMAIN_ANGLE_STREAM_HPP */
