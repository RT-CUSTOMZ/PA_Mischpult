/*
* Main Project: PA Mischpult
* Based on ATxMega256A3U µController
*
* Module: DMX_TX.h
* Declarations for the non-blocking DMX transmitter
* Drives DMX_PAOUT (USARTC0 TX, PC3) and DMX_STROBE (USARTC1 TX, PC7)
*
*/

#ifndef DMX_TX_H_
#define DMX_TX_H_

#include <stdint.h>

//DMX frame layout: slot 0 is the start code, slots 1..512 are the channels
#define DMX_START_CODE		0x00
#define DMX_CHANNELS		512
#define DMX_FRAME_SIZE		(DMX_CHANNELS + 1)

//Output indices
enum{DMX_OUT_PA, DMX_OUT_STROBE, DMX_OUTPUTS};

void dmx_tx_init(void);

//Returns 1 if the back buffer of an output may be written
_Bool dmx_tx_ready(uint8_t out);

//Back buffer of an output: frame[1] = DMX channel 1 ... frame[512] = DMX channel 512
uint8_t *dmx_tx_back(uint8_t out);

//Hand the back buffer over to the transmitter, it is sent from the next frame on
void dmx_tx_commit(uint8_t out);

#endif /* DMX_TX_H_ */
