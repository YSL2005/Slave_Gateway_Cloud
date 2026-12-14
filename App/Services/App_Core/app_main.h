/**
 * @file    app_main.h
 * @brief   应用层唯一入口。main.c 只调用这两个函数。
 */
#ifndef APP_MAIN_H
#define APP_MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 应用初始化。在 CubeMX 的 MX_xxx_Init() 全部执行完之后调用。
 *        完成：显示初始化、Modbus 协议栈初始化、寄存器映射初始化。
 * @note  此时调度器尚未启动，不允许调用任何会阻塞的 FreeRTOS API。
 */
void App_Init( void );

/**
 * @brief 创建所有任务并启动调度器。
 * @note  正常情况下不返回。
 */
void App_Start( void );

#ifdef __cplusplus
}
#endif

#endif /* APP_MAIN_H */
