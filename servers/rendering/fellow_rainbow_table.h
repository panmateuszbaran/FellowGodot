/**************************************************************************/
/*  fellow_rainbow_table.h                                                */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#pragma once

// FellowEngine rainbows (decision 0134): the bows' colour by angle from the point opposite the sun, for sunlight, as linear
// sRGB with the primary's brightest luminance 1. Shared by the RenderingDevice renderers' FellowRainbow (a half-float
// texture) and, since milestone 418 (decision 0575), the Compatibility renderer's.
namespace Fellow {

static constexpr int RAINBOW_TABLE_SIZE = 512;
static constexpr float RAINBOW_TABLE_MIN = 30.0f; // degrees from the point opposite the sun
static constexpr float RAINBOW_TABLE_MAX = 60.0f;

// r_rgb: RAINBOW_TABLE_SIZE × 3 floats, entry k at TABLE_MIN + (k + 0.5) / SIZE × (TABLE_MAX - TABLE_MIN) degrees.
void rainbow_table(float *r_rgb);

} // namespace Fellow
