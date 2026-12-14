/**
 * @file    Bsp_uart.h
 * @brief   板级串口封装：把"串口"抽象成一个不含任何协议语义的对象。
 *
 * 目的：让 Middleware 层（FreeModbus 移植层）不再直接操作
 *       huart1.Instance->CR1 之类的寄存器，换芯片/换串口只改这里。
 */
#ifndef BSP_UART_H
#define BSP_UART_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 校验方式（取值与 FreeModbus 的 eMBParity 一致） */
typedef enum
{
    BSP_UART_PARITY_NONE = 0,
    BSP_UART_PARITY_ODD  = 1,
    BSP_UART_PARITY_EVEN = 2
} BspUartParity_t;

typedef struct
{
    uint32_t        baudrate;
    uint8_t         data_bits;   /**< 只支持 8 */
    uint8_t         stop_bits;   /**< 1 或 2 */
    BspUartParity_t parity;
} BspUartConfig_t;

/* 中断回调：由上层注册，Bsp 层不知道它们是谁 */
typedef void ( * BspUartTxReadyCallback_t )( void );
typedef void ( * BspUartRxByteCallback_t )( void );
typedef void ( * BspUartTxCompleteCallback_t )( void );

/**
 * @brief 按配置重新初始化串口。
 * @note  调用前 CubeMX 生成的 MX_USARTx_UART_Init() 必须已经执行过（GPIO 时钟就绪）。
 *        HAL_UART_Init() 在 gState != RESET 时会跳过 MspInit，只重算参数，正合需要。
 * @return true 成功
 */
bool Bsp_Uart_Init( const BspUartConfig_t * pConfig );

/** 注册中断回调。传 NULL 表示不关心。 */
void Bsp_Uart_SetCallbacks( BspUartTxReadyCallback_t   onTxReady,
                            BspUartRxByteCallback_t    onRxByte,
                            BspUartTxCompleteCallback_t onTxComplete );

void    Bsp_Uart_EnableRxIrq( bool enable );
void    Bsp_Uart_EnableTxIrq( bool enable );

void    Bsp_Uart_WriteByte( uint8_t byte );
uint8_t Bsp_Uart_ReadByte( void );

/**
 * @brief 串口中断统一入口。
 * @note  在 Core/Src/stm32f1xx_it.c 里调用后立刻 return，不要走 HAL_UART_IRQHandler。
 *        内部负责：溢出错误清除、TC 时机释放 RS-485 总线、TXE/RXNE 分发。
 */
void Bsp_Uart_IrqHandler( void );

#ifdef __cplusplus
}
#endif

#endif /* BSP_UART_H */
