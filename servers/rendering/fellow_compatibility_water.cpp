/**************************************************************************/
/*  fellow_compatibility_water.cpp                                        */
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

#include "fellow_compatibility_water.h"

HashMap<ObjectID, FellowCompatibilityWater::Job> FellowCompatibilityWater::jobs;

void FellowCompatibilityWater::set_textures(ObjectID p_node, RID p_displacement, RID p_slopes, RID p_caustics, int p_size, int p_cascades) {
	Job &job = jobs[p_node];
	job.displacement = p_displacement;
	job.slopes = p_slopes;
	job.caustics = p_caustics;
	job.size = p_size;
	job.cascades = p_cascades;
	job.params_version++; // (drawn into the new arrays)
}

void FellowCompatibilityWater::set_spectrum(ObjectID p_node, const Vector<uint8_t> &p_h0) {
	Job &job = jobs[p_node];
	job.h0 = p_h0;
	job.h0_version++;
}

void FellowCompatibilityWater::set_params(ObjectID p_node, const Vector<uint8_t> &p_params) {
	if (p_params.size() != PARAMS_SIZE) {
		return;
	}
	Job &job = jobs[p_node];
	job.params = p_params;
	job.params_version++;
}

void FellowCompatibilityWater::remove(ObjectID p_node) {
	jobs.erase(p_node);
}
