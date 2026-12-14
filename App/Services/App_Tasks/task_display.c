/**
 * @file    task_display.c
 * @brief   显示与采样任务。
 *
 * 数据流：
 *   ADC(DMA) ──► s_adcDmaBuf ──加锁拷贝──► usRegHoldingBuf ──► Modbus 主站读取
 *                                          └──► OLED 显示
 *
 * 为什么不让 DMA 直接写 usRegHoldingBuf：
 *   DMA 是硬件，不受互斥量保护；Modbus 回调在另一个任务里读写同一个数组。
 *   两者并发 = 数据撕裂（读到一半被改）。
 *   规范做法：DMA 写自己的缓冲，任务在锁内同步到共享寄存器。
 */
#include "Bsp_adc.h"
#include "OLED.h"
#include "RegHolding.h"

#include "app_config.h"
#include "app_tasks.h"

#include "FreeRTOS.h"
#include "task.h"

#define ADC_CHANNEL_COUNT       ( 1U )
#define ADC_DMA_TIMEOUT_TICKS   pdMS_TO_TICKS( 10 )

/* 栈水位探针轮换一周的时间（毫秒） */
#define STACK_PROBE_PERIOD_MS   ( 2000U )

/* DMA 目标缓冲：只属于本任务，不共享 */
static uint32_t s_adcDmaBuf[ ADC_CHANNEL_COUNT ];

#if ( APP_DBG_STACK_PROBE == 1 )
/* --------------------------------------------------------------------------
 * 栈水位探针（临时调试代码，发布前把 APP_DBG_STACK_PROBE 改成 0）
 *
 * 原理：任务创建时整块栈被填成 0xA5，用过的部分会被覆盖。
 *       uxTaskGetStackHighWaterMark() 从栈底往上数还剩多少 0xA5 字节，
 *       再除以 sizeof(StackType_t) 换成"格"。
 *       返回值 = 该任务历史上**最少还剩多少格**（1 格 = 4 字节）。
 * -------------------------------------------------------------------------- */

static uint8_t s_probeIdx = 0U;

static void prvShowStack( void )
{
    TaskHandle_t h;
    UBaseType_t  wm;
    const char * pcName;

    if( s_probeIdx >= ( uint8_t ) APP_TASK_ID_COUNT )
    {
        s_probeIdx = 0U;
    }

    h  = App_Tasks_GetHandle( ( AppTaskId_t ) s_probeIdx );
    wm = uxTaskGetStackHighWaterMark( h );      /* 单位：Word */

    /* 任务名直接取任务表里的名字——新增任务时这里不用改 */
    pcName = App_Tasks_GetName( ( AppTaskId_t ) s_probeIdx );

    /* OLED_ShowString 的参数不是 const，这里显式去掉修饰（该函数只读不写） */
    OLED_ShowString( 0,  48, ( char * ) pcName, 8 );
    OLED_ShowNum   ( 64, 48, ( uint32_t ) wm, 3, 8 );

    s_probeIdx++;
}
#endif /* APP_DBG_STACK_PROBE */

void Task_Display( void * pvParameters )
{
    uint32_t        ulAdcRaw;
    USHORT          usAdcValue;
#if ( APP_DBG_STACK_PROBE == 1 )
    uint16_t        usProbeTick = 0U;
#endif

    ( void ) pvParameters;

    ( void ) Bsp_Adc_StartDma( s_adcDmaBuf, ADC_CHANNEL_COUNT );

    for( ;; )
    {
        ulAdcRaw   = s_adcDmaBuf[ 0 ];
        usAdcValue = ( USHORT ) ( ulAdcRaw & 0x0FFFU );    /* ADC1 是 12 位 */

        /* 把采样值发布到 Modbus 保持寄存器（加锁，与协议栈回调互斥） */
        if( xMbRegsLock( ADC_DMA_TIMEOUT_TICKS ) == TRUE )
        {
            usRegHoldingBuf[ 0 ] = usAdcValue;
            vMbRegsUnlock();
        }

        OLED_ShowNum( 0, 0, ( uint32_t ) usRegHoldingBuf[ 0 ], 4, 8 );
        OLED_ShowNum( 0, 16, ( uint32_t ) usRegHoldingBuf[ 1 ], 4, 8 );

#if ( APP_DBG_STACK_PROBE == 1 )
        /* 每 STACK_PROBE_PERIOD_MS 轮换显示一个任务的剩余栈 */
        usProbeTick += APP_DISPLAY_PERIOD_MS;

        if( usProbeTick >= STACK_PROBE_PERIOD_MS )
        {
            usProbeTick = 0U;
            prvShowStack();
        }
#endif

        OLED_Update();

        vTaskDelay( pdMS_TO_TICKS( APP_DISPLAY_PERIOD_MS ) );
    }
}
