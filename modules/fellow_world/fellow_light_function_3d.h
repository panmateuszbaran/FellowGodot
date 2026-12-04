/**************************************************************************/
/*  fellow_light_function_3d.h                                            */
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

#include "scene/main/node.h"
#include "scene/resources/texture.h"

// FellowEngine (milestone 321, decision 0473): a directional light's light function — a texture repeated over the light's
// plane (its +X and +Y), multiplied into its light: a canopy's or clouds' shadows drifting over the ground, a pattern
// of light through a lattice far away. A child of the DirectionalLight3D it shapes; the first directional light with one
// (of the frame's) has it; Forward+.
class FellowLightFunction3D : public Node {
	GDCLASS(FellowLightFunction3D, Node);

	Ref<Texture2D> texture;
	Vector2 size = Vector2(40, 40);
	Vector2 scroll;
	float strength = 1.0f;
	RID light; // (the light it was given to)

	void _update();
	void _clear();

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_texture(const Ref<Texture2D> &p_texture);
	Ref<Texture2D> get_texture() const { return texture; }
	void set_size(const Vector2 &p_size);
	Vector2 get_size() const { return size; }
	void set_scroll(const Vector2 &p_scroll);
	Vector2 get_scroll() const { return scroll; }
	void set_strength(float p_strength);
	float get_strength() const { return strength; }

	virtual PackedStringArray get_configuration_warnings() const override;
};
