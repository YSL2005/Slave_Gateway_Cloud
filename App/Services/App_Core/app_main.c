/**
 * @file    app_main.c
 * @brief   应用层入口实现。
 *
 * 分层约定：
 *   main.c   只负责 HAL/外设初始化，不出现任何业务逻辑
 *   App_Init 负责把各服务拉起来
 *   App_Start 负责创建任务并交出 CPU
 */
#include "app_main.h"

#include "app_config.h"
#include "app_system.h"
#include "app_tasks.h"
#include "app_param.h"

#include "mb.h"
#include "RegHolding.h"
#include "OLED.h"

#include "FreeRTOS.h"
#include "task.h"

/* ==========================================================================
 * 应用初始化
 * ========================================================================== */
void App_Init( void )
{
    const app_param_t * pParam;
    eMBErrorCode        eStatus;

    /* ---- 1. 显示 ---- */
    OLED_Init();
    OLED_Clear();

    /* ---- 2. 参数区：从机地址 / 角色 / 波特率以 flash 里的配置为准 ---- */
    ( void ) App_Param_Load();
    pParam = App_Param_Get();

    /* ---- 3. 寄存器映射（先于协议栈，回调可能随时被调用）---- */
    if( xMbRegsInit() == FALSE )
    {
        App_System_Fatal( "xMbRegsInit", __LINE__ );
    }

    /* ---- 4. Modbus 协议栈 ---- */
    eStatus = eMBInit( APP_MB_MODE,
                       ( UCHAR ) pParam->slave_addr,
                       ( UCHAR ) APP_MB_PORT,
                       ( ULONG ) pParam->baudrate,
                       ( eMBParity ) pParam->parity,
                       ( UCHAR ) pParam->stop_bits );

    if( eStatus != MB_ENOERR )
    {
        App_System_Fatal( "eMBInit", __LINE__ );
    }

    /* ---- 5. 把当前配置显示出来（第 3 行，显示任务不占用这一行）---- */
    OLED_ShowString( 0,  32, "A:", 8 );
    OLED_ShowNum   ( 16, 32, ( uint32_t ) pParam->slave_addr, 3, 8 );
    OLED_ShowString( 48, 32, "R:", 8 );
    OLED_ShowNum   ( 64, 32, ( uint32_t ) pParam->role, 1, 8 );
    OLED_Update();
}

/* ==========================================================================
 * 创建任务并启动调度器
 * ========================================================================== */
void App_Start( void )
{
    App_Tasks_CreateAll();

    vTaskStartScheduler();

    /* 走到这里说明堆内存不足，调度器没能启动 */
    App_System_Fatal( "vTaskStartScheduler", __LINE__ );
}
