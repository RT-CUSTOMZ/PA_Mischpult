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
* Module: DMX.h
* Settings of the DMX page and DMX input selection
*
*/

#ifndef DMX_H_
#define DMX_H_

#include <stdint.h>

//Input selection buttons
void dmx_internal(void);
void dmx_external(void);

//USB DMX interface on the setup page
void dmx_select_internal_usb_mux(unsigned int source);
enum{MADRIX,FTDI};

//Sliders on the DMX page
void level_brightness(unsigned char slider);
void level_red(unsigned char slider);
void level_blue(unsigned char slider);
void level_green(unsigned char slider);
void frequency(unsigned char slider);

extern unsigned char internal_dmx_source;

extern unsigned char global_brightness;
extern unsigned char global_red;
extern unsigned char global_blue;
extern unsigned char global_green;
extern unsigned char global_frequency;	

extern _Bool toogle_red;
extern _Bool toogle_green;
extern _Bool toogle_blue;
extern _Bool toogle_solid;
extern _Bool toogle_worklight;

#endif /* DMX_H_ */