/**
 * @file    Bsp_flash.h
 * @brief   内部 Flash 读写封装。
 *
 * 本文件是 App/ 下**唯一**直接操作 Flash 擦写的地方。
 *
 * STM32F1 的几个硬约束（决定了本层的写法）：
 *   1. 编程单位是 **半字（16 bit）**，不是字节，也不是字。
 *   2. 写之前必须先擦除整页（1 KB），擦除后为 0xFF。
 *   3. 页擦除耗时约 **20~40 ms**，期间 CPU 取指被总线阻塞。
 *      —— 所以调用方必须选好时机（通信空闲时），并且本层会关中断。
 */
#ifndef BSP_FLASH_H
#define BSP_FLASH_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 擦除包含 addr 的那一页（1 KB）。
 * @note  内部会关中断；耗时 20~40 ms，会阻塞所有中断和任务。
 * @return true 成功
 */
bool Bsp_Flash_ErasePage( uint32_t addr );

/**
 * @brief 从 addr 开始写入数据（先擦后写由调用方负责）。
 * @param len 字节数，**必须是 2 的倍数**（半字编程）
 * @return true 成功
 */
bool Bsp_Flash_Write( uint32_t addr, const void * pData, uint32_t len );

/** 按字节比较，判断 [addr, addr+len) 是否全为 0xFF（即已擦除） */
bool Bsp_Flash_IsErased( uint32_t addr, uint32_t len );

/** 只读访问：把 flash 地址转成可直接读的常量指针 */
static inline const void * Bsp_Flash_Ptr( uint32_t addr )
{
    return ( const void * ) addr;
}

#ifdef __cplusplus
}
#endif

#endif /* BSP_FLASH_H */
