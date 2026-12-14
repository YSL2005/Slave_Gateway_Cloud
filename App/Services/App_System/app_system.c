/**
 * @file    app_system.c
 * @brief   系统级支撑实现：断言、致命错误、FreeRTOS 钩子。
 *
 * 设计原则：**任何异常都要留下可定位的信息。**
 *   裸机的 `while(1)` 死循环是最糟的调试体验——出问题只知道"卡住了"。
 *   这里把文件名和行号存进两个全局变量，用调试器看一眼就知道死在哪。
 *
 * 后续可升级为：把 file/line 写进 flash 的"崩溃现场区"，重启后上报，
 * 那就是完整的 HardFault 诊断体系（见 docs/）。
 */
#include "app_system.h"

#include "FreeRTOS.h"
#include "task.h"
#include "stm32f1xx_hal.h"

/* 调试器里直接看这三个变量 */
const char * volatile g_app_fault_file  = NULL;
volatile uint32_t     g_app_fault_line  = 0U;
volatile uint32_t     g_app_fault_count = 0U;

/* ==========================================================================
 * 停机
 * ========================================================================== */
void App_System_Halt( void )
{
    __disable_irq();

    for( ;; )
    {
        __NOP();
    }
}

void App_System_Fatal( const char * file, uint32_t line )
{
    g_app_fault_file = file;
    g_app_fault_line = line;
    g_app_fault_count++;

    App_System_Halt();
}

/* ==========================================================================
 * FreeRTOS 钩子
 * ========================================================================== */

/**
 * @brief 任务栈溢出（configCHECK_FOR_STACK_OVERFLOW = 2）
 * @note  g_app_fault_file 这里存的是**任务名**，方便直接看出是哪个任务爆栈。
 *        栈深度不够时优先调大 app_config.h 里的 xxx_STACK。
 */
void vApplicationStackOverflowHook( TaskHandle_t xTask, char * pcTaskName )
{
    ( void ) xTask;

    g_app_fault_file  = pcTaskName;
    g_app_fault_line  = 0xAA55U;    /* 魔数标记：栈溢出 */
    g_app_fault_count++;

    App_System_Halt();
}

/**
 * @brief 动态内存申请失败（configUSE_MALLOC_FAILED_HOOK = 1）
 * @note  heap_4 耗尽时触发。多半是 configTOTAL_HEAP_SIZE 不够，
 *        或任务/队列创建太多。
 */
void vApplicationMallocFailedHook( void )
{
    g_app_fault_file  = "heap_exhausted";
    g_app_fault_line  = 0x5AA5U;    /* 魔数标记：堆耗尽 */
    g_app_fault_count++;

    App_System_Halt();
}
