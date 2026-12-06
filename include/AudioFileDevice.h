/*
 * AudioFileDevice.h - base-class for audio-device-classes which write
 *                     their output into a file
 *
 * Copyright (c) 2004-2014 Tobias Doerffel <tobydox/at/users.sourceforge.net>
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

#ifndef LMMS_AUDIO_FILE_DEVICE_H
#define LMMS_AUDIO_FILE_DEVICE_H

#include <random>
#include <span>

#include <QFile>

#include "AudioDevice.h"
#include "OutputSettings.h"

namespace lmms
{

class AudioFileDevice : public AudioDevice
{
public:
	AudioFileDevice(OutputSettings const & outputSettings,
			const ch_cnt_t _channels, const QString & _file,
			AudioEngine* audioEngine );
	~AudioFileDevice() override;

	QString outputFile() const
	{
		return m_outputFile.fileName();
	}

	OutputSettings const & getOutputSettings() const { return m_outputSettings; }

	//! Write `size` sample frames from `buf` into the output file.
	virtual void writeBuffer(const SampleFrame* buf, const f_cnt_t frames) = 0;

protected:
	int writeData( const void* data, int len );

	inline bool outputFileOpened() const
	{
		return m_outputFile.isOpen();
	}

	inline int outputFileHandle() const
	{
		return m_outputFile.handle();
	}

	//! @brief Converts to 16-bit integers as @ref AudioDevice::toInt16leInterleaved does - with triangular (TPDF)
	//! dither of +-1 step before the rounding when the output settings ask for it.
	void toInt16leInterleavedForFile(std::span<const SampleFrame> src, std::span<int_sample_t> dst);

	//! @brief One draw of triangular (TPDF) dither in 16-bit steps, in [-1, 1).
	//!
	//! Built from the raw output of std::mt19937 (which the standard fixes bit for bit), not from
	//! std::uniform_real_distribution (which every standard library implements its own way): the same project
	//! renders to the same file on every platform.
	float ditherTpdf();

private:
	void startProcessingImpl() override {}
	void stopProcessingImpl() override {}

	QFile m_outputFile;
	OutputSettings m_outputSettings;
	std::mt19937 m_ditherNoise{std::mt19937::default_seed}; //!< a fixed seed, so exports are reproducible
} ;

using AudioFileDeviceInstantiaton
	= AudioFileDevice* (*)(const QString&, const OutputSettings&, const ch_cnt_t, AudioEngine*, bool&);

} // namespace lmms

#endif // LMMS_AUDIO_FILE_DEVICE_H
