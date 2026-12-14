#ifndef __REGHOLDING_H
#define __REGHOLDING_H

#include "port.h"
#include "FreeRTOS.h"      /* TickType_t */
#include "mb.h"            /* eMBErrorCode / eMBRegisterMode */

/* ---- Modbus 保持寄存器映射（应用层配置）---- */
#define REG_HOLDING_START   1
#define REG_HOLDING_NREGS   64

extern USHORT usRegHoldingBuf[ REG_HOLDING_NREGS ];

/* ---- 本模块对外接口（供 main / 任务调用）---- */
BOOL xMbRegsInit( void );
BOOL xMbRegsLock( TickType_t xTimeout );
void vMbRegsUnlock( void );

/* ---- FreeModbus 回调：由协议栈在 eMBPoll() 内部调用 ----
 * 属于"库反向调用应用"的接缝，实现在本文件对应的 .c 中。 */
eMBErrorCode eMBRegHoldingCB( UCHAR * pucRegBuffer,
                              USHORT usAddress,
                              USHORT usNRegs,
                              eMBRegisterMode eMode );

#endif /* __REGHOLDING_H */
