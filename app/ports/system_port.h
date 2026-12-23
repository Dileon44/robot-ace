#ifndef __APP_PORT_SYSTEM_H
#define __APP_PORT_SYSTEM_H

#include "def_types.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

typedef struct {
	u32 Sysclk;
	u32 Hclk;
	u32 Apb1;
	u32 Apb2;
} Port_SystemClocks_t;

void        Port_System_Reset(void);
u32         Port_System_GetCpuCounter(void);
u32*        Port_System_GetUidStr(char* pDst);
void        Port_System_GetCpuStr(char* pDst);
u32         Port_System_GetFlashSize(void);
const char* Port_System_GetResetFlagStr(void);
void        Port_System_GetClocks(Port_SystemClocks_t* pClocks);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* __APP_PORT_SYSTEM_H */
