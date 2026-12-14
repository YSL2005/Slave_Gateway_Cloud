/*
 * FreeModbus Libary: 串口移植层
 * Copyright (C) 2006 Christian Walter <wolti@sil.at>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * 改造说明：
 *   原版直接操作 huart1.Instance->CR1 / DR，把"协议移植"和"芯片寄存器"
 *   绑死在一起，换串口或换芯片必须改这个文件。
 *
 *   现在所有硬件动作都走 App/Bsp/Bsp_uart，本文件只保留 **Modbus 语义**：
 *     - 帧格式必须是 8 数据位
 *     - 发送结束的时机由 Bsp 的 TC 逻辑保证（RS-485 方向切换）
 *     - TXE / RXNE 事件转成协议栈回调
 *
 *   依赖方向：Port_Modbus → Bsp  （单向，没有反向 include）
 */

#include "port.h"

/* ----------------------- Modbus includes ----------------------------------*/
#include "mb.h"
#include "mbport.h"

/* ----------------------- Bsp includes -------------------------------------*/
#include "Bsp_uart.h"

/* ----------------------- 内部转发 -----------------------------------------*/
static void prvvUARTTxReadyISR( void );
static void prvvUARTRxISR( void );

/* ----------------------- 移植接口 -----------------------------------------*/
BOOL
xMBPortSerialInit( UCHAR ucPort, ULONG ulBaudRate, UCHAR ucDataBits,
                   eMBParity eParity, UCHAR ucStopBits )
{
    BspUartConfig_t xConfig;

    ( void ) ucPort;    /* 本板只挂一路串口，参数保留以符合接口 */

    xConfig.baudrate  = ulBaudRate;
    xConfig.data_bits = ucDataBits;
    xConfig.stop_bits = ucStopBits;
    xConfig.parity    = ( BspUartParity_t ) eParity;   /* 枚举值一一对应 */

    Bsp_Uart_SetCallbacks( prvvUARTTxReadyISR, prvvUARTRxISR, NULL );

    return ( Bsp_Uart_Init( &xConfig ) == true ) ? TRUE : FALSE;
}

void
vMBPortSerialEnable( BOOL xRxEnable, BOOL xTxEnable )
{
    Bsp_Uart_EnableRxIrq( ( xRxEnable != FALSE ) ? true : false );
    Bsp_Uart_EnableTxIrq( ( xTxEnable != FALSE ) ? true : false );
}

BOOL
xMBPortSerialPutByte( CHAR ucByte )
{
    Bsp_Uart_WriteByte( ( uint8_t ) ucByte );
    return TRUE;
}

BOOL
xMBPortSerialGetByte( CHAR * pucByte )
{
    *pucByte = ( CHAR ) Bsp_Uart_ReadByte();
    return TRUE;
}

/* ----------------------- 协议栈回调 ---------------------------------------*/

/* TXE：协议栈说"可以再给我一个字节了" */
void prvvUARTTxReadyISR( void )
{
    pxMBFrameCBTransmitterEmpty();
}

/* RXNE：收到一个字节，交给协议栈 */
void prvvUARTRxISR( void )
{
    pxMBFrameCBByteReceived();
}
