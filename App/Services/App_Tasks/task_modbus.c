/**
 * @file    task_modbus.c
 * @brief   Modbus 协议栈轮询任务。
 *
 * 职责非常单一：等事件 → 调 eMBPoll()。
 *
 * 为什么不是 while(1) 里直接 eMBPoll()：
 *   eMBPoll() 内部是非阻塞取事件，空转会把 CPU 吃满。
 *   这里先让任务阻塞在事件队列上（portMAX_DELAY），
 *   有帧收完 / 该执行 / 该发送时才被唤醒。
 */
#include "mb.h"
#include "port.h"           /* xMBPortEventWait */

#include "FreeRTOS.h"
#include "task.h"

void Task_Modbus( void * pvParameters )
{
    eMBErrorCode eStatus;

    ( void ) pvParameters;

    eStatus = eMBEnable();

    if( eStatus != MB_ENOERR )
    {
        /* 使能失败通常是端口初始化没走通，见 Port_Modbus/ */
        for( ;; )
        {
            vTaskDelay( portMAX_DELAY );
        }
    }

    for( ;; )
    {
        if( xMBPortEventWait( portMAX_DELAY ) == TRUE )
        {
            ( void ) eMBPoll();
        }
    }
}
