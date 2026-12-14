/**
 * @file    Bsp_flash.c
 * @brief   内部 Flash 读写实现。
 *
 * 关键设计：所有擦写操作都在**关中断**状态下完成。
 *
 * 原因：F1 在擦除/编程期间会阻塞闪存总线。如果此时有中断触发，
 *      CPU 需要取向量表/中断服务程序（都在 flash 里），行为不可预期。
 *      所以用 PRIMASK 把中断整体屏蔽，操作完再恢复原状态。
 *
 * 代价：一次页擦除约 20~40 ms 内核全停，SysTick 会丢 tick。
 *      因此本层**不适合高频调用**，只能用于：
 *        - 参数保存（配置变化时，极少发生）
 *        - 崩溃记录（系统已经死了，无所谓）
 *        - 环形日志（写入频率要控制在秒级以上）
 */
#include "Bsp_flash.h"
#include "board_config.h"

#include "stm32f1xx_hal.h"

/* ----------------------- 内部：关/开中断 ---------------------------------*/
static uint32_t prvEnterCritical( void )
{
    uint32_t ulPrimask = __get_PRIMASK();
    __disable_irq();
    return ulPrimask;
}

static void prvExitCritical( uint32_t ulPrimask )
{
    __set_PRIMASK( ulPrimask );
}

/* ----------------------- 擦除 --------------------------------------------*/
bool Bsp_Flash_ErasePage( uint32_t addr )
{
    FLASH_EraseInitTypeDef xErase;
    uint32_t               ulPageError = 0U;
    uint32_t               ulPrimask;
    bool                   bOk = false;

    /* 地址必须落在 flash 内，且按页对齐 */
    if( ( addr < BOARD_FLASH_BASE ) ||
        ( addr >= ( BOARD_FLASH_BASE + BOARD_FLASH_SIZE ) ) ||
        ( ( addr % BOARD_FLASH_PAGE_SIZE ) != 0U ) )
    {
        return false;
    }

    ulPrimask = prvEnterCritical();

    if( HAL_FLASH_Unlock() == HAL_OK )
    {
        __HAL_FLASH_CLEAR_FLAG( FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPERR );

        xErase.TypeErase   = FLASH_TYPEERASE_PAGES;
        xErase.PageAddress = addr;
        xErase.NbPages     = 1U;

        if( HAL_FLASHEx_Erase( &xErase, &ulPageError ) == HAL_OK )
        {
            bOk = true;
        }

        ( void ) HAL_FLASH_Lock();
    }

    prvExitCritical( ulPrimask );

    return bOk;
}

/* ----------------------- 写入 --------------------------------------------*/
bool Bsp_Flash_Write( uint32_t addr, const void * pData, uint32_t len )
{
    const uint8_t * pSrc = ( const uint8_t * ) pData;
    uint32_t        i;
    uint32_t        ulPrimask;
    bool            bOk = true;

    if( ( pData == NULL ) || ( len == 0U ) || ( ( len % 2U ) != 0U ) )
    {
        return false;
    }

    if( ( addr < BOARD_FLASH_BASE ) ||
        ( ( addr + len ) > ( BOARD_FLASH_BASE + BOARD_FLASH_SIZE ) ) )
    {
        return false;
    }

    ulPrimask = prvEnterCritical();

    if( HAL_FLASH_Unlock() != HAL_OK )
    {
        prvExitCritical( ulPrimask );
        return false;
    }

    __HAL_FLASH_CLEAR_FLAG( FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPERR );

    /* F1 只支持半字编程，按 16 bit 逐个写 */
    for( i = 0U; i < len; i += 2U )
    {
        uint16_t usHalfWord = ( uint16_t ) pSrc[ i ];

        usHalfWord |= ( uint16_t ) ( ( uint16_t ) pSrc[ i + 1U ] << 8 );

        if( HAL_FLASH_Program( FLASH_TYPEPROGRAM_HALFWORD, addr + i, usHalfWord ) != HAL_OK )
        {
            bOk = false;
            break;
        }
    }

    ( void ) HAL_FLASH_Lock();
    prvExitCritical( ulPrimask );

    return bOk;
}

/* ----------------------- 查询是否已擦除 ----------------------------------*/
bool Bsp_Flash_IsErased( uint32_t addr, uint32_t len )
{
    const volatile uint8_t * p = ( const volatile uint8_t * ) addr;
    uint32_t                 i;

    if( ( addr < BOARD_FLASH_BASE ) ||
        ( ( addr + len ) > ( BOARD_FLASH_BASE + BOARD_FLASH_SIZE ) ) )
    {
        return false;
    }

    for( i = 0U; i < len; i++ )
    {
        if( p[ i ] != 0xFFU )
        {
            return false;
        }
    }

    return true;
}
