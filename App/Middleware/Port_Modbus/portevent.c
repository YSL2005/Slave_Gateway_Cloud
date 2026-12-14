/*
 * FreeModbus Libary: 事件队列移植层
 * Copyright (C) 2006 Christian Walter <wolti@sil.at>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * 改造说明：
 *   原版 BARE 移植用一个 volatile 变量 + 标志位传递事件，裸机可用，
 *   但在 FreeRTOS 里任务和中断会并发访问，必须换成队列。
 *
 *   本文件用 FreeRTOS 队列承载 eMBEventType：
 *     - 中断上下文用 xQueueSendFromISR()
 *     - 任务上下文用 xQueueSend()
 *   两者由 xPortIsInsideInterrupt() 自动区分。
 */

/* ----------------------- Modbus includes ----------------------------------*/
#include "mb.h"
#include "mbport.h"
#include "port.h"

/* ----------------------- FreeRTOS includes --------------------------------*/
#include "FreeRTOS.h"
#include "queue.h"

/* ----------------------- 内部状态 -----------------------------------------*/
#define MB_EVENT_QUEUE_LENGTH   ( 4U )

static QueueHandle_t s_eventQueue = NULL;

/* ----------------------- 移植接口 -----------------------------------------*/
BOOL
xMBPortEventInit( void )
{
    s_eventQueue = xQueueCreate( MB_EVENT_QUEUE_LENGTH, sizeof( eMBEventType ) );
    return ( s_eventQueue != NULL ) ? TRUE : FALSE;
}

BOOL
xMBPortEventPost( eMBEventType eEvent )
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    BaseType_t xPosted;

    /* 本函数既会被 ISR 调用（帧收完 / 发完），也会被 eMBPoll 在任务里调用（EV_EXECUTE） */
    if( xPortIsInsideInterrupt() != 0 )
    {
        xPosted = xQueueSendFromISR( s_eventQueue, &eEvent, &xHigherPriorityTaskWoken );
        portYIELD_FROM_ISR( xHigherPriorityTaskWoken );
    }
    else
    {
        xPosted = xQueueSend( s_eventQueue, &eEvent, 0 );
    }

    return ( xPosted == pdTRUE ) ? TRUE : FALSE;
}

BOOL
xMBPortEventGet( eMBEventType * eEvent )
{
    return ( xQueueReceive( s_eventQueue, eEvent, 0 ) == pdTRUE ) ? TRUE : FALSE;
}

/**
 * @brief 等待事件到达但不取走，供 Modbus 任务在空闲时挂起。
 * @param xTimeout 超时（tick）。portMAX_DELAY 表示永久等待。
 */
BOOL
xMBPortEventWait( TickType_t xTimeout )
{
    eMBEventType eEvent;

    return ( xQueuePeek( s_eventQueue, &eEvent, xTimeout ) == pdTRUE ) ? TRUE : FALSE;
}

/** 清空事件队列（协议栈复位时使用） */
void
vMbEventFlush( void )
{
    if( s_eventQueue != NULL )
    {
        xQueueReset( s_eventQueue );
    }
}
