/**
 * @file    Bsp_timer.h
 * @brief   板级定时器封装：提供固定 50us 计数基准的单次超时定时器。
 *
 * 为什么是 50us：
 *   FreeModbus 的 T3.5 超时以 50us 为单位传给 xMBPortTimersInit()
 *   （mbrtu.c 里算的是 35000000 / baud）。9600bps 时约需 3645 tick，
 *   若用 1us 计数会溢出 16 位 ARR，所以计数时钟必须压到 20kHz。
 */
#ifndef BSP_TIMER_H
#define BSP_TIMER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 定时器超时回调 */
typedef void ( * BspTimerCallback_t )( void );

/**
 * @brief 初始化定时器为 50us 计数基准。
 * @note  依赖 CubeMX 已配置好 Prescaler（72MHz / 3601 = 20kHz）。
 * @return true 成功
 */
bool Bsp_Timer_Init( void );

/** 设置超时长度，单位 50us。例：T3.5 @9600bps ≈ 3645 */
void Bsp_Timer_SetTimeout50us( uint16_t ticks50us );

void Bsp_Timer_SetCallback( BspTimerCallback_t onExpired );

void Bsp_Timer_Start( void );
void Bsp_Timer_Stop( void );

/**
 * @brief 定时器中断统一入口。
 * @note  在 stm32f1xx_it.c 里调用后立刻 return。
 */
void Bsp_Timer_IrqHandler( void );

#ifdef __cplusplus
}
#endif

#endif /* BSP_TIMER_H */
