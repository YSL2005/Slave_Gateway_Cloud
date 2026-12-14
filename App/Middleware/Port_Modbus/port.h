/*
 * FreeModbus Libary: 移植层公共头文件
 * Copyright (C) 2006 Christian Walter <wolti@sil.at>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * 本文件已针对 STM32F1 + FreeRTOS 改造：
 *   - 移除了对 stm32f1xx_hal.h / usart.h / tim.h 的直接依赖，
 *     移植层不再认识任何具体外设（硬件细节全部下沉到 App/Bsp）。
 *   - 临界区从"空宏"改为 FreeRTOS 的真正临界区。
 *
 * File: $Id$
 */

#ifndef _PORT_H
#define _PORT_H

#include <assert.h>
#include <inttypes.h>

/* ----------------------- FreeRTOS -----------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ----------------------- 编译器相关 ---------------------------------------*/
#define INLINE                      inline
#define PR_BEGIN_EXTERN_C           extern "C" {
#define PR_END_EXTERN_C             }

/* ----------------------- 临界区 -------------------------------------------
 * 原版 BARE 移植把这两个宏定义成空，在裸机上没问题（单线程）。
 * 但在 FreeRTOS 里，mbrtu.c / mb.c 会在任务上下文改帧缓冲区和状态机，
 * 同时串口中断也在改同一批数据——空宏等于没有保护。
 *
 * 注意：这两个宏只能在任务上下文使用（FreeModbus 仅在 eMBPoll 路径中调用）。
 * ------------------------------------------------------------------------*/
#define ENTER_CRITICAL_SECTION( )   taskENTER_CRITICAL( )
#define EXIT_CRITICAL_SECTION( )    taskEXIT_CRITICAL( )

/* ----------------------- 类型定义 -----------------------------------------*/
typedef uint8_t     BOOL;

typedef unsigned char UCHAR;
typedef char        CHAR;

typedef uint16_t    USHORT;
typedef int16_t     SHORT;

typedef uint32_t    ULONG;
typedef int32_t     LONG;

#ifndef TRUE
#define TRUE            1
#endif

#ifndef FALSE
#define FALSE           0
#endif



/* ----------------------- 事件等待（由 portevent.c 实现）------------------
 * eMBPoll() 内部是非阻塞取事件；本函数用于让任务在"无事件"时挂起，
 * 避免忙等空转。
 * ------------------------------------------------------------------------*/
BOOL xMBPortEventWait( uint32_t xTimeout );

#ifdef __cplusplus
}
#endif

#endif /* _PORT_H */
