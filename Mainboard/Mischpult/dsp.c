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
* Module: dsp.c
* Everything related to DSP communication
* Processing volume and source selection
* Reading and processing VU and spectrum informations
*
*/

#include "twi_master_driver.h"
#include "dsp.h"
#include "display.h"
#include "draw.h"
#include <util/delay.h>

//Look-Up Table for Volume Control
const uint32_t lut_volume[115] =
{	0x07ECA9CD,		//0 
	0x07100C4D,
	0x064B6CAD,
	0x059C2F01,
	0x05000000,
	0x0474CD1B,
	0x04000000,
	0x038A2BAC,
	0x0327A01A,
	0x02CFCC01,
	0x02818508,
	0x023BC147,
	0x02000000,
	0x01C62940,
	0x0194C583,
	0x0168C0C5,
	0x0141857E,
	0x011E8E6A,
	0x00F11B69,
	0x00D6E30C,
	0x00CADDC7,
	0x00B4CE07,
	0x00A12477,
	0x008F9E4C,
	0x00800000,		//24 = 0dB
	0x00721482,
	0x0065AC8C,
	0x005A9DF7,
	0x0050C335,
	0x0047FACC,
	0x00400000,
	0x00392CED,
	0x0032F52C,
	0x002D6A86,
	0x00287A26,
	0x00241346,
	0x00200000,
	0x001CA7D7,
	0x00198A13,
	0x0016C310,
	0x00144960,
	0x0012149A,
	0x00100000,
	0x000E5CA1,
	0x000CCCCC,
	0x000B6873,
	0x000A2ADA,
	0x00090FCB,
	0x00080000,
	0x000732AE,
	0x00066A4A,
	0x0005B7B1,
	0x00051884,
	0x00048AA7,
	0x00040000,
	0x00039B87,
	0x00033718,
	0x0002DD95,
	0x00028DCE,
	0x000246B4,
	0x00020000,
	0x0001CEDC,
	0x00019C86,
	0x00016FA9,
	0x000147AE,
	0x0001240B,
	0x00010000,
	0x0000E7FA,
	0x0000CEC0,
	0x0000B844,
	0x0000A43A,
	0x0000925E,
	0x00008000,
	0x00007443,
	0x0000679F,
	0x00005C5A,
	0x0000524F,
	0x0000495B,
	0x00004000,
	0x00003A45,
	0x000033EF,
	0x00002E49,
	0x00002940,
	0x000024C4,
	0x00002000,
	0x00001D34,
	0x00001A07,
	0x00001732,
	0x000014AC,
	0x0000126D,
	0x00001000,
	0x00000EA3,
	0x00000D0B,
	0x00000BA0,
	0x00000A5C,
	0x00000800,
	0x00000689,
	0x00000531,
	0x00000400,
	0x00000346,
	0x0000029A,
	0x00000200,
	0x000001A4,
	0x0000014D,
	0x00000109,
	0x000000D2,
	0x000000A7,
	0x00000084,
	0x00000069,
	0x00000053,
	0x00000042,
	0x00000034,
	0x0000002A,
	0x00000021,
	0x0000001A,
};

#define VOLUME_STEPS		(sizeof(lut_volume) / sizeof(lut_volume[0]))	//115 entries, index 0 = loudest
#define VOLUME_QUIETEST		(VOLUME_STEPS - 1)								//-110 dB
#define VOLUME_0DB			24												//Index of 0 dB
#define VOLUME_FADE_STEP	4												//LUT entries per fade step
#define VOLUME_RAMP_TICKS	5												//Volume keys step every 5 x 100 ms

static uint8_t mute_index = VOLUME_0DB;										//Volume to restore when unmuting
static int8_t ramp_direction;												//Held volume key: 1 = louder, -1 = quieter, 0 = none
static uint8_t ramp_ticks;


//Read a 32 bit register of the DSP, MSB first
static uint32_t dsp_read32(uint8_t reg)
{
	uint32_t value = 0;
	uint8_t i;

	if (!TWI_MasterWriteRead(&twiDSP, TWI_SLAVE_DSP_W, &reg, 1, 4)) return 0;
	for (i = 0; i < 4; i++)
	{
		value = (value << 8) | twiDSP.readData[i];
	}
	return value;
}


//Write a 32 bit register of the DSP, MSB first
static void dsp_write32(uint8_t reg, uint32_t value)
{
	uint8_t buf[5] = {reg, value >> 24, value >> 16, value >> 8, value};

	TWI_MasterWriteRead(&twiDSP, TWI_SLAVE_DSP_W, buf, 5, 0);
}


//LUT index of a DSP volume value: the first entry that is not louder than the value
static uint8_t volume_index(uint32_t value)
{
	uint8_t i;

	for (i = 0; i < VOLUME_QUIETEST; i++)
	{
		if (lut_volume[i] <= value) break;
	}
	return i;
}


static uint8_t volume_read_index(void)
{
	return volume_index(dsp_read32(volreg));
}


static void volume_write_index(uint8_t index)
{
	if (index > VOLUME_QUIETEST) index = VOLUME_QUIETEST;
	dsp_write32(volreg, lut_volume[index]);
}


//Fade the master volume from one LUT index to another in steps of VOLUME_FADE_STEP
static void volume_fade(uint8_t from, uint8_t to)
{
	int16_t index = from;
	int8_t step = (to > from) ? VOLUME_FADE_STEP : -VOLUME_FADE_STEP;

	while (index != to)
	{
		index += step;
		if ((step > 0 && index > to) || (step < 0 && index < to)) index = to;
		volume_write_index(index);
	}
}


//Switch the audio input: fade out, switch the external mux and the DSP mux, fade back in
void switchdspinput(uint8_t int_channel, uint8_t ext_channel)
{
	uint8_t volume = volume_read_index();

	volume_fade(volume, VOLUME_QUIETEST);

	switch(ext_channel)			//Here we switch the external Mux switches
	{
		case 2:
		PORTD.OUTSET = PIN0_bm;
		PORTD.OUTCLR = PIN1_bm;
		break;

		case 3: //USB
		PORTD.OUTCLR = PIN0_bm;
		PORTD.OUTSET = PIN1_bm;
		break;

		case 4:
		PORTD.OUTSET = PIN0_bm;
		PORTD.OUTSET = PIN1_bm;
		break;

		default:
		PORTD.OUTCLR = PIN0_bm;
		PORTD.OUTCLR = PIN1_bm;
		break;
	}

	//Switch to selected input channel via dsp internal mux switch
	dsp_write32(muxreg, int_channel);

	volume_fade(VOLUME_QUIETEST, volume);
}


//Master volume as bar graph value 1 (quietest) .. 115 (loudest)
uint8_t readmastervolume(void)
{
	return VOLUME_STEPS - volume_read_index();
}


//Set master volume from the bar graph value 1 (quietest) .. 115 (loudest)
void setmastervolume(uint8_t level)
{
	if (level < 1) level = 1;
	if (level > VOLUME_STEPS) level = VOLUME_STEPS;
	volume_write_index(VOLUME_STEPS - level);
}


void vumeter(unsigned char update_on)
{
	dsp_write32(DSP_REG_VU, 0x00800000);						//Enable the vu meter
	_delay_ms(1);												//Give the DSP some time to sample the values internaly

	if (TWI_MasterWriteRead(&twiDSP, TWI_SLAVE_DSP_W, (uint8_t[]){DSP_REG_VU}, 1, 4) && update_on)
	{
		eDIP_BA(21,twiDSP.readData[0]);							//Set bar graph left channel to vu meter read value
		eDIP_BA(22,twiDSP.readData[1]);							//Set bar graph right channel to vu meter read value
	}

	dsp_write32(DSP_REG_VU, 0);									//Disable the vu meter
}


void spectrum(unsigned char update_on)
{
	uint8_t i;

	dsp_write32(DSP_REG_SPECTRUM, 0x00800000);					//Enable the spectrum analysis
	_delay_ms(1);												//Give the DSP some time to sample the values internaly

	//14 values: first 7 bytes left channel, last 7 bytes right channel
	if (TWI_MasterWriteRead(&twiDSP, TWI_SLAVE_DSP_W, (uint8_t[]){DSP_REG_SPECTRUM}, 1, 16) && update_on)
	{
		for (i = 0; i < 14; i++)
		{
			eDIP_BA(i + 1, twiDSP.readData[i]);
		}
	}

	dsp_write32(DSP_REG_SPECTRUM, 0);							//Disable the spectrum analysis
}


void mute(uint8_t mute_on_off)
{
	if (mute_on_off)
	{
		mute_index = volume_read_index();						//Remember the volume for unmuting
		volume_fade(mute_index, VOLUME_QUIETEST);
		clear_area(2,145,90,165);								//Clear all level information before writing new values
		show_mute();											//write "Muted" as level information while mute is on
	}
	else
	{
		volume_fade(volume_read_index(), mute_index);
		update_levels();										//And also restore the volume information and slider
	}
}


//Volume key pressed (1 = louder, -1 = quieter) or released (0), the first step happens immediately
void volume_ramp(int8_t direction)
{
	ramp_direction = direction;
	ramp_ticks = 0;
	if (direction) volume_task();
}


//Call every 100 ms: steps the volume while a volume key is held
void volume_tick(void)
{
	if (ramp_direction && ++ramp_ticks >= VOLUME_RAMP_TICKS)
	{
		ramp_ticks = 0;
		volume_task();
	}
}


//One step of the held volume key
void volume_task(void)
{
	uint8_t index = volume_read_index();

	if (ramp_direction > 0 && index > 0)
	{
		volume_write_index(index - 1);
	}
	else if (ramp_direction < 0 && index < VOLUME_QUIETEST)
	{
		volume_write_index(index + 1);
	}
	else
	{
		return;
	}
	update_levels();
}
