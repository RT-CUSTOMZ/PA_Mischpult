/*
* Main Project: PA Mischpult
* Based on ATxMega256A3U µController
*
* Module: DMX_TX.c
* Non-blocking DMX transmitter for DMX_PAOUT (USARTC0 TX, PC3) and DMX_STROBE (USARTC1 TX, PC7)
*
* Timer D0 runs the frame sequence for both outputs synchronously:
*   Overflow (every 25 ms) : swap committed buffers, disable TX, pull lines low -> break
*   Compare A (after 100 µs): release lines high -> mark after break
*   Compare B (MAB + 12 µs) : enable TX and let DMA CH2/CH3 send start code + 512 channels
* DMA is triggered by the USART data register empty flag, the CPU only handles 3 short ISRs per frame
*
*/

#include "dmx_tx.h"
#include <avr/io.h>
#include <avr/interrupt.h>

//Timer D0 runs at 32 MHz / 64 = 500 kHz -> 2 µs per tick
#define DMX_TX_PERIOD_TICKS	12500		//25 ms frame period = 40 frames per second
#define DMX_TX_BREAK_TICKS	50			//100 µs break (DMX minimum 88 µs)
#define DMX_TX_MAB_TICKS	6			//12 µs mark after break (DMX minimum 8 µs)

//Double buffer per output, the DMA always sends the front buffer
static uint8_t dmx_tx_frame[DMX_OUTPUTS][2][DMX_FRAME_SIZE];
static volatile uint8_t dmx_tx_front[DMX_OUTPUTS];
static volatile _Bool dmx_tx_pending[DMX_OUTPUTS];
static volatile _Bool dmx_tx_busy[DMX_OUTPUTS];

//Outputs taking part in the frame currently being started
static volatile uint8_t dmx_tx_pins;

static USART_t * const dmx_tx_usart[DMX_OUTPUTS] = {&USARTC0, &USARTC1};
static DMA_CH_t * const dmx_tx_dma[DMX_OUTPUTS] = {&DMA.CH2, &DMA.CH3};
static const uint8_t dmx_tx_pin[DMX_OUTPUTS] = {PIN3_bm, PIN7_bm};
static const uint8_t dmx_tx_trigger[DMX_OUTPUTS] = {DMA_CH_TRIGSRC_USARTC0_DRE_gc, DMA_CH_TRIGSRC_USARTC1_DRE_gc};


void dmx_tx_init(void)
{
	uint8_t out;

	//Route both output SP3T switches to the µController TX pins
	PORTE.OUTSET = PIN6_bm;											//DMX_PAOUT_CTRL1 high
	PORTE.OUTCLR = PIN7_bm;											//DMX_PAOUT_CTRL2 low
	PORTE.OUTSET = PIN4_bm;											//DMX_STROBE_CTRL1 high
	PORTE.OUTCLR = PIN5_bm;											//DMX_STROBE_CTRL2 low

	//TX pins are outputs idling high, the port value drives the line while TX is disabled
	PORTC.OUTSET = PIN3_bm | PIN7_bm;
	PORTC.DIRSET = PIN3_bm | PIN7_bm;

	//Enable DMA controller
	DMA.CTRL |= DMA_ENABLE_bm;

	for (out = 0; out < DMX_OUTPUTS; out++)
	{
		DMA_CH_t *dma = dmx_tx_dma[out];

		//Increment through the frame, write always to the same USART data register
		dma->ADDRCTRL = DMA_CH_SRCRELOAD_NONE_gc | DMA_CH_SRCDIR_INC_gc | DMA_CH_DESTRELOAD_NONE_gc | DMA_CH_DESTDIR_FIXED_gc;
		dma->TRIGSRC = dmx_tx_trigger[out];
		dma->DESTADDR0 = ((uint16_t)&dmx_tx_usart[out]->DATA >> 0) & 0xFF;
		dma->DESTADDR1 = ((uint16_t)&dmx_tx_usart[out]->DATA >> 8) & 0xFF;
		dma->DESTADDR2 = 0;
		//Transaction complete interrupt marks the output as idle
		dma->CTRLB = DMA_CH_TRNINTLVL_LO_gc;

		dmx_tx_frame[out][0][0] = DMX_START_CODE;
		dmx_tx_frame[out][1][0] = DMX_START_CODE;
	}

	//Frame timer
	TCD0.CTRLB = TC_WGMODE_NORMAL_gc;
	TCD0.PER = DMX_TX_PERIOD_TICKS - 1;
	TCD0.CCA = DMX_TX_BREAK_TICKS;
	TCD0.INTCTRLA = TC_OVFINTLVL_MED_gc;
	TCD0.INTCTRLB = TC_CCAINTLVL_MED_gc;
	TCD0.CTRLA = TC_CLKSEL_DIV64_gc;
}


_Bool dmx_tx_ready(uint8_t out)
{
	return !dmx_tx_pending[out];
}


uint8_t *dmx_tx_back(uint8_t out)
{
	return dmx_tx_frame[out][dmx_tx_front[out] ^ 1];
}


void dmx_tx_commit(uint8_t out)
{
	dmx_tx_back(out)[0] = DMX_START_CODE;
	dmx_tx_pending[out] = 1;
}


//Frame start: generate break on all idle outputs
ISR(TCD0_OVF_vect)
{
	uint8_t out;
	uint8_t pins = 0;

	for (out = 0; out < DMX_OUTPUTS; out++)
	{
		//Skip an output whose last frame is still being sent
		if (dmx_tx_busy[out]) continue;

		if (dmx_tx_pending[out])
		{
			dmx_tx_front[out] ^= 1;
			dmx_tx_pending[out] = 0;
		}
		//Disable TX to gain control over the port pin
		dmx_tx_usart[out]->CTRLB &= ~USART_TXEN_bm;
		pins |= dmx_tx_pin[out];
	}

	//Disabling TX turns the TxD pin into an input in hardware, so latch low and make it an output again
	PORTC.OUTCLR = pins;
	PORTC.DIRSET = pins;
	dmx_tx_pins = pins;
}


//End of break: release lines and time the mark after break
ISR(TCD0_CCA_vect)
{
	PORTC.OUTSET = dmx_tx_pins;

	//Measure MAB from now so a delayed ISR can never shorten it
	TCD0.CCB = TCD0.CNT + DMX_TX_MAB_TICKS;
	TCD0.INTFLAGS = TC0_CCBIF_bm;
	TCD0.INTCTRLB |= TC_CCBINTLVL_MED_gc;
}


//End of mark after break: start code and channel data via DMA
ISR(TCD0_CCB_vect)
{
	uint8_t out;

	TCD0.INTCTRLB &= ~TC0_CCBINTLVL_gm;

	for (out = 0; out < DMX_OUTPUTS; out++)
	{
		if (!(dmx_tx_pins & dmx_tx_pin[out])) continue;

		DMA_CH_t *dma = dmx_tx_dma[out];
		uint16_t src = (uint16_t)dmx_tx_frame[out][dmx_tx_front[out]];

		dmx_tx_busy[out] = 1;
		dma->SRCADDR0 = (src >> 0) & 0xFF;
		dma->SRCADDR1 = (src >> 8) & 0xFF;
		dma->SRCADDR2 = 0;
		dma->TRFCNT = DMX_FRAME_SIZE;
		dmx_tx_usart[out]->CTRLB |= USART_TXEN_bm;
		dma->CTRLA = DMA_CH_ENABLE_bm | DMA_CH_SINGLE_bm | DMA_CH_BURSTLEN_1BYTE_gc;
	}
}


//PA frame handed over to the USART completely
ISR(DMA_CH2_vect)
{
	DMA.CH2.CTRLB |= DMA_CH_TRNIF_bm;
	dmx_tx_busy[DMX_OUT_PA] = 0;
}


//Strobe frame handed over to the USART completely
ISR(DMA_CH3_vect)
{
	DMA.CH3.CTRLB |= DMA_CH_TRNIF_bm;
	dmx_tx_busy[DMX_OUT_STROBE] = 0;
}
