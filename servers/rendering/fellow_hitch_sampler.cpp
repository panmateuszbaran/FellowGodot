/**************************************************************************/
/*  fellow_hitch_sampler.cpp                                              */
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

#include "fellow_hitch_sampler.h"

#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "core/debugger/engine_debugger.h"
#include "core/io/file_access.h"
#include "core/math/math_funcs.h"
#include "core/os/memory.h"
#include "core/os/mutex.h"
#include "core/os/semaphore.h"
#include "core/os/os.h"
#include "core/os/thread.h"
#include "core/string/print_string.h"
#include "core/string/ustring.h"
#include "core/templates/hash_map.h"
#include "core/templates/list.h"
#include "core/templates/local_vector.h"
#include "core/templates/sort_array.h"
#include "core/variant/array.h"

#include <atomic>
#include <cstring>

#if defined(WINDOWS_ENABLED) && (defined(_M_X64) || defined(__x86_64__))
#define FELLOW_HITCH_WINDOWS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <dbghelp.h>
#include <tlhelp32.h>
#ifdef _MSC_VER
#include <intrin.h>
#pragma comment(lib, "dbghelp.lib") // the platform links it only for its crash handler's builds
#else
#include <x86intrin.h>
#endif
#elif defined(__linux__) && defined(__GLIBC__)
#define FELLOW_HITCH_LINUX
#include <cxxabi.h>
#include <dirent.h>
#include <dlfcn.h>
#include <execinfo.h>
#include <link.h>
#include <signal.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#endif

#if defined(FELLOW_HITCH_WINDOWS) || defined(FELLOW_HITCH_LINUX)
#define FELLOW_HITCH_SUPPORTED
#endif

namespace {
std::atomic<uint64_t> hitch_count{ 0 };
std::atomic<uint64_t> sample_count{ 0 };
std::atomic<uint64_t> base_usec{ 0 }; // the reports' "s in": the sampler's start (the CPU's, else the first GPU frame's)

// Decision 0239: the script language's call stack (set once by GDScript; describe() used under script_hooks_mutex, which
// clearing the hooks takes too).
FellowHitchSampler::ScriptStackHooks script_hooks;
Mutex script_hooks_mutex;

// The editor's debugger (milestone 119, decision 0238): hitches sent as they happen, by the main thread at its next frame
// step (it alone runs while the debugger exists: none is sent after the main loop).
std::atomic<bool> live_on{ false }; // a debugger was attached when the sampler started
Mutex live_outbox_mutex;
LocalVector<Pair<String, Array>> live_outbox;
std::atomic<uint32_t> live_outbox_count{ 0 };

void live_post(const String &p_message, const Array &p_data) {
	MutexLock lock(live_outbox_mutex);
	if (live_outbox.size() >= 64) {
		return; // nobody reading: the exit report has them
	}
	live_outbox.push_back(Pair<String, Array>(p_message, p_data));
	live_outbox_count.store(live_outbox.size(), std::memory_order_release);
}

void live_flush() {
	LocalVector<Pair<String, Array>> outbox;
	{
		MutexLock lock(live_outbox_mutex);
		outbox = live_outbox;
		live_outbox.clear();
		live_outbox_count.store(0, std::memory_order_release);
	}
	if (!EngineDebugger::is_active()) {
		return;
	}
	for (const Pair<String, Array> &message : outbox) {
		EngineDebugger::get_singleton()->send_message(message.first, message.second);
	}
}

// The GPU's side (milestone 119, decision 0237).
constexpr uint32_t GPU_MAX_HITCHES = 64;
constexpr uint32_t GPU_SHOWN_PASSES = 6;
constexpr double GPU_AVERAGE_FRAMES = 32.0; // the averages follow about this many ordinary frames

struct GpuPass {
	String name;
	double usec = 0.0;
	double average_usec = -1.0; // -1: not seen in an ordinary frame
};

struct GpuHitch {
	uint64_t frame = 0;
	double at_sec = 0.0; // when its first timestamp was recorded, from base_usec
	double passes_usec = 0.0; // first timestamp to last
	double passes_average_usec = 0.0;
	double gap_usec = -1.0; // after the previous frame's last timestamp (-1: that frame had none)
	double gap_average_usec = 0.0;
	double cpu_gap_usec = 0.0; // the CPU's time from recording the previous frame's last timestamp to this one's first
	// The asynchronous compute queue's part (-1: none): its first timestamp from the frame's earliest, and its span.
	double async_start_usec = -1.0;
	double async_span_usec = 0.0;
	double async_start_average_usec = 0.0;
	double async_span_average_usec = 0.0;
	uint32_t markers = 0;
	LocalVector<GpuPass> passes; // the longest past their average
};

std::atomic<int> gpu_state{ 0 }; // 0 not read yet, 1 on, -1 off
// Milestone 121 (decision 0243): the editor asked for a frame's passes (the time it asked, 0: none pending); the
// timestamps are captured until one recorded after it is read back.
std::atomic<uint64_t> capture_requested_usec{ 0 };
// Decision 0244: the editor asked for every frame recorded between these times (until 0: none); the frames are sent in
// batches as their timestamps are read back, the last batch marked, and the request cleared then.
std::atomic<uint64_t> record_from_usec{ 0 };
std::atomic<uint64_t> record_until_usec{ 0 };
Array record_batch; // the render thread's alone
uint64_t record_last_cpu_usec = 0;
uint32_t record_sent = 0;
constexpr uint32_t RECORD_BATCH = 30;
constexpr uint32_t RECORD_MAX_FRAMES = 3000;
std::atomic<uint64_t> gpu_hitch_count{ 0 };
Mutex gpu_mutex;
double gpu_threshold_usec = 33300.0;
HashMap<String, double> gpu_pass_average; // a pass's time in the ordinary frames (summed within a frame)
double gpu_passes_average = 0.0;
double gpu_async_start_average = 0.0; // the asynchronous part's start into the frame, and its span (ordinary frames)
double gpu_async_span_average = 0.0;
uint64_t gpu_async_frames = 0;
double gpu_gap_average = 0.0;
uint64_t gpu_frames = 0;
uint64_t gpu_ordinary_frames = 0;
uint64_t gpu_gap_frames = 0;
uint64_t gpu_prev_frame = 0;
uint64_t gpu_prev_end_nsec = 0;
uint64_t gpu_prev_cpu_last_usec = 0;
bool gpu_prev_valid = false;
double gpu_longest_passes = 0.0;
double gpu_longest_gap = 0.0;
LocalVector<GpuHitch> gpu_hitches;
uint64_t gpu_hitches_dropped = 0;

double gpu_follow(double p_average, double p_value, uint64_t p_count) {
	return p_average + (p_value - p_average) / MIN(double(p_count), GPU_AVERAGE_FRAMES);
}

String gpu_hitch_text(uint32_t p_number, const GpuHitch &hitch) {
	const String gap = hitch.gap_usec >= 0.0 ? vformat("began %.1f ms after the previous frame's last timestamp (average %.2f; the CPU's own time between recording the two, less its waits for the GPU, %.1f ms)", hitch.gap_usec / 1000.0, hitch.gap_average_usec / 1000.0, hitch.cpu_gap_usec / 1000.0) : String("followed a frame that was not timed");
	String passes;
	for (uint32_t i = 0; i < hitch.passes.size(); i++) {
		const GpuPass &pass = hitch.passes[i];
		passes += vformat("\n    \"%s\" %.2f ms (%s)", pass.name, pass.usec / 1000.0, pass.average_usec >= 0.0 ? vformat("average %.2f", pass.average_usec / 1000.0) : String("not in an ordinary frame"));
	}
	const String async = hitch.async_start_usec >= 0.0 ? vformat(" The asynchronous compute queue's part began %.1f ms into the frame (average %.2f) and took %.1f ms (average %.2f).", hitch.async_start_usec / 1000.0, hitch.async_start_average_usec / 1000.0, hitch.async_span_usec / 1000.0, hitch.async_span_average_usec / 1000.0) : String();
	return vformat("FellowEngine GPU hitch %d: recorded %.2f s in (read back at drawn frame %d): its passes %.1f ms (average %.2f), %d timestamps; it %s.%s The passes longest past their averages:%s",
			p_number, hitch.at_sec, (int64_t)hitch.frame, hitch.passes_usec / 1000.0, hitch.passes_average_usec / 1000.0, hitch.markers, gap, async, passes);
}

// Decisions 0242, 0243: a frame's passes for the editor's time line — [name, queue (0 main, 1 async), start and length in
// microseconds from the frame's earliest timestamp, the pass's average (-1: none; -2: the sampler off, no averages)].
// gpu_mutex need not be held: the averages are read without it (the render thread alone writes them).
Array gpu_timeline(uint32_t p_count, const String *p_names, const uint64_t *p_gpu_nsec, const uint8_t *p_async, uint64_t p_first_nsec, bool p_averages) {
	Array timeline;
	for (uint32_t i = 0; i + 1 < p_count; i++) {
		const uint8_t queue = p_async ? p_async[i] : 0;
		uint32_t next = i + 1;
		while (p_async && next < p_count && p_async[next] != queue) {
			next++;
		}
		if (next >= p_count || p_gpu_nsec[next] < p_gpu_nsec[i]) {
			continue;
		}
		const String name = queue ? p_names[i] + " (async queue)" : p_names[i];
		const double *average = p_averages ? gpu_pass_average.getptr(name) : nullptr;
		Array pass;
		pass.push_back(p_names[i]);
		pass.push_back(int(queue));
		pass.push_back(double(p_gpu_nsec[i] - p_first_nsec) / 1000.0);
		pass.push_back(double(p_gpu_nsec[next] - p_gpu_nsec[i]) / 1000.0);
		pass.push_back(average ? *average : (p_averages ? -1.0 : -2.0));
		timeline.push_back(pass);
	}
	return timeline;
}

void gpu_report() {
	MutexLock lock(gpu_mutex);
	if (gpu_state.load(std::memory_order_acquire) != 1 || gpu_frames == 0) {
		return;
	}
	const String head = vformat("%d frames timed on the GPU; their passes %.2f ms on average (the longest %.1f ms), %.2f ms from one frame's last timestamp to the next one's first (the longest %.1f ms)",
			(int64_t)gpu_frames, gpu_passes_average / 1000.0, gpu_longest_passes / 1000.0, gpu_gap_average / 1000.0, gpu_longest_gap / 1000.0);
	if (gpu_hitches.is_empty()) {
		print_line(vformat("FellowEngine GPU hitches: none over %.1f ms (%s).", gpu_threshold_usec / 1000.0, head));
		return;
	}
	print_line(vformat("FellowEngine GPU hitches: %d over %.1f ms%s (%s).", (int64_t)gpu_hitch_count.load(), gpu_threshold_usec / 1000.0,
			gpu_hitches_dropped > 0 ? vformat(", %d not kept", (int64_t)gpu_hitches_dropped) : String(), head));
	for (uint32_t h = 0; h < gpu_hitches.size(); h++) {
		print_line(gpu_hitch_text(h + 1, gpu_hitches[h]));
	}
}
} // namespace

#ifdef FELLOW_HITCH_SUPPORTED

namespace {

constexpr uint32_t MAX_DEPTH = 64;
constexpr uint32_t MAX_SAMPLES = 256; // the stepping thread's, a hitch (spread over it: see stride)
constexpr uint32_t MAX_THREADS = 128; // other threads followed during a hitch
constexpr uint32_t MAX_OTHER_STACKS = 2048; // their samples, a hitch
constexpr uint64_t OTHERS_BUDGET_USEC = 400; // the other threads sampled in turn after each sample of the stepping thread, for this long
constexpr uint64_t RELIST_USEC = 2000000; // the process's threads listed again between hitches
constexpr uint32_t MAX_HITCHES = 64;
constexpr uint32_t DURATION_RING = 16;
constexpr uint32_t NAME_SIZE = 64;

constexpr uint32_t MAX_SCRIPT_DEPTH = 16;

struct Stack {
	uint32_t depth = 0;
	uint64_t pc[MAX_DEPTH]; // [0] where the thread was, then return addresses outwards
	uint32_t script_depth = 0; // decision 0239: the script call levels, innermost first
	void *script_function[MAX_SCRIPT_DEPTH];
	int32_t script_line[MAX_SCRIPT_DEPTH];
};

// Decision 0239: the script call levels from p_head outwards, while they lie within [p_lo, p_hi) (Windows: the stack's
// copy, its pointers moved to it) or anywhere (p_hi 0: Linux, in the signal handler, on the thread itself). Reads only.
void walk_script(const uint8_t *p_head, uint64_t p_lo, uint64_t p_hi, Stack &r_stack) {
	const FellowHitchSampler::ScriptStackHooks &hooks = script_hooks;
	uint32_t count = 0;
	const uint8_t *level = p_head;
	while (level && count < MAX_SCRIPT_DEPTH && hooks.level_size > 0) {
		if (p_hi != 0 && (uint64_t(level) < p_lo || uint64_t(level) + hooks.level_size > p_hi)) {
			break;
		}
		void *function = *(void *const *)(level + hooks.function_offset);
		const int *line = *(const int *const *)(level + hooks.line_offset);
		int value = 0;
		if (line && (p_hi == 0 || (uint64_t(line) >= p_lo && uint64_t(line) + sizeof(int) <= p_hi))) {
			value = *line;
		}
		r_stack.script_function[count] = function;
		r_stack.script_line[count] = value;
		count++;
		level = *(const uint8_t *const *)(level + hooks.prev_offset);
	}
	r_stack.script_depth = count;
}

struct NativeThread {
	uint64_t os_id = 0;
#ifdef FELLOW_HITCH_WINDOWS
	HANDLE handle = nullptr;
#endif
};

enum SlotMode {
	SLOT_UNREGISTERED,
	SLOT_REGISTERED,
	SLOT_IGNORED, // the draw slot on the main thread: the main slot covers it
};

struct SlotState {
	std::atomic<int> mode{ SLOT_UNREGISTERED };
	std::atomic<uint64_t> begin_usec{ 0 }; // 0 between steps
	std::atomic<uint64_t> seq{ 0 };
	std::atomic<uint64_t> frame{ 0 };
	std::atomic<uint64_t> ring_seq[DURATION_RING];
	std::atomic<uint64_t> ring_usec[DURATION_RING];
	NativeThread thread;
	void **script_head = nullptr; // decision 0239: the thread's innermost script call level pointer
};

struct OtherThread {
	NativeThread thread;
	char name[NAME_SIZE];
	uint64_t cpu_first = 0;
	uint64_t cpu_last = 0;
	uint64_t t_first = 0;
	uint64_t t_last = 0;
	uint32_t cpu_reads = 0;
};

struct OtherSample {
	uint32_t thread = 0;
	Stack stack;
};

struct Capture {
	bool active = false;
	uint64_t seq = 0;
	uint64_t step_begin = 0;
	uint64_t frame = 0;
	uint64_t first_usec = 0;
	uint64_t last_usec = 0;
	uint64_t cpu_first = 0;
	uint64_t cpu_last = 0;
	uint32_t cpu_reads = 0;
	uint32_t samples = 0;
	uint32_t ticks = 0;
	// Milestone 336: a sample every stride ticks. When the stepping thread's samples fill (a step longer than about a
	// quarter of a second), every other one is dropped and the stride doubles: the samples cover the whole step, not
	// its first quarter second (a first frame of 90 s had been described by its first 0.26 s).
	uint32_t stride = 1;
	Stack *stacks = nullptr; // MAX_SAMPLES
	uint32_t thread_count = 0;
	uint32_t next_other = 0;
	OtherThread *threads = nullptr; // MAX_THREADS: the known threads' copies (their handles the list's) with this hitch's CPU times
	uint32_t other_count = 0;
	OtherSample *others = nullptr; // MAX_OTHER_STACKS
};

struct HitchOther {
	String name;
	uint64_t os_id = 0;
	double cpu_share = -1.0;
	LocalVector<Stack> stacks;
};

struct Hitch {
	uint32_t slot = 0;
	uint64_t frame = 0;
	uint64_t step_usec = 0;
	bool step_known = true;
	uint64_t at_usec = 0; // the step's start, from the sampler's start
	uint64_t first_offset_usec = 0; // the first sample, from the step's start
	uint64_t last_offset_usec = 0;
	double cpu_share = -1.0; // of the time between the first and the last sample
	LocalVector<Stack> stacks;
	LocalVector<HitchOther> others;
	HashMap<void *, String> script_names; // decision 0239: the sampled script functions, named when the step ended
};

std::atomic<int> sampler_state{ 0 }; // 0 not started, 1 running, -1 off
SlotState slots[FellowHitchSampler::SLOT_MAX];
Capture captures[FellowHitchSampler::SLOT_MAX];
Thread watchdog_thread;
std::atomic<bool> exit_requested{ false };
uint64_t watchdog_os_id = 0;
uint64_t start_threshold_usec = 0;
uint64_t report_threshold_usec = 0;
uint64_t sampler_start_usec = 0;
LocalVector<Hitch> hitches; // the watchdog's until it has stopped
uint32_t hitches_dropped = 0;
uint64_t steps_sampled = 0; // captures started (steps past half the threshold)

// The editor's debugger (decision 0238): a hitch handed to a thread of its own, which names it (symbolize() is slow:
// a process or a linker map) and posts it.
struct LiveHitch {
	uint32_t number = 0;
	Hitch hitch;
};
Thread live_thread;
Semaphore live_semaphore;
Mutex live_mutex;
LocalVector<LiveHitch> live_pending;
std::atomic<bool> live_exit{ false };
bool ever_started = false; // the watchdog ran (the sampler can be started from the editor only before that)
void live_queue(uint32_t p_number, const Hitch &p_hitch);
uint64_t longest_gap_usec = 0; // the longest wait between two samples of a stepping thread
OtherThread *known_threads = nullptr; // MAX_THREADS: the process's other threads, listed by the watchdog between hitches
uint32_t known_count = 0;
uint64_t known_listed_usec = 0;
double cpu_units_per_usec = 1.0;

const char *slot_name(uint32_t p_slot) {
	return p_slot == FellowHitchSampler::SLOT_MAIN ? "the main thread's frame step" : "the render thread's draw";
}

/* Platforms: the current thread's id and a handle the watchdog can sample it by; a thread's CPU time; a thread's stack;
 * the process's threads; the names of addresses. */

#ifdef FELLOW_HITCH_WINDOWS

uint8_t *stack_copy = nullptr;
constexpr uint64_t STACK_COPY_SIZE = 1024 * 1024;

typedef HRESULT(WINAPI *GetThreadDescriptionFn)(HANDLE, PWSTR *);
GetThreadDescriptionFn get_thread_description = nullptr;

bool platform_init() {
	stack_copy = (uint8_t *)memalloc(STACK_COPY_SIZE);
	HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
	if (kernel) {
		get_thread_description = (GetThreadDescriptionFn)(void *)GetProcAddress(kernel, "GetThreadDescription");
	}
	// QueryThreadCycleTime() counts the time-stamp counter's cycles: measure its rate.
	LARGE_INTEGER freq, q0, q1;
	QueryPerformanceFrequency(&freq);
	QueryPerformanceCounter(&q0);
	const uint64_t c0 = __rdtsc();
	Sleep(20);
	const uint64_t c1 = __rdtsc();
	QueryPerformanceCounter(&q1);
	const double usec = double(q1.QuadPart - q0.QuadPart) * 1000000.0 / double(freq.QuadPart);
	cpu_units_per_usec = usec > 0.0 ? double(c1 - c0) / usec : 1.0;
	return true;
}

void platform_finish() {
	if (stack_copy) {
		memfree(stack_copy);
		stack_copy = nullptr;
	}
}

uint64_t current_os_id() {
	return GetCurrentThreadId();
}

bool register_current(NativeThread &r_thread) {
	HANDLE handle = nullptr;
	if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &handle,
				THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0)) {
		return false;
	}
	r_thread.handle = handle;
	r_thread.os_id = GetCurrentThreadId();
	return true;
}

void close_thread(NativeThread &r_thread) {
	if (r_thread.handle) {
		CloseHandle(r_thread.handle);
		r_thread.handle = nullptr;
	}
}

bool thread_cpu(const NativeThread &p_thread, uint64_t &r_units) {
	ULONG64 cycles = 0;
	if (!p_thread.handle || !QueryThreadCycleTime(p_thread.handle, &cycles)) {
		return false;
	}
	r_units = cycles;
	return true;
}

// Unwinds a copied stack from its registers with the executable images' unwind tables (no locks are taken while the
// thread is suspended: it runs again before this). Plain data only, for the structured exception guard.
uint32_t unwind_copy(CONTEXT *p_context, uint64_t p_lo, uint64_t p_hi, uint64_t *r_pc, uint32_t p_max) {
	uint32_t depth = 0;
#ifdef _MSC_VER
	__try {
#endif
		while (depth < p_max) {
			const DWORD64 pc = p_context->Rip;
			if (pc == 0) {
				break;
			}
			r_pc[depth++] = pc;
			if (p_context->Rsp < p_lo || p_context->Rsp + 8 > p_hi) {
				break;
			}
			DWORD64 image_base = 0;
			PRUNTIME_FUNCTION function = RtlLookupFunctionEntry(pc, &image_base, nullptr);
			if (function) {
				PVOID handler_data = nullptr;
				DWORD64 establisher_frame = 0;
				RtlVirtualUnwind(UNW_FLAG_NHANDLER, image_base, pc, function, p_context, &handler_data, &establisher_frame, nullptr);
			} else {
				// A leaf function: the return address is on the top of the stack.
				p_context->Rip = *(const DWORD64 *)p_context->Rsp;
				p_context->Rsp += 8;
			}
		}
#ifdef _MSC_VER
	} __except (EXCEPTION_EXECUTE_HANDLER) {
	}
#endif
	return depth;
}

// Decision 0239: the script call levels in the stack's copy, under the structured exception guard (plain data only).
void walk_script_copy(const uint8_t *p_head, uint64_t p_lo, uint64_t p_hi, Stack &r_stack) {
#ifdef _MSC_VER
	__try {
#endif
		walk_script(p_head, p_lo, p_hi, r_stack);
#ifdef _MSC_VER
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		r_stack.script_depth = 0;
	}
#endif
}

bool sample_thread(const NativeThread &p_thread, Stack &r_stack, void **p_script_head) {
	r_stack.depth = 0;
	r_stack.script_depth = 0;
	if (!p_thread.handle || !stack_copy) {
		return false;
	}
	if (SuspendThread(p_thread.handle) == (DWORD)-1) {
		return false;
	}
	uint64_t script_head = 0;
	// While the thread is suspended: its registers and a copy of its stack, nothing that could take a lock it holds.
	CONTEXT context;
	memset(&context, 0, sizeof(context));
	context.ContextFlags = CONTEXT_FULL;
	bool ok = GetThreadContext(p_thread.handle, &context) != 0; // also waits for the suspension
	uint64_t lo = 0;
	uint64_t size = 0;
	if (ok) {
		MEMORY_BASIC_INFORMATION info;
		if (VirtualQuery((LPCVOID)context.Rsp, &info, sizeof(info)) == sizeof(info) && info.State == MEM_COMMIT) {
			lo = context.Rsp;
			const uint64_t top = uint64_t(info.BaseAddress) + uint64_t(info.RegionSize);
			size = MIN(top - lo, STACK_COPY_SIZE) & ~uint64_t(7);
			memcpy(stack_copy, (const void *)lo, size);
			if (p_script_head) {
				script_head = (uint64_t)*p_script_head; // the thread's own variable, read while it is suspended
			}
		} else {
			ok = false;
		}
	}
	ResumeThread(p_thread.handle);
	if (!ok || size == 0) {
		return false;
	}

	// Pointers into the stack (in the registers and on the stack itself) moved to the copy.
	const uint64_t hi = lo + size;
	const uint64_t copy_lo = uint64_t(stack_copy);
	const uint64_t delta = copy_lo - lo;
	DWORD64 *registers[] = { &context.Rax, &context.Rbx, &context.Rcx, &context.Rdx, &context.Rsi, &context.Rdi,
		&context.Rbp, &context.Rsp, &context.R8, &context.R9, &context.R10, &context.R11, &context.R12, &context.R13,
		&context.R14, &context.R15 };
	for (DWORD64 *reg : registers) {
		if (*reg >= lo && *reg < hi) {
			*reg += delta;
		}
	}
	uint64_t *words = (uint64_t *)stack_copy;
	for (uint64_t i = 0; i < size / 8; i++) {
		if (words[i] >= lo && words[i] < hi) {
			words[i] += delta;
		}
	}
	r_stack.depth = unwind_copy(&context, copy_lo, copy_lo + size, r_stack.pc, MAX_DEPTH);
	if (script_head >= lo && script_head < hi) {
		walk_script_copy((const uint8_t *)(script_head + delta), copy_lo, copy_lo + size, r_stack);
	}
	return r_stack.depth > 0;
}

void thread_name(HANDLE p_handle, char *r_name) {
	r_name[0] = 0;
	if (!get_thread_description || !p_handle) {
		return;
	}
	PWSTR description = nullptr;
	if (SUCCEEDED(get_thread_description(p_handle, &description)) && description) {
		WideCharToMultiByte(CP_UTF8, 0, description, -1, r_name, NAME_SIZE, nullptr, nullptr);
		r_name[NAME_SIZE - 1] = 0;
		LocalFree(description);
	}
}

void list_threads(OtherThread *r_threads, uint32_t &r_count, const uint64_t *p_skip, uint32_t p_skip_count) {
	r_count = 0;
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
	if (snapshot == INVALID_HANDLE_VALUE) {
		return;
	}
	const DWORD pid = GetCurrentProcessId();
	THREADENTRY32 entry;
	entry.dwSize = sizeof(entry);
	if (Thread32First(snapshot, &entry)) {
		do {
			if (entry.th32OwnerProcessID != pid || r_count >= MAX_THREADS) {
				continue;
			}
			bool skip = false;
			for (uint32_t i = 0; i < p_skip_count; i++) {
				skip = skip || p_skip[i] == entry.th32ThreadID;
			}
			if (skip) {
				continue;
			}
			HANDLE handle = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, entry.th32ThreadID);
			if (!handle) {
				continue;
			}
			OtherThread &other = r_threads[r_count++];
			other = OtherThread();
			other.thread.handle = handle;
			other.thread.os_id = entry.th32ThreadID;
			thread_name(handle, other.name);
		} while (Thread32Next(snapshot, &entry));
	}
	CloseHandle(snapshot);
}

// A linker map's functions (linkflags=/MAP): their addresses relative to the image and decorated names.
struct MapSymbols {
	Vector<uint8_t> text;
	struct Entry {
		uint32_t rva = 0;
		uint32_t name = 0; // offset in text, zero-terminated
		bool operator<(const Entry &p_other) const { return rva < p_other.rva; }
	};
	LocalVector<Entry> entries;

	static bool parse_hex(const uint8_t *p_from, const uint8_t *p_to, uint64_t &r_value) {
		r_value = 0;
		if (p_from >= p_to) {
			return false;
		}
		for (const uint8_t *c = p_from; c < p_to; c++) {
			const uint8_t ch = *c;
			uint32_t digit;
			if (ch >= '0' && ch <= '9') {
				digit = ch - '0';
			} else if (ch >= 'a' && ch <= 'f') {
				digit = ch - 'a' + 10;
			} else if (ch >= 'A' && ch <= 'F') {
				digit = ch - 'A' + 10;
			} else {
				return false;
			}
			r_value = (r_value << 4) | digit;
		}
		return true;
	}

	bool load(const String &p_path) {
		if (!FileAccess::exists(p_path)) {
			return false;
		}
		text = FileAccess::get_file_as_bytes(p_path);
		if (text.is_empty()) {
			return false;
		}
		uint8_t *data = text.ptrw();
		const int64_t size = text.size();
		uint64_t preferred_base = 0x140000000ull;
		int64_t line = 0;
		while (line < size) {
			int64_t end = line;
			while (end < size && data[end] != '\n') {
				end++;
			}
			// Tokens: "0001:00000000  ?name@@...  0000000140001000 f  lib:object.obj"
			const uint8_t *tokens[5];
			const uint8_t *token_ends[5];
			int count = 0;
			int64_t i = line;
			while (i < end && count < 5) {
				while (i < end && (data[i] == ' ' || data[i] == '\t' || data[i] == '\r')) {
					i++;
				}
				if (i >= end) {
					break;
				}
				tokens[count] = data + i;
				while (i < end && data[i] != ' ' && data[i] != '\t' && data[i] != '\r') {
					i++;
				}
				token_ends[count] = data + i;
				count++;
			}
			if (count >= 4 && token_ends[0] - tokens[0] == 13 && tokens[0][4] == ':' && token_ends[2] - tokens[2] == 16 &&
					token_ends[3] - tokens[3] == 1 && tokens[3][0] == 'f') {
				uint64_t address = 0;
				if (parse_hex(tokens[2], token_ends[2], address) && address >= preferred_base) {
					Entry entry;
					entry.rva = uint32_t(address - preferred_base);
					entry.name = uint32_t(tokens[1] - data);
					data[token_ends[1] - data] = 0; // the name terminated in place
					entries.push_back(entry);
				}
			} else if (count >= 5 && memcmp(tokens[0], "Preferred", 9) == 0) {
				uint64_t base = 0;
				if (parse_hex(tokens[4], token_ends[4], base) && base != 0) {
					preferred_base = base;
				}
			}
			line = end + 1;
		}
		entries.sort();
		return !entries.is_empty();
	}

	String lookup(uint32_t p_rva) const {
		if (entries.is_empty() || p_rva < entries[0].rva) {
			return String();
		}
		uint32_t lo = 0;
		uint32_t hi = entries.size();
		while (hi - lo > 1) {
			const uint32_t mid = (lo + hi) / 2;
			if (entries[mid].rva <= p_rva) {
				lo = mid;
			} else {
				hi = mid;
			}
		}
		const char *decorated = (const char *)text.ptr() + entries[lo].name;
		char undecorated[1024];
		if (decorated[0] == '?' && UnDecorateSymbolName(decorated, undecorated, sizeof(undecorated), UNDNAME_NAME_ONLY)) {
			return String::utf8(undecorated);
		}
		return String::utf8(decorated);
	}
};

void symbolize(const LocalVector<uint64_t> &p_addresses, HashMap<uint64_t, String> &r_names) {
	HANDLE process = GetCurrentProcess();
	SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_NO_PROMPTS);
	const String exe_path = OS::get_singleton()->get_executable_path();
	const String search = exe_path.get_base_dir().replace("/", "\\");
	const bool symbols = SymInitialize(process, search.utf8().get_data(), TRUE) != 0;
	HMODULE exe_module = GetModuleHandleW(nullptr);
	bool exe_pdb = false;
	if (symbols) {
		IMAGEHLP_MODULE64 info;
		memset(&info, 0, sizeof(info));
		info.SizeOfStruct = sizeof(info);
		if (SymGetModuleInfo64(process, (DWORD64)exe_module, &info)) {
			exe_pdb = info.SymType == SymPdb;
		}
	}
	// The map parsed once: the editor's debugger has each hitch named as it happens (decision 0238).
	static MapSymbols map;
	static int map_state = 0; // 0 not read, 1 read, -1 none
	if (!exe_pdb && map_state == 0) {
		map_state = map.load(exe_path.get_basename() + ".map") ? 1 : -1;
	}
	const bool map_loaded = !exe_pdb && map_state > 0;
	static bool told = false;
	if (!told) {
		told = true;
		print_line(vformat("FellowEngine hitch sampler: names from %s.", exe_pdb ? "the executable's PDB" : (map_loaded ? "the executable's linker map" : "exports only (no PDB or .map next to the executable)")));
	}

	alignas(8) uint8_t symbol_buffer[sizeof(SYMBOL_INFO) + 1024];
	for (uint64_t address : p_addresses) {
		HMODULE module = nullptr;
		GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(uintptr_t)address, &module);
		String module_name = "?";
		if (module) {
			wchar_t path[MAX_PATH];
			const DWORD length = GetModuleFileNameW(module, path, MAX_PATH);
			if (length > 0) {
				module_name = String::utf16((const char16_t *)path, length).replace("\\", "/").get_file();
			}
		}
		String name;
		if (module == exe_module && !exe_pdb) {
			if (map_loaded) {
				name = map.lookup(uint32_t(address - uint64_t(module)));
			}
		} else if (symbols) {
			SYMBOL_INFO *symbol = (SYMBOL_INFO *)symbol_buffer;
			memset(symbol, 0, sizeof(SYMBOL_INFO));
			symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
			symbol->MaxNameLen = 1024;
			DWORD64 displacement = 0;
			if (SymFromAddr(process, address, &displacement, symbol)) {
				name = String::utf8(symbol->Name);
				if ((symbol->Flags & SYMFLAG_EXPORT) && displacement > 0x400) {
					name += "+0x" + String::num_uint64(displacement, 16); // the nearest export: a hint only
				}
			}
		}
		if (name.is_empty()) {
			name = module_name + "+0x" + String::num_uint64(module ? address - uint64_t(module) : address, 16);
		} else if (module != exe_module) {
			name = module_name.get_basename() + "!" + name;
		}
		r_names.insert(address, name);
	}
	if (symbols) {
		SymCleanup(process);
	}
}

#elif defined(FELLOW_HITCH_LINUX)

int hitch_signal = 0;
std::atomic<int64_t> signal_target{ 0 };
std::atomic<int> signal_done{ 0 };
void *signal_frames[MAX_DEPTH + 8];
std::atomic<int> signal_count{ 0 };

void **signal_script_head = nullptr; // decision 0239: the target's innermost script call level pointer
Stack signal_script; // its script call levels (only the script fields)

void signal_handler(int, siginfo_t *, void *) {
	const int saved_errno = errno;
	if ((int64_t)syscall(SYS_gettid) == signal_target.load(std::memory_order_acquire)) {
		const int count = backtrace(signal_frames, MAX_DEPTH + 8);
		signal_count.store(count, std::memory_order_relaxed);
		signal_script.script_depth = 0;
		if (signal_script_head) {
			walk_script((const uint8_t *)*signal_script_head, 0, 0, signal_script); // the thread's own call levels
		}
		signal_done.store(1, std::memory_order_release);
	}
	errno = saved_errno;
}

bool platform_init() {
	void *prime[4];
	backtrace(prime, 4); // loads the unwinder outside a signal handler
	hitch_signal = SIGRTMIN + 7;
	struct sigaction action;
	memset(&action, 0, sizeof(action));
	action.sa_sigaction = signal_handler;
	action.sa_flags = SA_SIGINFO | SA_RESTART;
	sigemptyset(&action.sa_mask);
	if (sigaction(hitch_signal, &action, nullptr) != 0) {
		return false;
	}
	cpu_units_per_usec = 1000.0; // nanoseconds
	return true;
}

void platform_finish() {
}

uint64_t current_os_id() {
	return (uint64_t)syscall(SYS_gettid);
}

bool register_current(NativeThread &r_thread) {
	r_thread.os_id = current_os_id();
	return true;
}

void close_thread(NativeThread &r_thread) {
	r_thread.os_id = r_thread.os_id; // nothing to close
}

bool thread_cpu(const NativeThread &p_thread, uint64_t &r_units) {
	// The thread's scheduler CPU clock (MAKE_THREAD_CPUCLOCK(tid, CPUCLOCK_SCHED)).
	const clockid_t clock = clockid_t((~uint32_t(p_thread.os_id) << 3) | 6u);
	struct timespec ts;
	if (clock_gettime(clock, &ts) != 0) {
		return false;
	}
	r_units = uint64_t(ts.tv_sec) * 1000000000ull + uint64_t(ts.tv_nsec);
	return true;
}

bool sample_thread(const NativeThread &p_thread, Stack &r_stack, void **p_script_head) {
	r_stack.depth = 0;
	r_stack.script_depth = 0;
	signal_done.store(0, std::memory_order_relaxed);
	signal_script_head = p_script_head;
	signal_target.store((int64_t)p_thread.os_id, std::memory_order_release);
	if (syscall(SYS_tgkill, getpid(), (pid_t)p_thread.os_id, hitch_signal) != 0) {
		signal_target.store(0, std::memory_order_release);
		return false;
	}
	for (int i = 0; i < 2000 && !signal_done.load(std::memory_order_acquire); i++) {
		usleep(10);
	}
	signal_target.store(0, std::memory_order_release);
	if (!signal_done.load(std::memory_order_acquire)) {
		return false;
	}
	// [0] the handler, [1] the signal trampoline, [2] where the thread was.
	const int count = signal_count.load(std::memory_order_relaxed);
	for (int i = 2; i < count && r_stack.depth < MAX_DEPTH; i++) {
		r_stack.pc[r_stack.depth++] = (uint64_t)signal_frames[i];
	}
	r_stack.script_depth = signal_script.script_depth;
	for (uint32_t i = 0; i < signal_script.script_depth; i++) {
		r_stack.script_function[i] = signal_script.script_function[i];
		r_stack.script_line[i] = signal_script.script_line[i];
	}
	return r_stack.depth > 0;
}

void list_threads(OtherThread *r_threads, uint32_t &r_count, const uint64_t *p_skip, uint32_t p_skip_count) {
	r_count = 0;
	DIR *dir = opendir("/proc/self/task");
	if (!dir) {
		return;
	}
	while (struct dirent *entry = readdir(dir)) {
		if (entry->d_name[0] < '0' || entry->d_name[0] > '9' || r_count >= MAX_THREADS) {
			continue;
		}
		const uint64_t tid = strtoull(entry->d_name, nullptr, 10);
		bool skip = false;
		for (uint32_t i = 0; i < p_skip_count; i++) {
			skip = skip || p_skip[i] == tid;
		}
		if (skip) {
			continue;
		}
		OtherThread &other = r_threads[r_count++];
		other = OtherThread();
		other.thread.os_id = tid;
		other.name[0] = 0;
		char path[64];
		snprintf(path, sizeof(path), "/proc/self/task/%llu/comm", (unsigned long long)tid);
		if (FILE *f = fopen(path, "r")) {
			if (fgets(other.name, NAME_SIZE, f)) {
				const size_t length = strlen(other.name);
				if (length > 0 && other.name[length - 1] == '\n') {
					other.name[length - 1] = 0;
				}
			}
			fclose(f);
		}
	}
	closedir(dir);
}

void symbolize(const LocalVector<uint64_t> &p_addresses, HashMap<uint64_t, String> &r_names) {
	Dl_info self;
	void *exe_base = nullptr;
	if (dladdr((void *)&FellowHitchSampler::finish, &self)) {
		exe_base = self.dli_fbase;
	}
	const uintptr_t relocation = _r_debug.r_map->l_addr; // a PIE executable's
	List<String> args;
	LocalVector<uint64_t> exe_addresses;
	for (uint64_t address : p_addresses) {
		Dl_info info;
		String name;
		if (dladdr((void *)address, &info)) {
			if (info.dli_fbase == exe_base) {
				exe_addresses.push_back(address);
				args.push_back("0x" + String::num_uint64(address - relocation, 16));
				continue;
			}
			const String module = String::utf8(info.dli_fname ? info.dli_fname : "?").get_file();
			if (info.dli_sname) {
				int status = 0;
				char *demangled = abi::__cxa_demangle(info.dli_sname, nullptr, nullptr, &status);
				name = module + "!" + String::utf8(status == 0 && demangled ? demangled : info.dli_sname);
				if (demangled) {
					free(demangled);
				}
			} else {
				name = module + "+0x" + String::num_uint64(address - uint64_t(info.dli_fbase), 16);
			}
		} else {
			name = "0x" + String::num_uint64(address, 16);
		}
		r_names.insert(address, name);
	}
	if (exe_addresses.is_empty()) {
		return;
	}
	List<String> exec_args;
	exec_args.push_back("-f");
	exec_args.push_back("-C");
	exec_args.push_back("-e");
	exec_args.push_back(OS::get_singleton()->get_executable_path());
	for (const String &a : args) {
		exec_args.push_back(a);
	}
	String output;
	int exit_code = 0;
	Vector<String> lines;
	if (OS::get_singleton()->execute("addr2line", exec_args, &output, &exit_code) == OK && exit_code == 0) {
		lines = output.split("\n");
	}
	static bool told = false;
	if (!told && !exe_addresses.is_empty()) {
		told = true;
		print_line(vformat("FellowEngine hitch sampler: names from %s.", lines.size() >= int(exe_addresses.size() * 2) ? "addr2line (the executable's symbol table: FELLOW_KEEP_SYMBOLS=1 at link)" : "nothing (addr2line failed)"));
	}
	for (uint32_t i = 0; i < exe_addresses.size(); i++) {
		String name;
		if (int(i * 2) < lines.size()) {
			name = lines[i * 2].strip_edges();
		}
		if (name.is_empty() || name == "??") {
			name = OS::get_singleton()->get_executable_path().get_file() + "+0x" + String::num_uint64(exe_addresses[i] - relocation, 16);
		}
		r_names.insert(exe_addresses[i], name);
	}
}

#endif

void capture_reset(Capture &r_capture) {
	r_capture.active = false;
	r_capture.samples = 0;
	r_capture.ticks = 0;
	r_capture.stride = 1;
	r_capture.cpu_reads = 0;
	r_capture.thread_count = 0;
	r_capture.next_other = 0;
	r_capture.other_count = 0;
}

// The process's other threads listed again (between hitches: listing them takes milliseconds on Windows).
void relist_known() {
	for (uint32_t i = 0; i < known_count; i++) {
		close_thread(known_threads[i].thread);
	}
	uint64_t skip[FellowHitchSampler::SLOT_MAX + 1];
	uint32_t skip_count = 0;
	skip[skip_count++] = watchdog_os_id;
	for (uint32_t s = 0; s < FellowHitchSampler::SLOT_MAX; s++) {
		if (slots[s].mode.load(std::memory_order_acquire) == SLOT_REGISTERED) {
			skip[skip_count++] = slots[s].thread.os_id;
		}
	}
	list_threads(known_threads, known_count, skip, skip_count);
	known_listed_usec = OS::get_singleton()->get_ticks_usec();
}

void capture_finish(uint32_t p_slot, Capture &r_capture) {
	SlotState &slot = slots[p_slot];
	const uint32_t ring = r_capture.seq % DURATION_RING;
	uint64_t duration = r_capture.last_usec - r_capture.step_begin;
	bool known = false;
	if (slot.ring_seq[ring].load(std::memory_order_acquire) == r_capture.seq) {
		duration = slot.ring_usec[ring].load(std::memory_order_relaxed);
		known = true;
	}
	if (duration >= report_threshold_usec && r_capture.samples > 0) {
		if (hitches.size() < MAX_HITCHES) {
			Hitch hitch;
			hitch.slot = p_slot;
			hitch.frame = r_capture.frame;
			hitch.step_usec = duration;
			hitch.step_known = known;
			hitch.at_usec = r_capture.step_begin - sampler_start_usec;
			hitch.first_offset_usec = r_capture.first_usec - r_capture.step_begin;
			hitch.last_offset_usec = r_capture.last_usec - r_capture.step_begin;
			if (r_capture.cpu_reads >= 2 && r_capture.last_usec > r_capture.first_usec) {
				hitch.cpu_share = double(r_capture.cpu_last - r_capture.cpu_first) / cpu_units_per_usec / double(r_capture.last_usec - r_capture.first_usec);
			}
			for (uint32_t i = 0; i < r_capture.samples; i++) {
				hitch.stacks.push_back(r_capture.stacks[i]);
			}
			{
				// Decision 0239: the script functions named now, while they exist (the language's lock taken).
				MutexLock lock(script_hooks_mutex);
				for (const Stack &stack : hitch.stacks) {
					for (uint32_t k = 0; k < stack.script_depth; k++) {
						void *function = stack.script_function[k];
						if (function && !hitch.script_names.has(function)) {
							String name;
							if (!script_hooks.describe || !script_hooks.describe(function, name)) {
								name = "?";
							}
							hitch.script_names.insert(function, name);
						}
					}
				}
			}
			for (uint32_t t = 0; t < r_capture.thread_count; t++) {
				const OtherThread &other = r_capture.threads[t];
				HitchOther h;
				h.name = String::utf8(other.name);
				h.os_id = other.thread.os_id;
				if (other.cpu_reads >= 2 && other.t_last > other.t_first) {
					h.cpu_share = double(other.cpu_last - other.cpu_first) / cpu_units_per_usec / double(other.t_last - other.t_first);
				}
				for (uint32_t i = 0; i < r_capture.other_count; i++) {
					if (r_capture.others[i].thread == t) {
						h.stacks.push_back(r_capture.others[i].stack);
					}
				}
				if (!h.stacks.is_empty()) {
					hitch.others.push_back(h);
				}
			}
			hitches.push_back(hitch);
			hitch_count.fetch_add(1, std::memory_order_relaxed);
			if (live_on.load(std::memory_order_acquire)) {
				live_queue(hitches.size(), hitches[hitches.size() - 1]);
			}
		} else {
			hitches_dropped++;
		}
	}
	capture_reset(r_capture);
}

// The other threads in turn, for up to OTHERS_BUDGET_USEC (one at least): the stepping thread is sampled again soon.
void sample_others(Capture &r_capture) {
	if (r_capture.thread_count == 0) {
		return;
	}
	const uint64_t from = OS::get_singleton()->get_ticks_usec();
	for (uint32_t visited = 0; visited < r_capture.thread_count; visited++) {
		const uint32_t t = r_capture.next_other;
		r_capture.next_other = (r_capture.next_other + 1) % r_capture.thread_count;
		OtherThread &other = r_capture.threads[t];
		uint64_t cpu = 0;
		if (thread_cpu(other.thread, cpu)) {
			const uint64_t now = OS::get_singleton()->get_ticks_usec();
			if (other.cpu_reads == 0) {
				other.cpu_first = cpu;
				other.t_first = now;
			}
			other.cpu_last = cpu;
			other.t_last = now;
			other.cpu_reads++;
		}
		if (r_capture.other_count < MAX_OTHER_STACKS) {
			OtherSample &sample = r_capture.others[r_capture.other_count];
			if (sample_thread(other.thread, sample.stack, nullptr)) {
				sample.thread = t;
				r_capture.other_count++;
			}
		}
		if (OS::get_singleton()->get_ticks_usec() - from >= OTHERS_BUDGET_USEC) {
			break;
		}
	}
}

void watchdog(void *) {
	Thread::set_name("FellowEngine hitch sampler");
	watchdog_os_id = current_os_id();
	// The main thread registers its slot right after starting this thread: it is not one of the others.
	while (slots[FellowHitchSampler::SLOT_MAIN].mode.load(std::memory_order_acquire) == SLOT_UNREGISTERED && !exit_requested.load(std::memory_order_acquire)) {
		OS::get_singleton()->delay_usec(1000);
	}
	relist_known();
	while (!exit_requested.load(std::memory_order_acquire)) {
		OS::get_singleton()->delay_usec(1000);
		bool capturing = false;
		for (uint32_t s = 0; s < FellowHitchSampler::SLOT_MAX; s++) {
			capturing = capturing || captures[s].active;
		}
		if (!capturing && OS::get_singleton()->get_ticks_usec() - known_listed_usec >= RELIST_USEC) {
			relist_known();
		}
		for (uint32_t s = 0; s < FellowHitchSampler::SLOT_MAX; s++) {
			SlotState &slot = slots[s];
			if (slot.mode.load(std::memory_order_acquire) != SLOT_REGISTERED) {
				continue;
			}
			Capture &capture = captures[s];
			const uint64_t now = OS::get_singleton()->get_ticks_usec();
			const uint64_t begin = slot.begin_usec.load(std::memory_order_acquire);
			const uint64_t seq = slot.seq.load(std::memory_order_acquire);
			const bool long_step = begin != 0 && now > begin && now - begin >= start_threshold_usec;
			if (capture.active && (!long_step || capture.seq != seq)) {
				capture_finish(s, capture);
			}
			if (!long_step) {
				continue;
			}
			if (!capture.active) {
				capture.active = true;
				capture.seq = seq;
				capture.step_begin = begin;
				capture.frame = slot.frame.load(std::memory_order_relaxed);
				capture.thread_count = known_count;
				capture.next_other = 0;
				for (uint32_t t = 0; t < known_count; t++) {
					capture.threads[t] = known_threads[t];
					capture.threads[t].cpu_reads = 0;
				}
				steps_sampled++;
			}
			uint64_t cpu = 0;
			const bool cpu_ok = thread_cpu(slot.thread, cpu);
			const uint64_t t = OS::get_singleton()->get_ticks_usec();
			if (capture.samples < MAX_SAMPLES && capture.ticks % capture.stride == 0 && sample_thread(slot.thread, capture.stacks[capture.samples], slot.script_head)) {
				if (capture.samples == 0) {
					capture.first_usec = t;
				} else {
					longest_gap_usec = MAX(longest_gap_usec, t - capture.last_usec);
				}
				capture.samples++;
				sample_count.fetch_add(1, std::memory_order_relaxed);
				if (capture.samples == MAX_SAMPLES) {
					// Milestone 336: the even samples kept, the stride doubled.
					for (uint32_t i = 1; i < MAX_SAMPLES / 2; i++) {
						capture.stacks[i] = capture.stacks[i * 2];
					}
					capture.samples = MAX_SAMPLES / 2;
					capture.stride *= 2;
				}
			}
			if (capture.samples > 0) {
				capture.last_usec = t;
				if (cpu_ok) {
					if (capture.cpu_reads == 0) {
						capture.cpu_first = cpu;
						capture.first_usec = t;
					}
					capture.cpu_last = cpu;
					capture.cpu_reads++;
				}
			}
			sample_others(capture);
			capture.ticks++;
		}
	}
	for (uint32_t s = 0; s < FellowHitchSampler::SLOT_MAX; s++) {
		if (captures[s].active) {
			capture_finish(s, captures[s]);
		}
	}
}

/* The report. */

struct NameTable {
	HashMap<String, int> ids;
	Vector<String> names;
	int intern(const String &p_name) {
		const int *found = ids.getptr(p_name);
		if (found) {
			return *found;
		}
		const int id = names.size();
		names.push_back(p_name);
		ids.insert(p_name, id);
		return id;
	}
};

// A stack's frames as name ids, outermost first. Return addresses (all but the innermost frame) are looked up one byte
// back, inside their call.
LocalVector<int> named_stack(const Stack &p_stack, const HashMap<uint64_t, int> &p_ids) {
	LocalVector<int> frames;
	for (int i = int(p_stack.depth) - 1; i >= 0; i--) {
		const uint64_t address = i == 0 ? p_stack.pc[0] : p_stack.pc[i] - 1;
		const int *id = p_ids.getptr(address);
		frames.push_back(id ? *id : -1);
	}
	return frames;
}

struct Count {
	int id = 0;
	uint32_t count = 0;
	bool operator<(const Count &p_other) const { return count > p_other.count || (count == p_other.count && id < p_other.id); }
};

String share(uint32_t p_count, uint32_t p_total) {
	return itos(int(Math::round(100.0 * double(p_count) / double(MAX(1u, p_total))))).lpad(3) + " %";
}

struct PathStep {
	int id = -1;
	uint32_t count = 0;
};

// The hottest call path: from the outermost frame, the most common function at each depth among the samples that
// followed the path so far, while it holds a fifth of the samples.
LocalVector<PathStep> hottest_path(const LocalVector<LocalVector<int>> &p_stacks) {
	LocalVector<PathStep> path;
	LocalVector<uint32_t> following;
	for (uint32_t i = 0; i < p_stacks.size(); i++) {
		following.push_back(i);
	}
	for (uint32_t depth = 0; depth < MAX_DEPTH; depth++) {
		HashMap<int, uint32_t> counts;
		for (uint32_t i : following) {
			if (depth < p_stacks[i].size()) {
				counts[p_stacks[i][depth]]++;
			}
		}
		PathStep best;
		for (const KeyValue<int, uint32_t> &kv : counts) {
			if (kv.value > best.count || (kv.value == best.count && kv.key < best.id)) {
				best.id = kv.key;
				best.count = kv.value;
			}
		}
		if (best.count == 0 || best.count * 5 < p_stacks.size()) {
			break;
		}
		path.push_back(best);
		LocalVector<uint32_t> next;
		for (uint32_t i : following) {
			if (depth < p_stacks[i].size() && p_stacks[i][depth] == best.id) {
				next.push_back(i);
			}
		}
		following = next;
	}
	return path;
}

String frame_name(const NameTable &p_names, int p_id) {
	return p_id >= 0 ? p_names.names[p_id] : String("?");
}

LocalVector<Count> innermost(const LocalVector<LocalVector<int>> &p_stacks) {
	HashMap<int, uint32_t> leaves;
	for (const LocalVector<int> &stack : p_stacks) {
		if (!stack.is_empty()) {
			leaves[stack[stack.size() - 1]]++;
		}
	}
	LocalVector<Count> sorted;
	for (const KeyValue<int, uint32_t> &kv : leaves) {
		Count c;
		c.id = kv.key;
		c.count = kv.value;
		sorted.push_back(c);
	}
	sorted.sort();
	return sorted;
}

// A report line printed, or added to r_out (the editor's debugger, decision 0238).
void emit_line(String *r_out, const String &p_line) {
	if (r_out) {
		*r_out += p_line + "\n";
	} else {
		print_line(p_line);
	}
}

void print_profile(const LocalVector<LocalVector<int>> &p_stacks, const NameTable &p_names, const String &p_indent, int p_path_lines, int p_leaves, String *r_out = nullptr, const String &p_path_title = "hottest call path", const String &p_leaves_title = "innermost") {
	const uint32_t total = p_stacks.size();
	if (total == 0) {
		return;
	}
	if (p_path_lines > 0) {
		const LocalVector<PathStep> path = hottest_path(p_stacks);
		// The frames every sample shares at the top (the thread's start, the main loop) are cut down to the eight above the
		// deepest one they all share (the callers of a wait, or of the work).
		uint32_t shared = 0;
		while (shared + 1 < path.size() && path[shared + 1].count == total) {
			shared++;
		}
		uint32_t from = shared > 8 ? shared - 8 : 0;
		// When the path is longer than the lines, its innermost part is shown.
		if (path.size() - from > uint32_t(p_path_lines)) {
			from = path.size() - p_path_lines;
		}
		emit_line(r_out, p_indent + p_path_title + " (share of the samples)" + (from > 0 ? vformat(", from depth %d:", from) : String(":")));
		for (uint32_t i = from; i < path.size(); i++) {
			emit_line(r_out, p_indent + "  " + share(path[i].count, total) + "  " + frame_name(p_names, path[i].id));
		}
	}
	const LocalVector<Count> leaves = innermost(p_stacks);
	String line = p_indent + p_leaves_title + ":";
	for (uint32_t i = 0; i < leaves.size() && int(i) < p_leaves; i++) {
		line += (i > 0 ? "; " : " ") + share(leaves[i].count, total).strip_edges() + " " + frame_name(p_names, leaves[i].id);
	}
	emit_line(r_out, line);
}

// A thread whose innermost frames are mostly a wait (a kernel wait, a futex, a sleep) is idle.
bool waits_mostly(const LocalVector<LocalVector<int>> &p_stacks, const NameTable &p_names) {
	static const char *waits[] = { "Wait", "wait", "Delay", "Sleep", "sleep", "RemoveIoCompletion", "syscall", "futex", "poll", "select", "pause", "sigtimedwait", "Alert" };
	uint32_t waiting = 0;
	for (const LocalVector<int> &stack : p_stacks) {
		bool found = false;
		for (uint32_t k = 0; k < 4 && k < stack.size() && !found; k++) {
			const String name = frame_name(p_names, stack[stack.size() - 1 - k]);
			for (const char *w : waits) {
				if (name.contains(w)) {
					found = true;
					break;
				}
			}
		}
		waiting += found ? 1 : 0;
	}
	return waiting * 2 >= p_stacks.size();
}

// Decision 0239: the stepping thread's script call levels, as a call path and innermost functions of their own; a script
// function is "name (script:line)". r_where: the hottest path's innermost.
void script_profile(const Hitch &p_hitch, const String &p_indent, bool p_emit, String *r_out, String *r_where) {
	NameTable names;
	LocalVector<LocalVector<int>> stacks;
	for (const Stack &stack : p_hitch.stacks) {
		if (stack.script_depth == 0) {
			continue;
		}
		LocalVector<int> frames;
		for (int k = int(stack.script_depth) - 1; k >= 0; k--) {
			const String *name = p_hitch.script_names.getptr(stack.script_function[k]);
			String function = name ? *name : String("?");
			String script;
			const int colon = function.rfind("::");
			if (colon >= 0) {
				script = function.substr(0, colon);
				function = function.substr(colon + 2);
			}
			frames.push_back(names.intern(vformat("%s (%s:%d)", function, script, stack.script_line[k])));
		}
		stacks.push_back(std::move(frames));
	}
	if (stacks.is_empty()) {
		return;
	}
	if (p_emit) {
		emit_line(r_out, vformat("%sscript call levels in %d of %d samples:", p_indent, stacks.size(), p_hitch.stacks.size()));
		print_profile(stacks, names, p_indent, 16, 4, r_out, "script call path", "script innermost");
	}
	if (r_where) {
		const LocalVector<PathStep> path = hottest_path(stacks);
		if (!path.is_empty()) {
			*r_where = frame_name(names, path[path.size() - 1].id);
		}
	}
}

// One hitch's part of the report (printed at exit, or sent to the editor's debugger as it happens: decision 0238).
void hitch_text(uint32_t p_number, const Hitch &hitch, const NameTable &table, const HashMap<uint64_t, int> &ids, String *r_out) {
	String cpu = hitch.cpu_share >= 0.0 ? vformat("; the thread on a CPU %d %% of that time", int(Math::round(100.0 * MIN(1.0, hitch.cpu_share)))) : String();
	emit_line(r_out, vformat("FellowEngine hitch %d: %s (process frame %d, %.2f s in) took %s%.1f ms; %d samples from %.1f to %.1f ms of it%s.", p_number, slot_name(hitch.slot), (int64_t)hitch.frame, hitch.at_usec / 1000000.0, hitch.step_known ? "" : "at least ", hitch.step_usec / 1000.0, hitch.stacks.size(), hitch.first_offset_usec / 1000.0, hitch.last_offset_usec / 1000.0, cpu));
	LocalVector<LocalVector<int>> stacks;
	for (const Stack &stack : hitch.stacks) {
		stacks.push_back(named_stack(stack, ids));
	}
	print_profile(stacks, table, "  ", 40, 6, r_out);
	script_profile(hitch, "  ", true, r_out, nullptr);

	// The other threads: those on a CPU a fifth of the time or more, and those not waiting (a thread that holds what
	// the stepping thread waits for may not be running either), the busiest first.
	struct OtherInfo {
		uint32_t index = 0;
		double cpu = 0.0;
		LocalVector<LocalVector<int>> stacks;
	};
	LocalVector<OtherInfo> shown;
	for (uint32_t i = 0; i < hitch.others.size(); i++) {
		OtherInfo info;
		info.index = i;
		info.cpu = hitch.others[i].cpu_share;
		for (const Stack &stack : hitch.others[i].stacks) {
			info.stacks.push_back(named_stack(stack, ids));
		}
		if (info.cpu >= 0.2 || !waits_mostly(info.stacks, table)) {
			shown.push_back(info);
		}
	}
	for (uint32_t i = 0; i < shown.size(); i++) {
		for (uint32_t j = i + 1; j < shown.size(); j++) {
			if (shown[j].cpu > shown[i].cpu) {
				SWAP(shown[i], shown[j]);
			}
		}
	}
	emit_line(r_out, vformat("  other threads: %d sampled, %d busy or not waiting%s", hitch.others.size(), shown.size(), shown.is_empty() ? "." : ":"));
	for (uint32_t i = 0; i < shown.size() && i < 10; i++) {
		const HitchOther &other = hitch.others[shown[i].index];
		const String cpu_text = other.cpu_share >= 0.0 ? vformat("on a CPU %d %% of the time", int(Math::round(100.0 * MIN(1.0, other.cpu_share)))) : String("its CPU time unknown");
		emit_line(r_out, vformat("  thread \"%s\" (id %d): %s, %d samples", other.name, (int64_t)other.os_id, cpu_text, other.stacks.size()));
		print_profile(shown[i].stacks, table, "    ", 30, 3, r_out);
	}
	// The waiting ones, a line each: where their last sample waited (the innermost frames, the outermost last).
	String waiting_lines;
	int waiting_count = 0;
	for (uint32_t i = 0; i < hitch.others.size(); i++) {
		bool listed = false;
		for (const OtherInfo &info : shown) {
			listed = listed || info.index == i;
		}
		if (listed || hitch.others[i].stacks.is_empty()) {
			continue;
		}
		const HitchOther &other = hitch.others[i];
		const LocalVector<int> frames = named_stack(other.stacks[other.stacks.size() - 1], ids);
		String where;
		for (int k = int(frames.size()) - 1, n = 0; k >= 0 && n < 7; k--, n++) {
			where += (n > 0 ? " < " : "") + frame_name(table, frames[k]);
		}
		waiting_lines += vformat("\n    \"%s\" (id %d, %s): %s", other.name, (int64_t)other.os_id,
				other.cpu_share >= 0.0 ? vformat("CPU %d %%", int(Math::round(100.0 * MIN(1.0, other.cpu_share)))) : String("CPU ?"), where);
		waiting_count++;
	}
	if (waiting_count > 0) {
		emit_line(r_out, vformat("  waiting threads (innermost frames first):%s", waiting_lines));
	}
}

void live_queue(uint32_t p_number, const Hitch &p_hitch) {
	{
		MutexLock lock(live_mutex);
		if (live_pending.size() >= 8) {
			return; // the namer behind: the exit report has it
		}
		LiveHitch item;
		item.number = p_number;
		item.hitch = p_hitch;
		live_pending.push_back(item);
	}
	live_semaphore.post();
}

void live_namer(void *) {
	Thread::set_name("FellowEngine hitch namer");
	HashMap<uint64_t, String> names; // every address named so far
	while (true) {
		live_semaphore.wait();
		if (live_exit.load(std::memory_order_acquire)) {
			break;
		}
		LocalVector<LiveHitch> batch;
		{
			MutexLock lock(live_mutex);
			batch = live_pending;
			live_pending.clear();
		}
		for (const LiveHitch &item : batch) {
			LocalVector<uint64_t> addresses;
			HashMap<uint64_t, int> wanted;
			auto add_stack = [&](const Stack &p_stack) {
				for (uint32_t i = 0; i < p_stack.depth; i++) {
					const uint64_t address = i == 0 ? p_stack.pc[0] : p_stack.pc[i] - 1;
					if (!names.has(address) && !wanted.has(address)) {
						wanted.insert(address, 0);
						addresses.push_back(address);
					}
				}
			};
			for (const Stack &stack : item.hitch.stacks) {
				add_stack(stack);
			}
			for (const HitchOther &other : item.hitch.others) {
				for (const Stack &stack : other.stacks) {
					add_stack(stack);
				}
			}
			if (!addresses.is_empty()) {
				HashMap<uint64_t, String> found;
				symbolize(addresses, found);
				for (const KeyValue<uint64_t, String> &kv : found) {
					names.insert(kv.key, kv.value);
				}
			}
			NameTable table;
			HashMap<uint64_t, int> ids;
			for (const KeyValue<uint64_t, String> &kv : names) {
				ids.insert(kv.key, table.intern(kv.value));
			}
			String text;
			hitch_text(item.number, item.hitch, table, ids, &text);
			// For the editor's list: the innermost of the hottest path's functions that is the executable's (a system
			// library's wait or sleep says less than its caller).
			String where;
			{
				LocalVector<LocalVector<int>> stacks;
				for (const Stack &stack : item.hitch.stacks) {
					stacks.push_back(named_stack(stack, ids));
				}
				const LocalVector<PathStep> path = hottest_path(stacks);
				for (int i = int(path.size()) - 1; i >= 0 && where.is_empty(); i--) {
					const String name = frame_name(table, path[i].id);
					if (!name.contains("!") && !name.contains("+0x") && !name.begins_with("0x") && name != "?") {
						where = name.get_slice("(", 0); // without its parameters
					}
				}
				if (where.is_empty() && !path.is_empty()) {
					where = frame_name(table, path[path.size() - 1].id);
				}
				String script_where;
				script_profile(item.hitch, String(), false, nullptr, &script_where);
				if (!script_where.is_empty()) {
					where = script_where; // decision 0239: the script's function says more than the interpreter's
				}
			}
			Array message;
			message.push_back(int64_t(item.number));
			message.push_back(item.hitch.at_usec / 1000000.0);
			message.push_back(item.hitch.step_usec / 1000.0);
			message.push_back(String(slot_name(item.hitch.slot)) + (where.is_empty() ? String() : ": " + where));
			message.push_back(text);
			live_post("fellow_hitch:cpu", message);
		}
	}
}

void report() {
	if (hitches.is_empty()) {
		print_line(vformat("FellowEngine hitch sampler: no hitch over %.1f ms (%d steps sampled past %.1f ms).", report_threshold_usec / 1000.0, (int64_t)steps_sampled, start_threshold_usec / 1000.0));
		return;
	}
	// Every address named once.
	LocalVector<uint64_t> addresses;
	HashMap<uint64_t, int> seen;
	auto add_stack = [&](const Stack &p_stack) {
		for (uint32_t i = 0; i < p_stack.depth; i++) {
			const uint64_t address = i == 0 ? p_stack.pc[0] : p_stack.pc[i] - 1;
			if (!seen.has(address)) {
				seen.insert(address, 0);
				addresses.push_back(address);
			}
		}
	};
	for (const Hitch &hitch : hitches) {
		for (const Stack &stack : hitch.stacks) {
			add_stack(stack);
		}
		for (const HitchOther &other : hitch.others) {
			for (const Stack &stack : other.stacks) {
				add_stack(stack);
			}
		}
	}
	HashMap<uint64_t, String> names;
	symbolize(addresses, names);
	NameTable table;
	HashMap<uint64_t, int> ids;
	for (const KeyValue<uint64_t, String> &kv : names) {
		ids.insert(kv.key, table.intern(kv.value));
	}

	print_line(vformat("FellowEngine hitch sampler: %d hitches over %.1f ms%s (%d steps sampled past %.1f ms; the longest gap between two samples of a stepping thread %.1f ms).", hitches.size(), report_threshold_usec / 1000.0,
			hitches_dropped > 0 ? vformat(", %d more not kept", hitches_dropped) : String(), (int64_t)steps_sampled, start_threshold_usec / 1000.0, longest_gap_usec / 1000.0));
	for (uint32_t h = 0; h < hitches.size(); h++) {
		hitch_text(h + 1, hitches[h], table, ids, nullptr);
	}
}

void start() {
	int expected = 0;
	if (!sampler_state.compare_exchange_strong(expected, -1)) {
		return; // started already (or off)
	}
	ProjectSettings *settings = ProjectSettings::get_singleton();
	if (!settings || !settings->has_setting("rendering/fellow/debug/hitch_sampler") || !bool(settings->get_setting("rendering/fellow/debug/hitch_sampler"))) {
		return; // stays off
	}
	const double threshold_ms = MAX(1.0, double(settings->get_setting("rendering/fellow/debug/hitch_sampler_ms", 33.3)));
	report_threshold_usec = uint64_t(threshold_ms * 1000.0);
	start_threshold_usec = report_threshold_usec / 2;
	if (!platform_init()) {
		WARN_PRINT("FellowEngine hitch sampler: could not be set up on this system.");
		return;
	}
	for (uint32_t s = 0; s < FellowHitchSampler::SLOT_MAX; s++) {
		captures[s].stacks = (Stack *)memalloc(sizeof(Stack) * MAX_SAMPLES);
		captures[s].threads = (OtherThread *)memalloc(sizeof(OtherThread) * MAX_THREADS);
		captures[s].others = (OtherSample *)memalloc(sizeof(OtherSample) * MAX_OTHER_STACKS);
	}
	known_threads = (OtherThread *)memalloc(sizeof(OtherThread) * MAX_THREADS);
	known_count = 0;
	sampler_start_usec = OS::get_singleton()->get_ticks_usec();
	base_usec.store(sampler_start_usec, std::memory_order_release);
	exit_requested.store(false, std::memory_order_release);
	Thread::Settings thread_settings;
	thread_settings.priority = Thread::PRIORITY_HIGH;
	watchdog_thread.start(watchdog, nullptr, thread_settings);
	ever_started = true;
	if (EngineDebugger::is_active()) { // decision 0238: hitches named and sent to the editor as they happen
		live_on.store(true, std::memory_order_release);
	}
	if (live_on.load(std::memory_order_acquire)) {
		live_exit.store(false, std::memory_order_release);
		Thread::Settings namer_settings;
		namer_settings.priority = Thread::PRIORITY_LOW;
		live_thread.start(live_namer, nullptr, namer_settings);
	}
	print_line(vformat("FellowEngine hitch sampler: on (steps over %.1f ms reported when the engine exits).", threshold_ms));
	sampler_state.store(1, std::memory_order_release);
}

} // namespace

#endif // FELLOW_HITCH_SUPPORTED

void FellowHitchSampler::step_begin(Slot p_slot) {
	if (p_slot == SLOT_MAIN && live_outbox_count.load(std::memory_order_acquire) > 0) {
		live_flush(); // decision 0238: the hitches named since the last frame step, to the editor
	}
#ifdef FELLOW_HITCH_SUPPORTED
	int state = sampler_state.load(std::memory_order_acquire);
	if (state < 0) {
		return;
	}
	if (state == 0) {
		if (p_slot != SLOT_MAIN) {
			return;
		}
		start();
		if (sampler_state.load(std::memory_order_acquire) <= 0) {
			return;
		}
	}
	SlotState &slot = slots[p_slot];
	int mode = slot.mode.load(std::memory_order_acquire);
	if (mode == SLOT_UNREGISTERED) {
		const uint64_t id = current_os_id();
		if (p_slot != SLOT_MAIN && slots[SLOT_MAIN].mode.load(std::memory_order_acquire) == SLOT_REGISTERED && slots[SLOT_MAIN].thread.os_id == id) {
			slot.mode.store(SLOT_IGNORED, std::memory_order_release);
			return;
		}
		if (!register_current(slot.thread)) {
			slot.mode.store(SLOT_IGNORED, std::memory_order_release);
			return;
		}
		{
			MutexLock lock(script_hooks_mutex);
			slot.script_head = script_hooks.current_head_slot ? script_hooks.current_head_slot() : nullptr; // decision 0239
		}
		mode = SLOT_REGISTERED;
		slot.mode.store(SLOT_REGISTERED, std::memory_order_release);
	}
	if (mode != SLOT_REGISTERED) {
		return;
	}
	slot.seq.fetch_add(1, std::memory_order_acq_rel);
	slot.frame.store(Engine::get_singleton()->get_process_frames(), std::memory_order_relaxed);
	slot.begin_usec.store(OS::get_singleton()->get_ticks_usec(), std::memory_order_release);
#else
	(void)p_slot;
#endif
}

void FellowHitchSampler::step_end(Slot p_slot) {
#ifdef FELLOW_HITCH_SUPPORTED
	if (sampler_state.load(std::memory_order_acquire) <= 0) {
		return;
	}
	SlotState &slot = slots[p_slot];
	if (slot.mode.load(std::memory_order_acquire) != SLOT_REGISTERED) {
		return;
	}
	const uint64_t begin = slot.begin_usec.load(std::memory_order_relaxed);
	if (begin == 0) {
		return; // ended already
	}
	const uint64_t seq = slot.seq.load(std::memory_order_relaxed);
	const uint32_t ring = seq % DURATION_RING;
	slot.ring_usec[ring].store(OS::get_singleton()->get_ticks_usec() - begin, std::memory_order_relaxed);
	slot.ring_seq[ring].store(seq, std::memory_order_release);
	slot.begin_usec.store(0, std::memory_order_release);
#else
	(void)p_slot;
#endif
}

void FellowHitchSampler::finish() {
#ifdef FELLOW_HITCH_SUPPORTED
	if (sampler_state.load(std::memory_order_acquire) != 1) {
		sampler_state.store(-1, std::memory_order_release);
		gpu_report();
		return;
	}
	exit_requested.store(true, std::memory_order_release);
	watchdog_thread.wait_to_finish();
	if (live_thread.is_started()) {
		live_exit.store(true, std::memory_order_release);
		live_semaphore.post();
		live_thread.wait_to_finish();
	}
	live_on.store(false, std::memory_order_release);
	sampler_state.store(-1, std::memory_order_release);
	report();
	hitches.clear();
	for (uint32_t s = 0; s < SLOT_MAX; s++) {
		capture_reset(captures[s]);
		memfree(captures[s].stacks);
		memfree(captures[s].threads);
		memfree(captures[s].others);
		captures[s].stacks = nullptr;
		captures[s].threads = nullptr;
		captures[s].others = nullptr;
		if (slots[s].mode.load(std::memory_order_acquire) == SLOT_REGISTERED) {
			close_thread(slots[s].thread);
		}
	}
	for (uint32_t i = 0; i < known_count; i++) {
		close_thread(known_threads[i].thread);
	}
	memfree(known_threads);
	known_threads = nullptr;
	known_count = 0;
	platform_finish();
#endif
	gpu_report();
}

uint64_t FellowHitchSampler::get_hitch_count() {
	return hitch_count.load(std::memory_order_relaxed);
}

uint64_t FellowHitchSampler::get_sample_count() {
	return sample_count.load(std::memory_order_relaxed);
}

bool FellowHitchSampler::gpu_wanted() {
	if (capture_requested_usec.load(std::memory_order_acquire) != 0 || record_until_usec.load(std::memory_order_acquire) != 0) {
		return true; // decisions 0243, 0244: a frame, or the frames of a span, asked for by the editor
	}
	const int state = gpu_state.load(std::memory_order_acquire);
	if (state != 0) {
		return state > 0;
	}
	ProjectSettings *settings = ProjectSettings::get_singleton();
	if (!settings || !settings->has_setting("rendering/fellow/debug/hitch_sampler")) {
		return false; // FellowEngine's settings not registered yet: asked again next frame
	}
	const bool on = bool(settings->get_setting("rendering/fellow/debug/hitch_sampler"));
	{
		MutexLock lock(gpu_mutex);
		gpu_threshold_usec = 1000.0 * MAX(1.0, double(settings->get_setting("rendering/fellow/debug/hitch_sampler_ms", 33.3)));
	}
	if (on && EngineDebugger::is_active()) {
		live_on.store(true, std::memory_order_release);
	}
	gpu_state.store(on ? 1 : -1, std::memory_order_release);
	return on;
}

// The editor's "start" message (decision 0238): the sampler turned on, or its threshold changed, while the game runs.
static Error fellow_hitch_debugger_capture(void *p_user, const String &p_msg, const Array &p_args, bool &r_captured) {
	r_captured = false;
	if (p_msg == "capture") { // decision 0243: the next frame's passes, for the editor's time line
		r_captured = true;
		live_on.store(true, std::memory_order_release);
		capture_requested_usec.store(MAX<uint64_t>(1, OS::get_singleton()->get_ticks_usec()), std::memory_order_release);
		return OK;
	}
	if (p_msg == "record") { // decision 0244: every frame of the next seconds
		r_captured = true;
		if (record_until_usec.load(std::memory_order_acquire) != 0) {
			return OK; // one recording at a time
		}
		const double seconds = CLAMP(p_args.size() > 0 ? double(p_args[0]) : 2.0, 0.1, 30.0);
		const uint64_t now = MAX<uint64_t>(1, OS::get_singleton()->get_ticks_usec());
		live_on.store(true, std::memory_order_release);
		record_from_usec.store(now, std::memory_order_release);
		record_until_usec.store(now + uint64_t(seconds * 1000000.0), std::memory_order_release);
		return OK;
	}
	if (p_msg != "start") {
		return OK;
	}
	r_captured = true;
	const double threshold_ms = MAX(1.0, p_args.size() > 0 ? double(p_args[0]) : 33.3);
	ProjectSettings *settings = ProjectSettings::get_singleton();
	settings->set_setting("rendering/fellow/debug/hitch_sampler", true);
	settings->set_setting("rendering/fellow/debug/hitch_sampler_ms", threshold_ms);
	live_on.store(true, std::memory_order_release);
	{
		MutexLock lock(gpu_mutex);
		gpu_threshold_usec = 1000.0 * threshold_ms;
	}
	gpu_state.store(0, std::memory_order_release); // read again at the next frame
#ifdef FELLOW_HITCH_SUPPORTED
	const int state = sampler_state.load(std::memory_order_acquire);
	if (state < 0 && !ever_started) {
		sampler_state.store(0, std::memory_order_release); // started at the main thread's next frame step
	} else if (state == 1) {
		report_threshold_usec = uint64_t(threshold_ms * 1000.0);
		start_threshold_usec = report_threshold_usec / 2;
	}
#endif
	print_line(vformat("FellowEngine hitch sampler: started from the editor (steps over %.1f ms).", threshold_ms));
	return OK;
}

void FellowHitchSampler::register_debugger() {
	if (EngineDebugger::is_active() && !EngineDebugger::has_capture("fellow_hitch")) {
		EngineDebugger::register_message_capture("fellow_hitch", EngineDebugger::Capture(nullptr, &fellow_hitch_debugger_capture));
	}
}

void FellowHitchSampler::gpu_frame(uint64_t p_frame, uint32_t p_count, const String *p_names, const uint64_t *p_gpu_nsec, uint64_t p_cpu_usec, uint64_t p_cpu_last_usec, uint64_t p_cpu_wait_usec, const uint8_t *p_async) {
	const uint64_t capture_from = capture_requested_usec.load(std::memory_order_acquire);
	const bool capture = capture_from != 0 && p_cpu_usec >= capture_from;
	const uint64_t record_until = record_until_usec.load(std::memory_order_acquire);
	const bool recording = record_until != 0 && p_cpu_usec >= record_from_usec.load(std::memory_order_acquire);
	if (recording && p_cpu_usec > record_until) {
		// Decision 0244: the first frame recorded after the span — the rest sent, the request cleared.
		Array message;
		message.push_back(record_batch);
		message.push_back(true);
		live_post("fellow_hitch:frames", message);
		record_batch = Array();
		record_last_cpu_usec = 0;
		record_sent = 0;
		record_until_usec.store(0, std::memory_order_release);
		record_from_usec.store(0, std::memory_order_release);
	}
	const bool record_frame = recording && p_cpu_usec <= record_until && record_sent < RECORD_MAX_FRAMES;
	if ((gpu_state.load(std::memory_order_acquire) != 1 && !capture && !record_frame) || p_count < 2 || p_gpu_nsec[p_count - 1] < p_gpu_nsec[0]) {
		return;
	}
	if (gpu_state.load(std::memory_order_acquire) == 1) {
		uint64_t expected = 0;
		base_usec.compare_exchange_strong(expected, p_cpu_usec);
	}
	// A pass's time: from its timestamp to the next one written on the same queue (the asynchronous compute queue's
	// overlap the main queue's: their names marked); a name timed twice in a frame summed.
	HashMap<String, double> passes;
	for (uint32_t i = 0; i + 1 < p_count; i++) {
		const uint8_t queue = p_async ? p_async[i] : 0;
		uint32_t next = i + 1;
		while (p_async && next < p_count && p_async[next] != queue) {
			next++;
		}
		if (next >= p_count) {
			continue; // the queue's last timestamp
		}
		const double usec = p_gpu_nsec[next] >= p_gpu_nsec[i] ? double(p_gpu_nsec[next] - p_gpu_nsec[i]) / 1000.0 : 0.0;
		const String name = queue ? p_names[i] + " (async queue)" : p_names[i];
		double *found = passes.getptr(name);
		if (found) {
			*found += usec;
		} else {
			passes.insert(name, usec);
		}
	}
	uint64_t first_nsec = p_gpu_nsec[0];
	uint64_t last_nsec = p_gpu_nsec[p_count - 1];
	for (uint32_t i = 0; i < p_count; i++) {
		first_nsec = MIN(first_nsec, p_gpu_nsec[i]);
		last_nsec = MAX(last_nsec, p_gpu_nsec[i]);
	}
	const double passes_usec = double(last_nsec - first_nsec) / 1000.0;
	double async_start_usec = -1.0;
	double async_span_usec = 0.0;
	if (p_async) {
		uint64_t async_first = UINT64_MAX;
		uint64_t async_last = 0;
		for (uint32_t i = 0; i < p_count; i++) {
			if (p_async[i]) {
				async_first = MIN(async_first, p_gpu_nsec[i]);
				async_last = MAX(async_last, p_gpu_nsec[i]);
			}
		}
		if (async_first != UINT64_MAX) {
			async_start_usec = double(async_first - first_nsec) / 1000.0;
			async_span_usec = double(async_last - async_first) / 1000.0;
		}
	}

	if (capture) {
		// Decision 0243: the frame the editor asked for, its passes longest first and on a time line.
		capture_requested_usec.store(0, std::memory_order_release);
		Array timeline = gpu_timeline(p_count, p_names, p_gpu_nsec, p_async, first_nsec, gpu_state.load(std::memory_order_acquire) == 1);
		LocalVector<Pair<double, String>> longest;
		for (const KeyValue<String, double> &kv : passes) {
			longest.push_back(Pair<double, String>(kv.value, kv.key));
		}
		for (uint32_t i = 0; i < longest.size(); i++) {
			for (uint32_t j = i + 1; j < longest.size(); j++) {
				if (longest[j].first > longest[i].first) {
					SWAP(longest[i], longest[j]);
				}
			}
		}
		// From the sampler's start like the hitches when it runs, else from the game's.
		const double at_sec = double(p_cpu_usec - MIN(p_cpu_usec, base_usec.load(std::memory_order_acquire))) / 1000000.0;
		String text = vformat("FellowEngine GPU frame captured %.2f s in (read back at drawn frame %d): its passes %.2f ms, %d timestamps%s. The longest passes:",
				at_sec, (int64_t)p_frame, passes_usec / 1000.0, p_count,
				async_start_usec >= 0.0 ? vformat("; the asynchronous compute queue's part began %.2f ms into it and took %.2f ms", async_start_usec / 1000.0, async_span_usec / 1000.0) : String());
		for (uint32_t i = 0; i < longest.size() && i < 16; i++) {
			text += vformat("\n    \"%s\" %.3f ms", longest[i].second, longest[i].first / 1000.0);
		}
		Array message;
		message.push_back(0);
		message.push_back(at_sec);
		message.push_back(passes_usec / 1000.0);
		message.push_back(longest.is_empty() ? String() : longest[0].second);
		message.push_back(text);
		message.push_back(timeline);
		message.push_back(-1.0);
		live_post("fellow_hitch:frame", message);
		if (gpu_state.load(std::memory_order_acquire) != 1 && !record_frame) {
			return; // the sampler off: the capture only
		}
	}

	if (record_frame) {
		// Decision 0244: [frame, seconds in, the interval since the previous frame's first timestamp was recorded (-1:
		// unknown), the CPU's recording of its passes, its wait for the GPU before it, its passes' time — milliseconds —
		// the time line].
		Array frame;
		frame.push_back(int64_t(p_frame));
		frame.push_back(double(p_cpu_usec - MIN(p_cpu_usec, base_usec.load(std::memory_order_acquire))) / 1000000.0);
		frame.push_back(record_last_cpu_usec != 0 && p_cpu_usec > record_last_cpu_usec ? double(p_cpu_usec - record_last_cpu_usec) / 1000.0 : -1.0);
		frame.push_back(p_cpu_last_usec > p_cpu_usec ? double(p_cpu_last_usec - p_cpu_usec) / 1000.0 : 0.0);
		frame.push_back(double(p_cpu_wait_usec) / 1000.0);
		frame.push_back(passes_usec / 1000.0);
		frame.push_back(gpu_timeline(p_count, p_names, p_gpu_nsec, p_async, first_nsec, gpu_state.load(std::memory_order_acquire) == 1));
		record_batch.push_back(frame);
		record_last_cpu_usec = p_cpu_usec;
		record_sent++;
		if (record_batch.size() >= int(RECORD_BATCH)) {
			Array message;
			message.push_back(record_batch);
			message.push_back(false);
			live_post("fellow_hitch:frames", message);
			record_batch = Array();
		}
		if (gpu_state.load(std::memory_order_acquire) != 1) {
			return; // the sampler off: the recording only
		}
	}

	MutexLock lock(gpu_mutex);
	gpu_frames++;
	double gap_usec = -1.0;
	double cpu_gap_usec = 0.0;
	if (gpu_prev_valid && p_frame == gpu_prev_frame + 1 && first_nsec >= gpu_prev_end_nsec) {
		gap_usec = double(first_nsec - gpu_prev_end_nsec) / 1000.0;
		// The CPU's own time between recording the two frames: less its wait for the GPU (a fence) when this one began.
		cpu_gap_usec = p_cpu_usec > gpu_prev_cpu_last_usec ? MAX(0.0, double(p_cpu_usec - gpu_prev_cpu_last_usec) - double(p_cpu_wait_usec)) : 0.0;
	}
	gpu_prev_valid = true;
	gpu_prev_frame = p_frame;
	gpu_prev_end_nsec = last_nsec;
	gpu_prev_cpu_last_usec = p_cpu_last_usec;
	gpu_longest_passes = MAX(gpu_longest_passes, passes_usec);
	gpu_longest_gap = MAX(gpu_longest_gap, gap_usec);

	// A gap the CPU explains (it recorded the frame that much later: the GPU had nothing to do) is the CPU's hitch, not
	// the GPU's; what is left of it is time the GPU spent on something else first.
	const double unexplained_gap_usec = gap_usec - cpu_gap_usec;
	const bool hitch = passes_usec > gpu_threshold_usec || unexplained_gap_usec > gpu_threshold_usec;
	if (!hitch) {
		gpu_ordinary_frames++;
		gpu_passes_average = gpu_follow(gpu_passes_average, passes_usec, gpu_ordinary_frames);
		if (async_start_usec >= 0.0) {
			gpu_async_frames++;
			gpu_async_start_average = gpu_follow(gpu_async_start_average, async_start_usec, gpu_async_frames);
			gpu_async_span_average = gpu_follow(gpu_async_span_average, async_span_usec, gpu_async_frames);
		}
		if (gap_usec >= 0.0) {
			gpu_gap_frames++;
			gpu_gap_average = gpu_follow(gpu_gap_average, gap_usec, gpu_gap_frames);
		}
		for (const KeyValue<String, double> &kv : passes) {
			double *average = gpu_pass_average.getptr(kv.key);
			if (average) {
				*average = gpu_follow(*average, kv.value, MIN(gpu_ordinary_frames, uint64_t(GPU_AVERAGE_FRAMES)));
			} else {
				gpu_pass_average.insert(kv.key, kv.value);
			}
		}
		return;
	}
	gpu_hitch_count.fetch_add(1, std::memory_order_relaxed);
	if (gpu_hitches.size() >= GPU_MAX_HITCHES) {
		gpu_hitches_dropped++;
		return;
	}
	GpuHitch record;
	record.frame = p_frame;
	record.at_sec = double(p_cpu_usec - MIN(p_cpu_usec, base_usec.load(std::memory_order_acquire))) / 1000000.0;
	record.passes_usec = passes_usec;
	record.passes_average_usec = gpu_passes_average;
	record.gap_usec = gap_usec;
	record.gap_average_usec = gpu_gap_average;
	record.cpu_gap_usec = cpu_gap_usec;
	record.async_start_usec = async_start_usec;
	record.async_span_usec = async_span_usec;
	record.async_start_average_usec = gpu_async_start_average;
	record.async_span_average_usec = gpu_async_span_average;
	record.markers = p_count;
	// The passes longest past their average (a pass not seen in an ordinary frame counts whole).
	LocalVector<GpuPass> all;
	for (const KeyValue<String, double> &kv : passes) {
		GpuPass pass;
		pass.name = kv.key;
		pass.usec = kv.value;
		const double *average = gpu_pass_average.getptr(kv.key);
		pass.average_usec = average ? *average : -1.0;
		all.push_back(pass);
	}
	for (uint32_t i = 0; i < all.size() && i < GPU_SHOWN_PASSES; i++) {
		uint32_t best = i;
		for (uint32_t j = i + 1; j < all.size(); j++) {
			const double excess_j = all[j].usec - MAX(0.0, all[j].average_usec);
			const double excess_best = all[best].usec - MAX(0.0, all[best].average_usec);
			if (excess_j > excess_best) {
				best = j;
			}
		}
		SWAP(all[i], all[best]);
		if (i > 0 && all[i].usec - MAX(0.0, all[i].average_usec) < 100.0) {
			break; // the rest within 0.1 ms of their averages
		}
		record.passes.push_back(all[i]);
	}
	gpu_hitches.push_back(record);
	if (live_on.load(std::memory_order_acquire)) {
		Array message;
		message.push_back(int64_t(gpu_hitches.size()));
		message.push_back(record.at_sec);
		message.push_back(MAX(record.passes_usec, record.gap_usec) / 1000.0);
		message.push_back(record.passes.is_empty() ? String() : record.passes[0].name);
		message.push_back(gpu_hitch_text(gpu_hitches.size(), record));
		// Milestone 120 (decision 0242): the frame's passes for the editor's timeline — [name, queue (0 main, 1 async),
		// start and length in microseconds from the frame's earliest timestamp, the pass's average (-1: none)], and the
		// gap before the frame (-1: unknown).
		message.push_back(gpu_timeline(p_count, p_names, p_gpu_nsec, p_async, first_nsec, true));
		message.push_back(gap_usec);
		live_post("fellow_hitch:gpu", message);
	}
}

uint64_t FellowHitchSampler::get_gpu_hitch_count() {
	return gpu_hitch_count.load(std::memory_order_relaxed);
}

void FellowHitchSampler::set_script_stack_hooks(const ScriptStackHooks &p_hooks) {
	MutexLock lock(script_hooks_mutex);
	script_hooks = p_hooks;
}
