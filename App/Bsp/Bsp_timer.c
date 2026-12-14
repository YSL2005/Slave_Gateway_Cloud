/**
 * @file    Bsp_timer.c
 * @brief   板级定时器实现（50us 计数基准，用于 Modbus T3.5）
 *
 * 本文件是 App/ 下**唯一**直接操作 TIM 外设的地方。
 */
#include "Bsp_timer.h"
#include "board_config.h"

static TIM_HandleTypeDef * const s_tim = BOARD_MB_TIM;
static BspTimerCallback_t        s_onExpired = NULL;

bool Bsp_Timer_Init( void )
{
    if( HAL_TIM_Base_Stop_IT( s_tim ) != HAL_OK )
    {
        /* 首次调用时定时器未启动，HAL 会返回错误，属正常，无需处理 */
    }

    __HAL_TIM_DISABLE( s_tim );

    /* 预分频由本层接管，不依赖 CubeMX 里 tim.c 的配置。
     * 多算一次少算一次都不会报错，只会让 T3.5 偏移，
     * 最终表现成"偶发 CRC 错误"，所以这里必须自己说了算。 */
    __HAL_TIM_SET_PRESCALER( s_tim, BOARD_MB_TIM_PSC );
    s_tim->Instance->EGR |= 0x01U;              /* 让新的 PSC 立即生效 */

    __HAL_TIM_SET_COUNTER( s_tim, 0U );
    __HAL_TIM_CLEAR_FLAG( s_tim, TIM_FLAG_UPDATE );
    __HAL_TIM_SET_AUTORELOAD( s_tim, 1U );      /* 先给个最小值，SetTimeout 会覆盖 */

    HAL_NVIC_SetPriority( BOARD_MB_TIM_IRQn, BOARD_IRQ_PRIO_MODBUS, 0U );
    HAL_NVIC_EnableIRQ( BOARD_MB_TIM_IRQn );

    return true;
}

void Bsp_Timer_SetTimeout50us( uint16_t ticks50us )
{
    __HAL_TIM_DISABLE( s_tim );

    if( ticks50us == 0U )
    {
        ticks50us = 1U;
    }

    __HAL_TIM_SET_AUTORELOAD( s_tim, ( uint32_t ) ticks50us - 1U );
    s_tim->Instance->EGR |= 0x01U;              /* 让新 ARR 立即生效 */
    __HAL_TIM_CLEAR_FLAG( s_tim, TIM_FLAG_UPDATE );
}

void Bsp_Timer_SetCallback( BspTimerCallback_t onExpired )
{
    s_onExpired = onExpired;
}

void Bsp_Timer_Start( void )
{
    __HAL_TIM_SET_COUNTER( s_tim, 0U );
    __HAL_TIM_CLEAR_FLAG( s_tim, TIM_FLAG_UPDATE );
    HAL_TIM_Base_Start_IT( s_tim );
}

void Bsp_Timer_Stop( void )
{
    __HAL_TIM_SET_COUNTER( s_tim, 0U );
    __HAL_TIM_CLEAR_FLAG( s_tim, TIM_FLAG_UPDATE );
    HAL_TIM_Base_Stop_IT( s_tim );
}

void Bsp_Timer_IrqHandler( void )
{
    if( __HAL_TIM_GET_FLAG( s_tim, TIM_FLAG_UPDATE ) != RESET )
    {
        __HAL_TIM_CLEAR_FLAG( s_tim, TIM_FLAG_UPDATE );    /* 先清，再回调 */

        if( s_onExpired != NULL )
        {
            s_onExpired();
        }
    }
}
