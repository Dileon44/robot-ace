#ifndef __AS5600_FAST_HPP
#define __AS5600_FAST_HPP

#include "as5600_reg_map.h"
#include "stream_engine.hpp"

namespace drivers::as5600 {

/*
 * Fast AS5600 codec: one burst read starting at STATUS gives STATUS,
 * RAW_ANGLE_H and RAW_ANGLE_L in a single I2C transaction.
 */
struct FastCodec {
	static constexpr u16 TxSize = 1U;
	static constexpr u16 RxSize = 3U;

	static bool PrepareRequest(u8* pTxBuf, u8* pRxBuf, drivers::encoder::StreamRequest& out) {
		if (!pTxBuf || !pRxBuf) {
			return false;
		}
		pTxBuf[0]  = AS5600_REG_STATUS;
		out.txData = pTxBuf;
		out.txLen  = TxSize;
		out.rxData = pRxBuf;
		out.rxLen  = RxSize;
		return true;
	}

	static bool Decode(const u8* pRxBuf, u16 len, drivers::encoder::RawAngleSample& out) {
		if (!pRxBuf || (len < RxSize)) {
			return false;
		}
		out.status	 = pRxBuf[0];
		out.rawCount = static_cast<u16>((static_cast<u16>(pRxBuf[1] & 0x0FU) << 8U) | pRxBuf[2]);
		out.valid	 = (out.status & AS5600_STATUS_MD_BIT) != 0U;
		return true;
	}
};

}  // namespace drivers::as5600

#endif /* __AS5600_FAST_HPP */
