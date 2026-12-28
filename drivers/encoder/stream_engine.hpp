#ifndef __DRIVERS_ENCODER_STREAM_ENGINE_HPP
#define __DRIVERS_ENCODER_STREAM_ENGINE_HPP

#include "def_types.h"

namespace drivers::encoder {

struct StreamRequest {
	const u8* txData = nullptr;
	u16 txLen		 = 0;
	u8* rxData		 = nullptr;
	u16 rxLen		 = 0;
};

struct RawAngleSample {
	u16 rawCount = 0;
	u8 status	 = 0;
	bool valid	 = false;
};

/*
 * Asynchronous periodic sample acquisition.
 *
 * Transport and timer are board-owned. The board provides Start/Abort
 * callbacks (function pointers, no virtual dispatch) while the chip driver
 * provides a compile-time Codec:
 *
 *   Codec::TxSize, Codec::RxSize
 *   Codec::PrepareRequest(txBuf, rxBuf, request)
 *   Codec::Decode(rxBuf, len, sample)
 *
 * OnTick() is called from the sampling timer ISR, OnComplete() from the
 * transport completion ISR. No heap and no RTOS calls are made here.
 */
template <typename Codec> class StreamEngine {
  public:
	using StartFn	= bool (*)(void* pCtx, const StreamRequest& request,
							   void (*pDone)(void* pDoneCtx, RET_STATE_t rs), void* pDoneCtx);
	using AbortFn	= void (*)(void* pCtx);
	using PublishFn = void (*)(void* pCtx, const RawAngleSample& sample, u32 timestamp);
	using OverrunFn = void (*)(void* pCtx);
	using ErrorFn	= void (*)(void* pCtx, RET_STATE_t rs);

	constexpr StreamEngine() = default;

	void Init(StartFn startFn, AbortFn abortFn, void* pTransportCtx, PublishFn publishFn,
			  OverrunFn overrunFn, ErrorFn errorFn, void* pSinkCtx) {
		startFn_	   = startFn;
		abortFn_	   = abortFn;
		pTransportCtx_ = pTransportCtx;
		publishFn_	   = publishFn;
		overrunFn_	   = overrunFn;
		errorFn_	   = errorFn;
		pSinkCtx_	   = pSinkCtx;
		busy_		   = false;
		missedTicks_   = 0U;
		initialized_   = true;
	}

	void OnTick(u32 timestamp) {
		if (!initialized_) {
			return;
		}

		if (busy_) {
			if (overrunFn_) {
				overrunFn_(pSinkCtx_);
			}
			missedTicks_++;
			if (missedTicks_ > MaxMissedTicks) {
				if (abortFn_) {
					abortFn_(pTransportCtx_);
				}
				busy_		 = false;
				missedTicks_ = 0U;
				NotifyError(RET_STATE_ERR_TIMEOUT);
			}
			return;
		}

		StreamRequest request{};
		if (!Codec::PrepareRequest(txBuf_, rxBuf_, request)) {
			NotifyError(RET_STATE_ERR_PARAM);
			return;
		}

		pendingTimestamp_ = timestamp;
		missedTicks_	  = 0U;
		busy_			  = true;

		const bool started = startFn_ && startFn_(pTransportCtx_, request, &DoneThunk, this);
		if (!started) {
			busy_ = false;
			NotifyError(RET_STATE_ERR_BUSY);
		}
	}

	void OnComplete(RET_STATE_t rs) {
		if (!busy_) {
			return;
		}

		busy_		 = false;
		missedTicks_ = 0U;

		if (rs != RET_STATE_SUCCESS) {
			NotifyError(rs);
			return;
		}

		RawAngleSample sample{};
		if (!Codec::Decode(rxBuf_, Codec::RxSize, sample)) {
			NotifyError(RET_STATE_ERR_CRC);
			return;
		}

		if (publishFn_) {
			publishFn_(pSinkCtx_, sample, pendingTimestamp_);
		}
	}

	bool IsBusy() const {
		return busy_;
	}

	void Reset() {
		initialized_ = false;
		busy_		 = false;
		missedTicks_ = 0U;
	}

  private:
	static constexpr u32 MaxMissedTicks = 2U;

	static void DoneThunk(void* pCtx, RET_STATE_t rs) {
		static_cast<StreamEngine*>(pCtx)->OnComplete(rs);
	}

	void NotifyError(RET_STATE_t rs) {
		if (errorFn_) {
			errorFn_(pSinkCtx_, rs);
		}
	}

	StartFn startFn_		 = nullptr;
	AbortFn abortFn_		 = nullptr;
	void* pTransportCtx_	 = nullptr;
	PublishFn publishFn_	 = nullptr;
	OverrunFn overrunFn_	 = nullptr;
	ErrorFn errorFn_		 = nullptr;
	void* pSinkCtx_			 = nullptr;
	bool initialized_		 = false;
	bool busy_				 = false;
	u32 missedTicks_		 = 0U;
	u32 pendingTimestamp_	 = 0U;
	u8 txBuf_[Codec::TxSize] = {};
	u8 rxBuf_[Codec::RxSize] = {};
};

}  // namespace drivers::encoder

#endif /* __DRIVERS_ENCODER_STREAM_ENGINE_HPP */
