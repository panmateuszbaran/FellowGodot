/**************************************************************************/
/*  pipeline_hash_map_rd.h                                                */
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

#include "core/object/worker_thread_pool.h"
#include "core/os/mutex.h"
#include "core/os/os.h"
#include "core/templates/safe_refcount.h"
#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"
#include "core/templates/rb_map.h"
#include "core/templates/rb_set.h"
#include "core/templates/rid.h"
#include "core/templates/vector.h"
#include "servers/rendering/fellow_settings.h"
#include "servers/rendering/rendering_device.h"
#include "servers/rendering/rendering_server_enums.h"

#define PRINT_PIPELINE_COMPILATION_KEYS 0

template <typename Key, typename CreationClass, typename CreationFunction>
class PipelineHashMapRD {
private:
	CreationClass *creation_object = nullptr;
	CreationFunction creation_function = nullptr;
	Mutex *compilations_mutex = nullptr;
	uint32_t *compilations = nullptr;
	RBMap<uint32_t, RID> hash_map;
	LocalVector<Pair<uint32_t, RID>> compiled_queue;
	Mutex compiled_queue_mutex;
	RBSet<uint32_t> compilation_set;
	HashMap<uint32_t, WorkerThreadPool::TaskID> compilation_tasks;
	Mutex local_mutex;

	// FellowEngine (decision 0496, rendering/fellow/frame/hold_speculative_pipelines): the compilations Godot asks for
	// as a scene's surfaces are set up — every surface's ubershader in every pass it could be drawn in, at high priority —
	// held here and submitted a few at a time, as many in flight as the worker threads (fellow_submit_held(), once a
	// frame), so that what a frame draws with, asked for when it is needed, is not queued behind them. One asked for while
	// held is compiled as asked, and skipped when its turn comes.
	struct FellowHeld {
		Key key;
		uint32_t hash = 0;
		RSE::PipelineSource source = RSE::PIPELINE_SOURCE_SURFACE;
	};
	LocalVector<FellowHeld> fellow_held; // local_mutex
	uint32_t fellow_held_next = 0; // local_mutex
	RBSet<uint32_t> fellow_held_set; // local_mutex
	RBSet<uint32_t> fellow_speculative; // submitted from fellow_held, not compiled yet: compiled_queue_mutex
	static inline SafeNumeric<int32_t> fellow_in_flight; // every map of this type
	static inline SafeNumeric<int32_t> fellow_max_in_flight; // the worker threads, from fellow_submit_held()
	static inline SafeNumeric<uint64_t> fellow_last_progress_usec;
	static inline Mutex fellow_registry_mutex; // taken before a map's local_mutex, never after
	static inline LocalVector<PipelineHashMapRD *> fellow_registry; // the maps holding compilations

	// Submits held compilations while fewer than p_max are in flight; true once none is held.
	bool _fellow_submit_some(int32_t p_max) {
		while (fellow_in_flight.get() < p_max) {
			FellowHeld h;
			{
				MutexLock local_lock(local_mutex);
				if (fellow_held_next >= fellow_held.size()) {
					fellow_held.clear();
					fellow_held_next = 0;
					return true;
				}
				h = fellow_held[fellow_held_next++];
				fellow_held_set.erase(h.hash);
				if (compilation_set.has(h.hash)) {
					continue; // asked for meanwhile
				}
				MutexLock queue_lock(compiled_queue_mutex);
				fellow_speculative.insert(h.hash);
			}
			fellow_in_flight.increment();
			compile_pipeline(h.key, h.hash, h.source, true);
		}
		MutexLock local_lock(local_mutex);
		return fellow_held_next >= fellow_held.size();
	}

	bool _add_new_pipelines_to_map() {
		thread_local Vector<uint32_t> hashes_added;
		hashes_added.clear();

		{
			MutexLock lock(compiled_queue_mutex);
			for (const Pair<uint32_t, RID> &pair : compiled_queue) {
				hash_map[pair.first] = pair.second;
				hashes_added.push_back(pair.first);
			}

			compiled_queue.clear();
		}

		{
			MutexLock local_lock(local_mutex);
			for (uint32_t hash : hashes_added) {
				HashMap<uint32_t, WorkerThreadPool::TaskID>::Iterator task_it = compilation_tasks.find(hash);
				if (task_it != compilation_tasks.end()) {
					compilation_tasks.remove(task_it);
				}
			}
		}

		return !hashes_added.is_empty();
	}

	void _wait_for_all_pipelines() {
		thread_local LocalVector<WorkerThreadPool::TaskID> tasks_to_wait;
		tasks_to_wait.clear();
		{
			MutexLock local_lock(local_mutex);
			for (KeyValue<uint32_t, WorkerThreadPool::TaskID> key_value : compilation_tasks) {
				tasks_to_wait.push_back(key_value.value);
			}
		}

		for (WorkerThreadPool::TaskID task_id : tasks_to_wait) {
			WorkerThreadPool::get_singleton()->wait_for_task_completion(task_id);
		}
	}

public:
	void add_compiled_pipeline(uint32_t p_hash, RID p_pipeline) {
		bool fellow_next = false;
		compiled_queue_mutex.lock();
		compiled_queue.push_back({ p_hash, p_pipeline });
		if (unlikely(!fellow_speculative.is_empty()) && fellow_speculative.erase(p_hash)) {
			fellow_in_flight.decrement(); // decision 0496
			fellow_last_progress_usec.set(OS::get_singleton()->get_ticks_usec());
			fellow_next = true;
		}
		compiled_queue_mutex.unlock();
		if (fellow_next) {
			// Decision 0496: the next held one, from this worker thread — the threads stay busy while the render thread
			// waits for a pipeline it needs (queued ahead of the held ones, which are submitted one at a time).
			fellow_submit_held(fellow_max_in_flight.get());
		}
	}

	// FellowEngine (decision 0496): a speculative compilation held, not submitted (see fellow_held).
	void fellow_hold_pipeline(const Key &p_key, uint32_t p_key_hash, RSE::PipelineSource p_source) {
		bool first = false;
		{
			MutexLock local_lock(local_mutex);
			if (compilation_set.has(p_key_hash) || fellow_held_set.has(p_key_hash)) {
				return;
			}
			fellow_held_set.insert(p_key_hash);
			fellow_held.push_back({ p_key, p_key_hash, p_source });
			first = fellow_held.size() - fellow_held_next == 1;
		}
		if (first) {
			MutexLock reg_lock(fellow_registry_mutex);
			if (fellow_registry.find(this) < 0) {
				fellow_registry.push_back(this);
			}
		}
	}

	// FellowEngine (decision 0496): the held compilations of every map of this type submitted while fewer than p_max (the
	// worker threads) are in flight — once a frame, and as each one finishes. A compilation that failed never reports:
	// after 10 s without one submitted, the count starts again.
	static void fellow_submit_held(int32_t p_max) {
		fellow_max_in_flight.set(p_max);
		const uint64_t now = OS::get_singleton()->get_ticks_usec();
		if (fellow_in_flight.get() > 0 && now - fellow_last_progress_usec.get() > 10000000) {
			fellow_in_flight.set(0);
		}
		if (fellow_in_flight.get() >= p_max) {
			return;
		}
		MutexLock reg_lock(fellow_registry_mutex);
		const int32_t before = fellow_in_flight.get();
		uint32_t i = 0;
		while (i < fellow_registry.size() && fellow_in_flight.get() < p_max) {
			if (fellow_registry[i]->_fellow_submit_some(p_max)) {
				fellow_registry.remove_at_unordered(i);
			} else {
				i++;
			}
		}
		if (fellow_in_flight.get() > before) {
			fellow_last_progress_usec.set(now);
		}
	}

	// Start compilation of a pipeline ahead of time in the background. Returns true if the compilation was started, false if it wasn't required. Source is only used for collecting statistics.
	void compile_pipeline(const Key &p_key, uint32_t p_key_hash, RSE::PipelineSource p_source, bool p_high_priority) {
		DEV_ASSERT((creation_object != nullptr) && (creation_function != nullptr) && "Creation object and function was not set before attempting to compile a pipeline.");

		MutexLock local_lock(local_mutex);
		if (compilation_set.has(p_key_hash)) {
			// Check if the pipeline was already submitted.
			return;
		}

		// Record the pipeline as submitted, a task can't be started for it again.
		compilation_set.insert(p_key_hash);

		if (compilations_mutex != nullptr) {
			MutexLock compilations_lock(*compilations_mutex);
			compilations[p_source]++;
		}

#if PRINT_PIPELINE_COMPILATION_KEYS
		String source_name = "UNKNOWN";
		switch (p_source) {
			case RSE::PIPELINE_SOURCE_CANVAS:
				source_name = "CANVAS";
				break;
			case RSE::PIPELINE_SOURCE_MESH:
				source_name = "MESH";
				break;
			case RSE::PIPELINE_SOURCE_SURFACE:
				source_name = "SURFACE";
				break;
			case RSE::PIPELINE_SOURCE_DRAW:
				source_name = "DRAW";
				break;
			case RSE::PIPELINE_SOURCE_SPECIALIZATION:
				source_name = "SPECIALIZATION";
				break;
		}

		print_line("HASH:", p_key_hash, "SOURCE:", source_name);
#endif

		// Queue a background compilation task.
		WorkerThreadPool::TaskID task_id = WorkerThreadPool::get_singleton()->add_template_task(creation_object, creation_function, p_key, p_high_priority, "PipelineCompilation");
		compilation_tasks.insert(p_key_hash, task_id);
	}

	void wait_for_pipeline(uint32_t p_key_hash) {
		WorkerThreadPool::TaskID task_id_to_wait = WorkerThreadPool::INVALID_TASK_ID;

		{
			MutexLock local_lock(local_mutex);
			if (!compilation_set.has(p_key_hash)) {
				// The pipeline was never submitted, we can't wait for it.
				return;
			}

			HashMap<uint32_t, WorkerThreadPool::TaskID>::Iterator task_it = compilation_tasks.find(p_key_hash);
			if (task_it != compilation_tasks.end()) {
				// Wait for and remove the compilation task if it exists.
				task_id_to_wait = task_it->value;
				compilation_tasks.remove(task_it);
			}
		}

		if (task_id_to_wait != WorkerThreadPool::INVALID_TASK_ID) {
			Fellow::CostScope fellow_cost(Fellow::stats().cost_pipeline_wait_usec, Fellow::stats().cost_pipeline_waits);
			WorkerThreadPool::get_singleton()->wait_for_task_completion(task_id_to_wait);
		}
	}

	// FellowEngine parallel recording (decision 0018): a lookup of the map alone, for the threads recording a forked draw
	// list (nothing writes the map meanwhile: get_pipeline() is the render thread's, and it records a segment too).
	// False if the pipeline is not in the map; the list is then recorded again serially, with get_pipeline().
	bool fellow_find_pipeline(uint32_t p_key_hash, RID &r_pipeline) const {
		const typename RBMap<uint32_t, RID>::Element *e = hash_map.find(p_key_hash);
		if (e == nullptr) {
			return false;
		}
		r_pipeline = e->value();
		return true;
	}

	// Retrieve a pipeline. It'll return an empty pipeline if it's not available yet, but it'll be guaranteed to succeed if 'wait for compilation' is true and stall as necessary. Source is just an optional number to aid debugging.
	RID get_pipeline(const Key &p_key, uint32_t p_key_hash, bool p_wait_for_compilation, RSE::PipelineSource p_source) {
		RBMap<uint32_t, RID>::Element *e = hash_map.find(p_key_hash);

		if (e == nullptr) {
			// Check if there's any new pipelines that need to be added and try again. This method triggers a mutex lock.
			if (_add_new_pipelines_to_map()) {
				e = hash_map.find(p_key_hash);
			}
		}

		if (e == nullptr) {
			// Request compilation. The method will ignore the request if it's already being compiled.
			compile_pipeline(p_key, p_key_hash, p_source, p_wait_for_compilation);

			if (p_wait_for_compilation) {
				wait_for_pipeline(p_key_hash);
				_add_new_pipelines_to_map();

				e = hash_map.find(p_key_hash);
				if (e != nullptr) {
					return e->value();
				} else {
					// Pipeline could not be compiled due to an internal error. Store an empty RID so compilation is not attempted again.
					hash_map[p_key_hash] = RID();
					return RID();
				}
			} else {
				return RID();
			}
		} else {
			return e->value();
		}
	}

	// Delete all cached pipelines. Can stall if background compilation is in progress.
	void clear_pipelines() {
		_wait_for_all_pipelines();
		_add_new_pipelines_to_map();
		{
			MutexLock local_lock(local_mutex); // decision 0496: the held compilations dropped with the rest
			fellow_held.clear();
			fellow_held_set.clear();
			fellow_held_next = 0;
		}

		for (KeyValue<uint32_t, RID> entry : hash_map) {
			RD::get_singleton()->free_rid(entry.value);
		}

		hash_map.clear();
		compilation_set.clear();
	}

	// Set the external pipeline compilations array to increase the counters on every time a pipeline is compiled.
	void set_compilations(uint32_t *p_compilations, Mutex *p_compilations_mutex) {
		compilations = p_compilations;
		compilations_mutex = p_compilations_mutex;
	}

	void set_creation_object_and_function(CreationClass *p_creation_object, CreationFunction p_creation_function) {
		creation_object = p_creation_object;
		creation_function = p_creation_function;
	}

	PipelineHashMapRD() {}

	~PipelineHashMapRD() {
		{
			MutexLock reg_lock(fellow_registry_mutex); // decision 0496
			int64_t idx = fellow_registry.find(this);
			if (idx >= 0) {
				fellow_registry.remove_at_unordered(idx);
			}
		}
		clear_pipelines();
	}
};
