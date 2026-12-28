#ifndef __I2C_H
#define __I2C_H

#include "board_hardware.h"
#include "main.h"
#include "mcu_ll.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

typedef void (*I2C_AsyncDone_t)(void* pCtx, RET_STATE_t rs);

bool I2C_Sensor_Init(void);
bool I2C_Sensor_DeInit(void);
RET_STATE_t I2C_Sensor_Read(u8 devAddr, u8 wordAddr, u8* pData, u16 len);
RET_STATE_t I2C_Sensor_Write(u8 devAddr, u8 wordAddr, const u8* pData, u16 len);

bool I2C_Sensor_StartReadAsync(u8 devAddr, u8 regAddr, u8* pDst, u16 len,
							   I2C_AsyncDone_t pDone, void* pCtx);
void I2C_Sensor_AbortAsync(void);
bool I2C_Sensor_IsAsyncBusy(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __I2C_H */
