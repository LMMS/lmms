// ProcessSharedSemaphore.cpp - semaphore living in memory shared between processes
//
// SPDX-FileCopyrightText: 2026 Ostap Brehin <osbre/at/protonmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "ProcessSharedSemaphore.h"

#include <atomic>
#include <thread>

#ifdef LMMS_WINE_MACOS
#	include <io.h>
#	include <windows.h>
#	include "WineMacOS.h"
#else
#	include <cerrno>
#	include <fcntl.h>
#	include <poll.h>
#	include <signal.h>
#	include <unistd.h>
#	include <mach/mach.h>
#	include <mach/mach_time.h>
#	include <mach/thread_policy.h>
#endif

namespace lmms {

namespace {

static_assert(std::atomic_ref<std::uint32_t>::is_always_lock_free);
static_assert(alignof(std::uint32_t) == std::atomic_ref<std::uint32_t>::required_alignment);

#ifdef BUILD_REMOTE_PLUGIN_CLIENT
constexpr auto ThisSide = 1;
#else
constexpr auto ThisSide = 0;
#endif
constexpr auto OtherSide = 1 - ThisSide;

void waitOnAddress(std::atomic<std::uint32_t>& atomic, std::uint32_t value) noexcept
{
#ifdef LMMS_WINE_MACOS
	WaitOnAddress(&atomic, &value, sizeof(value), INFINITE);
#else
	atomic.wait(value);
#endif
}

void wakeByAddressAll(std::atomic<std::uint32_t>& atomic) noexcept
{
#ifdef LMMS_WINE_MACOS
	WakeByAddressAll(&atomic);
#else
	atomic.notify_all();
#endif
}

// The audio threads wait on the doorbell thread, so it needs real-time priority too.
void makeDoorbellThreadRealtime() noexcept
{
	constexpr auto PeriodNs = std::uint32_t{1'000'000};
#ifdef LMMS_WINE_MACOS
	wine_macos::setCurrentThreadRealtime(PeriodNs);
#else
	auto timebase = mach_timebase_info_data_t{};
	mach_timebase_info(&timebase);
	const auto period = static_cast<std::uint32_t>(std::uint64_t{PeriodNs} * timebase.denom / timebase.numer);
	auto policy = thread_time_constraint_policy_data_t{period, period / 2, period, true};
	const auto thread = mach_thread_self();
	thread_policy_set(thread, THREAD_TIME_CONSTRAINT_POLICY, reinterpret_cast<thread_policy_t>(&policy),
		THREAD_TIME_CONSTRAINT_POLICY_COUNT);
	mach_port_deallocate(mach_task_self(), thread);
#endif
}

} // namespace

struct ProcessDoorbell::State
{
	std::atomic<std::uint32_t> generation = 0;

	void wake() noexcept
	{
		generation.fetch_add(1);
		wakeByAddressAll(generation);
	}

#ifdef LMMS_WINE_MACOS
	HANDLE in = nullptr;
	HANDLE out = nullptr;
#else
	int in = -1;
	int out = -1;
#endif
#ifndef BUILD_REMOTE_PLUGIN_CLIENT
	int remoteIn = -1;
	int remoteOut = -1;
	int stop[2] = {-1, -1};
	std::thread thread;
#endif
};

#ifndef BUILD_REMOTE_PLUGIN_CLIENT

ProcessDoorbell::ProcessDoorbell() :
	m_state{std::make_shared<State>()}
{
	auto& state = *m_state;
	int toRemote[2], fromRemote[2];
	if (pipe(toRemote) != 0 || pipe(fromRemote) != 0 || pipe(state.stop) != 0) { return; }
	for (const auto fd : {toRemote[0], toRemote[1], fromRemote[0], fromRemote[1], state.stop[0], state.stop[1]})
	{
		fcntl(fd, F_SETFD, FD_CLOEXEC);
	}
	state.remoteIn = toRemote[0];
	state.out = toRemote[1];
	state.in = fromRemote[0];
	state.remoteOut = fromRemote[1];

	// ring() must not block the audio thread or raise SIGPIPE after the remote plugin exits.
	fcntl(state.out, F_SETFL, O_NONBLOCK);
	fcntl(state.out, F_SETNOSIGPIPE, 1);

	state.thread = std::thread{[&state]
	{
		makeDoorbellThreadRealtime();
		char bytes[64];
		while (true)
		{
			pollfd fds[] = {{state.in, POLLIN, 0}, {state.stop[0], POLLIN, 0}};
			if (poll(fds, 2, -1) < 0)
			{
				if (errno == EINTR) { continue; }
				break;
			}
			if (fds[1].revents) { break; }
			if (!fds[0].revents) { continue; }

			const auto read = ::read(state.in, bytes, sizeof(bytes));
			state.wake();
			if (read == 0 || (read < 0 && errno != EINTR)) { break; } // the remote plugin is gone
		}
	}};
}

ProcessDoorbell::~ProcessDoorbell()
{
	auto& state = *m_state;
	if (state.thread.joinable())
	{
		::write(state.stop[1], "", 1);
		state.thread.join();
	}
	remoteStarted();
	for (const auto fd : {state.in, state.out, state.stop[0], state.stop[1]})
	{
		if (fd != -1) { close(fd); }
	}
}

auto ProcessDoorbell::remoteInput() const noexcept -> int
{
	return m_state->remoteIn;
}

auto ProcessDoorbell::remoteOutput() const noexcept -> int
{
	return m_state->remoteOut;
}

void ProcessDoorbell::remoteStarted() noexcept
{
	for (auto fd : {&m_state->remoteIn, &m_state->remoteOut})
	{
		if (*fd != -1) { close(*fd); }
		*fd = -1;
	}
}

#else // BUILD_REMOTE_PLUGIN_CLIENT

ProcessDoorbell::ProcessDoorbell() :
	m_state{std::make_shared<State>()}
{
	auto& state = *m_state;

	// Use stdout for the doorbell and send any other output to stderr.
#ifdef LMMS_WINE_MACOS
	state.in = GetStdHandle(STD_INPUT_HANDLE);
	DuplicateHandle(GetCurrentProcess(), GetStdHandle(STD_OUTPUT_HANDLE), GetCurrentProcess(), &state.out, 0, false,
		DUPLICATE_SAME_ACCESS);
	SetStdHandle(STD_OUTPUT_HANDLE, GetStdHandle(STD_ERROR_HANDLE));
	_dup2(_fileno(stderr), _fileno(stdout));
#else
	state.in = STDIN_FILENO;
	state.out = dup(STDOUT_FILENO);
	dup2(STDERR_FILENO, STDOUT_FILENO);
#endif

	// Detached because it blocks on read until exit. The shared state stays alive past this object.
	std::thread{[state = m_state]
	{
		makeDoorbellThreadRealtime();
		char bytes[64];
#ifdef LMMS_WINE_MACOS
		auto read = DWORD{0};
		while (ReadFile(state->in, bytes, sizeof(bytes), &read, nullptr) && read > 0)
		{
			state->wake();
		}
		// Wine on macOS has no job object to terminate this process with the host.
		TerminateProcess(GetCurrentProcess(), 1);
#else
		while (::read(state->in, bytes, sizeof(bytes)) > 0)
		{
			state->wake();
		}
		kill(getpid(), SIGHUP);
#endif
	}}.detach();
}

ProcessDoorbell::~ProcessDoorbell() = default;

#endif // BUILD_REMOTE_PLUGIN_CLIENT

auto ProcessDoorbell::generation() const noexcept -> std::uint32_t
{
	return m_state->generation.load();
}

void ProcessDoorbell::wait(std::uint32_t generation) noexcept
{
	while (this->generation() == generation)
	{
		waitOnAddress(m_state->generation, generation);
	}
}

void ProcessDoorbell::wake() noexcept
{
	m_state->wake();
}

void ProcessDoorbell::ring() noexcept
{
#ifdef LMMS_WINE_MACOS
	auto written = DWORD{0};
	WriteFile(m_state->out, "", 1, &written, nullptr);
#else
	// A full pipe means wakeups are already queued for the other process.
	[[maybe_unused]] const auto written = ::write(m_state->out, "", 1);
#endif
}

void ProcessSharedSemaphore::init(std::uint32_t value) noexcept
{
	std::atomic_ref{m_count}.store(value);
	for (auto& waiters : m_waiters)
	{
		std::atomic_ref{waiters}.store(0);
	}
}

void ProcessSharedSemaphore::acquire(ProcessDoorbell& doorbell) noexcept
{
	auto count = std::atomic_ref{m_count};
	auto waiters = std::atomic_ref{m_waiters[ThisSide]};

	while (true)
	{
		auto value = count.load();
		while (value > 0)
		{
			if (count.compare_exchange_weak(value, value - 1)) { return; }
		}

		// Either release() sees us waiting and wakes us, or we see its new count
		const auto generation = doorbell.generation();
		waiters.fetch_add(1);
		if (count.load() == 0) { doorbell.wait(generation); }
		waiters.fetch_sub(1);
	}
}

void ProcessSharedSemaphore::release(ProcessDoorbell& doorbell) noexcept
{
	std::atomic_ref{m_count}.fetch_add(1);
	if (std::atomic_ref{m_waiters[ThisSide]}.load() > 0) { doorbell.wake(); }
	if (std::atomic_ref{m_waiters[OtherSide]}.load() > 0) { doorbell.ring(); }
}

} // namespace lmms
