/**************************************************************************/
/*  fellow_gi_follow.h                                                    */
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

#include "core/templates/safe_refcount.h"
#include "servers/rendering/fellow_settings.h"

// FellowEngine: SDFGI follows the scene (docs/decisions/0397-sdfgi-follows-changes.md). Stock SDFGI voxelizes a cascade
// when the camera scrolls it and never again: a static object moved, removed or added, or a material whose colour or
// emission changed (a house's windows lit at night), leaves its old light in the cascades. The scene cull logs the
// boxes of its GI instances (static GI mode, not skinned) that changed; each view's SDFGI marks the cascades they touch
// stale and voxelizes them again, the finest first, one at most every follow_interval frames.
namespace Fellow {

inline bool sdfgi_follow_changes() {
	return enabled() && GLOBAL_GET_CACHED(bool, "rendering/fellow/sdfgi/follow_changes");
}

inline int sdfgi_follow_interval() {
	return MAX(1, (int)GLOBAL_GET_CACHED(int, "rendering/fellow/sdfgi/follow_interval"));
}

// FellowEngine (docs/decisions/0485-sdfgi-cut-spread.md): a camera cut (or a teleport) moves every cascade at once, and
// stock voxelizes them all (whole or a scroll's slabs) in that frame. At most this many a frame (0: all).
inline int sdfgi_voxelized_cascades_per_frame() {
	return enabled() ? MAX(0, (int)GLOBAL_GET_CACHED(int, "rendering/fellow/sdfgi/voxelized_cascades_per_frame")) : 0;
}

struct SDFGIFollowStats {
	SafeNumeric<uint64_t> changes; // boxes logged
	SafeNumeric<uint64_t> refreshes; // cascades voxelized again
	SafeNumeric<uint64_t> cascades_deferred; // decision 0485: cascades left where they were for a later frame
};

inline SDFGIFollowStats &sdfgi_follow_stats() {
	static SDFGIFollowStats stats;
	return stats;
}

} // namespace Fellow
