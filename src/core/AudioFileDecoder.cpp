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
#include <vorbis/vorbisfile.h>

#include "DrumSynth.h"
#include "PathUtil.h"
#include "lmmsconfig.h"

namespace lmms {
class AudioFileDecoder::Backend
{
public:
	virtual ~Backend() = default;
	virtual f_cnt_t read(float* dst, f_cnt_t frames) = 0;
	virtual f_off_t seek(f_off_t frames, AudioFileDecoder::Whence whence) = 0;
	virtual f_cnt_t frames() = 0;
	virtual ch_cnt_t channels() = 0;
	virtual sample_rate_t sampleRate() = 0;
};

class SndfileBackend : public AudioFileDecoder::Backend
{
public:
	SndfileBackend(SNDFILE* sndfile, SF_INFO info)
		: m_sndfile{sndfile}
		, m_info{std::move(info)}
	{
	}

	~SndfileBackend()
	{
		sf_close(m_sndfile);
	}

	static SndfileBackend* open(const std::filesystem::path& path)
	{
		auto info = SF_INFO{};
		auto sndfile = static_cast<SNDFILE*>(nullptr);

#ifndef LMMS_BUILD_WIN32
		sndfile = sf_open(path.c_str(), SFM_READ, &info);
#else
		sndfile = sf_wchar_open(path.c_str(), SFM_READ, &info);
#endif

		if (!sndfile) { return nullptr; }
		return new SndfileBackend{sndfile, std::move(info)};
	}

	f_off_t seek(f_off_t frames, AudioFileDecoder::Whence whence) override
	{
		int sfWhence = 0;
		switch (whence)
		{
		case AudioFileDecoder::Whence::Set:
			sfWhence = SF_SEEK_SET;
			break;
		case AudioFileDecoder::Whence::Cur:
			sfWhence = SF_SEEK_CUR;
			break;
		case AudioFileDecoder::Whence::End:
			sfWhence = SF_SEEK_END;
			break;
		}

		return sf_seek(m_sndfile, frames, sfWhence);
	}

	f_cnt_t read(float* dst, f_cnt_t frames) override { return sf_readf_float(m_sndfile, dst, frames); }
	f_cnt_t frames() override { return m_info.frames; }
	ch_cnt_t channels() override { return m_info.channels; }
	sample_rate_t sampleRate() override { return m_info.samplerate; }

private:
	SNDFILE* m_sndfile{};
	SF_INFO m_info{};
};

class VorbisBackend : public AudioFileDecoder::Backend
{
public:
	explicit VorbisBackend(OggVorbis_File vf)
		: m_vf{std::move(vf)}
	{
	}

	~VorbisBackend()
	{
		ov_clear(&m_vf);
	}

	static VorbisBackend* open(const std::filesystem::path& path)
	{
		auto vf = OggVorbis_File{};

#ifndef LMMS_BUILD_WIN32
		const auto file = fopen(path.c_str(), "rb");
#else
		const auto file = _wfopen(path.c_str(), L"rb");
#endif

		if (!file) { return nullptr; }

		if (ov_open_callbacks(file, &vf, nullptr, 0, OV_CALLBACKS_DEFAULT) < 0)
		{
			fclose(file);
			return nullptr;
		}

		return new VorbisBackend{std::move(vf)};
	}

	f_cnt_t read(float* dst, f_cnt_t frames) override
	{
		auto totalFramesRead = f_cnt_t{};
		while (totalFramesRead < frames)
		{
			auto pcm = static_cast<float**>(nullptr);
			auto bitstream = 0;

			const auto framesToRead = std::min(f_cnt_t{1024}, frames - totalFramesRead);
			auto framesRead = ov_read_float(&m_vf, &pcm, framesToRead, &bitstream);

			// Ogg is able to chain different bitstreams of varying channels and sample rates
			// We are only going to read up to the first bitstream (or upon EOF)
			if (framesRead <= 0 || bitstream != 0)
			{
				break;
			}

			const auto numChannels = channels();
			for (auto channel = 0; channel < numChannels; ++channel)
			{
				for (auto frame = 0; frame < framesRead; ++frame)
				{
					dst[(totalFramesRead + frame) * numChannels + channel] = pcm[channel][frame];
				}
			}

			totalFramesRead += framesRead;
		}

		return totalFramesRead;
	}

	f_off_t seek(f_off_t frames, AudioFileDecoder::Whence whence) override
	{
		auto pos = ogg_int64_t{0};
		switch (whence)
		{
		case AudioFileDecoder::Whence::Set:
			pos = frames;
			break;
		case AudioFileDecoder::Whence::Cur:
			pos = ov_pcm_tell(&m_vf) + frames;
			break;
		case AudioFileDecoder::Whence::End:
			pos = ov_pcm_total(&m_vf, 0) + frames;
			break;
		}

		if (pos >= 0 && pos <= this->frames() && ov_pcm_seek(&m_vf, pos) == 0) { return ov_pcm_tell(&m_vf); }
		return -1;
	}

	f_cnt_t frames() override { return ov_pcm_total(&m_vf, 0); }
	ch_cnt_t channels() override { return ov_info(&m_vf, 0)->channels; }
	sample_rate_t sampleRate() override { return ov_info(&m_vf, 0)->rate; }

private:
	OggVorbis_File m_vf{};
};

class DrumSynthBackend : public AudioFileDecoder::Backend
{
public:
	DrumSynthBackend(std::unique_ptr<int_sample_t[]> buffer, f_cnt_t frames, ch_cnt_t channels, sample_rate_t sampleRate)
		: m_buffer{std::move(buffer)}
		, m_frames{frames}
		, m_channels{channels}
		, m_sampleRate{sampleRate}
	{
	}

	static DrumSynthBackend* open(const std::filesystem::path& path)
	{
		// Populated by DrumSynth::GetDSFileSamples
		int_sample_t* dataPtr = nullptr;

		constexpr auto sampleRate = sample_rate_t{44100};
		constexpr auto numChannels = ch_cnt_t{2};

		auto ds = DrumSynth{};
		const auto qPath = PathUtil::pathToQString(path);
		const auto frames = ds.GetDSFileSamples(qPath, dataPtr, numChannels, sampleRate);
		auto data = std::unique_ptr<int_sample_t[]>{dataPtr};

		if (frames <= 0 || !data) { return nullptr; }
		return new DrumSynthBackend{std::move(data), static_cast<f_cnt_t>(frames), numChannels, sampleRate};
	}

	f_cnt_t read(float* dst, f_cnt_t frames) override
	{
		if (static_cast<f_cnt_t>(m_pos) >= m_frames) { return 0; }
		const auto framesToRead = std::min(frames, m_frames - static_cast<f_cnt_t>(m_pos));

		for (auto frame = f_cnt_t{0}; frame < framesToRead; ++frame)
		{
			for (auto channel = ch_cnt_t{0}; channel < m_channels; ++channel)
			{
				dst[frame * m_channels + channel]
					= m_buffer[(m_pos + frame) * m_channels + channel] / OUTPUT_SAMPLE_MULTIPLIER;
			}
		}

		m_pos += framesToRead;
		return framesToRead;
	}

	f_off_t seek(f_off_t frames, AudioFileDecoder::Whence whence) override
	{
		auto newPos = f_off_t{};
		switch (whence)
		{
		case AudioFileDecoder::Whence::Set:
			newPos = frames;
			break;
		case AudioFileDecoder::Whence::Cur:
			newPos = m_pos + frames;
			break;
		case AudioFileDecoder::Whence::End:
			newPos = m_frames + frames;
			break;
		}

		if (newPos < 0 || newPos > m_frames) { return -1; }

		m_pos = newPos;
		return m_pos;
	}

	f_cnt_t frames() override { return m_frames; }
	ch_cnt_t channels() override { return m_channels; }
	sample_rate_t sampleRate() override { return m_sampleRate; }

private:
	std::unique_ptr<int_sample_t[]> m_buffer;
	f_off_t m_pos{};
	f_cnt_t m_frames{};
	ch_cnt_t m_channels{};
	sample_rate_t m_sampleRate{};
};

AudioFileDecoder::AudioFileDecoder(Backend* backend)
	: m_backend{backend}
{
}

AudioFileDecoder::AudioFileDecoder(AudioFileDecoder&& decoder)
	: m_backend{std::move(decoder.m_backend)}
{
}

AudioFileDecoder::~AudioFileDecoder() = default;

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
	if (const auto backend = SndfileBackend::open(path)) { return AudioFileDecoder{backend}; }
	if (const auto backend = DrumSynthBackend::open(path)) { return AudioFileDecoder{backend}; }
	if (const auto backend = VorbisBackend::open(path)) { return AudioFileDecoder{backend}; }
	return std::nullopt;
}

auto AudioFileDecoder::read(InterleavedBufferView<float> dst) -> f_cnt_t
{
	assert(m_backend);
	assert(dst.channels() == channels());
	return static_cast<Backend*>(m_backend.get())->read(dst.data(), dst.frames());
}

auto AudioFileDecoder::seek(f_off_t frames, Whence whence) -> f_off_t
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