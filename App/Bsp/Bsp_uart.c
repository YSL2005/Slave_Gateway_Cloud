/**
 * @file    Bsp_uart.c
 * @brief   板级串口实现（STM32 HAL + RS-485 方向控制）
 *
 * 本文件是 App/ 下**唯一**直接操作 UART 寄存器的地方。
 *
 * RS-485 关键时序：
 *   协议栈把最后一个字节写进 DR 后，会立刻调用 EnableTxIrq(false)。
 *   此时字节还在移位寄存器里（TC = 0），若立刻拉低 DE 会截断帧尾。
 *   正确做法：关 TXE → 打开 TC 中断 → 在 TC 中断里才释放总线。
 *   该问题表现为"通信成功率 99%、偶发最后一字节错误 / CRC 错"。
 */
#include "Bsp_uart.h"
#include "board_config.h"

/* ==========================================================================
 * 内部状态
 * ========================================================================== */
static UART_HandleTypeDef * const s_uart = BOARD_MB_UART;

static BspUartTxReadyCallback_t    s_onTxReady    = NULL;
static BspUartRxByteCallback_t     s_onRxByte     = NULL;
static BspUartTxCompleteCallback_t s_onTxComplete = NULL;

/* TC 中断待处理标志：由 EnableTxIrq(false) 置位，TC 中断里清零。
 * 用它代替"读 CR1 判断 TCIE"，既快，也避开 F1 上"写 DR 清 TC 会多发一字节"的坑。 */
static volatile bool s_tcPending = false;

/* ==========================================================================
 * 初始化
 * ========================================================================== */
bool Bsp_Uart_Init( const BspUartConfig_t * pConfig )
{
    if( pConfig == NULL )
    {
        return false;
    }

    if( pConfig->data_bits != 8U )
    {
        return false;   /* Modbus RTU 固定 8 数据位 */
    }

    BOARD_RS485_DE_RX();    /* 上电默认接收态，不占用总线 */

    s_uart->Init.BaudRate     = pConfig->baudrate;
    s_uart->Init.Mode         = UART_MODE_TX_RX;
    s_uart->Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    s_uart->Init.OverSampling = UART_OVERSAMPLING_16;

    /* HAL 的坑：8 数据位 + 校验位时必须配成 9 位字长（8 数据 + 1 校验）。
     * 写成 WORDLENGTH_8B + PARITY_EVEN 会丢最高数据位，
     * 表现为"地址 > 127 的从站收不到"或"寄存器值总是差 0x80"。 */
    if( pConfig->parity == BSP_UART_PARITY_NONE )
    {
        s_uart->Init.WordLength = UART_WORDLENGTH_8B;
        s_uart->Init.Parity     = UART_PARITY_NONE;
    }
    else
    {
        s_uart->Init.WordLength = UART_WORDLENGTH_9B;
        s_uart->Init.Parity     = ( pConfig->parity == BSP_UART_PARITY_ODD )
                                  ? UART_PARITY_ODD : UART_PARITY_EVEN;
    }

    s_uart->Init.StopBits = ( pConfig->stop_bits == 2U )
                            ? UART_STOPBITS_2 : UART_STOPBITS_1;

    if( HAL_UART_Init( s_uart ) != HAL_OK )
    {
        return false;
    }

    HAL_NVIC_SetPriority( BOARD_MB_UART_IRQn, BOARD_IRQ_PRIO_MODBUS, 0U );
    HAL_NVIC_EnableIRQ( BOARD_MB_UART_IRQn );

    return true;
}

void Bsp_Uart_SetCallbacks( BspUartTxReadyCallback_t    onTxReady,
                            BspUartRxByteCallback_t     onRxByte,
                            BspUartTxCompleteCallback_t onTxComplete )
{
    s_onTxReady    = onTxReady;
    s_onRxByte     = onRxByte;
    s_onTxComplete = onTxComplete;
}

/* ==========================================================================
 * 收发中断使能
 * ========================================================================== */
void Bsp_Uart_EnableRxIrq( bool enable )
{
    if( enable )
    {
        __HAL_UART_ENABLE_IT( s_uart, UART_IT_RXNE );
        BOARD_RS485_DE_RX();
    }
    else
    {
        __HAL_UART_DISABLE_IT( s_uart, UART_IT_RXNE );
    }
}

void Bsp_Uart_EnableTxIrq( bool enable )
{
    if( enable )
    {
        /* 顺序不能反：先占住总线，再允许 TXE 中断，
         * 否则 TXE 可能在 DE 还没拉高时就进 ISR。 */
        BOARD_RS485_DE_TX();
        __HAL_UART_ENABLE_IT( s_uart, UART_IT_TXE );
    }
    else
    {
        __HAL_UART_DISABLE_IT( s_uart, UART_IT_TXE );
        s_tcPending = true;
        __HAL_UART_ENABLE_IT( s_uart, UART_IT_TC );
    }
}

/* ==========================================================================
 * 字节读写
 * ========================================================================== */
void Bsp_Uart_WriteByte( uint8_t byte )
{
    s_uart->Instance->DR = byte;
}

uint8_t Bsp_Uart_ReadByte( void )
{
    return ( uint8_t ) ( s_uart->Instance->DR & 0xFFU );
}

/* ==========================================================================
 * 中断统一入口
 * ========================================================================== */
void Bsp_Uart_IrqHandler( void )
{
    /* ---- 0. 溢出错误：本帧已损坏，清掉让 T3.5 超时收尾 ---- */
    if( __HAL_UART_GET_FLAG( s_uart, UART_FLAG_ORE ) != RESET )
    {
        __HAL_UART_CLEAR_OREFLAG( s_uart );     /* 读 SR + 读 DR，顺带吃掉脏数据 */
        return;
    }

    /* ---- 1. TC：帧尾已完整移出，释放 RS-485 总线 ---- */
    if( ( s_tcPending != false ) &&
        ( __HAL_UART_GET_FLAG( s_uart, UART_FLAG_TC ) != RESET ) )
    {
        s_tcPending = false;
        __HAL_UART_DISABLE_IT( s_uart, UART_IT_TC );
        __HAL_UART_CLEAR_FLAG( s_uart, UART_FLAG_TC );
        BOARD_RS485_DE_RX();

        if( s_onTxComplete != NULL )
        {
            s_onTxComplete();
        }
    }

    /* ---- 2. TXE：喂下一个字节，或通知协议栈发送结束 ---- */
    if( ( __HAL_UART_GET_IT_SOURCE( s_uart, UART_IT_TXE ) != RESET ) &&
        ( __HAL_UART_GET_FLAG( s_uart, UART_FLAG_TXE ) != RESET ) )
    {
        if( s_onTxReady != NULL )
        {
            s_onTxReady();
        }
    }

    /* ---- 3. RXNE：收到一个字节 ---- */
    if( ( __HAL_UART_GET_IT_SOURCE( s_uart, UART_IT_RXNE ) != RESET ) &&
        ( __HAL_UART_GET_FLAG( s_uart, UART_FLAG_RXNE ) != RESET ) )
    {
        if( s_onRxByte != NULL )
        {
            s_onRxByte();
        }
    }
}
