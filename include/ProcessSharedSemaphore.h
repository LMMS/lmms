// ProcessSharedSemaphore.h - semaphore living in memory shared between processes
//
// SPDX-FileCopyrightText: 2026 Ostap Brehin <osbre/at/protonmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef LMMS_PROCESS_SHARED_SEMAPHORE_H
#define LMMS_PROCESS_SHARED_SEMAPHORE_H

#include <cstdint>
#include <memory>

namespace lmms {

//! Wakes the threads waiting on the ProcessSharedSemaphores of one host <-> remote plugin connection.
//! To wake the other process, it writes a byte to a pipe, which works under Wine too. The remote plugin
//! gets the pipes as stdin and stdout, and exits when its stdin closes, i.e. when the host is gone.
class ProcessDoorbell
{
public:
	ProcessDoorbell();
	~ProcessDoorbell();

	ProcessDoorbell(const ProcessDoorbell&) = delete;
	auto operator=(const ProcessDoorbell&) -> ProcessDoorbell& = delete;

#ifndef BUILD_REMOTE_PLUGIN_CLIENT
	//! The file descriptors the remote plugin must get as stdin and stdout
	auto remoteInput() const noexcept -> int;
	auto remoteOutput() const noexcept -> int;

	//! Closes our copies of them once the remote plugin has started
	void remoteStarted() noexcept;
#endif

	auto generation() const noexcept -> std::uint32_t;

	//! Sleeps while generation() still returns `generation`
	void wait(std::uint32_t generation) noexcept;

	//! Wakes the waiting threads in this process
	void wake() noexcept;

	//! Wakes the waiting threads in the other process
	void ring() noexcept;

private:
	struct State;
	std::shared_ptr<State> m_state; // shared with the doorbell thread
};

//! Counting semaphore living in shared memory, used by the host and one remote plugin.
//! Call init() once, from the creating process.
class ProcessSharedSemaphore
{
public:
	void init(std::uint32_t value) noexcept;

	void acquire(ProcessDoorbell& doorbell) noexcept;
	void release(ProcessDoorbell& doorbell) noexcept;

private:
	std::uint32_t m_count;
	std::uint32_t m_waiters[2]; // in the host, in the remote plugin
};

} // namespace lmms

#endif // LMMS_PROCESS_SHARED_SEMAPHORE_H
