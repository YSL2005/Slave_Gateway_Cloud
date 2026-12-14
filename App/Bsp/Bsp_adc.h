/**
 * @file    Bsp_adc.h
 * @brief   板级 ADC 封装。
 *
 * 存在的理由：业务层（App/Services）不允许出现 HAL 调用。
 *           ADC 的启动细节（句柄、DMA 目标、通道数）属于硬件知识，
 *           收在这一层，业务层只表达"我要采样"。
 */
#ifndef BSP_ADC_H
#define BSP_ADC_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 启动 ADC 的 DMA 采样。
 * @param pBuf   DMA 目标缓冲区（**不要**传共享的 Modbus 寄存器数组，
 *               否则 DMA 会和协议栈并发访问同一块内存）
 * @param length 采样点数
 * @return true 成功
 */
bool Bsp_Adc_StartDma( uint32_t * pBuf, uint16_t length );

/** 停止 ADC DMA 采样 */
void Bsp_Adc_Stop( void );

#ifdef __cplusplus
}
#endif

#endif /* BSP_ADC_H */
