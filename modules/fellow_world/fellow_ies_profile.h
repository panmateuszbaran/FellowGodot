/**************************************************************************/
/*  fellow_ies_profile.h                                                  */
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

#include "core/io/resource_loader.h"
#include "scene/resources/texture.h"

// FellowEngine (milestone 315, decision 0467): IES light profiles. A luminaire's photometric data (IESNA LM-63, the
// `.ies` files manufacturers publish: candela by vertical and horizontal angle) read into a FellowIESProfile, and baked
// by a FellowIESTexture into the texture an omni or spot light projects (Light3D's `light_projector`): the light's
// intensity in each direction as a share of its peak. Type C photometry (the vertical angle from the nadir, the
// horizontal planes C0-C360) with the symmetries LM-63 allows (one plane, a quadrant, a half, 90-270, the whole).
class FellowIESProfile : public Resource {
	GDCLASS(FellowIESProfile, Resource);

	PackedFloat32Array vertical_angles;
	PackedFloat32Array horizontal_angles;
	PackedFloat32Array candela; // nH x nV, horizontal-major, candela (the file's multiplier and ballast factors applied)
	float rated_lumens = -1.0f;
	Dictionary keywords;

	mutable float max_candela = -1.0f; // (computed when asked; -1: not yet)
	mutable float total_lumens = -1.0f;

	void _data_changed();
	float _map_horizontal(float p_h) const;

protected:
	static void _bind_methods();

public:
	Error parse(const String &p_text);

	void set_vertical_angles(const PackedFloat32Array &p_angles);
	PackedFloat32Array get_vertical_angles() const { return vertical_angles; }
	void set_horizontal_angles(const PackedFloat32Array &p_angles);
	PackedFloat32Array get_horizontal_angles() const { return horizontal_angles; }
	void set_candela(const PackedFloat32Array &p_candela);
	PackedFloat32Array get_candela() const { return candela; }
	void set_rated_lumens(float p_lumens);
	float get_rated_lumens() const { return rated_lumens; }
	void set_keywords(const Dictionary &p_keywords);
	Dictionary get_keywords() const { return keywords; }

	bool is_valid() const;
	float get_candela_at(float p_vertical_degrees, float p_horizontal_degrees) const;
	float get_max_candela() const;
	float get_total_lumens() const;
};

class FellowIESTexture : public Texture2D {
	GDCLASS(FellowIESTexture, Texture2D);

public:
	enum Mode {
		MODE_OMNI,
		MODE_SPOT,
	};

private:
	Ref<FellowIESProfile> profile;
	Mode mode = MODE_OMNI;
	float spot_angle = 45.0f;
	int resolution = 256;

	mutable RID texture;
	mutable bool update_pending = false;

	void _queue_update();
	void _update() const;

protected:
	static void _bind_methods();
	void _validate_property(PropertyInfo &p_property) const;

public:
	void set_profile(const Ref<FellowIESProfile> &p_profile);
	Ref<FellowIESProfile> get_profile() const { return profile; }
	void set_mode(Mode p_mode);
	Mode get_mode() const { return mode; }
	void set_spot_angle(float p_degrees);
	float get_spot_angle() const { return spot_angle; }
	void set_resolution(int p_resolution);
	int get_resolution() const { return resolution; }

	// The photometric angles (degrees) a texel at (u, v) stands for, in the layout the renderer reads a light's projector
	// with: an omni light's as a panorama the decal atlas folds into its dual paraboloid, a spot light's in its frustum.
	static void texel_angles(Mode p_mode, float p_spot_angle, float p_u, float p_v, float &r_vertical, float &r_horizontal);

	virtual int get_width() const override;
	virtual int get_height() const override;
	virtual RID get_rid() const override;
	virtual bool has_alpha() const override { return false; }
	virtual Ref<Image> get_image() const override;
	void update_now() const;

	FellowIESTexture();
	virtual ~FellowIESTexture();
};

VARIANT_ENUM_CAST(FellowIESTexture::Mode);

class ResourceFormatLoaderFellowIES : public ResourceFormatLoader {
	GDSOFTCLASS(ResourceFormatLoaderFellowIES, ResourceFormatLoader);

public:
	virtual Ref<Resource> load(const String &p_path, const String &p_original_path = "", Error *r_error = nullptr, bool p_use_sub_threads = false, float *r_progress = nullptr, CacheMode p_cache_mode = CACHE_MODE_REUSE) override;
	virtual void get_recognized_extensions(List<String> *p_extensions) const override;
	virtual bool handles_type(const String &p_type) const override;
	virtual String get_resource_type(const String &p_path) const override;
};
