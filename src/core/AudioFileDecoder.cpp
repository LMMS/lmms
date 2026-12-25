/*
 * AudioFileDecoder.cpp
 *
 * Copyright (c) 2026 saker <sakertooth@gmail.com>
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
 *
 */

#include "AudioFileDecoder.h"

#include <sndfile.h>

#include "lmmsconfig.h"

namespace lmms {
namespace {
class Backend
{
public:
	virtual f_cnt_t read(float* dst, f_cnt_t frames) = 0;
	virtual f_cnt_t write(const float* src, f_cnt_t frames) = 0;
	virtual f_cnt_t seek(f_cnt_t frames, AudioFileDecoder::Whence whence) = 0;
	virtual f_cnt_t frames() = 0;
	virtual ch_cnt_t channels() = 0;
	virtual sample_rate_t sampleRate() = 0;
    virtual void free() = 0;
};

class SndfileBackend : public Backend
{
public:
	SndfileBackend(SNDFILE* sndfile, SF_INFO info)
		: m_sndfile{sndfile}
		, m_info{std::move(info)}
	{
	}

	static auto open(const std::filesystem::path& path) -> SndfileBackend*
	{
		auto info = SF_INFO{};
		auto sndfile = static_cast<SNDFILE*>(nullptr);

#ifndef LMMS_BUILD_WIN32
		sndfile = sf_open(path.c_str(), SFM_READ, &info);
#else
		sndfile = sf_wchar_open(path.c_str(), SFM_READ, &info);
#endif

		if (!sndfile || sf_error(sndfile) != 0) { return nullptr; }
		return new SndfileBackend{sndfile, std::move(info)};
	}

	f_cnt_t seek(f_cnt_t frames, AudioFileDecoder::Whence whence) override
	{
		const auto pos = sf_seek(m_sndfile, frames, convertWhence(whence));
		return pos == -1 ? sf_seek(m_sndfile, 0, SF_SEEK_CUR) : pos;
	}

	f_cnt_t read(float* dst, f_cnt_t frames) override { return sf_readf_float(m_sndfile, dst, frames); }
	f_cnt_t write(const float* src, f_cnt_t frames) override { return sf_writef_float(m_sndfile, src, frames); }
	f_cnt_t frames() override { return m_info.frames; }
	ch_cnt_t channels() override { return m_info.channels; }
	sample_rate_t sampleRate() override { return m_info.samplerate; }
    void free() override { sf_close(m_sndfile); }


private:
	constexpr int convertWhence(AudioFileDecoder::Whence whence)
	{
		switch (whence)
		{
		case AudioFileDecoder::Whence::Set:
			return SF_SEEK_SET;
		case AudioFileDecoder::Whence::Cur:
			return SF_SEEK_CUR;
		case AudioFileDecoder::Whence::End:
			return SF_SEEK_END;
		}

		return -1;
	}

	SNDFILE* m_sndfile;
	SF_INFO m_info;
};
}; // namespace

void AudioFileDecoder::BackendDeleter::operator()(void* ptr)
{
    static_cast<Backend*>(ptr)->free();
}

AudioFileDecoder::AudioFileDecoder(void* backend)
	: m_backend{backend}
{
}

auto AudioFileDecoder::supportedFormats() -> std::span<const Format>
{
	constexpr static auto formats = std::array{
        // Essential Formats
		Format{"WAV", "wav"},
        Format{"AIFF", "aiff"},
        Format{"FLAC", "flac"},
#ifdef LMMS_HAVE_SNDFILE_MP3
		Format{"MP3", "mp3"},
#endif
		Format{"OGG", "ogg"},
        Format{"CAF", "caf"},
        Format{"AIFC", "aifc"},

		// DrumSynth format that we support ourselves
		Format{"DS", "ds"},

		// Legacy formats
		Format{"OPUS", "opus"},
        Format{"SPX", "spx"},
        Format{"VOC", "voc"},
        Format{"RAW", "raw"}};

	return {formats.data(), formats.size()};
}

auto AudioFileDecoder::open(const std::filesystem::path& path) -> std::optional<AudioFileDecoder>
{
	if (auto backend = SndfileBackend::open(path)) { return AudioFileDecoder{backend}; }
	return std::nullopt;
}

auto AudioFileDecoder::read(InterleavedBufferView<float> dst) -> f_cnt_t
{
	assert(m_backend);
	assert(dst.channels() == channels());
	return static_cast<Backend*>(m_backend.get())->read(dst.data(), dst.frames());
}

auto AudioFileDecoder::write(InterleavedBufferView<const float> src) -> f_cnt_t
{
	assert(m_backend);
	assert(src.channels() == channels());
	return static_cast<Backend*>(m_backend.get())->write(src.data(), src.frames());
}

auto AudioFileDecoder::seek(f_cnt_t frames, Whence whence) -> f_cnt_t
{
	assert(m_backend);
	return static_cast<Backend*>(m_backend.get())->seek(frames, whence);
}

auto AudioFileDecoder::channels() const -> ch_cnt_t
{
    assert(m_backend);
    return static_cast<Backend*>(m_backend.get())->channels();
}

auto AudioFileDecoder::sampleRate() const -> sample_rate_t
{
    assert(m_backend);
    return static_cast<Backend*>(m_backend.get())->sampleRate();
}

auto AudioFileDecoder::frames() const -> f_cnt_t
{
    assert(m_backend);
    return static_cast<Backend*>(m_backend.get())->frames();
}

} // namespace lmms