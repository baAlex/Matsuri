/*

Copyright (c) 2026 Alexander Brandt

The contents of this file are subject to the terms of the
Common Development and Distribution License (the "License").
You may not use this file except in compliance with the License.

If a copy of the CDDL was not distributed with this file, You
can obtain one at https://opensource.org/license/CDDL-1.0.
*/

#include "yuika.hpp"


void yuika::NewDrawRectangle(DrawApi::Colour colour, Rect rect, Rect clip, Vector out_size, uint32_t* output)
{
	rect = rect.Intersection(Rect({{}, out_size}).Intersection(clip));
	if (rect.size.x == 0 || rect.size.y == 0)
		return;

	auto* out = output + static_cast<size_t>(rect.pos.x + rect.pos.y * out_size.x);
	const auto pitch = static_cast<size_t>(out_size.x);
	const auto end = out + static_cast<size_t>(rect.size.y * out_size.x);

	for (uint32_t* row = out; row < end; row += pitch)
	{
#if 1
		std::fill_n(row, rect.size.x, colour);
#else
		for (uint32_t* col = row; col < row + rect.size.x; col += 1)
			*col = colour;
#endif
	}
}


static uint32_t sBlend(uint32_t dest, uint32_t src, uint32_t a)
{
	return ((dest << 8) + (src - dest) * a) >> 8; // An approximation, but it's half the instructions
}

static uint32_t sBlendPreMultiplied(uint32_t dest, uint32_t src, uint32_t a)
{
	return (dest * a + src) >> 8;
}


void yuika::NewDrawBlendRectangle(DrawApi::Colour colour, uint8_t alpha, Rect rect, Rect clip, Vector out_size,
                                  uint32_t* output)
{
	rect = rect.Intersection(Rect({{}, out_size}).Intersection(clip));
	if (rect.size.x == 0 || rect.size.y == 0)
		return;

	auto* out = output + static_cast<size_t>(rect.pos.x + rect.pos.y * out_size.x);
	const auto pitch = static_cast<size_t>(out_size.x);
	const auto end = out + static_cast<size_t>(rect.size.y * out_size.x);

	const auto c_a = ((colour >> 24) & 0xFF) * alpha;
	const auto c_r = ((colour >> 16) & 0xFF) * alpha;
	const auto c_g = ((colour >> 8) & 0xFF) * alpha;
	const auto c_b = ((colour >> 0) & 0xFF) * alpha;
	alpha = 255 - alpha;

	for (uint32_t* row = out; row < end; row += pitch)
	{
		for (uint32_t* col = row; col < row + rect.size.x; col += 1)
		{
#if 1
			const uint32_t a = sBlendPreMultiplied((*col >> 24) & 0xFF, c_a, alpha);
			const uint32_t r = sBlendPreMultiplied((*col >> 16) & 0xFF, c_r, alpha);
			const uint32_t g = sBlendPreMultiplied((*col >> 8) & 0xFF, c_g, alpha);
			const uint32_t b = sBlendPreMultiplied((*col >> 0) & 0xFF, c_b, alpha);
#else
			const uint32_t a = sBlend((*col >> 24) & 0xFF, (colour >> 24) & 0xFF, alpha);
			const uint32_t r = sBlend((*col >> 16) & 0xFF, (colour >> 16) & 0xFF, alpha);
			const uint32_t g = sBlend((*col >> 8) & 0xFF, (colour >> 8) & 0xFF, alpha);
			const uint32_t b = sBlend((*col >> 0) & 0xFF, (colour >> 0) & 0xFF, alpha);
#endif

			*col = (b << 0) | (g << 8) | (r << 16) | (a << 24);
		}
	}
}


void yuika::NewDrawBorder(Rect rect, DrawApi::BorderStyle style, DrawApi::Colour colour, Rect clip, Vector out_size,
                          uint32_t* output)
{
	auto draw_lt = [&](Rect r, DrawApi::Colour c)
	{
		NewDrawRectangle(c, {{r.pos.x, r.pos.y}, {r.size.x, 1}}, clip, out_size, output);
		NewDrawRectangle(c, {{r.pos.x, r.pos.y + 1}, {1, r.size.y - 1}}, clip, out_size, output);
	};

	auto draw_rb = [&](Rect r, DrawApi::Colour c)
	{
		NewDrawRectangle(c, {{r.pos.x, r.pos.y + r.size.y - 1}, {r.size.x, 1}}, clip, out_size, output);
		NewDrawRectangle(c, {{r.pos.x + r.size.x - 1, r.pos.y}, {1, r.size.y - 1}}, clip, out_size, output);
	};

	switch (style)
	{
	case DrawApi::BorderStyle::Inset:
		draw_lt({rect.pos, rect.size - 1}, DrawApi::BEVEL_MID);
		draw_rb(rect, DrawApi::BEVEL_MID);
		break;
	case DrawApi::BorderStyle::Outset:
		if (rect.size.x > 4 && rect.size.y > 4) // To avoid those subtractions yield a wrong size,
		{                                       // it also looks ugly at such tiny size
			draw_rb(rect, DrawApi::BEVEL_SHADOW);
			draw_lt({rect.pos, rect.size - 1}, DrawApi::BEVEL_LIGHT);
			draw_rb({rect.pos + 1, rect.size - 2}, DrawApi::BEVEL_MID);
		}
		break;
	case DrawApi::BorderStyle::ThickOutset:
		if (rect.size.x > 4 && rect.size.y > 4)
		{
			draw_rb(rect, DrawApi::BEVEL_SHADOW);
			draw_lt({rect.pos, rect.size - 1}, DrawApi::BUTTON_BACKGROUND);
			draw_lt({rect.pos + 1, rect.size - 3}, DrawApi::BEVEL_LIGHT);
			draw_rb({rect.pos + 1, rect.size - 2}, DrawApi::BEVEL_MID);
		}
		break;
	case DrawApi::BorderStyle::Solid:
		draw_rb(rect, colour);
		draw_lt({rect.pos, rect.size - 1}, colour);
		break;
	}
}


void yuika::NewDrawCharacter(DrawApi::Colour colour, float pos_x, float pos_y, const CharacterMetric* ch,
                             size_t atlas_pitch, const uint8_t* atlas_data, Rect clip, Vector out_size,
                             uint32_t* output)
{
	const Rect rect = {{static_cast<int>(pos_x + ch->x_offset), static_cast<int>(pos_y + ch->y_offset)},
	                   {ch->width, ch->height}};

	const auto clipped_rect = rect.Intersection(Rect({{}, out_size}).Intersection(clip));
	if (clipped_rect.size.x == 0 || clipped_rect.size.y == 0)
		return;

	const auto clip_diff_x = static_cast<size_t>(clipped_rect.pos.x - rect.pos.x);
	const auto clip_diff_y = static_cast<size_t>(clipped_rect.pos.y - rect.pos.y);
	const auto* atlas_row = atlas_data + (ch->atlas_x + clip_diff_x) + atlas_pitch * (ch->atlas_y + clip_diff_y);

	auto* out = output + static_cast<size_t>(clipped_rect.pos.x + clipped_rect.pos.y * out_size.x);
	const auto pitch = static_cast<size_t>(out_size.x);
	const auto end = out + static_cast<size_t>(clipped_rect.size.y * out_size.x);

	for (uint32_t* row = out; row < end; row += pitch)
	{
		const uint8_t* in = atlas_row;

		for (uint32_t* out_col = row; out_col < row + clipped_rect.size.x; out_col += 1)
		{
#if 1
			const uint32_t a = sBlend((*out_col >> 24) & 0xFF, (colour >> 24) & 0xFF, *in);
			const uint32_t r = sBlend((*out_col >> 16) & 0xFF, (colour >> 16) & 0xFF, *in);
			const uint32_t g = sBlend((*out_col >> 8) & 0xFF, (colour >> 8) & 0xFF, *in);
			const uint32_t b = sBlend((*out_col >> 0) & 0xFF, (colour >> 0) & 0xFF, *in);
#else
			// clang-format off
			const auto in1 = ((255 - *in) << 0) | ((255 - *in) << 8) | ((255 - *in) << 16) | ((255 - *in) << 24);
			const auto in2 = ((*in)       << 0) | ((*in)       << 8) | ((*in)       << 16) | ((*in)       << 24);

			const auto a = static_cast<uint32_t>(((*out_col >> 24) & 0xFF) * ((in1 >> 24) & 0xFF) + ((colour >> 24) & 0xFF) * ((in2 >> 24) & 0xFF)) / 255;
			const auto r = static_cast<uint32_t>(((*out_col >> 16) & 0xFF) * ((in1 >> 16) & 0xFF) + ((colour >> 16) & 0xFF) * ((in2 >> 16) & 0xFF)) / 255;
			const auto g = static_cast<uint32_t>(((*out_col >> 8)  & 0xFF) * ((in1 >> 8)  & 0xFF) + ((colour >> 8)  & 0xFF) * ((in2 >> 8)  & 0xFF)) / 255;
			const auto b = static_cast<uint32_t>(((*out_col >> 0)  & 0xFF) * ((in1 >> 0)  & 0xFF) + ((colour >> 0)  & 0xFF) * ((in2 >> 0)  & 0xFF)) / 255;
			// clang-format on
#endif

			*out_col = (b << 0) | (g << 8) | (r << 16) | (a << 24);
			in += 1;
		}

		atlas_row += atlas_pitch;
	}
}


#if defined(__clang__) || defined(__GNUC__)
static int sFindLastSet(uint32_t v) noexcept
{
	return v == 0 ? 0 : 32 - __builtin_clz(v);
}

#elif defined(_MSC_VER)
#include <intrin.h>
static int sFindLastSet(uint32_t v) noexcept
{
	unsigned long index;
	return _BitScanReverse(&index, v) ? static_cast<int>(index + 1) : 0;
}

#else
static int sClz(uint32_t x) noexcept
{
	// https://blog.stephencleary.com/2010/10/implementing-gccs-builtin-functions.html
	int n = 32;
	uint32_t y;

	// clang-format off
	y = x >>16; if (y != 0) {n = n -16; x = y;}
	y = x >> 8; if (y != 0) {n = n - 8; x = y;}
	y = x >> 4; if (y != 0) {n = n - 4; x = y;}
	y = x >> 2; if (y != 0) {n = n - 2; x = y;}
	y = x >> 1; if (y != 0) return n - 2;
	// clang-format on

	return n - static_cast<int>(x);
}
static int sFindLastSet(uint32_t v) noexcept
{
	return v == 0 ? 0 : 32 - sClz(v);
}
#endif

void yuika::NewColourConversion(uint32_t* in_out, Vector size, const uint32_t masks[3], int stride)
{
	if (masks[2] == 0x00FF0000 && masks[1] == 0x0000FF00 && masks[0] == 0x000000FF)
		return;

	// Disgusting but the auto-vectoriser is doing it! (and in a horizontal manner, which
	// makes sense since there is no shift for individual lanes.

	const int set[4] = {sFindLastSet(masks[0]), //
	                    sFindLastSet(masks[1]), //
	                    sFindLastSet(masks[2]), 0};

	const int ls[4] = {(set[0] >= 8) ? set[0] - 8 : 0, //
	                   (set[1] >= 8) ? set[1] - 8 : 0, //
	                   (set[2] >= 8) ? set[2] - 8 : 0, 0};
	const uint32_t lm[4] = {(set[0] >= 8) ? masks[0] : 0, //
	                        (set[1] >= 8) ? masks[1] : 0, //
	                        (set[2] >= 8) ? masks[2] : 0, 0};

	const int rs[4] = {(set[0] < 8) ? 8 - set[0] : 0, //
	                   (set[1] < 8) ? 8 - set[1] : 0, //
	                   (set[2] < 8) ? 8 - set[2] : 0, 0};
	const uint32_t rm[4] = {(set[0] < 8) ? masks[0] : 0, //
	                        (set[1] < 8) ? masks[1] : 0, //
	                        (set[2] < 8) ? masks[2] : 0, 0};

	for (uint32_t* row = in_out; row < in_out + static_cast<size_t>(size.y * stride); row += stride)
	{
		for (uint32_t* col = row; col < row + static_cast<size_t>(size.x); col += 1)
		{
			const auto a = static_cast<uint32_t>((*col >> 24) & 0xFF);
			const auto r = static_cast<uint32_t>((*col >> 16) & 0xFF);
			const auto g = static_cast<uint32_t>((*col >> 8) & 0xFF);
			const auto b = static_cast<uint32_t>((*col >> 0) & 0xFF);

			*col = ((b << ls[0]) & lm[0]) | ((g << ls[1]) & lm[1]) | //
			       ((r << ls[2]) & lm[2]) | ((a << ls[3]) & lm[3]) | //
			       ((b >> rs[0]) & rm[0]) | ((g >> rs[1]) & rm[1]) | //
			       ((r >> rs[2]) & rm[2]) | ((a >> rs[3]) & rm[3]);
		}
	}
}
