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
#include "core/os/thread.h"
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

namespace Fellow {
// FellowEngine (decision 0500): the pipeline compilations queued or running, every renderer's, and those held to be
// submitted later (the statistics' "pipelines_compiling" and "pipelines_held": a loading screen's progress while
// frame/skip_uncompiled_draws leaves out of the frames what is not compiled yet).
extern SafeNumeric<int32_t> pipelines_compiling;
extern SafeNumeric<int32_t> pipelines_held;
} // namespace Fellow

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

	// FellowEngine (decision 0500, frame/skip_uncompiled_draws): the ubershaders Godot asks for as a scene's surfaces are
	// set up — every surface's in every pass it could be drawn in, hundreds at high priority — held here, and those draws
	// asked for and were left out without queued ahead of them (fellow_compile_soon()); fellow_submit_held() submits them
	// a few at a time (once a frame, and as each finishes): a draw's at high priority, up to half the worker threads, the
	// held at low priority, up to the pool's low-priority threads. The rest of the pool stays free for what a frame waits
	// for: the physics step's tasks, the 2D renderer's pipelines, shader variants. One asked for again or compiled
	// meanwhile is skipped when its turn comes. (Decision 0496 held them with draws that waited for their ubershaders:
	// rejected, a frame then waited for each in turn.)
	struct FellowHeld {
		Key key;
		uint32_t hash = 0;
		RSE::PipelineSource source = RSE::PIPELINE_SOURCE_SURFACE;
	};
	LocalVector<FellowHeld> fellow_held; // local_mutex
	uint32_t fellow_held_next = 0; // local_mutex
	RBSet<uint32_t> fellow_held_set; // local_mutex
	LocalVector<FellowHeld> fellow_soon; // local_mutex: asked for by draws, submitted first
	uint32_t fellow_soon_next = 0; // local_mutex
	// Decision 0625 (frame/compile_waited_pipelines): the submitted compilations no thread has started, and the tasks of
	// those the waiting thread took over (get_pipeline()): they do nothing, but the map waits for them before it goes.
	RBSet<uint32_t> fellow_queued; // local_mutex
	LocalVector<WorkerThreadPool::TaskID> fellow_abandoned; // local_mutex
	LocalVector<Thread *> fellow_threads; // decision 0626, the render thread's: compilations on threads of their own
	static inline SafeNumeric<int32_t> fellow_own_in_flight; // of maps of this type; the queued ones wait for them
	static void _fellow_thread_compile(void *p_map_and_key) {
		Pair<PipelineHashMapRD *, Key> *job = static_cast<Pair<PipelineHashMapRD *, Key> *>(p_map_and_key);
		static const bool debug = OS::get_singleton()->has_environment("FELLOW_PIPELINES_DEBUG");
		const uint64_t from = OS::get_singleton()->get_ticks_msec();
		(job->first->creation_object->*(job->first->creation_function))(job->second);
		if (debug) {
			const uint64_t now = OS::get_singleton()->get_ticks_msec();
			print_line(vformat("FellowEngine: stand-in pipeline %x compiled at %.3f s, %d ms", job->second.hash(), now / 1e3, int64_t(now - from)));
		}
		Fellow::pipelines_compiling.decrement();
		memdelete(job);
		if (fellow_own_in_flight.decrement() == 0 && fellow_held_count.get() > 0) {
			fellow_submit_held(fellow_max_soon.get(), fellow_max_in_flight.get());
		}
	}
	enum FellowKind {
		FELLOW_KIND_PLAIN, // stock's compile_pipeline()
		FELLOW_KIND_SOON, // a draw's: high priority, counted in fellow_soon_in_flight
		FELLOW_KIND_HELD, // a held one: low priority, counted in fellow_in_flight
		FELLOW_KIND_FIRST, // decision 0627: high priority, counted in fellow_own_in_flight (the queued ones wait)
	};
	static inline SafeNumeric<int32_t> fellow_in_flight; // held ones of maps of this type submitted, not finished
	static inline SafeNumeric<int32_t> fellow_soon_in_flight; // draws' ones submitted, not finished
	static inline SafeNumeric<int32_t> fellow_max_in_flight; // the pool's low-priority threads (fellow_submit_held())
	static inline SafeNumeric<int32_t> fellow_max_soon; // half the worker threads (fellow_submit_held())
	static inline SafeNumeric<int32_t> fellow_held_count; // held or queued by draws, in maps of this type
	static inline Mutex fellow_registry_mutex; // taken before a map's local_mutex, never after
	static inline LocalVector<PipelineHashMapRD *> fellow_registry; // the maps holding compilations

	// Submits this map's queued compilations — the draws' first, while fewer than p_max_soon of them are in flight, then
	// the held, while fewer than p_max of those are; true once it holds none.
	bool _fellow_submit_some(int32_t p_max_soon, int32_t p_max) {
		while (true) {
			FellowHeld h;
			FellowKind kind = FELLOW_KIND_HELD;
			{
				MutexLock local_lock(local_mutex);
				if (fellow_soon_next < fellow_soon.size() && fellow_soon_in_flight.get() < p_max_soon) {
					h = fellow_soon[fellow_soon_next++];
					kind = FELLOW_KIND_SOON;
					if (fellow_soon_next >= fellow_soon.size()) {
						fellow_soon.clear();
						fellow_soon_next = 0;
					}
				} else if (fellow_held_next < fellow_held.size() && fellow_in_flight.get() < p_max) {
					h = fellow_held[fellow_held_next++];
					fellow_held_set.erase(h.hash);
				} else {
					if (fellow_held_next >= fellow_held.size()) {
						fellow_held.clear();
						fellow_held_next = 0;
					}
					return fellow_held.is_empty() && fellow_soon_next >= fellow_soon.size();
				}
				fellow_held_count.decrement();
				Fellow::pipelines_held.decrement();
				if (compilation_set.has(h.hash)) {
					continue; // asked for meanwhile, or submitted from the other queue
				}
			}
			_fellow_submit(h.key, h.hash, h.source, kind == FELLOW_KIND_SOON, kind);
		}
	}

	void _fellow_register() {
		MutexLock reg_lock(fellow_registry_mutex);
		if (fellow_registry.find(this) < 0) {
			fellow_registry.push_back(this);
		}
	}

	// A compilation task (decision 0500): the creation function, then the counts lowered (whether or not it made a
	// pipeline). Nothing of this map is touched after the creation function: the map may be gone once it has added
	// its pipeline.
	// Once the game quits (decision 0622), one not started yet is not compiled: nothing draws with it, and the shader it
	// belongs to waits for it before it is freed. (A draw that does wait for one then makes it itself, get_pipeline().)
	void _fellow_create(const Key &p_key) {
		{
			MutexLock local_lock(local_mutex);
			if (!fellow_queued.erase(p_key.hash())) {
				return; // compiled by the thread that waited for it
			}
		}
		if (!Fellow::quitting.is_set()) {
			(creation_object->*creation_function)(p_key);
		}
	}

	void _fellow_compile(Key p_key) {
		_fellow_create(p_key);
		Fellow::pipelines_compiling.decrement();
	}

	void _fellow_compile_held(Key p_key) {
		_fellow_create(p_key);
		Fellow::pipelines_compiling.decrement();
		fellow_in_flight.decrement();
		if (fellow_held_count.get() > 0) {
			fellow_submit_held(fellow_max_soon.get(), fellow_max_in_flight.get()); // the next, from this worker thread
		}
	}

	void _fellow_compile_first(Key p_key) {
		_fellow_create(p_key);
		Fellow::pipelines_compiling.decrement();
		if (fellow_own_in_flight.decrement() == 0 && fellow_held_count.get() > 0) {
			fellow_submit_held(fellow_max_soon.get(), fellow_max_in_flight.get());
		}
	}

	void _fellow_compile_soon(Key p_key) {
		_fellow_create(p_key);
		Fellow::pipelines_compiling.decrement();
		fellow_soon_in_flight.decrement();
		if (fellow_held_count.get() > 0) {
			fellow_submit_held(fellow_max_soon.get(), fellow_max_in_flight.get()); // the next, from this worker thread
		}
	}

	// compile_pipeline() below, for one of the queued compilations (p_kind: counted in flight, chained) or stock's.
	void _fellow_submit(const Key &p_key, uint32_t p_key_hash, RSE::PipelineSource p_source, bool p_high_priority, FellowKind p_kind) {
		DEV_ASSERT((creation_object != nullptr) && (creation_function != nullptr) && "Creation object and function was not set before attempting to compile a pipeline.");

		MutexLock local_lock(local_mutex);
		if (compilation_set.has(p_key_hash)) {
			// Check if the pipeline was already submitted.
			return;
		}

		// Record the pipeline as submitted, a task can't be started for it again.
		compilation_set.insert(p_key_hash);
		fellow_queued.insert(p_key_hash);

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
		// FellowEngine (decision 0500): through _fellow_compile(), which counts it while it is queued or running.
		Fellow::pipelines_compiling.increment();
		WorkerThreadPool::TaskID task_id;
		if (p_kind == FELLOW_KIND_HELD) {
			fellow_in_flight.increment();
			task_id = WorkerThreadPool::get_singleton()->add_template_task(this, &PipelineHashMapRD::_fellow_compile_held, p_key, p_high_priority, "PipelineCompilation");
		} else if (p_kind == FELLOW_KIND_FIRST) {
			fellow_own_in_flight.increment();
			task_id = WorkerThreadPool::get_singleton()->add_template_task(this, &PipelineHashMapRD::_fellow_compile_first, p_key, p_high_priority, "PipelineCompilation");
		} else if (p_kind == FELLOW_KIND_SOON) {
			fellow_soon_in_flight.increment();
			task_id = WorkerThreadPool::get_singleton()->add_template_task(this, &PipelineHashMapRD::_fellow_compile_soon, p_key, p_high_priority, "PipelineCompilation");
		} else {
			task_id = WorkerThreadPool::get_singleton()->add_template_task(this, &PipelineHashMapRD::_fellow_compile, p_key, p_high_priority, "PipelineCompilation");
		}
		compilation_tasks.insert(p_key_hash, task_id);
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
			for (WorkerThreadPool::TaskID task_id : fellow_abandoned) {
				tasks_to_wait.push_back(task_id);
			}
			fellow_abandoned.clear();
		}

		for (WorkerThreadPool::TaskID task_id : tasks_to_wait) {
			WorkerThreadPool::get_singleton()->wait_for_task_completion(task_id);
		}
	}

	// Decision 0625: a pipeline the calling thread waits for that no worker thread has started is compiled by the caller.
	// Queued, it would come after what the workers compile now and all that is queued before it: the 2D renderer's one
	// pipeline held a cold first frame for 6.5 s. True if it was compiled here.
	bool _fellow_compile_waited(const Key &p_key, uint32_t p_key_hash, RSE::PipelineSource p_source) {
		{
			MutexLock local_lock(local_mutex);
			if (!compilation_set.has(p_key_hash)) {
				compilation_set.insert(p_key_hash);
				if (compilations_mutex != nullptr) {
					MutexLock compilations_lock(*compilations_mutex);
					compilations[p_source]++;
				}
			} else if (fellow_queued.erase(p_key_hash)) {
				HashMap<uint32_t, WorkerThreadPool::TaskID>::Iterator task_it = compilation_tasks.find(p_key_hash);
				if (task_it != compilation_tasks.end()) {
					fellow_abandoned.push_back(task_it->value);
					compilation_tasks.remove(task_it);
				}
			} else {
				return false;
			}
		}
		(creation_object->*creation_function)(p_key);
		return true;
	}

public:
	void add_compiled_pipeline(uint32_t p_hash, RID p_pipeline) {
		compiled_queue_mutex.lock();
		compiled_queue.push_back({ p_hash, p_pipeline });
		compiled_queue_mutex.unlock();
	}

	// Start compilation of a pipeline ahead of time in the background. Returns true if the compilation was started, false if it wasn't required. Source is only used for collecting statistics.
	void compile_pipeline(const Key &p_key, uint32_t p_key_hash, RSE::PipelineSource p_source, bool p_high_priority) {
		_fellow_submit(p_key, p_key_hash, p_source, p_high_priority, FELLOW_KIND_PLAIN);
	}

	// FellowEngine (decision 0627): a pipeline that compiles fast and shows a surface meanwhile: at once at high priority,
	// the queued ones (draws' and held) after all of these.
	void fellow_compile_first(const Key &p_key, uint32_t p_key_hash, RSE::PipelineSource p_source) {
		_fellow_submit(p_key, p_key_hash, p_source, true, FELLOW_KIND_FIRST);
	}

	// FellowEngine (decision 0626): a pipeline compiled on a thread of its own, for the few the rest of the frame stands on
	// while hundreds compile: the worker threads' queue has no front to put it at. The render thread's.
	void fellow_compile_on_own_thread(const Key &p_key, uint32_t p_key_hash) {
		{
			MutexLock local_lock(local_mutex);
			if (compilation_set.has(p_key_hash)) {
				return;
			}
			compilation_set.insert(p_key_hash);
		}
		Fellow::pipelines_compiling.increment();
		fellow_own_in_flight.increment();
		Thread *thread = memnew(Thread);
		Pair<PipelineHashMapRD *, Key> *job = memnew((Pair<PipelineHashMapRD *, Key>)(this, p_key));
		fellow_threads.push_back(thread);
		thread->start(&PipelineHashMapRD::_fellow_thread_compile, job);
	}

	// FellowEngine (decision 0500): a speculative compilation held, not submitted (see fellow_held).
	void fellow_hold_pipeline(const Key &p_key, uint32_t p_key_hash, RSE::PipelineSource p_source) {
		bool first = false;
		{
			MutexLock local_lock(local_mutex);
			if (compilation_set.has(p_key_hash) || fellow_held_set.has(p_key_hash)) {
				return;
			}
			fellow_held_set.insert(p_key_hash);
			fellow_held.push_back({ p_key, p_key_hash, p_source });
			fellow_held_count.increment();
			Fellow::pipelines_held.increment();
			first = fellow_held.size() - fellow_held_next == 1;
		}
		if (first) {
			_fellow_register();
		}
	}

	// FellowEngine (decision 0500): a pipeline a draw asked for and was left out without (held, or never asked for):
	// queued ahead of the held ones, submitted at high priority as soon as fewer than half the worker threads compile the
	// draws' (at once if there is room).
	void fellow_compile_soon(const Key &p_key, uint32_t p_key_hash, RSE::PipelineSource p_source) {
		{
			MutexLock local_lock(local_mutex);
			if (compilation_set.has(p_key_hash)) {
				return;
			}
			for (uint32_t i = fellow_soon_next; i < fellow_soon.size(); i++) {
				if (fellow_soon[i].hash == p_key_hash) {
					return;
				}
			}
			fellow_soon.push_back({ p_key, p_key_hash, p_source });
			fellow_held_count.increment();
			Fellow::pipelines_held.increment();
		}
		_fellow_register();
		fellow_submit_held(fellow_max_soon.get(), fellow_max_in_flight.get());
	}

	// FellowEngine (decision 0500): the queued compilations of every map of this type submitted — the draws' while fewer
	// than p_max_soon of them are in flight, the held while fewer than p_max. Once a frame (the renderer's update(): half
	// the worker threads and the pool's low-priority threads) and as each finishes.
	static void fellow_submit_held(int32_t p_max_soon, int32_t p_max) {
		p_max_soon = MAX(1, p_max_soon);
		p_max = MAX(1, p_max);
		fellow_max_soon.set(p_max_soon);
		fellow_max_in_flight.set(p_max);
		if (Fellow::quitting.is_set()) {
			return; // decision 0622: the held ones dropped with their maps
		}
		if (fellow_own_in_flight.get() > 0) {
			return; // decision 0626: the processor left to the few that show the whole scene
		}
		if (fellow_held_count.get() <= 0 || (fellow_soon_in_flight.get() >= p_max_soon && fellow_in_flight.get() >= p_max)) {
			return;
		}
		MutexLock reg_lock(fellow_registry_mutex);
		// The draws' first, across the maps; then the held.
		for (uint32_t i = 0; i < fellow_registry.size() && fellow_soon_in_flight.get() < p_max_soon; i++) {
			fellow_registry[i]->_fellow_submit_some(p_max_soon, 0);
		}
		uint32_t i = 0;
		while (i < fellow_registry.size()) {
			if (fellow_registry[i]->_fellow_submit_some(p_max_soon, p_max)) {
				fellow_registry.remove_at_unordered(i);
			} else {
				i++;
			}
		}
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
			// FellowEngine (decision 0625): the 2D renderer's, waited for and started by no thread, is compiled here (a 3D
			// draw that waits needs what the workers compile anyway: its frame came 3 s of 98 later when it did the same).
			const bool fellow_compiled = p_wait_for_compilation && p_source == RSE::PIPELINE_SOURCE_CANVAS && Fellow::frame_compile_waited_pipelines() && _fellow_compile_waited(p_key, p_key_hash, p_source);
			if (!fellow_compiled) {
				compile_pipeline(p_key, p_key_hash, p_source, p_wait_for_compilation);
			}

			if (p_wait_for_compilation) {
				if (!fellow_compiled) {
					wait_for_pipeline(p_key_hash);
				}
				_add_new_pipelines_to_map();

				e = hash_map.find(p_key_hash);
				if (e == nullptr && Fellow::quitting.is_set()) {
					// FellowEngine (decision 0622): its task compiles nothing any more, and this draw (a frame a script asks for
					// as the game quits) waits for it.
					(creation_object->*creation_function)(p_key);
					_add_new_pipelines_to_map();
					e = hash_map.find(p_key_hash);
				}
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
		{
			MutexLock local_lock(local_mutex); // decision 0500: the held compilations dropped with the rest
			const int32_t held = int32_t(fellow_held.size() - fellow_held_next + fellow_soon.size() - fellow_soon_next);
			fellow_held_count.sub(held);
			Fellow::pipelines_held.sub(held);
			fellow_held.clear();
			fellow_held_set.clear();
			fellow_held_next = 0;
			fellow_soon.clear();
			fellow_soon_next = 0;
		}
		_wait_for_all_pipelines();
		for (Thread *thread : fellow_threads) { // decision 0626
			thread->wait_to_finish();
			memdelete(thread);
		}
		fellow_threads.clear();
		_add_new_pipelines_to_map();
		{
			MutexLock local_lock(local_mutex);
			compilation_tasks.clear(); // decision 0622: those that compiled nothing, waited for above
			fellow_queued.clear();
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
			MutexLock reg_lock(fellow_registry_mutex); // decision 0500
			const int64_t idx = fellow_registry.find(this);
			if (idx >= 0) {
				fellow_registry.remove_at_unordered(idx);
			}
		}
		clear_pipelines();
	}
};
