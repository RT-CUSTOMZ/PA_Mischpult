/*
* Main Project: PA Mischpult
* Based on ATxMega256A3U µController
*
* Module: DMX_RX.c
* DMA based DMX receiver for DMX_USBIN (USARTC0 RX, PC2) and DMX_Directin (USARTC1 RX, PC6)
*
* DMA CH0 copies every received byte from the active USART into a frame buffer, no interrupt per byte.
* Break detection: the RX pin drives event channel 0, every edge restarts Timer C1.
* Compare A fires only after 60 µs without any edge (data has at most 40 µs), if the line is low
* at that moment a break is in progress and DMA is re-armed for start code + 512 channels.
* Three frame buffers (being written / newest complete / locked by reader) avoid tearing and copying.
*
*/

#include "dmx_rx.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>

//Timer C1 runs at 32 MHz / 8 = 4 MHz -> 0.25 µs per tick
#define DMX_RX_BREAK_TICKS	240			//60 µs without edge while low = break
#define DMX_RX_TIMEOUT		10			//10 x 100 ms without frame = signal lost
#define DMX_RX_NONE			0xFF

static uint8_t dmx_rx_frame[3][DMX_FRAME_SIZE];
static volatile uint8_t dmx_rx_write = 1;
static volatile uint8_t dmx_rx_latest = 0;
static volatile uint8_t dmx_rx_reading = DMX_RX_NONE;
static volatile uint8_t dmx_rx_seq;
static volatile uint8_t dmx_rx_age = DMX_RX_TIMEOUT;

static USART_t *dmx_rx_usart = &USARTC0;
static uint8_t dmx_rx_pin = PIN2_bm;


static void dmx_rx_stop(void)
{
	DMA.CH0.CTRLA &= ~DMA_CH_ENABLE_bm;
	while (DMA.CH0.CTRLB & DMA_CH_CHBUSY_bm);
	DMA.CH0.CTRLB |= DMA_CH_TRNIF_bm | DMA_CH_ERRIF_bm;
}


void dmx_rx_init(void)
{
	//Enable DMA controller
	DMA.CTRL |= DMA_ENABLE_bm;

	//Read always from the same USART data register, write the frame upwards
	DMA.CH0.ADDRCTRL = DMA_CH_SRCRELOAD_NONE_gc | DMA_CH_SRCDIR_FIXED_gc | DMA_CH_DESTRELOAD_NONE_gc | DMA_CH_DESTDIR_INC_gc;
	DMA.CH0.CTRLB = DMA_CH_TRNINTLVL_LO_gc;

	//Break detection timer, restarted by every edge on the RX pin via event channel 0
	TCC1.CTRLB = TC_WGMODE_NORMAL_gc;
	TCC1.PER = 0xFFFF;
	TCC1.CCA = DMX_RX_BREAK_TICKS;
	TCC1.CTRLD = TC_EVACT_RESTART_gc | TC_EVSEL_CH0_gc;
	TCC1.INTCTRLB = TC_CCAINTLVL_MED_gc;
	TCC1.CTRLA = TC_CLKSEL_DIV8_gc;

	dmx_rx_select(DMX_IN_USB);
}


void dmx_rx_select(uint8_t input)
{
	ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
	{
		dmx_rx_stop();

		if (input == DMX_IN_XLR)
		{
			dmx_rx_usart = &USARTC1;
			dmx_rx_pin = PIN6_bm;
			DMA.CH0.TRIGSRC = DMA_CH_TRIGSRC_USARTC1_RXC_gc;
			EVSYS.CH0MUX = EVSYS_CHMUX_PORTC_PIN6_gc;
		}
		else
		{
			dmx_rx_usart = &USARTC0;
			dmx_rx_pin = PIN2_bm;
			DMA.CH0.TRIGSRC = DMA_CH_TRIGSRC_USARTC0_RXC_gc;
			EVSYS.CH0MUX = EVSYS_CHMUX_PORTC_PIN2_gc;
		}

		DMA.CH0.SRCADDR0 = ((uint16_t)&dmx_rx_usart->DATA >> 0) & 0xFF;
		DMA.CH0.SRCADDR1 = ((uint16_t)&dmx_rx_usart->DATA >> 8) & 0xFF;
		DMA.CH0.SRCADDR2 = 0;

		//Keep the last frame but report no signal until the new input delivers one
		dmx_rx_age = DMX_RX_TIMEOUT;
	}
}


const uint8_t *dmx_rx_acquire(uint8_t *seq)
{
	const uint8_t *frame;

	ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
	{
		dmx_rx_reading = dmx_rx_latest;
		*seq = dmx_rx_seq;
	}
	frame = dmx_rx_frame[dmx_rx_reading];
	return frame;
}


void dmx_rx_release(void)
{
	dmx_rx_reading = DMX_RX_NONE;
}


_Bool dmx_rx_signal(void)
{
	return dmx_rx_age < DMX_RX_TIMEOUT;
}


void dmx_rx_tick(void)
{
	if (dmx_rx_age < DMX_RX_TIMEOUT) dmx_rx_age++;
}


//No edge for 60 µs: a low line means break, re-arm DMA for the following start code
ISR(TCC1_CCA_vect)
{
	uint8_t buf;
	uint16_t dest;

	if (PORTC.IN & dmx_rx_pin) return;

	dmx_rx_stop();

	//The framing error byte of the break may still sit in the receive buffer
	while (dmx_rx_usart->STATUS & USART_RXCIF_bm) (void)dmx_rx_usart->DATA;

	//Use the buffer that is neither the newest frame nor locked by the reader
	for (buf = 0; buf < 3; buf++)
	{
		if (buf != dmx_rx_latest && buf != dmx_rx_reading) break;
	}
	dmx_rx_write = buf;

	dest = (uint16_t)dmx_rx_frame[buf];
	DMA.CH0.DESTADDR0 = (dest >> 0) & 0xFF;
	DMA.CH0.DESTADDR1 = (dest >> 8) & 0xFF;
	DMA.CH0.DESTADDR2 = 0;
	DMA.CH0.TRFCNT = DMX_FRAME_SIZE;
	DMA.CH0.CTRLA = DMA_CH_ENABLE_bm | DMA_CH_SINGLE_bm | DMA_CH_BURSTLEN_1BYTE_gc;
}


//Start code and 512 channels received
ISR(DMA_CH0_vect)
{
	DMA.CH0.CTRLB |= DMA_CH_TRNIF_bm | DMA_CH_ERRIF_bm;

	//Only frames with the null start code carry dimmer data
	if (dmx_rx_frame[dmx_rx_write][0] == DMX_START_CODE)
	{
		dmx_rx_latest = dmx_rx_write;
		dmx_rx_seq++;
		dmx_rx_age = 0;
	}
}
