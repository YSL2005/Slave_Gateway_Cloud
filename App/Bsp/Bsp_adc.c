/**
 * @file    Bsp_adc.c
 * @brief   板级 ADC 实现。
 */
#include "Bsp_adc.h"

#include "adc.h"            /* hadc1（CubeMX 生成）*/

bool Bsp_Adc_StartDma( uint32_t * pBuf, uint16_t length )
{
    if( ( pBuf == NULL ) || ( length == 0U ) )
    {
        return false;
    }

    return ( HAL_ADC_Start_DMA( &hadc1, pBuf, ( uint32_t ) length ) == HAL_OK );
}

void Bsp_Adc_Stop( void )
{
    ( void ) HAL_ADC_Stop_DMA( &hadc1 );
}
