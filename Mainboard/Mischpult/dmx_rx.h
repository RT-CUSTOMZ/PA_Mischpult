/*
* Main Project: PA Mischpult
* Based on ATxMega256A3U µController
*
* Module: DMX_RX.h
* Declarations for the DMA based DMX receiver
* Receives either DMX_USBIN (USARTC0 RX, PC2) or DMX_Directin (USARTC1 RX, PC6)
*
*/

#ifndef DMX_RX_H_
#define DMX_RX_H_

#include <stdint.h>
#include "dmx_tx.h"

//Input selection
enum{DMX_IN_USB, DMX_IN_XLR};

void dmx_rx_init(void);

//Switch reception to another input, the last received frame is kept
void dmx_rx_select(uint8_t input);

//Lock the newest complete frame for reading: frame[1] = DMX channel 1 ... frame[512] = DMX channel 512
//seq is incremented with every new frame, release the frame again with dmx_rx_release()
const uint8_t *dmx_rx_acquire(uint8_t *seq);
void dmx_rx_release(void);

//1 while frames arrive, 0 after 1 s without a valid frame
_Bool dmx_rx_signal(void);

//Signal timeout bookkeeping, call every 100 ms
void dmx_rx_tick(void);

#endif /* DMX_RX_H_ */
