/**
 * @file    Bsp_gpio.c
 * @brief   板级 GPIO 实现。
 *
 * 本文件是 App/ 下**唯一**直接操作 GPIO 的地方。
 * 映射表顺序必须与 Bsp_gpio.h 里 BspPin_t 的枚举顺序严格一致。
 */
#include "Bsp_gpio.h"
#include "board_config.h"

/* ----------------------- 引脚映射表 --------------------------------------*/
typedef struct
{
    GPIO_TypeDef * port;
    uint16_t       pin;
} BspPinDef_t;

static const BspPinDef_t s_pinMap[ BSP_PIN_COUNT ] =
{
    /* BSP_PIN_OLED_SCL */ { BOARD_OLED_SCL_PORT, BOARD_OLED_SCL_PIN },
    /* BSP_PIN_OLED_SDA */ { BOARD_OLED_SDA_PORT, BOARD_OLED_SDA_PIN },
    /* BSP_PIN_LED      */ { BOARD_LED_PORT,      BOARD_LED_PIN      },
    /* BSP_PIN_KEY      */ { BOARD_KEY_PORT,      BOARD_KEY_PIN      },
};

/* ----------------------- 内部工具 ----------------------------------------*/
static void prvEnablePortClock( GPIO_TypeDef * port )
{
    if( port == GPIOA )
    {
        __HAL_RCC_GPIOA_CLK_ENABLE();
    }
    else if( port == GPIOB )
    {
        __HAL_RCC_GPIOB_CLK_ENABLE();
    }
    else if( port == GPIOC )
    {
        __HAL_RCC_GPIOC_CLK_ENABLE();
    }
    else
    {
        /* 其它端口如需使用，请在此补充 */
    }
}

static bool prvIsValid( BspPin_t pin )
{
    return ( ( uint32_t ) pin < ( uint32_t ) BSP_PIN_COUNT ) ? true : false;
}

/* ----------------------- 初始化 ------------------------------------------*/
void Bsp_Gpio_InitOpenDrainOutput( BspPin_t pin )
{
    GPIO_InitTypeDef xInit = { 0 };

    if( prvIsValid( pin ) == false )
    {
        return;
    }

    prvEnablePortClock( s_pinMap[ pin ].port );

    xInit.Mode  = GPIO_MODE_OUTPUT_OD;
    xInit.Speed = GPIO_SPEED_FREQ_HIGH;
    xInit.Pin   = s_pinMap[ pin ].pin;

    HAL_GPIO_Init( s_pinMap[ pin ].port, &xInit );

    /* 开漏输出初始为高（释放总线），否则 I2C 一上电就被拉死 */
    HAL_GPIO_WritePin( s_pinMap[ pin ].port, s_pinMap[ pin ].pin, GPIO_PIN_SET );
}

void Bsp_Gpio_InitInputPullUp( BspPin_t pin )
{
    GPIO_InitTypeDef xInit = { 0 };

    if( prvIsValid( pin ) == false )
    {
        return;
    }

    prvEnablePortClock( s_pinMap[ pin ].port );

    xInit.Mode = GPIO_MODE_INPUT;
    xInit.Pull = GPIO_PULLUP;
    xInit.Pin  = s_pinMap[ pin ].pin;

    HAL_GPIO_Init( s_pinMap[ pin ].port, &xInit );
}

/* ----------------------- 读写 --------------------------------------------*/
void Bsp_Gpio_Write( BspPin_t pin, bool level )
{
    if( prvIsValid( pin ) == false )
    {
        return;
    }

    HAL_GPIO_WritePin( s_pinMap[ pin ].port,
                       s_pinMap[ pin ].pin,
                       ( level != false ) ? GPIO_PIN_SET : GPIO_PIN_RESET );
}

void Bsp_Gpio_Toggle( BspPin_t pin )
{
    if( prvIsValid( pin ) == false )
    {
        return;
    }

    HAL_GPIO_TogglePin( s_pinMap[ pin ].port, s_pinMap[ pin ].pin );
}

bool Bsp_Gpio_Read( BspPin_t pin )
{
    if( prvIsValid( pin ) == false )
    {
        return false;
    }

    return ( HAL_GPIO_ReadPin( s_pinMap[ pin ].port, s_pinMap[ pin ].pin ) == GPIO_PIN_SET )
           ? true : false;
}

/* ----------------------- 语义封装 ----------------------------------------*/
void Bsp_Led_On( void )
{
    Bsp_Gpio_Write( BSP_PIN_LED, true );
}

void Bsp_Led_Off( void )
{
    Bsp_Gpio_Write( BSP_PIN_LED, false );
}

void Bsp_Led_Toggle( void )
{
    Bsp_Gpio_Toggle( BSP_PIN_LED );
}

bool Bsp_Key_IsDown( void )
{
    /* 按键按下接地 → 读到低电平 */
    return ( Bsp_Gpio_Read( BSP_PIN_KEY ) == false ) ? true : false;
}
