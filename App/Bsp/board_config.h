/**
 * @file    board_config.h
 * @brief   板级配置：本工程所有"和这块板子绑定"的定义都在这里。
 *
 * 设计原则：
 *   - 整个 App/ 目录下，**只有 Bsp 层**允许出现具体的外设实例（huart1 / htim2）
 *     和具体的引脚号。
 *   - 换板子时，理论上只改本文件 + Bsp 层实现。
 *   - 上层（Middleware / Services / Drivers）一律通过 Bsp_xxx() 接口访问硬件。
 *
 * 注意：本文件只放"定义"，不放"行为"。要用灯、按键、GPIO，
 *       请调 Bsp_gpio.h 里的接口，不要在这里加宏。
 */
#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

#include "stm32f1xx_hal.h"
#include "usart.h"          /* huart1 */
#include "tim.h"            /* htim2  */

/* ==========================================================================
 * Modbus RTU 串口
 * ========================================================================== */
#define BOARD_MB_UART               ( &huart1 )
#define BOARD_MB_UART_IRQn          USART1_IRQn
#define BOARD_MB_UART_IRQ_HANDLER   USART1_IRQHandler

/* ==========================================================================
 * Modbus T3.5 字符超时定时器（FreeModbus 要求 50us 计数基准）
 *
 * 时钟换算：72MHz / (3600 + 1) ≈ 20kHz → 1 tick = 50us
 *
 * 注意：**预分频由 Bsp_timer 在初始化时写入 TIM2->PSC**，
 *      CubeMX 里 tim.c 的 Prescaler 只是一个图形占位，改它不会生效。
 *      原因：T3.5 的正确性完全依赖这个 50us 基准，不能让它隐式依赖
 *      一个"在别处、由图形界面维护"的值——那样改错了不会有任何报错，
 *      只会表现成偶发 CRC 错误，极难排查。
 * ========================================================================== */
#define BOARD_MB_TIM                ( &htim2 )
#define BOARD_MB_TIM_IRQn           TIM2_IRQn
#define BOARD_MB_TIM_IRQ_HANDLER    TIM2_IRQHandler
#define BOARD_MB_TIM_PSC            ( 3599U )   /* 写入 PSC 寄存器的值 */
#define BOARD_MB_TIM_CLK_HZ         ( 72000000U )

/* ==========================================================================
 * 中断优先级
 *
 * 必须在 [configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY, 15] 区间内，
 * 否则在 ISR 里调用 FreeRTOS 的 xxxFromISR() 会破坏内核临界区。
 * 本工程 configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY = 5。
 * ========================================================================== */
#define BOARD_IRQ_PRIO_MODBUS       ( 5U )

/* ==========================================================================
 * RS-485 方向控制
 *
 * 板子上有 MAX485 之类的收发器时设为 1，并填好 DE 引脚。
 * 纯 TTL / RS-232 接法设为 0（本工程默认）。
 *
 * 注意：DE 必须等最后一个字节**移位完成**（TC 标志）后才能释放，
 *      不能一写完 DR 就拉低，否则帧尾被截断、从机 CRC 必错。
 *      这个时序在 Bsp_uart.c 里处理。
 * ========================================================================== */
#define BOARD_RS485_ENABLE          ( 0 )

#if ( BOARD_RS485_ENABLE == 1 )
    #define BOARD_RS485_DE_PORT     GPIOA
    #define BOARD_RS485_DE_PIN      GPIO_PIN_8
    #define BOARD_RS485_DE_TX()     HAL_GPIO_WritePin( BOARD_RS485_DE_PORT, BOARD_RS485_DE_PIN, GPIO_PIN_SET )
    #define BOARD_RS485_DE_RX()     HAL_GPIO_WritePin( BOARD_RS485_DE_PORT, BOARD_RS485_DE_PIN, GPIO_PIN_RESET )
#else
    #define BOARD_RS485_DE_TX()     ( ( void ) 0 )
    #define BOARD_RS485_DE_RX()     ( ( void ) 0 )
#endif

/* ==========================================================================
 * 引脚定义
 *
 * 这里是全工程**唯一**写 GPIO 端口号和引脚号的地方。
 * 行为封装见 Bsp_gpio.c（Bsp_Led_On / Bsp_Key_IsDown ...）。
 * ========================================================================== */

/* 板载 LED */
#define BOARD_LED_PORT              GPIOA
#define BOARD_LED_PIN               GPIO_PIN_0

/* 板载按键（按下为低电平） */
#define BOARD_KEY_PORT              GPIOB
#define BOARD_KEY_PIN               GPIO_PIN_10

/* OLED 软件 I2C 引脚（开漏输出） */
#define BOARD_OLED_SCL_PORT         GPIOB
#define BOARD_OLED_SCL_PIN          GPIO_PIN_8
#define BOARD_OLED_SDA_PORT         GPIOB
#define BOARD_OLED_SDA_PIN          GPIO_PIN_9

/* ==========================================================================
 * 内部 Flash 分区（64 KB）
 *
 *   0x08000000 ┌──────────────────────────┐
 *              │ app 代码                 │  61 KB  (0xF400)
 *   0x0800F400 ├──────────────────────────┤
 *              │ 参数区 A（主）           │   1 KB
 *   0x0800F800 ├──────────────────────────┤
 *              │ 参数区 B（备份）         │   1 KB
 *   0x0800FC00 ├──────────────────────────┤
 *              │ 崩溃现场记录             │   1 KB
 *   0x08010000 └──────────────────────────┘
 *
 * 注意：app 的上界必须与 Keil → Target → IROM1 的 Size 一致（0xF400），
 *       否则链接器会把代码排进参数区，运行时一擦参数就自杀。
 * ========================================================================== */
#define BOARD_FLASH_BASE            ( 0x08000000U )
#define BOARD_FLASH_SIZE            ( 64U * 1024U )
#define BOARD_FLASH_PAGE_SIZE       ( 1024U )

#define BOARD_APP_SIZE              ( 0x0000F400U )   /* 61 KB，对应 IROM1 Size */

#define BOARD_PARAM_A_ADDR          ( 0x0800F400U )
#define BOARD_PARAM_B_ADDR          ( 0x0800F800U )
#define BOARD_PARAM_PAGE_SIZE       ( 1024U )

#define BOARD_CRASH_ADDR            ( 0x0800FC00U )
#define BOARD_CRASH_SIZE            ( 1024U )

#endif /* BOARD_CONFIG_H */
