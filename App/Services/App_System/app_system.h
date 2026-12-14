/**
 * @file    app_system.h
 * @brief   系统级支撑：断言、致命错误、FreeRTOS 钩子。
 *
 * 目标：出问题时**能定位**，而不是卡在一个 while(1) 里什么信息都没有。
 *       所有异常路径都记录"哪个文件、哪一行"，可在调试器里直接查看。
 */
#ifndef APP_SYSTEM_H
#define APP_SYSTEM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 最近一次断言/致命错误的位置（调试器里查看这两个变量即可定位） */
extern const char * volatile g_app_fault_file;
extern volatile uint32_t    g_app_fault_line;
extern volatile uint32_t    g_app_fault_count;

/** 记录故障位置并停机（关中断，保留现场供调试器查看） */
void App_System_Fatal( const char * file, uint32_t line );

/** 无参版本，供 FREERTOS_ASSERT 之类使用 */
void App_System_Halt( void );

#ifdef __cplusplus
}
#endif

#endif /* APP_SYSTEM_H */
