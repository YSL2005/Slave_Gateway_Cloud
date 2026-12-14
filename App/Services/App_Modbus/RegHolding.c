#include "RegHolding.h"
#include "mb.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include "projdefs.h"
#include "string.h"

#define MB_REG_LOCK_WAIT_MS       5
static SemaphoreHandle_t xRegLock;
USHORT usRegHoldingBuf[REG_HOLDING_NREGS];

BOOL xMbRegsInit( void )
{
    xRegLock = xSemaphoreCreateMutex();    
    if( xRegLock == NULL ) return FALSE;

    memset( usRegHoldingBuf,  0, sizeof( usRegHoldingBuf ) );
    return TRUE;
}

BOOL xMbRegsLock( TickType_t xTimeout ) { return xSemaphoreTake( xRegLock, xTimeout ) == pdTRUE; }
void vMbRegsUnlock( void )              { ( void )xSemaphoreGive( xRegLock ); }


eMBErrorCode 
  eMBRegHoldingCB( UCHAR * pucRegBuffer, USHORT usAddress,
                  USHORT usNRegs, eMBRegisterMode eMode )
  {
     USHORT i, idx;

    /* 防溢出：先减后比，避免 usAddress + usNRegs 在 16 位上回绕 */
    if( ( usAddress < REG_HOLDING_START ) ||
        ( usNRegs > ( USHORT )( REG_HOLDING_NREGS - ( usAddress - REG_HOLDING_START ) ) ) )
    {
        return MB_ENOREG;
    }
    idx = ( USHORT )( usAddress - REG_HOLDING_START );

    if( xSemaphoreTake( xRegLock, pdMS_TO_TICKS( MB_REG_LOCK_WAIT_MS ) ) != pdTRUE )
        return MB_ETIMEDOUT;                    /* → 异常 06 SLAVE DEVICE BUSY */

    if( eMode == MB_REG_READ )
    {
        for( i = 0; i < usNRegs; i++ )
        {
            pucRegBuffer[2 * i]     = ( UCHAR )( usRegHoldingBuf[idx + i] >> 8 );
            pucRegBuffer[2 * i + 1] = ( UCHAR )( usRegHoldingBuf[idx + i] & 0xFF );
        }
    }
    else /* MB_REG_WRITE */
    {
        for( i = 0; i < usNRegs; i++ )
        {
            usRegHoldingBuf[idx + i] = ( USHORT )( ( ( USHORT )pucRegBuffer[2 * i] << 8 ) |
                                                     ( USHORT )pucRegBuffer[2 * i + 1] );
        }
    }

    /* 3) 放锁 */
    xSemaphoreGive( xRegLock );


    return MB_ENOERR;
  }








	
