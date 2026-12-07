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
* Module: DMX.c
* Settings of the DMX page set by the touch screen and selection of the DMX input
* Transmission, reception and frame generation are handled in dmx_tx.c, dmx_rx.c and dmx_compose.c
*
*/


#include "dmx.h"
#include "dmx_rx.h"
#include <avr/io.h>

unsigned char global_brightness = 100;
unsigned char global_red = 0;
unsigned char global_blue = 0;
unsigned char global_green = 0;
unsigned char global_frequency = 100;

_Bool toogle_red = 0;
_Bool toogle_green = 0;
_Bool toogle_blue = 0;
_Bool toogle_solid = 0;
_Bool toogle_worklight = 0;

//Button code of the selected USB DMX interface on the setup page
unsigned char internal_dmx_source=240;


//USB button: receive DMX_USBIN
void dmx_internal()
{
	dmx_rx_select(DMX_IN_USB);
}

void dmx_select_internal_usb_mux(unsigned int source)
{
	//If FTDI open DMX is selected use internal FTDI chip as DMX source and set MUX accordingly
	if(source)
	{
		internal_dmx_source = 242;
		PORTA.OUTCLR = PIN0_bm;
	}
	//Madrix NEO dongle shall be used as internal DMX source
	else
	{
		internal_dmx_source = 240;
		PORTA.OUTSET = PIN0_bm;
	}
}


//XLR button: receive DMX_Directin
void dmx_external()
{
	dmx_rx_select(DMX_IN_XLR);
}


void level_brightness(uint8_t slider)
{
	global_brightness = slider;
}


void level_red(uint8_t slider)
{
	global_red = slider;
}


void level_blue(uint8_t slider)
{
	global_blue = slider;
}


void level_green(uint8_t slider)
{
	global_green = slider;
}


void frequency(uint8_t slider)
{
	global_frequency = slider;
}
