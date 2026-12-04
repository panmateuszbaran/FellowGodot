/**************************************************************************/
/*  fellow_light_function_3d.cpp                                          */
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

#include "fellow_light_function_3d.h"

#include "core/object/class_db.h"
#include "scene/3d/light_3d.h"
#include "servers/rendering/rendering_server.h"

void FellowLightFunction3D::_update() {
	if (!is_inside_tree()) {
		return;
	}
	const DirectionalLight3D *parent = Object::cast_to<DirectionalLight3D>(get_parent());
	const RID parent_light = parent ? parent->get_light_rid() : RID();
	if (light.is_valid() && light != parent_light) {
		_clear();
	}
	light = parent_light;
	if (light.is_valid()) {
		RS::get_singleton()->fellow_light_set_function(light, texture.is_valid() ? texture->get_rid() : RID(), size, scroll, strength);
	}
}

void FellowLightFunction3D::_clear() {
	if (light.is_valid()) {
		RS::get_singleton()->fellow_light_set_function(light, RID(), size, Vector2(), 1.0f);
		light = RID();
	}
}

void FellowLightFunction3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			_update();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			_clear();
		} break;
		case NOTIFICATION_PARENTED:
		case NOTIFICATION_UNPARENTED: {
			update_configuration_warnings();
		} break;
	}
}

void FellowLightFunction3D::set_texture(const Ref<Texture2D> &p_texture) {
	texture = p_texture;
	_update();
	update_configuration_warnings();
}

void FellowLightFunction3D::set_size(const Vector2 &p_size) {
	size = p_size.max(Vector2(0.01, 0.01));
	_update();
}

void FellowLightFunction3D::set_scroll(const Vector2 &p_scroll) {
	scroll = p_scroll;
	_update();
}

void FellowLightFunction3D::set_strength(float p_strength) {
	strength = CLAMP(p_strength, 0.0f, 1.0f);
	_update();
}

PackedStringArray FellowLightFunction3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node::get_configuration_warnings();
	if (!Object::cast_to<DirectionalLight3D>(get_parent())) {
		warnings.push_back(RTR("A FellowLightFunction3D shapes the DirectionalLight3D it is a child of: make it one's child."));
	}
	if (texture.is_null()) {
		warnings.push_back(RTR("No texture: the light is as it is. Give it one (a seamless NoiseTexture2D for clouds or a canopy, a ViewportTexture for anything drawn)."));
	}
	return warnings;
}

void FellowLightFunction3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_texture", "texture"), &FellowLightFunction3D::set_texture);
	ClassDB::bind_method(D_METHOD("get_texture"), &FellowLightFunction3D::get_texture);
	ClassDB::bind_method(D_METHOD("set_size", "size"), &FellowLightFunction3D::set_size);
	ClassDB::bind_method(D_METHOD("get_size"), &FellowLightFunction3D::get_size);
	ClassDB::bind_method(D_METHOD("set_scroll", "scroll"), &FellowLightFunction3D::set_scroll);
	ClassDB::bind_method(D_METHOD("get_scroll"), &FellowLightFunction3D::get_scroll);
	ClassDB::bind_method(D_METHOD("set_strength", "strength"), &FellowLightFunction3D::set_strength);
	ClassDB::bind_method(D_METHOD("get_strength"), &FellowLightFunction3D::get_strength);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "texture", PROPERTY_HINT_RESOURCE_TYPE, "Texture2D"), "set_texture", "get_texture");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "size", PROPERTY_HINT_NONE, "suffix:m"), "set_size", "get_size");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "scroll", PROPERTY_HINT_NONE, "suffix:m/s"), "set_scroll", "get_scroll");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "strength", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_strength", "get_strength");
}
