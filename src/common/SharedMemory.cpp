/*
 * SharedMemory.cpp
 *
 * Copyright (c) 2022 Dominic Clark <mrdomclark/at/gmail.com>
 * Copyright (c) 2025-2026 Dalton Messmer <messmer.dalton/at/gmail.com>
 *
 * This file is part of LMMS - https://lmms.io
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program (see COPYING); if not, write to the
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301 USA.
 */

#include "SharedMemory.h"

#include <random>
#include <system_error>
#include <utility>

#include "lmmsconfig.h"
#include "RaiiHelpers.h"

#ifdef LMMS_HAVE_UNISTD_H
#	include <unistd.h>
#endif

#if _POSIX_SHARED_MEMORY_OBJECTS > 0 || defined(LMMS_BUILD_APPLE)
#	include <sys/mman.h>
#	include <sys/stat.h>
#	include <fcntl.h>
#elif defined(LMMS_BUILD_WIN32)
#	include <windows.h>
#elif defined(LMMS_BUILD_WASM)
#	include <map>
#	include <mutex>
#	include <stdexcept>
#	include <vector>
#else
#	error "No shared memory implementation available"
#endif

namespace lmms::detail {

namespace {

//! Header for communicating the shared memory's data size in-band
struct Header
{
	//! The requested shared memory data size in bytes.
	//! `sizeof(Header) + size` is the total allocation size.
	std::uint64_t size;
};

} // namespace

#if _POSIX_SHARED_MEMORY_OBJECTS > 0 || defined(LMMS_BUILD_APPLE)

namespace {

[[noreturn]] void throwSystemError(const char* message)
{
	throw std::system_error{errno, std::generic_category(), message};
}

template<typename F>
int retryWhileInterrupted(F&& function) noexcept(std::is_nothrow_invocable_v<F>)
{
	while (true) {
		const auto result = function();
		if (result != -1 || errno != EINTR) { return result; }
	}
}

void deleteFileDescriptor(int fd) noexcept { retryWhileInterrupted([fd]() noexcept { return close(fd); }); }
void deleteShmObject(const char* name) noexcept { shm_unlink(name); }

using FileDescriptor = UniqueNullableResource<int, -1, deleteFileDescriptor>;
using ShmObject = UniqueNullableResource<const char*, nullptr, deleteShmObject>;

} // namespace

class SharedMemoryImpl
{
public:
	SharedMemoryImpl(const std::string& key, bool readOnly, bool isArray)
		: m_key{'/' + key}
	{
		const auto openFlags = readOnly ? O_RDONLY : O_RDWR;
		const auto fd = FileDescriptor{
			retryWhileInterrupted([&]() noexcept { return shm_open(m_key.c_str(), openFlags, 0); })
		};
		if (!fd) { throwSystemError("SharedMemoryImpl: shm_open() failed"); }

		auto stat = (struct stat){};
		if (fstat(fd.get(), &stat) == -1) { throwSystemError("SharedMemoryImpl: fstat() failed"); }

		// NOTE: On macOS, this is the page size, not the size used to create the shared memory
		m_size = stat.st_size;

		const auto mappingProtection = readOnly ? PROT_READ : PROT_READ | PROT_WRITE;
		m_mapping = mmap(nullptr, m_size, mappingProtection, MAP_SHARED, fd.get(), 0);
		if (m_mapping == MAP_FAILED) { throwSystemError("SharedMemoryImpl: mmap() failed"); }

		if (isArray)
		{
			// Array size is stored in-band
			m_arraySize = static_cast<Header*>(m_mapping)->size;
		}
	}

	SharedMemoryImpl(const std::string& key, std::size_t size, bool readOnly, bool isArray)
		: m_key{'/' + key}
		, m_size{size}
	{
		if (isArray)
		{
			m_size += sizeof(Header); // space for the header
			m_arraySize = size;
		}

		const auto fd = FileDescriptor{
			retryWhileInterrupted([&]() noexcept { return shm_open(m_key.c_str(), O_RDWR | O_CREAT | O_EXCL, 0600); })
		};
		if (fd.get() == -1) { throwSystemError("SharedMemoryImpl: shm_open() failed"); }
		m_object.reset(m_key.c_str());

		if (retryWhileInterrupted([&]() noexcept { return ftruncate(fd.get(), m_size); }) == -1) {
			throwSystemError("SharedMemoryImpl: ftruncate() failed");
		}

		const auto mappingProtection = readOnly ? PROT_READ : PROT_READ | PROT_WRITE;
		m_mapping = mmap(nullptr, m_size, mappingProtection, MAP_SHARED, fd.get(), 0);
		if (m_mapping == MAP_FAILED) { throwSystemError("SharedMemoryImpl: mmap() failed"); }

		if (isArray)
		{
			new (m_mapping) Header(size);
		}
	}

	SharedMemoryImpl(const SharedMemoryImpl&) = delete;
	SharedMemoryImpl& operator=(const SharedMemoryImpl&) = delete;

	~SharedMemoryImpl()
	{
		munmap(m_mapping, m_size);
	}

	auto get() const noexcept -> void*
	{
		return m_arraySize > 0
			? static_cast<char*>(m_mapping) + sizeof(Header)
			: m_mapping;
	}

	auto arraySize() const noexcept -> std::size_t { return m_arraySize; }

private:
	std::string m_key;
	std::size_t m_size = 0;
	std::size_t m_arraySize = 0; // non-zero if it's an array
	void* m_mapping = nullptr;
	ShmObject m_object;
};

#elif defined(LMMS_BUILD_WIN32)

namespace {

template<typename T>
auto sizeToHighAndLow(T size) -> std::pair<DWORD, DWORD>
{
	if constexpr (sizeof(T) <= sizeof(DWORD)) {
		return {0, size};
	} else {
		return {static_cast<DWORD>(size >> 32), static_cast<DWORD>(size)};
	}
}

[[noreturn]] void throwLastError(const char* message)
{
	throw std::system_error{static_cast<int>(GetLastError()), std::system_category(), message};
}

using UniqueHandle = UniqueNullableResource<HANDLE, nullptr, CloseHandle>;
using FileView = UniqueNullableResource<void*, nullptr, UnmapViewOfFile>;

} // namespace

class SharedMemoryImpl
{
public:
	SharedMemoryImpl(const std::string& key, bool readOnly, bool isArray)
	{
		const auto access = readOnly ? FILE_MAP_READ : FILE_MAP_WRITE;
		m_mapping.reset(OpenFileMappingA(access, false, key.c_str()));
		if (!m_mapping) { throwLastError("SharedMemoryImpl: OpenFileMappingA() failed"); }

		m_view.reset(MapViewOfFile(m_mapping.get(), access, 0, 0, 0));
		if (!m_view) { throwLastError("SharedMemoryImpl: MapViewOfFile() failed"); }

		if (isArray)
		{
			// Array size is stored in-band
			m_arraySize = static_cast<Header*>(static_cast<void*>(m_view.get()))->size;
		}
	}

	SharedMemoryImpl(const std::string& key, std::size_t size, bool readOnly, bool isArray)
	{
		const auto [high, low] = isArray
			? sizeToHighAndLow(size + sizeof(Header))
			: sizeToHighAndLow(size);
		m_mapping.reset(CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, high, low, key.c_str()));
		// This constructor is supposed to create a new shared memory object,
		// but passing the name of an existing object causes CreateFileMappingA
		// to succeed and return a handle to that object. Thus we have to check
		// GetLastError() too.
		if (!m_mapping || GetLastError() == ERROR_ALREADY_EXISTS) {
			throwLastError("SharedMemoryImpl: CreateFileMappingA() failed");
		}

		const auto access = readOnly ? FILE_MAP_READ : FILE_MAP_WRITE;
		m_view.reset(MapViewOfFile(m_mapping.get(), access, 0, 0, 0));
		if (!m_view) { throwLastError("SharedMemoryImpl: MapViewOfFile() failed"); }

		if (isArray)
		{
			new (static_cast<void*>(m_view.get())) Header(size);
			m_arraySize = size;
		}
	}

	SharedMemoryImpl(const SharedMemoryImpl&) = delete;
	auto operator=(const SharedMemoryImpl&) -> SharedMemoryImpl& = delete;

	auto get() const noexcept -> void*
	{
		return m_arraySize > 0
			? static_cast<char*>(static_cast<void*>(m_view.get())) + sizeof(Header)
			: m_view.get();
	}

	auto arraySize() const noexcept -> std::size_t { return m_arraySize; }

private:
	UniqueHandle m_mapping;
	FileView m_view;
	std::size_t m_arraySize = 0; // non-zero if it's an array
};

#elif defined(LMMS_BUILD_WASM)

// The browser has one process and no shared memory objects. Only out-of-process plugins (VST, Carla,
// ZynAddSubFX's remote mode) use shared memory, and none of them exist in the browser build, so memory
// shared by key inside this one process is enough.
namespace {
std::mutex s_lock;
std::map<std::string, std::shared_ptr<std::vector<char>>> s_blocks;
} // namespace

class SharedMemoryImpl
{
public:
	SharedMemoryImpl(const std::string& key, bool readOnly, bool isArray)
	{
		(void) readOnly;
		const auto lock = std::lock_guard{s_lock};
		const auto it = s_blocks.find(key);
		if (it == s_blocks.end()) { throw std::runtime_error{"SharedMemoryImpl: no such block"}; }
		m_block = it->second;
		if (isArray) { m_arraySize = static_cast<std::size_t>(static_cast<Header*>(static_cast<void*>(m_block->data()))->size); }
	}

	SharedMemoryImpl(const std::string& key, std::size_t size, bool readOnly, bool isArray)
	{
		(void) readOnly;
		const auto lock = std::lock_guard{s_lock};
		if (s_blocks.count(key)) { throw std::runtime_error{"SharedMemoryImpl: block already exists"}; }
		m_key = key;
		m_block = std::make_shared<std::vector<char>>(isArray ? size + sizeof(Header) : size);
		s_blocks[key] = m_block;
		if (isArray)
		{
			new (static_cast<void*>(m_block->data())) Header(size);
			m_arraySize = size;
		}
	}

	~SharedMemoryImpl()
	{
		if (m_key.empty()) { return; }
		const auto lock = std::lock_guard{s_lock};
		s_blocks.erase(m_key);
	}

	SharedMemoryImpl(const SharedMemoryImpl&) = delete;
	auto operator=(const SharedMemoryImpl&) -> SharedMemoryImpl& = delete;

	auto get() const noexcept -> void*
	{
		return m_arraySize > 0 ? m_block->data() + sizeof(Header) : static_cast<void*>(m_block->data());
	}

	auto arraySize() const noexcept -> std::size_t { return m_arraySize; }

private:
	std::string m_key; // set when this side created the block
	std::shared_ptr<std::vector<char>> m_block;
	std::size_t m_arraySize = 0;
};

#endif

namespace {

auto createKey() -> std::string
{
	// Max length (minus prepended '/') on macOS (PSHMNAMLEN=31)
	constexpr int length = 30;

	std::string key;
	std::random_device rd;
	auto gen = std::mt19937{rd()}; // mersenne twister, seeded
	auto distrib = std::uniform_int_distribution{0, 15}; // hex range (0-15)

	key.reserve(length + 1);
	for (int i = 0; i < length; ++i)
	{
		key += "0123456789ABCDEF"[distrib(gen)];
	}

	return key;
}

} // namespace

SharedMemoryData::SharedMemoryData() noexcept = default;

SharedMemoryData::SharedMemoryData(std::string&& key, bool readOnly, bool isArray)
	: m_key{std::move(key)}
	, m_impl{std::make_unique<SharedMemoryImpl>(m_key, readOnly, isArray)}
	, m_ptr{m_impl->get()}
{ }

SharedMemoryData::SharedMemoryData(std::string&& key, std::size_t size, bool readOnly, bool isArray)
	: m_key{std::move(key)}
	, m_impl{std::make_unique<SharedMemoryImpl>(m_key, std::max(size, std::size_t{1}), readOnly, isArray)}
	, m_ptr{m_impl->get()}
{ }

SharedMemoryData::SharedMemoryData(std::size_t size, bool readOnly, bool isArray)
	: SharedMemoryData{createKey(), size, readOnly, isArray}
{ }

SharedMemoryData::~SharedMemoryData() = default;

SharedMemoryData::SharedMemoryData(SharedMemoryData&& other) noexcept :
	m_key{std::move(other.m_key)},
	m_impl{std::move(other.m_impl)},
	m_ptr{std::exchange(other.m_ptr, nullptr)}
{ }

auto SharedMemoryData::arraySize() const noexcept -> std::size_t
{
	return m_impl ? m_impl->arraySize() : 0;
}

} // namespace lmms::detail
