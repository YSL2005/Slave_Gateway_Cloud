/**
 * @file    task_key.c
 * @brief   按键扫描任务（示例业务：按下翻转 LED）。
 *
 * 说明：
 *   - 引脚定义在 App/Bsp/board_config.h，本文件不出现 GPIO 端口号。
 *   - 消抖用"检测到按下 → 延时 → 再确认"，简单可靠；
 *     正式产品建议改成状态机 + 定时器，避免 vTaskDelay 阻塞扫描周期。
 */
#include "Bsp_gpio.h"
#include "app_config.h"

#include "FreeRTOS.h"
#include "task.h"

void Task_Key( void * pvParameters )
{
    ( void ) pvParameters;

    for( ;; )
    {
        if( Bsp_Key_IsDown() == true )
        {
            vTaskDelay( pdMS_TO_TICKS( APP_KEY_DEBOUNCE_MS ) );

            if( Bsp_Key_IsDown() == true )
            {
                Bsp_Led_Toggle();

                /* 等待松开，避免长按连续触发 */
                while( Bsp_Key_IsDown() == true )
                {
                    vTaskDelay( pdMS_TO_TICKS( APP_KEY_SCAN_PERIOD_MS ) );
                }
            }
        }

        vTaskDelay( pdMS_TO_TICKS( APP_KEY_SCAN_PERIOD_MS ) );
    }
}
