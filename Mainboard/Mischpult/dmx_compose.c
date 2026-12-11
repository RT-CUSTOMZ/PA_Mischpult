/*
* Main Project: PA Mischpult
* Based on ATxMega256A3U µController
*
* Module: DMX_COMPOSE.c
* Builds the frame for DMX_PAOUT once per output frame (25 ms), DMX_STROBE always mirrors it
*
* Work light : all channels at master level
* Effect held: the received frame with the scope flashing
*              (Strobe = current colors, Puke = random color per pixel, Flash = full white), independent of Link
* Link on    : the received frame with the scope set to the generated color
* Otherwise  : the received frame unchanged
* Scope      : Group = the defined addresses of the PA elements (dmx_patch),
*              Global = the whole DMX universe as R-G-B pixels from channel 1
*
*/

#include "dmx_compose.h"
#include "dmx_rx.h"
#include "dmx.h"
#include "draw.h"
#include <avr/io.h>
#include <string.h>
#include <math.h>

//Patched fixtures, all are chains of R-G-B pixels
typedef struct
{
	uint16_t address;
	uint8_t pixels;
} dmx_fixture_t;

static const dmx_fixture_t dmx_patch[] =
{
	{297, 1},		//Flasher
	{300, 3},		//Top links oben
	{309, 3},		//Top links unten
	{318, 3},		//Top rechts oben
	{327, 3},		//Top rechts unten
	{336, 5},		//Bass links linkes Seitenteil
	{351, 4},		//Bass links Front
	{363, 5},		//Bass links rechtes Seitenteil
	{378, 5},		//Bass rechts linkes Seitenteil
	{393, 4},		//Bass rechts Front
	{405, 5},		//Bass rechts rechtes Seitenteil
	{420, 5},		//SubSub links obere Beleuchtung
	{435, 1},		//SubSub links Frontbeleuchtung
	{438, 5},		//SubSub rechts obere Beleuchtung
	{453, 1},		//SubSub rechts Frontbeleuchtung
};

#define DMX_PATCH_COUNT		(sizeof(dmx_patch) / sizeof(dmx_patch[0]))
#define DMX_SLIDER_MAX		127

//Puke colors as bit masks: bit 0 = red, bit 1 = green, bit 2 = blue
static const uint8_t dmx_puke_colors[7] = {1, 2, 4, 3, 6, 5, 7};

static uint8_t dmx_scope = DMX_SCOPE_GROUP;
static uint8_t dmx_effect = DMX_FX_NONE;
static _Bool dmx_effect_start;

//Strobe phases, one full 16 bit turn is one strobe period
static uint16_t dmx_strobe_phase;
static uint16_t dmx_effect_phase;
static uint16_t dmx_strobe_step;
static uint8_t dmx_strobe_slider = 0xFF;

static uint16_t dmx_random = 1;


void dmx_compose_scope(uint8_t scope)
{
	dmx_scope = scope;
}


uint8_t dmx_compose_get_scope(void)
{
	return dmx_scope;
}


void dmx_compose_effect(uint8_t effect)
{
	if (effect != DMX_FX_NONE && effect != dmx_effect)
	{
		//First frame of a new effect flashes immediately, timers give a different random start every time
		dmx_effect_start = 1;
		dmx_effect_phase = 0;
		dmx_random ^= TCD0.CNT ^ (TCC1.CNT << 3);
		if (dmx_random == 0) dmx_random = 1;
	}
	dmx_effect = effect;
}


//Slider 0..127 to DMX 0..255, scaled by the master slider
static uint8_t dmx_level(uint8_t slider)
{
	uint16_t value = (uint16_t)slider * 255 / DMX_SLIDER_MAX;

	return (uint8_t)(value * global_brightness / DMX_SLIDER_MAX);
}


//Phase step per 25 ms frame for 1..20 Hz, exponential over the frequency slider
static uint16_t dmx_strobe_increment(void)
{
	if (global_frequency != dmx_strobe_slider)
	{
		dmx_strobe_slider = global_frequency;
		dmx_strobe_step = (uint16_t)(1638.4 * pow(20.0, (double)global_frequency / DMX_SLIDER_MAX));
	}
	return dmx_strobe_step;
}


//16 bit xorshift pseudo random number
static uint16_t dmx_rand(void)
{
	dmx_random ^= dmx_random << 7;
	dmx_random ^= dmx_random >> 9;
	dmx_random ^= dmx_random << 8;
	return dmx_random;
}


//Write R-G-B pixels into a range of channels, a new random puke color per pixel if puke_level is not 0
static void dmx_fill_range(uint8_t *channel, uint16_t count, const uint8_t *rgb, uint8_t puke_level)
{
	uint8_t color[3] = {rgb[0], rgb[1], rgb[2]};
	uint8_t c = 0;

	while (count--)
	{
		if (c == 0 && puke_level)
		{
			uint8_t mask = dmx_puke_colors[((dmx_rand() & 0xFF) * 7) >> 8];

			color[0] = (mask & 1) ? puke_level : 0;
			color[1] = (mask & 2) ? puke_level : 0;
			color[2] = (mask & 4) ? puke_level : 0;
		}
		*channel++ = color[c];
		if (++c == 3) c = 0;
	}
}


//Write R-G-B pixels into the scope: Group = all defined addresses, Global = the whole universe from channel 1 (511 = R, 512 = G)
static void dmx_paint(uint8_t *frame, uint8_t red, uint8_t green, uint8_t blue, uint8_t puke_level)
{
	const uint8_t rgb[3] = {red, green, blue};
	uint8_t i;

	if (dmx_scope == DMX_SCOPE_GLOBAL)
	{
		dmx_fill_range(&frame[1], DMX_CHANNELS, rgb, puke_level);
		return;
	}
	for (i = 0; i < DMX_PATCH_COUNT; i++)
	{
		dmx_fill_range(&frame[dmx_patch[i].address], dmx_patch[i].pixels * 3, rgb, puke_level);
	}
}


//Write one color into every pixel of the scope
static void dmx_fill(uint8_t *frame, uint8_t red, uint8_t green, uint8_t blue)
{
	dmx_paint(frame, red, green, blue, 0);
}


//Write a random puke color into every pixel of the scope
static void dmx_fill_random(uint8_t *frame, uint8_t level)
{
	dmx_paint(frame, 0, 0, 0, level);
}


//Base color from the R/G/B sliders and buttons, steady with Solid, otherwise strobing with 50 % duty cycle
static void dmx_generate(uint8_t *frame)
{
	dmx_strobe_phase += dmx_strobe_increment();

	if (toogle_solid || dmx_strobe_phase < 0x8000)
	{
		dmx_fill(frame, toogle_red ? dmx_level(global_red) : 0, toogle_green ? dmx_level(global_green) : 0, toogle_blue ? dmx_level(global_blue) : 0);
	}
	else
	{
		dmx_fill(frame, 0, 0, 0);
	}
}


//Held effect button: one 25 ms flash per strobe period, dark in between
static void dmx_generate_effect(uint8_t *frame)
{
	uint16_t last = dmx_effect_phase;
	_Bool flash;

	dmx_effect_phase += dmx_strobe_increment();
	flash = dmx_effect_start || dmx_effect_phase < last;
	dmx_effect_start = 0;

	if (!flash)
	{
		dmx_fill(frame, 0, 0, 0);
	}
	else if (dmx_effect == DMX_FX_FLASH)
	{
		dmx_fill(frame, 255, 255, 255);
	}
	else if (dmx_effect == DMX_FX_PUKE)
	{
		dmx_fill_random(frame, dmx_level(DMX_SLIDER_MAX));
	}
	else
	{
		uint8_t red = toogle_red ? dmx_level(global_red) : 0;
		uint8_t green = toogle_green ? dmx_level(global_green) : 0;
		uint8_t blue = toogle_blue ? dmx_level(global_blue) : 0;

		//No color selected or all color sliders at 0: strobe white at master level instead of black
		if (!red && !green && !blue)
		{
			red = green = blue = dmx_level(DMX_SLIDER_MAX);
		}
		dmx_fill(frame, red, green, blue);
	}
}


void dmx_compose(void)
{
	uint8_t *pa;
	uint8_t *strobe;

	//Both back buffers become free once per output frame
	if (!dmx_tx_ready(DMX_OUT_PA) || !dmx_tx_ready(DMX_OUT_STROBE)) return;

	pa = dmx_tx_back(DMX_OUT_PA);
	strobe = dmx_tx_back(DMX_OUT_STROBE);

	if (toogle_worklight)
	{
		memset(pa + 1, dmx_level(DMX_SLIDER_MAX), DMX_CHANNELS);
	}
	else
	{
		uint8_t seq;
		const uint8_t *input = dmx_rx_acquire(&seq);

		memcpy(pa + 1, input + 1, DMX_CHANNELS);
		dmx_rx_release();

		if (dmx_effect != DMX_FX_NONE)
		{
			dmx_generate_effect(pa);
		}
		else if (selected_linked)
		{
			dmx_generate(pa);
		}
	}

	//DMX_STROBE mirrors DMX_PAOUT
	memcpy(strobe + 1, pa + 1, DMX_CHANNELS);

	dmx_tx_commit(DMX_OUT_PA);
	dmx_tx_commit(DMX_OUT_STROBE);
}
