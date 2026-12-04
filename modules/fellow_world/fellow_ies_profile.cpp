/**************************************************************************/
/*  fellow_ies_profile.cpp                                                */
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

#include "fellow_ies_profile.h"

#include "core/io/file_access.h"
#include "core/io/image.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "servers/rendering/rendering_server.h"

/* FellowIESProfile */

static bool _fellow_ies_angle_is(float p_angle, float p_value) {
	return Math::abs(p_angle - p_value) < 0.01f;
}

// The segment of an increasing table that holds p_x, and where in it (p_x within the table's range).
static void _fellow_ies_find(const float *p_table, int p_count, float p_x, int &r_index, float &r_t) {
	if (p_count < 2) {
		r_index = 0;
		r_t = 0.0f;
		return;
	}
	int lo = 0;
	int hi = p_count - 1;
	while (hi - lo > 1) {
		const int mid = (lo + hi) / 2;
		if (p_table[mid] <= p_x) {
			lo = mid;
		} else {
			hi = mid;
		}
	}
	const float span = p_table[lo + 1] - p_table[lo];
	r_index = lo;
	r_t = span > 0.0f ? CLAMP((p_x - p_table[lo]) / span, 0.0f, 1.0f) : 0.0f;
}

Error FellowIESProfile::parse(const String &p_text) {
	const Vector<String> lines = p_text.replace("\r", "\n").split("\n");
	int tilt_line = -1;
	Dictionary kw;
	String last_key;
	for (int i = 0; i < lines.size(); i++) {
		const String l = lines[i].strip_edges();
		if (l.begins_with("TILT")) {
			tilt_line = i;
			break;
		}
		if (l.begins_with("[")) {
			const int e = l.find("]");
			if (e > 1) {
				String key = l.substr(1, e - 1).strip_edges().to_upper();
				const String value = l.substr(e + 1).strip_edges();
				if (key == "MORE" && !last_key.is_empty()) {
					key = last_key;
				}
				kw[key] = kw.has(key) ? String(kw[key]) + " " + value : value;
				last_key = key;
			}
		}
	}
	ERR_FAIL_COND_V_MSG(tilt_line < 0, ERR_PARSE_ERROR, "IES profile: no TILT line (not an IESNA LM-63 file).");
	const String tilt = lines[tilt_line].strip_edges();
	const int eq = tilt.find("=");
	const String tilt_value = eq >= 0 ? tilt.substr(eq + 1).strip_edges().to_upper() : String("NONE");

	LocalVector<double> nums;
	for (int i = tilt_line + 1; i < lines.size(); i++) {
		const Vector<String> tokens = lines[i].replace(",", " ").split_spaces();
		for (const String &t : tokens) {
			ERR_FAIL_COND_V_MSG(!t.is_valid_float(), ERR_PARSE_ERROR, vformat("IES profile: \"%s\" (line %d) is not a number.", t, i + 1));
			nums.push_back(t.to_float());
		}
	}
	uint32_t at = 0;
	if (tilt_value == "INCLUDE") {
		// The lamp's tilt: its geometry, the number of angles, the angles and their factors (not applied: the luminaire
		// as measured).
		ERR_FAIL_COND_V_MSG(nums.size() < 2, ERR_PARSE_ERROR, "IES profile: TILT=INCLUDE without its data.");
		const int n = int(nums[1]);
		ERR_FAIL_COND_V_MSG(n < 0 || nums.size() < uint32_t(2 + 2 * n), ERR_PARSE_ERROR, "IES profile: TILT=INCLUDE's data cut short.");
		at = 2 + 2 * n;
	} else if (tilt_value != "NONE") {
		WARN_PRINT(vformat("IES profile: TILT=%s (a file of its own) is not read; the luminaire as measured.", tilt_value));
	}
	ERR_FAIL_COND_V_MSG(nums.size() < at + 13, ERR_PARSE_ERROR, "IES profile: the photometric header is cut short.");
	const double lamps = nums[at + 0];
	const double lumens_per_lamp = nums[at + 1];
	const double multiplier = nums[at + 2];
	const int n_vertical = int(nums[at + 3]);
	const int n_horizontal = int(nums[at + 4]);
	const int photometric_type = int(nums[at + 5]);
	double ballast = nums[at + 10];
	double ballast_lamp = nums[at + 11];
	at += 13;
	ERR_FAIL_COND_V_MSG(photometric_type != 1, ERR_PARSE_ERROR, vformat("IES profile: photometric type %d; only type C (1) is read.", photometric_type));
	ERR_FAIL_COND_V_MSG(n_vertical < 1 || n_horizontal < 1 || n_vertical > 100000 || n_horizontal > 100000, ERR_PARSE_ERROR, "IES profile: the numbers of angles are wrong.");
	const uint64_t needed = uint64_t(n_vertical) + uint64_t(n_horizontal) + uint64_t(n_vertical) * uint64_t(n_horizontal);
	ERR_FAIL_COND_V_MSG(uint64_t(nums.size() - at) < needed, ERR_PARSE_ERROR, vformat("IES profile: %d numbers where %d angles and candela values are needed.", int64_t(nums.size() - at), int64_t(needed)));
	if (ballast <= 0.0) {
		ballast = 1.0;
	}
	if (ballast_lamp <= 0.0) {
		ballast_lamp = 1.0;
	}
	const double scale = multiplier * ballast * ballast_lamp;

	PackedFloat32Array va;
	PackedFloat32Array ha;
	PackedFloat32Array cd;
	va.resize(n_vertical);
	ha.resize(n_horizontal);
	cd.resize(n_vertical * n_horizontal);
	for (int i = 0; i < n_vertical; i++) {
		va.write[i] = float(nums[at++]);
		ERR_FAIL_COND_V_MSG(i > 0 && va[i] <= va[i - 1], ERR_PARSE_ERROR, "IES profile: the vertical angles do not increase.");
	}
	for (int i = 0; i < n_horizontal; i++) {
		ha.write[i] = float(nums[at++]);
		ERR_FAIL_COND_V_MSG(i > 0 && ha[i] <= ha[i - 1], ERR_PARSE_ERROR, "IES profile: the horizontal angles do not increase.");
	}
	for (int i = 0; i < n_vertical * n_horizontal; i++) {
		cd.write[i] = float(MAX(0.0, nums[at++] * scale));
	}

	vertical_angles = va;
	horizontal_angles = ha;
	candela = cd;
	rated_lumens = lumens_per_lamp > 0.0 ? float(lamps * lumens_per_lamp) : -1.0f; // -1: absolute photometry
	keywords = kw;
	_data_changed();
	return OK;
}

void FellowIESProfile::_data_changed() {
	max_candela = -1.0f;
	total_lumens = -1.0f;
	emit_changed();
}

void FellowIESProfile::set_vertical_angles(const PackedFloat32Array &p_angles) {
	vertical_angles = p_angles;
	_data_changed();
}

void FellowIESProfile::set_horizontal_angles(const PackedFloat32Array &p_angles) {
	horizontal_angles = p_angles;
	_data_changed();
}

void FellowIESProfile::set_candela(const PackedFloat32Array &p_candela) {
	candela = p_candela;
	_data_changed();
}

void FellowIESProfile::set_rated_lumens(float p_lumens) {
	rated_lumens = p_lumens;
	emit_changed();
}

void FellowIESProfile::set_keywords(const Dictionary &p_keywords) {
	keywords = p_keywords;
	emit_changed();
}

bool FellowIESProfile::is_valid() const {
	return vertical_angles.size() > 0 && horizontal_angles.size() > 0 && candela.size() == vertical_angles.size() * horizontal_angles.size();
}

// A horizontal angle (degrees, any) into the planes the table covers, by the symmetry its first and last planes declare.
float FellowIESProfile::_map_horizontal(float p_h) const {
	float h = Math::fposmod(p_h, 360.0f);
	const float first = horizontal_angles[0];
	const float last = horizontal_angles[horizontal_angles.size() - 1];
	if (_fellow_ies_angle_is(first, 0.0f) && _fellow_ies_angle_is(last, 90.0f)) {
		// Symmetric in each quadrant.
		if (h > 180.0f) {
			h = 360.0f - h;
		}
		if (h > 90.0f) {
			h = 180.0f - h;
		}
	} else if (_fellow_ies_angle_is(first, 0.0f) && _fellow_ies_angle_is(last, 180.0f)) {
		// Symmetric about the 0-180 plane.
		if (h > 180.0f) {
			h = 360.0f - h;
		}
	} else if (_fellow_ies_angle_is(first, 90.0f) && _fellow_ies_angle_is(last, 270.0f)) {
		// Symmetric about the 90-270 plane.
		if (h < 90.0f) {
			h = 180.0f - h;
		} else if (h > 270.0f) {
			h = 540.0f - h;
		}
	}
	return h;
}

float FellowIESProfile::get_candela_at(float p_vertical_degrees, float p_horizontal_degrees) const {
	if (!is_valid()) {
		return 0.0f;
	}
	const int nv = vertical_angles.size();
	const int nh = horizontal_angles.size();
	const float *va = vertical_angles.ptr();
	const float *ha = horizontal_angles.ptr();
	const float *cd = candela.ptr();
	if (p_vertical_degrees < va[0] - 1e-3f || p_vertical_degrees > va[nv - 1] + 1e-3f) {
		return 0.0f; // (a downlight's table stops at 90 degrees, an uplight's starts there)
	}
	int vi;
	float vt;
	_fellow_ies_find(va, nv, CLAMP(p_vertical_degrees, va[0], va[nv - 1]), vi, vt);
	const int vj = MIN(vi + 1, nv - 1);
	if (nh == 1) {
		return Math::lerp(cd[vi], cd[vj], vt);
	}
	const float h = _map_horizontal(p_horizontal_degrees);
	int h0;
	int h1;
	float ht;
	if (h >= ha[0] && h <= ha[nh - 1]) {
		_fellow_ies_find(ha, nh, h, h0, ht);
		h1 = MIN(h0 + 1, nh - 1);
	} else {
		// Between the last plane and the first one round again (a table of 0-350 degrees, say).
		const float gap = ha[0] + 360.0f - ha[nh - 1];
		const float x = h >= ha[nh - 1] ? h - ha[nh - 1] : h + 360.0f - ha[nh - 1];
		h0 = nh - 1;
		h1 = 0;
		ht = gap > 0.0f ? CLAMP(x / gap, 0.0f, 1.0f) : 0.0f;
	}
	const float c0 = Math::lerp(cd[h0 * nv + vi], cd[h0 * nv + vj], vt);
	const float c1 = Math::lerp(cd[h1 * nv + vi], cd[h1 * nv + vj], vt);
	return Math::lerp(c0, c1, ht);
}

float FellowIESProfile::get_max_candela() const {
	if (max_candela < 0.0f) {
		float m = 0.0f;
		if (is_valid()) {
			for (int i = 0; i < candela.size(); i++) {
				m = MAX(m, candela[i]);
			}
		}
		max_candela = m;
	}
	return max_candela;
}

float FellowIESProfile::get_total_lumens() const {
	if (total_lumens < 0.0f) {
		// The intensity integrated over the sphere: half-degree rings of the vertical angle, one-degree planes.
		double sum = 0.0;
		if (is_valid()) {
			const int steps_v = 360;
			const int steps_h = horizontal_angles.size() == 1 ? 1 : 360;
			const double dv = Math::PI / steps_v;
			const double dh = Math::TAU / steps_h;
			for (int i = 0; i < steps_v; i++) {
				const double v = (i + 0.5) * dv;
				const double ring = Math::sin(v) * dv * dh;
				for (int j = 0; j < steps_h; j++) {
					sum += get_candela_at(float(Math::rad_to_deg(v)), float((j + 0.5) * 360.0 / steps_h)) * ring;
				}
			}
		}
		total_lumens = float(sum);
	}
	return total_lumens;
}

void FellowIESProfile::_bind_methods() {
	ClassDB::bind_method(D_METHOD("parse", "text"), &FellowIESProfile::parse);
	ClassDB::bind_method(D_METHOD("set_vertical_angles", "angles"), &FellowIESProfile::set_vertical_angles);
	ClassDB::bind_method(D_METHOD("get_vertical_angles"), &FellowIESProfile::get_vertical_angles);
	ClassDB::bind_method(D_METHOD("set_horizontal_angles", "angles"), &FellowIESProfile::set_horizontal_angles);
	ClassDB::bind_method(D_METHOD("get_horizontal_angles"), &FellowIESProfile::get_horizontal_angles);
	ClassDB::bind_method(D_METHOD("set_candela", "candela"), &FellowIESProfile::set_candela);
	ClassDB::bind_method(D_METHOD("get_candela"), &FellowIESProfile::get_candela);
	ClassDB::bind_method(D_METHOD("set_rated_lumens", "lumens"), &FellowIESProfile::set_rated_lumens);
	ClassDB::bind_method(D_METHOD("get_rated_lumens"), &FellowIESProfile::get_rated_lumens);
	ClassDB::bind_method(D_METHOD("set_keywords", "keywords"), &FellowIESProfile::set_keywords);
	ClassDB::bind_method(D_METHOD("get_keywords"), &FellowIESProfile::get_keywords);
	ClassDB::bind_method(D_METHOD("is_valid"), &FellowIESProfile::is_valid);
	ClassDB::bind_method(D_METHOD("get_candela_at", "vertical_degrees", "horizontal_degrees"), &FellowIESProfile::get_candela_at);
	ClassDB::bind_method(D_METHOD("get_max_candela"), &FellowIESProfile::get_max_candela);
	ClassDB::bind_method(D_METHOD("get_total_lumens"), &FellowIESProfile::get_total_lumens);

	ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "vertical_angles"), "set_vertical_angles", "get_vertical_angles");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "horizontal_angles"), "set_horizontal_angles", "get_horizontal_angles");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "candela"), "set_candela", "get_candela");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "rated_lumens", PROPERTY_HINT_NONE, "suffix:lm"), "set_rated_lumens", "get_rated_lumens");
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "keywords"), "set_keywords", "get_keywords");
}

/* FellowIESTexture */

FellowIESTexture::FellowIESTexture() {
	_queue_update();
}

FellowIESTexture::~FellowIESTexture() {
	if (texture.is_valid()) {
		ERR_FAIL_NULL(RenderingServer::get_singleton());
		RS::get_singleton()->free_rid(texture);
	}
}

void FellowIESTexture::texel_angles(Mode p_mode, float p_spot_angle, float p_u, float p_v, float &r_vertical, float &r_horizontal) {
	if (p_mode == MODE_SPOT) {
		// The spot light's frustum (its shadow's, 2 x spot_angle across): u from its -X to +X, v from +Y to -Y, the
		// nadir its -Z; the plane C0 through +X, C90 through +Y.
		const float t = Math::tan(Math::deg_to_rad(CLAMP(p_spot_angle, 0.1f, 89.9f)));
		const float x = (2.0f * p_u - 1.0f) * t;
		const float y = (1.0f - 2.0f * p_v) * t;
		r_vertical = Math::rad_to_deg(Math::atan(Math::sqrt(x * x + y * y)));
		r_horizontal = Math::fposmod(Math::rad_to_deg(Math::atan2(y, x)), 360.0f);
	} else {
		// A panorama, which the decal atlas folds into the omni light's dual paraboloid: v from the light's -Y (the nadir)
		// to +Y, u round it from -Z through -X, +Z and +X; the plane C0 through +X, C90 through -Z (counterclockwise seen
		// from above).
		r_vertical = 180.0f * p_v;
		r_horizontal = Math::fposmod(360.0f * (p_u + 0.25f), 360.0f);
	}
}

void FellowIESTexture::set_profile(const Ref<FellowIESProfile> &p_profile) {
	if (profile == p_profile) {
		return;
	}
	if (profile.is_valid()) {
		profile->disconnect_changed(callable_mp(this, &FellowIESTexture::_queue_update));
	}
	profile = p_profile;
	if (profile.is_valid()) {
		profile->connect_changed(callable_mp(this, &FellowIESTexture::_queue_update));
	}
	_queue_update();
	emit_changed();
}

void FellowIESTexture::set_mode(Mode p_mode) {
	if (mode == p_mode) {
		return;
	}
	mode = p_mode;
	notify_property_list_changed();
	_queue_update();
	emit_changed();
}

void FellowIESTexture::set_spot_angle(float p_degrees) {
	spot_angle = CLAMP(p_degrees, 0.1f, 89.9f);
	_queue_update();
	emit_changed();
}

void FellowIESTexture::set_resolution(int p_resolution) {
	resolution = CLAMP(p_resolution, 16, 2048);
	_queue_update();
	emit_changed();
}

int FellowIESTexture::get_width() const {
	return resolution;
}

int FellowIESTexture::get_height() const {
	// An omni light's panorama twice as tall as wide: the atlas folds it into two square halves of its size.
	return mode == MODE_OMNI ? resolution * 2 : resolution;
}

void FellowIESTexture::_queue_update() {
	if (update_pending) {
		return;
	}
	update_pending = true;
	callable_mp(this, &FellowIESTexture::update_now).call_deferred();
}

void FellowIESTexture::_update() const {
	update_pending = false;
	const int w = get_width();
	const int h = get_height();
	Vector<uint8_t> data;
	data.resize(w * h * 4);
	uint8_t *wd = data.ptrw();
	const bool valid = profile.is_valid() && profile->is_valid() && profile->get_max_candela() > 0.0f;
	const float inv_max = valid ? 1.0f / profile->get_max_candela() : 0.0f;
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			float value = 1.0f; // (no profile: the light as it is)
			if (valid) {
				float vertical;
				float horizontal;
				texel_angles(mode, spot_angle, (x + 0.5f) / w, (y + 0.5f) / h, vertical, horizontal);
				value = CLAMP(profile->get_candela_at(vertical, horizontal) * inv_max, 0.0f, 1.0f);
			}
			// The decal atlas is read through an sRGB view: the share stored sRGB-encoded.
			const float s = value <= 0.0031308f ? value * 12.92f : 1.055f * Math::pow(value, 1.0f / 2.4f) - 0.055f;
			const uint8_t b = uint8_t(CLAMP(Math::round(s * 255.0f), 0.0f, 255.0f));
			uint8_t *p = wd + (y * w + x) * 4;
			p[0] = b;
			p[1] = b;
			p[2] = b;
			p[3] = 255;
		}
	}
	Ref<Image> image = Image::create_from_data(w, h, false, Image::FORMAT_RGBA8, data);
	if (texture.is_valid()) {
		RID new_texture = RS::get_singleton()->texture_2d_create(image);
		RS::get_singleton()->texture_replace(texture, new_texture);
	} else {
		texture = RS::get_singleton()->texture_2d_create(image);
	}
	RS::get_singleton()->texture_set_path(texture, get_path());
}

void FellowIESTexture::update_now() const {
	if (update_pending) {
		_update();
	}
}

RID FellowIESTexture::get_rid() const {
	if (!texture.is_valid()) {
		texture = RS::get_singleton()->texture_2d_placeholder_create();
	}
	return texture;
}

Ref<Image> FellowIESTexture::get_image() const {
	update_now();
	if (!texture.is_valid()) {
		return Ref<Image>();
	}
	return RenderingServer::get_singleton()->texture_2d_get(texture);
}

void FellowIESTexture::_validate_property(PropertyInfo &p_property) const {
	if (p_property.name == "spot_angle" && mode != MODE_SPOT) {
		p_property.usage = PROPERTY_USAGE_NO_EDITOR;
	}
}

void FellowIESTexture::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_profile", "profile"), &FellowIESTexture::set_profile);
	ClassDB::bind_method(D_METHOD("get_profile"), &FellowIESTexture::get_profile);
	ClassDB::bind_method(D_METHOD("set_mode", "mode"), &FellowIESTexture::set_mode);
	ClassDB::bind_method(D_METHOD("get_mode"), &FellowIESTexture::get_mode);
	ClassDB::bind_method(D_METHOD("set_spot_angle", "degrees"), &FellowIESTexture::set_spot_angle);
	ClassDB::bind_method(D_METHOD("get_spot_angle"), &FellowIESTexture::get_spot_angle);
	ClassDB::bind_method(D_METHOD("set_resolution", "resolution"), &FellowIESTexture::set_resolution);
	ClassDB::bind_method(D_METHOD("get_resolution"), &FellowIESTexture::get_resolution);
	ClassDB::bind_method(D_METHOD("update_now"), &FellowIESTexture::update_now);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "profile", PROPERTY_HINT_RESOURCE_TYPE, "FellowIESProfile"), "set_profile", "get_profile");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "mode", PROPERTY_HINT_ENUM, "Omni,Spot"), "set_mode", "get_mode");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "spot_angle", PROPERTY_HINT_RANGE, "0.1,89.9,0.1,degrees"), "set_spot_angle", "get_spot_angle");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "resolution", PROPERTY_HINT_RANGE, "16,2048,1,suffix:px"), "set_resolution", "get_resolution");

	BIND_ENUM_CONSTANT(MODE_OMNI);
	BIND_ENUM_CONSTANT(MODE_SPOT);
}

/* ResourceFormatLoaderFellowIES */

Ref<Resource> ResourceFormatLoaderFellowIES::load(const String &p_path, const String &p_original_path, Error *r_error, bool p_use_sub_threads, float *r_progress, CacheMode p_cache_mode) {
	Error err = OK;
	const String text = FileAccess::get_file_as_string(p_path, &err);
	if (err != OK) {
		if (r_error) {
			*r_error = err;
		}
		ERR_FAIL_V_MSG(Ref<Resource>(), vformat("Cannot read the IES profile \"%s\".", p_path));
	}
	Ref<FellowIESProfile> profile;
	profile.instantiate();
	err = profile->parse(text);
	if (r_error) {
		*r_error = err;
	}
	if (err != OK) {
		ERR_FAIL_V_MSG(Ref<Resource>(), vformat("Cannot parse the IES profile \"%s\".", p_path));
	}
	return profile;
}

void ResourceFormatLoaderFellowIES::get_recognized_extensions(List<String> *p_extensions) const {
	p_extensions->push_back("ies");
}

bool ResourceFormatLoaderFellowIES::handles_type(const String &p_type) const {
	return ClassDB::is_parent_class("FellowIESProfile", p_type);
}

String ResourceFormatLoaderFellowIES::get_resource_type(const String &p_path) const {
	return p_path.get_extension().to_lower() == "ies" ? String("FellowIESProfile") : String();
}
