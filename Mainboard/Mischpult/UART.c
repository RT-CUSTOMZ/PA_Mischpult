/*        _         _             _       _                  _          _            _            _   _            _
*         /\ \      /\ \         /\ \     /\_\               / /\       /\ \         /\ \         /\_\/\_\ _      /\ \
*        /  \ \     \_\ \       /  \ \   / / /         _    / /  \      \_\ \       /  \ \       / / / / //\_\   /  \ \
*       / /\ \ \    /\__ \     / /\ \ \  \ \ \__      /\_\ / / /\ \__   /\__ \     / /\ \ \     /\ \/ \ \/ / /__/ /\ \ \
*      / / /\ \_\  / /_ \ \   / / /\ \ \  \ \___\    / / // / /\ \___\ / /_ \ \   / / /\ \ \   /  \____\__/ //___/ /\ \ \
*     / / /_/ / / / / /\ \ \ / / /  \ \_\  \__  /   / / / \ \ \ \/___// / /\ \ \ / / /  \ \_\ / /\/________/ \___\/ / / /
*    / / /__\/ / / / /  \/_// / /    \/_/  / / /   / / /   \ \ \     / / /  \/_// / /   / / // / /\/_// / /        / / /
*   / / /_____/ / / /      / / /          / / /   / / /_    \ \ \   / / /      / / /   / / // / /    / / /        / / /    _
*  / / /\ \ \  / / /      / / /________  / / /___/ / //_/\__/ / /  / / /      / / /___/ / // / /    / / /         \ \ \__/\_\
* / / /  \ \ \/_/ /      / / /_________\/ / /____\/ / \ \/___/ /  /_/ /      / / /____\/ / \/_/    / / /           \ \___\/ /
* \/_/    \_\/\_\/       \/____________/\/_________/   \_____\/   \_\/       \/_________/          \/_/             \/___/_/
*
*
* Main Project: PA Mischpult
* Based on ATxMega256A3U µController
*
* Module: UART.c
* Configurations of ATxMega UART Modules
*/

#include <stdlib.h>
#include <avr/io.h>


void UsartC0_init(void){
	
	//configure USARTC0 for DMX
	// Pin from USARTC0 TxD C3 set to output
	PORTC.DIRSET = PIN3_bm;
	// Pin from USARTC0 TxD C3 to high
	PORTC.OUTSET = PIN3_bm;
	// Pin from USARTC0 RxD C2 set to input
	PORTC.DIRCLR = PIN2_bm;
	// Asynchronous Modus
	USARTC0.CTRLC = (USARTC0.CTRLC & ~USART_CMODE_gm ) | USART_CMODE_ASYNCHRONOUS_gc;
	// No parity
	USARTC0.CTRLC = (USARTC0.CTRLC & ~USART_PMODE_gm ) | USART_PMODE_DISABLED_gc;
	// 8 data bits
	USARTC0.CTRLC = (USARTC0.CTRLC & ~USART_CHSIZE_gm ) | USART_CHSIZE_8BIT_gc;
	// 2 stop bits
	USARTC0.CTRLC = (USARTC0.CTRLC & ~USART_SBMODE_bm) | (0x01<<3);
	// 250 kBaud
	USARTC0.BAUDCTRLA = 07;
	// 250 kBaud
	USARTC0.BAUDCTRLB =(0 << USART_BSCALE0_bp)|(07 >> 8);
	// No RX interrupt, received bytes are fetched by DMA (dmx_rx.c)
	USARTC0.CTRLA = (USARTC0.CTRLA & ~USART_RXCINTLVL_gm) | USART_RXCINTLVL_OFF_gc;
	// activate USARTC0
	USARTC0.CTRLB = USART_TXEN_bm | USART_RXEN_bm;
}

void UsartC1_init(void){
	
	//configure USARTC1 for DMX
	// Pin from USARTC1 TxD C7 set to output
	PORTC.DIRSET = PIN7_bm;
	// Pin from USARTC1 TxD C7 to high
	PORTC.OUTSET = PIN7_bm;
	// Pin from USARTC1 RxD C6 set to input
	PORTC.DIRCLR = PIN6_bm;
	// Asynchronous Modus
	USARTC1.CTRLC = (USARTC1.CTRLC & ~USART_CMODE_gm ) | USART_CMODE_ASYNCHRONOUS_gc;
	// No parity
	USARTC1.CTRLC = (USARTC1.CTRLC & ~USART_PMODE_gm ) | USART_PMODE_DISABLED_gc;
	// 8 data bits
	USARTC1.CTRLC = (USARTC1.CTRLC & ~USART_CHSIZE_gm ) | USART_CHSIZE_8BIT_gc;
	// 2 stop bits
	USARTC1.CTRLC = (USARTC1.CTRLC & ~USART_SBMODE_bm) | (0x01<<3);
	// 250 kBaud
	USARTC1.BAUDCTRLA = 07;
	// 250 kBaud
	USARTC1.BAUDCTRLB =(0 << USART_BSCALE0_bp)|(07 >> 8);
	// No RX interrupt, received bytes are fetched by DMA (dmx_rx.c)
	USARTC1.CTRLA = (USARTC1.CTRLA & ~USART_RXCINTLVL_gm) | USART_RXCINTLVL_OFF_gc;
	// activate USARTC1
	USARTC1.CTRLB = USART_TXEN_bm | USART_RXEN_bm;
}