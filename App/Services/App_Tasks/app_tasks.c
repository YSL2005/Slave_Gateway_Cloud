/**
 * @file    app_tasks.c
 * @brief   任务创建集中实现。
 *
 * 用一张"任务表"的形式管理所有任务，取代原来"开始任务里再创建任务"
 * 的写法——后者多了一个任务、多一层栈，而且顺序隐含在函数体里，不好查。
 *
 * 任务表（下标与 app_tasks.h 里的 AppTaskId_t 一一对应）：
 *   名称      优先级                     栈(Word)   周期        职责
 *   modbus    APP_TASK_MODBUS_PRIO      128        事件驱动     协议栈轮询
 *   key       APP_TASK_KEY_PRIO         128        20 ms       按键扫描
 *   display   APP_TASK_DISPLAY_PRIO     256        100 ms      屏幕刷新
 */
#include "app_tasks.h"

#include "app_config.h"
#include "app_system.h"

#include "FreeRTOS.h"
#include "task.h"

/* ----------------------- 任务函数声明（实现在各自文件）-------------------*/
void Task_Modbus( void * pvParameters );
void Task_Key( void * pvParameters );
void Task_Display( void * pvParameters );

/* ----------------------- 任务定义表 --------------------------------------*/
typedef struct
{
    TaskFunction_t         pvTaskCode;
    const char *           pcName;
    configSTACK_DEPTH_TYPE uxStackDepth;
    UBaseType_t            uxPriority;
} TaskDef_t;

static const TaskDef_t s_taskDefs[ APP_TASK_ID_COUNT ] =
{
    /* APP_TASK_ID_MODBUS  */
    { Task_Modbus,  "modbus",  ( configSTACK_DEPTH_TYPE ) APP_TASK_MODBUS_STACK,
      ( UBaseType_t ) APP_TASK_MODBUS_PRIO },

    /* APP_TASK_ID_KEY     */
    { Task_Key,     "key",     ( configSTACK_DEPTH_TYPE ) APP_TASK_KEY_STACK,
      ( UBaseType_t ) APP_TASK_KEY_PRIO },

    /* APP_TASK_ID_DISPLAY */
    { Task_Display, "display", ( configSTACK_DEPTH_TYPE ) APP_TASK_DISPLAY_STACK,
      ( UBaseType_t ) APP_TASK_DISPLAY_PRIO },
};

/* ----------------------- 任务句柄表（调试和监控用）-----------------------*/
static TaskHandle_t s_taskTable[ APP_TASK_ID_COUNT ];

/* ----------------------- 对外接口 ----------------------------------------*/
void App_Tasks_CreateAll( void )
{
    uint32_t i;

    for( i = 0U; i < ( uint32_t ) APP_TASK_ID_COUNT; i++ )
    {
        BaseType_t xResult;

        xResult = xTaskCreate( s_taskDefs[ i ].pvTaskCode,
                               s_taskDefs[ i ].pcName,
                               s_taskDefs[ i ].uxStackDepth,
                               NULL,
                               s_taskDefs[ i ].uxPriority,
                               &s_taskTable[ i ] );

        /* 创建失败 = 堆内存不够，直接停机并留下 task 名便于定位 */
        if( xResult != pdPASS )
        {
            App_System_Fatal( s_taskDefs[ i ].pcName, __LINE__ );
        }
    }
}

TaskHandle_t App_Tasks_GetHandle( AppTaskId_t id )
{
    if( ( uint32_t ) id >= ( uint32_t ) APP_TASK_ID_COUNT )
    {
        return NULL;
    }

    return s_taskTable[ id ];
}

const char * App_Tasks_GetName( AppTaskId_t id )
{
    if( ( uint32_t ) id >= ( uint32_t ) APP_TASK_ID_COUNT )
    {
        return "?";
    }

    return s_taskDefs[ id ].pcName;
}
