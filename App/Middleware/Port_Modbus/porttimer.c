/*
 * FreeModbus Libary: 定时器移植层（T3.5 字符超时）
 * Copyright (C) 2006 Christian Walter <wolti@sil.at>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * 改造说明：
 *   原版直接操作 htim2（__HAL_TIM_SET_AUTORELOAD / HAL_TIM_Base_Start_IT），
 *   现在全部走 App/Bsp/Bsp_timer，本文件只负责把 50us 单位换算成定时器设定。
 *
 *   依赖方向：Port_Modbus → Bsp  （单向）
 */

#include "port.h"

/* ----------------------- Modbus includes ----------------------------------*/
#include "mb.h"
#include "mbport.h"

/* ----------------------- Bsp includes -------------------------------------*/
#include "Bsp_timer.h"

/* ----------------------------------------------------------------*/

static void prvvTIMERExpiredISR( void );


/* ----------------------- 移植接口 -----------------------------------------*/
BOOL
xMBPortTimersInit( USHORT usTim1Timerout50us )
{
    if( Bsp_Timer_Init() != true )
    {
        return FALSE;
    }

    Bsp_Timer_SetCallback( prvvTIMERExpiredISR );
    Bsp_Timer_SetTimeout50us( usTim1Timerout50us );

    return TRUE;
}

void
vMBPortTimersEnable( void )
{
    Bsp_Timer_Start();
}

void
vMBPortTimersDisable( void )
{
    Bsp_Timer_Stop();
}

/* ----------------------- 协议栈回调 ---------------------------------------*/
void prvvTIMERExpiredISR( void )
{
    ( void ) pxMBPortCBTimerExpired();
}
