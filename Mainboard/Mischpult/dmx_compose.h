/*
* Main Project: PA Mischpult
* Based on ATxMega256A3U µController
*
* Module: DMX_COMPOSE.h
* Declarations for building the DMX output frames from received data and the display settings
*
*/

#ifndef DMX_COMPOSE_H_
#define DMX_COMPOSE_H_

#include <stdint.h>
#include "dmx_tx.h"

//Effects active while the corresponding button is held
enum{DMX_FX_NONE, DMX_FX_STROBE, DMX_FX_PUKE, DMX_FX_FLASH};

//Build the next output frames, call from the main loop as often as possible
void dmx_compose(void);

//Output that receives the generated colors while Link is on (DMX_OUT_PA or DMX_OUT_STROBE)
void dmx_compose_target(uint8_t out);
uint8_t dmx_compose_get_target(void);

//Start an effect on button press (DMX_FX_STROBE, DMX_FX_PUKE, DMX_FX_FLASH), DMX_FX_NONE on release
void dmx_compose_effect(uint8_t effect);

#endif /* DMX_COMPOSE_H_ */
