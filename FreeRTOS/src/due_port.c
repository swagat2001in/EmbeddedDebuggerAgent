/*
 * Connects FreeRTOS to the Arduino SAM core on the Due.
 *
 * The core defines SVC_Handler and PendSV_Handler itself and only offers C hooks
 * from them. A hook can't be used for a context switch: built with -Og, the
 * core's handler pushes registers before calling it. So before main() runs, the
 * vector table is copied to RAM and those two entries are pointed straight at
 * the FreeRTOS handlers.
 */
#include <sam.h>

#include "FreeRTOS.h"
#include "task.h"

extern void vPortSVCHandler( void );
extern void xPortPendSVHandler( void );
extern void xPortSysTickHandler( void );

#define VECTOR_COUNT    ( 16 + PERIPH_COUNT_IRQn )

/* VTOR needs the table aligned to its size rounded up to a power of two. */
static uint32_t ulRamVectors[ VECTOR_COUNT ] __attribute__( ( aligned( 256 ) ) );

_Static_assert( sizeof( ulRamVectors ) <= 256, "vector table needs a larger alignment" );

__attribute__( ( constructor ) ) static void prvInstallHandlers( void )
{
    const uint32_t * pulFlashVectors = ( const uint32_t * ) SCB->VTOR;
    uint32_t i;

    for( i = 0; i < VECTOR_COUNT; i++ )
    {
        ulRamVectors[ i ] = pulFlashVectors[ i ];
    }

    ulRamVectors[ 16 + SVCall_IRQn ] = ( uint32_t ) vPortSVCHandler;
    ulRamVectors[ 16 + PendSV_IRQn ] = ( uint32_t ) xPortPendSVHandler;

    __DSB();
    SCB->VTOR = ( uint32_t ) ulRamVectors;
    __DSB();
}

/* Called by the core's SysTick_Handler every millisecond. Returning 0 lets the
 * core carry on counting for millis(). */
int sysTickHook( void )
{
    if( xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED )
    {
        xPortSysTickHandler();
    }

    return 0;
}
