/**
 * @file    app_param.c
 * @brief   参数区实现：双页冗余 + CRC 校验 + 序号仲裁。
 *
 * 写入策略（关键）：
 *   永远只擦写"较旧"的那一页，另一页保持完整。
 *   这样即使擦写中途断电，至少还有一页是好的。
 *
 *   断电时序：
 *     擦 A → 写 A → 校验 A  → 成功即生效（B 仍完好）
 *     若在"擦 A"或"写 A"中途掉电：A 报废，但 B 完好 → 下次启动读 B
 */
#include "app_param.h"

#include <stddef.h>
#include <string.h>

#include "board_config.h"
#include "Bsp_flash.h"
#include "app_config.h"     /* 默认值来源 */

/* ----------------------- 内部状态 ----------------------------------------*/
static app_param_t s_param;
static bool        s_isDefault = true;

/* ----------------------- CRC32（反射多项式 0xEDB88320）--------------------*/
static uint32_t prvCrc32( const void * pData, uint32_t len )
{
    const uint8_t * p   = ( const uint8_t * ) pData;
    uint32_t        crc = 0xFFFFFFFFU;
    uint32_t        i;
    uint32_t        b;

    for( i = 0U; i < len; i++ )
    {
        crc ^= p[ i ];

        for( b = 0U; b < 8U; b++ )
        {
            if( ( crc & 1U ) != 0U )
            {
                crc = ( crc >> 1 ) ^ 0xEDB88320U;
            }
            else
            {
                crc = ( crc >> 1 );
            }
        }
    }

    return ~crc;
}

/* ----------------------- 校验 --------------------------------------------*/
static bool prvValidate( const app_param_t * p )
{
    if( p->magic != APP_PARAM_MAGIC )
    {
        return false;
    }

    if( p->version != APP_PARAM_VERSION )
    {
        return false;
    }

    return ( prvCrc32( p, ( uint32_t ) offsetof( app_param_t, crc ) ) == p->crc );
}

/* ----------------------- 读一页 ------------------------------------------*/
static bool prvReadPage( uint32_t addr, app_param_t * pOut )
{
    ( void ) memcpy( pOut, Bsp_Flash_Ptr( addr ), sizeof( app_param_t ) );
    return prvValidate( pOut );
}

/* ----------------------- 选目标页（写较旧的一页）-------------------------*/
static uint32_t prvPickTargetPage( uint32_t ulSeqA, bool bOkA,
                                   uint32_t ulSeqB, bool bOkB )
{
    if( bOkA && !bOkB )
    {
        return BOARD_PARAM_B_ADDR;          /* A 有效 → 写 B */
    }

    if( bOkB && !bOkA )
    {
        return BOARD_PARAM_A_ADDR;          /* B 有效 → 写 A */
    }

    if( !bOkA && !bOkB )
    {
        return BOARD_PARAM_A_ADDR;          /* 都无效 → 写 A */
    }

    return ( ulSeqA <= ulSeqB ) ? BOARD_PARAM_A_ADDR : BOARD_PARAM_B_ADDR;
}

/* ----------------------- 原始写（不改 s_param / s_isDefault）-------------*/
static bool prvWriteRaw( app_param_t * p )
{
    app_param_t xA;
    app_param_t xB;
    bool        bOkA;
    bool        bOkB;
    uint32_t    ulTarget;
    bool        bResult;

    bOkA = prvReadPage( BOARD_PARAM_A_ADDR, &xA );
    bOkB = prvReadPage( BOARD_PARAM_B_ADDR, &xB );

    ulTarget = prvPickTargetPage( bOkA ? xA.seq : 0U, bOkA,
                                  bOkB ? xB.seq : 0U, bOkB );

    /* 补齐头部字段 */
    p->magic   = APP_PARAM_MAGIC;
    p->version = APP_PARAM_VERSION;
    p->seq     = ( ( bOkA ? xA.seq : 0U ) > ( bOkB ? xB.seq : 0U ) )
                 ? ( ( bOkA ? xA.seq : 0U ) + 1U )
                 : ( ( bOkB ? xB.seq : 0U ) + 1U );
    p->crc     = prvCrc32( p, ( uint32_t ) offsetof( app_param_t, crc ) );

    if( Bsp_Flash_ErasePage( ulTarget ) == false )
    {
        return false;
    }

    if( Bsp_Flash_Write( ulTarget, p, ( uint32_t ) sizeof( app_param_t ) ) == false )
    {
        return false;
    }

    /* 回读校验：确认真的写进去了 */
    {
        app_param_t xCheck;

        ( void ) memcpy( &xCheck, Bsp_Flash_Ptr( ulTarget ), sizeof( xCheck ) );
        bResult = prvValidate( &xCheck );
    }

    return bResult;
}

/* ----------------------- 对外接口 ----------------------------------------*/
void App_Param_GetDefault( app_param_t * pOut )
{
    ( void ) memset( pOut, 0, sizeof( *pOut ) );

    pOut->magic      = APP_PARAM_MAGIC;
    pOut->version    = APP_PARAM_VERSION;
    pOut->seq        = 0U;
    pOut->slave_addr = ( uint8_t ) APP_MB_SLAVE_ADDR;
    pOut->role       = ( uint8_t ) APP_ROLE_COLLECTOR;
    pOut->baudrate   = ( uint32_t ) APP_MB_BAUDRATE;
    pOut->parity     = ( uint8_t ) APP_MB_PARITY;
    pOut->stop_bits  = ( uint8_t ) APP_MB_STOP_BITS;
}

bool App_Param_Load( void )
{
    app_param_t xA;
    app_param_t xB;
    bool        bOkA;
    bool        bOkB;

    bOkA = prvReadPage( BOARD_PARAM_A_ADDR, &xA );
    bOkB = prvReadPage( BOARD_PARAM_B_ADDR, &xB );

    if( bOkA && bOkB )
    {
        s_param     = ( xA.seq >= xB.seq ) ? xA : xB;
        s_isDefault = false;
        return true;
    }

    if( bOkA )
    {
        s_param     = xA;
        s_isDefault = false;
        return true;
    }

    if( bOkB )
    {
        s_param     = xB;
        s_isDefault = false;
        return true;
    }

    /* 两页都无效（首次上电 / 都损坏）→ 用默认值，并写一份到 flash */
    App_Param_GetDefault( &s_param );
    s_isDefault = true;

    {
        app_param_t xTmp = s_param;
        ( void ) prvWriteRaw( &xTmp );      /* 失败也不致命，下次再试 */
    }

    return false;
}

const app_param_t * App_Param_Get( void )
{
    return &s_param;
}

bool App_Param_Save( const app_param_t * pNew )
{
    app_param_t xTmp;

    if( pNew == NULL )
    {
        return false;
    }

    xTmp = *pNew;

    /* 合法性检查：地址和波特率不能乱填 */
    if( ( xTmp.slave_addr == 0U ) || ( xTmp.slave_addr > 247U ) )
    {
        return false;
    }

    if( ( xTmp.baudrate != 9600U ) && ( xTmp.baudrate != 19200U ) &&
        ( xTmp.baudrate != 38400U ) && ( xTmp.baudrate != 115200U ) )
    {
        return false;
    }

    if( prvWriteRaw( &xTmp ) == false )
    {
        return false;
    }

    s_param     = xTmp;
    s_isDefault = false;

    return true;
}

bool App_Param_IsDefault( void )
{
    return s_isDefault;
}
