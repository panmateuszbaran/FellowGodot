/**************************************************************************/
/*  fellow_raster_blend.h                                                 */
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

#include "core/templates/hash_map.h"
#include "servers/rendering/rendering_device.h"

namespace RendererRD {

// FellowEngine (milestone 378): the effects that Forward+ writes into its colour buffer from compute passes (a storage
// image) are drawn into the Mobile renderer's colour attachment instead — a full-screen triangle blended over it. Their
// fragment shaders output (light, a): with BLEND_OVER the result is colour * a + light, with BLEND_ADD colour + light;
// the buffer's alpha is kept. One pipeline per framebuffer format, made at its first use.
class FellowRasterBlend {
public:
	enum Blend {
		BLEND_OVER,
		BLEND_ADD,
	};

private:
	HashMap<int64_t, RID> pipelines;

public:
	RID get_pipeline(RID p_shader, RID p_framebuffer, Blend p_blend) {
		const int64_t format = RD::get_singleton()->framebuffer_get_format(p_framebuffer);
		if (RID *p = pipelines.getptr(format)) {
			if (RD::get_singleton()->render_pipeline_is_valid(*p)) {
				return *p;
			}
		}
		RD::PipelineColorBlendState blend;
		RD::PipelineColorBlendState::Attachment a;
		a.enable_blend = true;
		a.src_color_blend_factor = RD::BLEND_FACTOR_ONE;
		a.dst_color_blend_factor = p_blend == BLEND_OVER ? RD::BLEND_FACTOR_SRC_ALPHA : RD::BLEND_FACTOR_ONE;
		a.color_blend_op = RD::BLEND_OP_ADD;
		a.src_alpha_blend_factor = RD::BLEND_FACTOR_ZERO;
		a.dst_alpha_blend_factor = RD::BLEND_FACTOR_ONE;
		a.alpha_blend_op = RD::BLEND_OP_ADD;
		blend.attachments.push_back(a);
		RID pipeline = RD::get_singleton()->render_pipeline_create(p_shader, format, RD::INVALID_ID, RD::RENDER_PRIMITIVE_TRIANGLES, RD::PipelineRasterizationState(), RD::PipelineMultisampleState(), RD::PipelineDepthStencilState(), blend, 0);
		pipelines[format] = pipeline;
		return pipeline;
	}

	// Draws the full-screen triangle into p_framebuffer with p_uniform_set (set 0) and the shader's push constant: the
	// light's divisor (the Mobile renderer's luminance multiplier) and three floats of padding.
	static void draw(RID p_framebuffer, RID p_pipeline, RID p_uniform_set, float p_luminance_multiplier, const Rect2i &p_region = Rect2i()) {
		float push[4] = { 1.0f / MAX(p_luminance_multiplier, 1e-4f), 0.0f, 0.0f, 0.0f };
		RD::DrawListID list = RD::get_singleton()->draw_list_begin(p_framebuffer, RD::DRAW_DEFAULT_ALL, Vector<Color>(), 1.0f, 0, Rect2(p_region));
		RD::get_singleton()->draw_list_bind_render_pipeline(list, p_pipeline);
		RD::get_singleton()->draw_list_bind_uniform_set(list, p_uniform_set, 0);
		RD::get_singleton()->draw_list_set_push_constant(list, push, sizeof(push));
		RD::get_singleton()->draw_list_draw(list, false, 1, 3);
		RD::get_singleton()->draw_list_end();
	}
};

} // namespace RendererRD
