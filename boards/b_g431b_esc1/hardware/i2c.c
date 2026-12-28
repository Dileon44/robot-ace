#include "i2c.h"
#include "sys.h"

#define I2C_F_SCL_STANDARD	100000
#define I2C_F_SCL_FAST		400000
#define I2C_F_SCL_FAST_PLUS 1000000

#define I2C_TIMING_SCLL_AND_SCLH_SUM_MAX 512
#define I2C_TIMING_SCLDEL_MAX			 0xF
#define I2C_TRANSFER_SIZE_MAX			 255u

// STM32H7 analog filter is enabled by default (CR1.ANFOFF=0).
// t_SYNC1 + t_SYNC2 ≈ 4*tI2CCLK + 2*tAF; using tAF_min guarantees f_actual ≤ f_target.
#define I2C_ANALOG_FILTER_DELAY_MIN_NS 50u

#define I2C_SENSOR			 I2C1
#define I2C_SENSOR_CLK_EN()	 LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_I2C1)
#define I2C_SENSOR_CLK_DIS() LL_APB1_GRP1_DisableClock(LL_APB1_GRP1_PERIPH_I2C1)

typedef u32 (*flagFunc)(const I2C_TypeDef* I2Cx);

#define I2C_ASYNC_DMA		  DMA1
#define I2C_ASYNC_TX_CHANNEL  LL_DMA_CHANNEL_4
#define I2C_ASYNC_RX_CHANNEL  LL_DMA_CHANNEL_5
#define I2C_ASYNC_EV_IRQ	  I2C1_EV_IRQn
#define I2C_ASYNC_ER_IRQ	  I2C1_ER_IRQn
#define I2C_ASYNC_EV_IRQ_HDL  I2C1_EV_IRQHandler
#define I2C_ASYNC_ER_IRQ_HDL  I2C1_ER_IRQHandler

typedef enum {
	I2C_ASYNC_IDLE = 0,
	I2C_ASYNC_WRITE_REG,
	I2C_ASYNC_READ_DATA,
} I2C_AsyncState_t;

static volatile I2C_AsyncState_t I2C_AsyncState = I2C_ASYNC_IDLE;
static I2C_AsyncDone_t I2C_AsyncDone			  = NULL;
static void* I2C_AsyncCtx					  = NULL;
static u8 I2C_AsyncDevAddr					  = 0U;
static u8 I2C_AsyncRegAddr					  = 0U;
static u8* I2C_AsyncRxData					  = NULL;
static u16 I2C_AsyncRxLen					  = 0U;

static void I2C_AbortTransfer(I2C_TypeDef* pI2Cx) {
	LL_I2C_GenerateStopCondition(pI2Cx);
	LL_I2C_ClearFlag_NACK(pI2Cx);
}

static bool I2C_WaitFlagSet(I2C_TypeDef* pI2Cx, u32 tmo, flagFunc func) {
	u32 endTime = Mcu_DelayTimer_GetMs() + tmo;
	for (;;) {
		if (LL_I2C_IsActiveFlag_NACK(pI2Cx)) {
			return false;
		}
		if (func(pI2Cx)) {
			return true;
		}
		if (Mcu_DelayTimer_GetMs() > endTime) {
			return false;
		}
	}
}

static bool I2C_WaitFlagReset(I2C_TypeDef* pI2Cx, u32 tmo, flagFunc func) {
	u32 endTime = Mcu_DelayTimer_GetMs() + tmo;
	while (func(pI2Cx)) {
		if (Mcu_DelayTimer_GetMs() > endTime) {
			return false;
		}
	}

	return true;
}

static bool I2C_Read_Common(I2C_TypeDef* pI2Cx, u8 devAddr, u8 reg, u8* pData, u16 len, u32 tmo) {
	if ((len == 0u) || (len > I2C_TRANSFER_SIZE_MAX)) {
		return false;
	}

	if (I2C_WaitFlagReset(pI2Cx, tmo, LL_I2C_IsActiveFlag_BUSY) != true) {
		return false;
	}

	const u32 addr8 = (u32)devAddr << 1;

	// Write the register address, then issue a repeated START for reading.
	LL_I2C_HandleTransfer(pI2Cx, addr8, LL_I2C_ADDRSLAVE_7BIT, 1U, LL_I2C_MODE_SOFTEND,
						  LL_I2C_GENERATE_START_WRITE);
	if (I2C_WaitFlagSet(pI2Cx, tmo, LL_I2C_IsActiveFlag_TXIS) != true) {
		I2C_AbortTransfer(pI2Cx);
		return false;
	}
	LL_I2C_TransmitData8(pI2Cx, reg);
	if (I2C_WaitFlagSet(pI2Cx, tmo, LL_I2C_IsActiveFlag_TC) != true) {
		I2C_AbortTransfer(pI2Cx);
		return false;
	}

	LL_I2C_HandleTransfer(pI2Cx, addr8, LL_I2C_ADDRSLAVE_7BIT, len, LL_I2C_MODE_AUTOEND,
						  LL_I2C_GENERATE_RESTART_7BIT_READ);
	for (u32 i = 0; i < len; i++) {
		if (I2C_WaitFlagSet(pI2Cx, tmo, LL_I2C_IsActiveFlag_RXNE) != true) {
			I2C_AbortTransfer(pI2Cx);
			return false;
		}
		*(pData + i) = LL_I2C_ReceiveData8(pI2Cx);
	}

	if (I2C_WaitFlagSet(pI2Cx, tmo, LL_I2C_IsActiveFlag_STOP) != true) {
		I2C_AbortTransfer(pI2Cx);
		return false;
	}
	LL_I2C_ClearFlag_STOP(pI2Cx);
	return true;
}

static bool I2C_Write_Common(I2C_TypeDef* pI2Cx, u8 devAddr, u8 reg, u8* pData, u16 dataLen,
							 u32 tmo) {
	if ((dataLen == 0u) || ((dataLen + 1u) > I2C_TRANSFER_SIZE_MAX)) {
		return false;
	}

	if (I2C_WaitFlagReset(pI2Cx, tmo, LL_I2C_IsActiveFlag_BUSY) != true) {
		return false;
	}

	const u32 addr8 = (u32)devAddr << 1;
	LL_I2C_HandleTransfer(pI2Cx, addr8, LL_I2C_ADDRSLAVE_7BIT, dataLen + 1U, LL_I2C_MODE_AUTOEND,
						  LL_I2C_GENERATE_START_WRITE);

	if (I2C_WaitFlagSet(pI2Cx, tmo, LL_I2C_IsActiveFlag_TXIS) != true) {
		I2C_AbortTransfer(pI2Cx);
		return false;
	}
	LL_I2C_TransmitData8(pI2Cx, reg);

	for (u32 i = 0; i < dataLen; i++) {
		if (I2C_WaitFlagSet(pI2Cx, tmo, LL_I2C_IsActiveFlag_TXIS) != true) {
			I2C_AbortTransfer(pI2Cx);
			return false;
		}
		LL_I2C_TransmitData8(pI2Cx, *(pData + i));
	}

	if (I2C_WaitFlagSet(pI2Cx, tmo, LL_I2C_IsActiveFlag_STOP) != true) {
		I2C_AbortTransfer(pI2Cx);
		return false;
	}
	LL_I2C_ClearFlag_STOP(pI2Cx);
	return true;
}

u32 I2C_CalculateTiming(u32 pclk, u32 fscl) {
	u32 presc = pclk / (fscl * I2C_TIMING_SCLL_AND_SCLH_SUM_MAX);

	// Minimum data-setup time per I2C spec mode
	u32 tScldelMin_ns;
	if (fscl <= I2C_F_SCL_STANDARD) {
		tScldelMin_ns = 250u;
	} else if (fscl <= I2C_F_SCL_FAST) {
		tScldelMin_ns = 100u;
	} else {
		tScldelMin_ns = 50u;
	}

	u64 scldelCycles = (u64)tScldelMin_ns * pclk;
	u64 scldelDen	 = (u64)(presc + 1u) * 1000000000ULL;
	s32 scldelTmp	 = (s32)((scldelCycles + scldelDen - 1u) / scldelDen) - 1;

	u32 scldel;
	if (scldelTmp < 0) {
		scldel = 0u;
	} else if ((u32)scldelTmp > I2C_TIMING_SCLDEL_MAX) {
		scldel = I2C_TIMING_SCLDEL_MAX;
	} else {
		scldel = (u32)scldelTmp;
	}

	u32 sdadel		 = 0u;
	u64 target_ns	 = 1000000000ULL / fscl;
	u64 tPresc_ns	 = (u64)(presc + 1u) * 1000000000ULL / pclk;
	u64 syncTotal_ns = 4ULL * 1000000000ULL / pclk + 2ULL * I2C_ANALOG_FILTER_DELAY_MIN_NS;
	u64 sclAvail_ns	 = (target_ns > syncTotal_ns) ? (target_ns - syncTotal_ns) : 0ULL;
	u32 sclh = (sclAvail_ns > 0ULL)
				   ? (u32)((sclAvail_ns + 2ULL * tPresc_ns - 1ULL) / (2ULL * tPresc_ns)) - 1u
				   : 0u;
	u32 scll = sclh;

	return __LL_I2C_CONVERT_TIMINGS(presc, scldel, sdadel, sclh, scll);
}

bool I2C_Sensor_Init(void) {
	if (!Mcu_InitState.Sys) {
		PANIC();
		return false;
	}

	if (Mcu_InitState.I2cSensor) {
		return true;
	}

	I2C_SENSOR_CLK_EN();

	LL_I2C_DisableOwnAddress2(I2C_SENSOR);
	LL_I2C_DisableGeneralCall(I2C_SENSOR);
	LL_I2C_DisableClockStretching(I2C_SENSOR);

	LL_I2C_InitTypeDef I2C_InitStruct;
	LL_I2C_StructInit(&I2C_InitStruct);
	I2C_InitStruct.PeripheralMode  = LL_I2C_MODE_I2C;
	I2C_InitStruct.Timing		   = I2C_CalculateTiming(Mcu_ClockInfo.APB1, I2C_F_SCL_FAST_PLUS);
	I2C_InitStruct.OwnAddress1	   = 0;
	I2C_InitStruct.TypeAcknowledge = LL_I2C_ACK;
	I2C_InitStruct.OwnAddrSize	   = LL_I2C_OWNADDRESS1_7BIT;

	if (LL_I2C_Init(I2C_SENSOR, &I2C_InitStruct) != SUCCESS) {
		PANIC();
		return false;
	}

	LL_I2C_SetOwnAddress2(I2C_SENSOR, 0, LL_I2C_OWNADDRESS2_NOMASK);

	LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_DMAMUX1);
	LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_DMA1);
	Sys_NVIC_SetPrioEnable(I2C_ASYNC_EV_IRQ, NVIC_IRQ_PRIO_ENCODER_STREAM);
	Sys_NVIC_SetPrioEnable(I2C_ASYNC_ER_IRQ, NVIC_IRQ_PRIO_ENCODER_STREAM);

	return true;
}

bool I2C_Sensor_DeInit(void) {
	if (!Mcu_InitState.Sys) {
		PANIC();
		return false;
	}

	if (!Mcu_InitState.I2cSensor) {
		return true;
	}

	I2C_Sensor_AbortAsync();
	LL_I2C_Disable(I2C_SENSOR);
	if (LL_I2C_DeInit(I2C_SENSOR) != SUCCESS) {
		PANIC();
		return false;
	}

	I2C_SENSOR_CLK_DIS();

	return true;
}

RET_STATE_t I2C_Sensor_Read(u8 devAddr, u8 wordAddr, u8* pData, u16 len) {
	if (I2C_Read_Common(I2C_SENSOR, devAddr, wordAddr, pData, len, 10)) {
		return RET_STATE_SUCCESS;
	}

	return RET_STATE_ERROR;
}

RET_STATE_t I2C_Sensor_Write(u8 devAddr, u8 wordAddr, const u8* pData, u16 len) {
	if (I2C_Write_Common(I2C_SENSOR, devAddr, wordAddr, (u8*)pData, len, 10)) {
		return RET_STATE_SUCCESS;
	}

	return RET_STATE_ERROR;
}

static bool I2C_AsyncPrepareDma(u32 channel, u32 direction, u32 memAddr, u32 periphAddr, u16 len,
								u32 request) {
	LL_DMA_DisableChannel(I2C_ASYNC_DMA, channel);
	if (channel == I2C_ASYNC_TX_CHANNEL) {
		LL_DMA_ClearFlag_GI4(I2C_ASYNC_DMA);
	} else {
		LL_DMA_ClearFlag_GI5(I2C_ASYNC_DMA);
	}

	LL_DMA_InitTypeDef dma;
	LL_DMA_StructInit(&dma);
	dma.PeriphOrM2MSrcAddress  = periphAddr;
	dma.MemoryOrM2MDstAddress  = memAddr;
	dma.Direction			   = direction;
	dma.Mode				   = LL_DMA_MODE_NORMAL;
	dma.PeriphOrM2MSrcIncMode  = LL_DMA_PERIPH_NOINCREMENT;
	dma.MemoryOrM2MDstIncMode  = (direction == LL_DMA_DIRECTION_PERIPH_TO_MEMORY)
									 ? LL_DMA_MEMORY_INCREMENT
									 : LL_DMA_MEMORY_NOINCREMENT;
	dma.PeriphOrM2MSrcDataSize = LL_DMA_PDATAALIGN_BYTE;
	dma.MemoryOrM2MDstDataSize = LL_DMA_MDATAALIGN_BYTE;
	dma.NbData				   = len;
	dma.PeriphRequest		   = request;
	dma.Priority			   = LL_DMA_PRIORITY_HIGH;
	return LL_DMA_Init(I2C_ASYNC_DMA, channel, &dma) == SUCCESS;
}

static void I2C_AsyncCleanup(void) {
	LL_I2C_DisableIT_TC(I2C_SENSOR);
	LL_I2C_DisableIT_STOP(I2C_SENSOR);
	LL_I2C_DisableIT_NACK(I2C_SENSOR);
	LL_I2C_DisableIT_ERR(I2C_SENSOR);
	LL_I2C_DisableDMAReq_TX(I2C_SENSOR);
	LL_I2C_DisableDMAReq_RX(I2C_SENSOR);
	LL_DMA_DisableChannel(I2C_ASYNC_DMA, I2C_ASYNC_TX_CHANNEL);
	LL_DMA_DisableChannel(I2C_ASYNC_DMA, I2C_ASYNC_RX_CHANNEL);
	LL_DMA_ClearFlag_GI4(I2C_ASYNC_DMA);
	LL_DMA_ClearFlag_GI5(I2C_ASYNC_DMA);
	LL_I2C_ClearFlag_NACK(I2C_SENSOR);
	LL_I2C_ClearFlag_STOP(I2C_SENSOR);
	LL_I2C_ClearFlag_BERR(I2C_SENSOR);
	LL_I2C_ClearFlag_ARLO(I2C_SENSOR);
	LL_I2C_ClearFlag_OVR(I2C_SENSOR);
	I2C_AsyncState = I2C_ASYNC_IDLE;
}

static void I2C_AsyncFinish(RET_STATE_t rs) {
	if ((rs != RET_STATE_SUCCESS) && LL_I2C_IsActiveFlag_BUSY(I2C_SENSOR)) {
		LL_I2C_GenerateStopCondition(I2C_SENSOR);
	}
	I2C_AsyncCleanup();
	I2C_AsyncDone_t done = I2C_AsyncDone;
	void* pCtx			 = I2C_AsyncCtx;
	I2C_AsyncDone		 = NULL;
	I2C_AsyncCtx		 = NULL;
	if (done) {
		done(pCtx, rs);
	}
}

bool I2C_Sensor_StartReadAsync(u8 devAddr, u8 regAddr, u8* pDst, u16 len,
							   I2C_AsyncDone_t pDone, void* pCtx) {
	if ((I2C_AsyncState != I2C_ASYNC_IDLE) || !pDst || (len == 0U) ||
		(len > I2C_TRANSFER_SIZE_MAX) || !pDone) {
		return false;
	}
	if (LL_I2C_IsActiveFlag_BUSY(I2C_SENSOR)) {
		return false;
	}

	I2C_AsyncDevAddr = devAddr;
	I2C_AsyncRegAddr = regAddr;
	I2C_AsyncRxData	 = pDst;
	I2C_AsyncRxLen	 = len;
	I2C_AsyncDone	 = pDone;
	I2C_AsyncCtx	 = pCtx;

	I2C_AsyncCleanup();
	if (!I2C_AsyncPrepareDma(I2C_ASYNC_TX_CHANNEL, LL_DMA_DIRECTION_MEMORY_TO_PERIPH,
							 (u32)&I2C_AsyncRegAddr,
							 LL_I2C_DMA_GetRegAddr(I2C_SENSOR, LL_I2C_DMA_REG_DATA_TRANSMIT),
							 1U, LL_DMAMUX_REQ_I2C1_TX)) {
		return false;
	}

	I2C_AsyncState = I2C_ASYNC_WRITE_REG;
	LL_I2C_EnableIT_TC(I2C_SENSOR);
	LL_I2C_EnableIT_NACK(I2C_SENSOR);
	LL_I2C_EnableIT_ERR(I2C_SENSOR);
	LL_I2C_EnableDMAReq_TX(I2C_SENSOR);
	LL_DMA_EnableChannel(I2C_ASYNC_DMA, I2C_ASYNC_TX_CHANNEL);
	LL_I2C_HandleTransfer(I2C_SENSOR, (u32)devAddr << 1, LL_I2C_ADDRSLAVE_7BIT, 1U,
						  LL_I2C_MODE_SOFTEND, LL_I2C_GENERATE_START_WRITE);
	return true;
}

void I2C_Sensor_AbortAsync(void) {
	if (I2C_AsyncState == I2C_ASYNC_IDLE && !LL_I2C_IsActiveFlag_BUSY(I2C_SENSOR)) {
		return;
	}
	if (LL_I2C_IsActiveFlag_BUSY(I2C_SENSOR)) {
		LL_I2C_GenerateStopCondition(I2C_SENSOR);
	}
	I2C_AsyncCleanup();
	I2C_AsyncDone = NULL;
	I2C_AsyncCtx  = NULL;
}

bool I2C_Sensor_IsAsyncBusy(void) {
	return I2C_AsyncState != I2C_ASYNC_IDLE;
}

void I2C_ASYNC_EV_IRQ_HDL(void) {
	if (I2C_AsyncState == I2C_ASYNC_IDLE) {
		return;
	}

	if (LL_I2C_IsActiveFlag_NACK(I2C_SENSOR)) {
		I2C_AsyncFinish(RET_STATE_ERROR);
		return;
	}

	if ((I2C_AsyncState == I2C_ASYNC_WRITE_REG) && LL_I2C_IsActiveFlag_TC(I2C_SENSOR)) {
		LL_I2C_DisableIT_TC(I2C_SENSOR);
		LL_I2C_DisableDMAReq_TX(I2C_SENSOR);
		LL_DMA_DisableChannel(I2C_ASYNC_DMA, I2C_ASYNC_TX_CHANNEL);

		if (!I2C_AsyncPrepareDma(I2C_ASYNC_RX_CHANNEL, LL_DMA_DIRECTION_PERIPH_TO_MEMORY,
								 (u32)I2C_AsyncRxData,
								 LL_I2C_DMA_GetRegAddr(I2C_SENSOR, LL_I2C_DMA_REG_DATA_RECEIVE),
								 I2C_AsyncRxLen, LL_DMAMUX_REQ_I2C1_RX)) {
			I2C_AsyncFinish(RET_STATE_ERROR);
			return;
		}

		I2C_AsyncState = I2C_ASYNC_READ_DATA;
		LL_I2C_EnableIT_STOP(I2C_SENSOR);
		LL_I2C_EnableDMAReq_RX(I2C_SENSOR);
		LL_DMA_EnableChannel(I2C_ASYNC_DMA, I2C_ASYNC_RX_CHANNEL);
		LL_I2C_HandleTransfer(I2C_SENSOR, (u32)I2C_AsyncDevAddr << 1, LL_I2C_ADDRSLAVE_7BIT,
							  I2C_AsyncRxLen, LL_I2C_MODE_AUTOEND,
							  LL_I2C_GENERATE_RESTART_7BIT_READ);
		return;
	}

	if ((I2C_AsyncState == I2C_ASYNC_READ_DATA) && LL_I2C_IsActiveFlag_STOP(I2C_SENSOR)) {
		I2C_AsyncFinish(RET_STATE_SUCCESS);
	}
}

void I2C_ASYNC_ER_IRQ_HDL(void) {
	if ((I2C_AsyncState == I2C_ASYNC_IDLE) ||
		!(LL_I2C_IsActiveFlag_BERR(I2C_SENSOR) || LL_I2C_IsActiveFlag_ARLO(I2C_SENSOR) ||
		  LL_I2C_IsActiveFlag_OVR(I2C_SENSOR))) {
		return;
	}
	I2C_AsyncFinish(RET_STATE_ERROR);
}
