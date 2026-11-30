// WineMacOS.cpp - macOS kernel access for Windows code running under Wine on macOS
//
// SPDX-FileCopyrightText: 2026 Ostap Brehin <osbre/at/protonmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "WineMacOS.h"

#include <cstddef>
#include <windows.h>

namespace lmms::wine_macos {

namespace {

#ifdef __x86_64__

// See xnu: osfmk/mach/i386/syscall_sw.h
constexpr long long MachTrap = 0x1000000;

// Mach traps without arguments, see xnu: osfmk/kern/syscall_sw.c
constexpr long long TrapMachReplyPort = 26;
constexpr long long TrapThreadSelf = 27;

auto machTrap(long long trap) noexcept -> std::uint32_t
{
	long long result;
	// syscall clobbers rcx and r11. rdx can hold a second return value.
	asm volatile("syscall" : "=a"(result) : "a"(MachTrap + trap) : "rcx", "rdx", "r11", "memory", "cc");
	return static_cast<std::uint32_t>(result);
}

// The kernel reads mach_msg_trap's 7th argument from the stack per the System V ABI.
[[gnu::sysv_abi, gnu::naked]] auto machMsgTrap(void* /*msg*/, int /*option*/, std::uint32_t /*sendSize*/,
	std::uint32_t /*receiveSize*/, std::uint32_t /*receiveName*/, std::uint32_t /*timeout*/,
	std::uint32_t /*notify*/) noexcept -> int
{
	asm("mov %rcx, %r10\n\t"
		"mov $0x100001f, %eax\n\t" // MachTrap + 31 (mach_msg_trap)
		"syscall\n\t"
		"ret");
}

auto setTimeConstraintPolicy(std::uint32_t periodNs) noexcept -> bool
{
	// Hand-written MIG request for thread_policy_set(THREAD_TIME_CONSTRAINT_POLICY), see mach/thread_act.h.
	// Times are in nanoseconds: x86-64 code (also under Rosetta) gets a mach_timebase_info of 1/1.
	struct
	{
		std::uint32_t bits, size, remotePort, localPort, voucherPort;
		std::int32_t id;
		std::uint8_t ndr[8];
		std::int32_t flavor;
		std::uint32_t count;
		std::uint32_t policy[4];
		std::uint32_t receiveSpace[16]; // reply and trailer
	} msg{};

	constexpr std::uint32_t MachMsgTypeCopySend = 19;
	constexpr std::uint32_t MachMsgTypeMakeSendOnce = 21;
	constexpr int MachSendMsg = 1;
	constexpr int MachRcvMsg = 2;

	msg.bits = MachMsgTypeCopySend | (MachMsgTypeMakeSendOnce << 8);
	msg.size = offsetof(decltype(msg), receiveSpace);
	msg.remotePort = machTrap(TrapThreadSelf);
	msg.localPort = machTrap(TrapMachReplyPort);
	msg.id = 3617; // thread_policy_set
	msg.ndr[4] = 1; // little-endian integers
	msg.flavor = 2; // THREAD_TIME_CONSTRAINT_POLICY
	msg.count = 4;
	msg.policy[0] = periodNs;
	msg.policy[1] = periodNs / 2; // computation
	msg.policy[2] = periodNs; // constraint
	msg.policy[3] = 1; // preemptible

	// The reply's return code lands where the request's flavor was
	return machMsgTrap(&msg, MachSendMsg | MachRcvMsg, msg.size, sizeof(msg), msg.localPort, 0, 0) == 0
		&& msg.flavor == 0;
}

#endif // __x86_64__

} // namespace

void setCurrentThreadRealtime([[maybe_unused]] std::uint32_t periodNs) noexcept
{
#ifdef __x86_64__
	if (setTimeConstraintPolicy(periodNs)) { return; }
#endif
	// 32-bit code can't make macOS system calls. Wine's highest priority is the best it gets.
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
}

} // namespace lmms::wine_macos
