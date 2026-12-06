/*
 * AudioFileFlac.cpp - Audio device which encodes a wave stream into a FLAC file (Implementation).
 *
 * Copyright (c) 2017 to present Levin Oehlmann <irrenhaus3/at/gmail[dot]com> et al.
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

#include "AudioFileFlac.h"

#ifdef LMMS_BUILD_WIN32
// TODO: libsndfile >=1.1.0: Remove the following two lines since they are no longer needed
#include <windows.h>
#define ENABLE_SNDFILE_WINDOWS_PROTOTYPES 1 // makes sf_wchar_open available
#endif

#include <sndfile.h>

#include "AudioEngine.h"

namespace lmms
{

AudioFileFlac::AudioFileFlac(const OutputSettings& outputSettings, const ch_cnt_t channels, bool& successful,
	const QString& file, AudioEngine* audioEngine)
	: AudioFileDevice(outputSettings, channels, file, audioEngine)
{
	successful = outputFileOpened() && startEncoding();
}

AudioFileFlac::~AudioFileFlac()
{
	finishEncoding();
}

bool AudioFileFlac::startEncoding()
{
	auto info = SF_INFO {
		.frames     = static_cast<sf_count_t>(audioEngine()->framesPerPeriod()),
		.samplerate = static_cast<int>(sampleRate()),
		.channels   = channels(),
		.format     = SF_FORMAT_FLAC,
		.sections   = 1,
		.seekable   = 0
	};

	switch (getOutputSettings().getBitDepth())
	{
		case OutputSettings::BitDepth::Depth32Bit:
			// TODO: libflac >=1.4.0: Add support for 32-bit PCM
			//       See: https://libsndfile.github.io/libsndfile/formats.html
			//       Until then, we'll fall back on 24-bit PCM.
			[[fallthrough]];
		case OutputSettings::BitDepth::Depth24Bit:
			info.format |= SF_FORMAT_PCM_24;
			break;
		default:
			info.format |= SF_FORMAT_PCM_16;
			break;
	}

#ifdef LMMS_BUILD_WIN32
	m_sf = sf_wchar_open(
		outputFile().toStdWString().c_str(),
		SFM_WRITE,
		&info
	);
#else
	m_sf = sf_open(
		outputFile().toUtf8().constData(),
		SFM_WRITE,
		&info
	);
#endif

	if (!m_sf) { return false; }

	double compression = getOutputSettings().getCompressionLevel();
	sf_command(static_cast<SNDFILE*>(m_sf), SFC_SET_COMPRESSION_LEVEL, &compression, sizeof(double));
	sf_command(static_cast<SNDFILE*>(m_sf), SFC_SET_CLIPPING, nullptr, SF_TRUE);

	sf_set_string(static_cast<SNDFILE*>(m_sf), SF_STR_SOFTWARE, "LMMS");

	return true;
}

void AudioFileFlac::writeBuffer(const SampleFrame* buffer, const f_cnt_t frames)
{
	OutputSettings::BitDepth depth = getOutputSettings().getBitDepth();

	if (depth == OutputSettings::BitDepth::Depth24Bit || depth == OutputSettings::BitDepth::Depth32Bit) // Float encoding
	{
		auto buf = std::vector<sample_t>(frames * channels());
		const auto channels = this->channels();
		for (f_cnt_t frame = 0; frame < frames; ++frame)
		{
			for (ch_cnt_t channel = 0; channel < channels; ++channel)
			{
				buf[frame * channels + channel] = buffer[frame][channel];
			}
		}
		reportShortWrite(sf_writef_float(static_cast<SNDFILE*>(m_sf), static_cast<float*>(buf.data()), frames), frames);
	}
	else // integer PCM encoding
	{
		auto buf = std::vector<int_sample_t>(frames * channels());
		toInt16leInterleaved(std::span{buffer, frames}, buf);
		reportShortWrite(sf_writef_short(static_cast<SNDFILE*>(m_sf), buf.data(), frames), frames);
	}
}

void AudioFileFlac::reportShortWrite(const long long written, const f_cnt_t frames)
{
	// Once the FLAC encoder has failed, libsndfile refuses every later write: the file ends here
	if (written != static_cast<long long>(frames) && !m_failed)
	{
		m_failed = true;
		qWarning("AudioFileFlac: the encoder took %lld of %lld frames, the file ends here: %s", written,
			static_cast<long long>(frames), sf_strerror(static_cast<SNDFILE*>(m_sf)));
	}
}

void AudioFileFlac::finishEncoding()
{
	if (m_sf)
	{
		sf_write_sync(static_cast<SNDFILE*>(m_sf));
		sf_close(static_cast<SNDFILE*>(m_sf));
	}
}

} // namespace lmms
