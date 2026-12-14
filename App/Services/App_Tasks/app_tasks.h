/**
 * @file    app_tasks.h
 * @brief   任务创建集中入口 + 任务句柄查询。
 */
#ifndef APP_TASKS_H
#define APP_TASKS_H

#include "FreeRTOS.h"
#include "task.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 任务编号。
 * @note  同时用作 s_taskTable[] 的数组下标，**顺序必须与 app_tasks.c 里的
 *        任务表严格一致**；新增任务时在 COUNT 之前插入。
 */
typedef enum
{
    APP_TASK_ID_MODBUS = 0,     /**< Modbus 协议栈轮询 */
    APP_TASK_ID_KEY,            /**< 按键扫描 */
    APP_TASK_ID_DISPLAY,        /**< 采样与显示 */

    APP_TASK_ID_COUNT           /**< 任务总数（必须保持在最后） */
} AppTaskId_t;

/**
 * @brief 创建应用全部任务。
 * @note  必须在 vTaskStartScheduler() 之前调用。
 *        任何一个任务创建失败都会走 configASSERT → App_System_Fatal。
 */
void App_Tasks_CreateAll( void );

/**
 * @brief 按编号取任务句柄，供调试 / 监控使用（如栈水位测量）。
 * @param[in] id 任务编号
 * @return 任务句柄；编号非法时返回 NULL
 */
TaskHandle_t App_Tasks_GetHandle( AppTaskId_t id );

/**
 * @brief 按编号取任务名（等同 xTaskCreate 时传入的名字）。
 * @note  调试显示用。**新增任务时不需要再维护任何名字数组**，
 *        名字只有一处来源：app_tasks.c 里的任务表。
 * @return 任务名；编号非法时返回 "?"
 */
const char * App_Tasks_GetName( AppTaskId_t id );

#ifdef __cplusplus
}
#endif

#endif /* APP_TASKS_H */
