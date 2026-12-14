/**
 * @file    Bsp_gpio.h
 * @brief   板级 GPIO 抽象：用"逻辑引脚"代替端口号 + 引脚号。
 *
 * 目的：让 Drivers / Services 层完全看不到 GPIOA / GPIO_PIN_x / HAL_GPIO_xxx。
 *       上层写 `Bsp_Gpio_Write( BSP_PIN_OLED_SCL, 1 )`，
 *       换板子只改 board_config.h 和 Bsp_gpio.c 的映射表。
 */
#ifndef BSP_GPIO_H
#define BSP_GPIO_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 逻辑引脚编号。新增引脚时：加枚举 + 在 Bsp_gpio.c 的映射表里加一行 */
typedef enum
{
    BSP_PIN_OLED_SCL = 0,
    BSP_PIN_OLED_SDA,
    BSP_PIN_LED,
    BSP_PIN_KEY,

    BSP_PIN_COUNT
} BspPin_t;

/* ----------------------- 通用接口 ----------------------------------------*/
void Bsp_Gpio_InitOpenDrainOutput( BspPin_t pin );
void Bsp_Gpio_InitInputPullUp( BspPin_t pin );

void Bsp_Gpio_Write( BspPin_t pin, bool level );
void Bsp_Gpio_Toggle( BspPin_t pin );
bool Bsp_Gpio_Read( BspPin_t pin );

/* ----------------------- 语义封装 ----------------------------------------*/
void Bsp_Led_On( void );
void Bsp_Led_Off( void );
void Bsp_Led_Toggle( void );

/** 按键是否按下（低电平有效） */
bool Bsp_Key_IsDown( void );

#ifdef __cplusplus
}
#endif

#endif /* BSP_GPIO_H */
