/*
* Main Project: PA Mischpult
* Based on ATxMega256A3U µController
*
* Module: DMX_COMPOSE.c
* Builds the frames for DMX_PAOUT and DMX_STROBE once per output frame (25 ms)
*
* Work light : all channels of both outputs at master level
* Effect held: the target output gets the received frame with all patched fixtures flashing
*              (Strobe = current colors, Puke = random color per pixel, Flash = full white), independent of Link
* Link on    : the target output gets the received frame with all patched fixtures set to the generated color
* Otherwise  : both outputs pass the received frame on unchanged
* The output that is not the target always passes the received frame on unchanged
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

static uint8_t dmx_target = DMX_OUT_PA;
static uint8_t dmx_effect = DMX_FX_NONE;
static _Bool dmx_effect_start;

//Strobe phases, one full 16 bit turn is one strobe period
static uint16_t dmx_strobe_phase;
static uint16_t dmx_effect_phase;
static uint16_t dmx_strobe_step;
static uint8_t dmx_strobe_slider = 0xFF;

static uint16_t dmx_random = 1;


void dmx_compose_target(uint8_t out)
{
	dmx_target = out;
}


uint8_t dmx_compose_get_target(void)
{
	return dmx_target;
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


//Write one color into every pixel of every patched fixture
static void dmx_fill(uint8_t *frame, uint8_t red, uint8_t green, uint8_t blue)
{
	uint8_t i, p;

	for (i = 0; i < DMX_PATCH_COUNT; i++)
	{
		uint8_t *pixel = &frame[dmx_patch[i].address];

		for (p = 0; p < dmx_patch[i].pixels; p++)
		{
			*pixel++ = red;
			*pixel++ = green;
			*pixel++ = blue;
		}
	}
}


//Write a random puke color into every pixel of every patched fixture
static void dmx_fill_random(uint8_t *frame, uint8_t level)
{
	uint8_t i, p;

	for (i = 0; i < DMX_PATCH_COUNT; i++)
	{
		uint8_t *pixel = &frame[dmx_patch[i].address];

		for (p = 0; p < dmx_patch[i].pixels; p++)
		{
			uint8_t color = dmx_puke_colors[((dmx_rand() & 0xFF) * 7) >> 8];

			*pixel++ = (color & 1) ? level : 0;
			*pixel++ = (color & 2) ? level : 0;
			*pixel++ = (color & 4) ? level : 0;
		}
	}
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
		uint8_t level = dmx_level(DMX_SLIDER_MAX);

		memset(pa + 1, level, DMX_CHANNELS);
		memset(strobe + 1, level, DMX_CHANNELS);
	}
	else
	{
		uint8_t seq;
		const uint8_t *input = dmx_rx_acquire(&seq);
		uint8_t *target = (dmx_target == DMX_OUT_STROBE) ? strobe : pa;

		memcpy(pa + 1, input + 1, DMX_CHANNELS);
		memcpy(strobe + 1, input + 1, DMX_CHANNELS);
		dmx_rx_release();

		if (dmx_effect != DMX_FX_NONE)
		{
			dmx_generate_effect(target);
		}
		else if (selected_linked)
		{
			dmx_generate(target);
		}
	}

	dmx_tx_commit(DMX_OUT_PA);
	dmx_tx_commit(DMX_OUT_STROBE);
}
