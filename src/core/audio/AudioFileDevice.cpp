/*
 * AudioFileDevice.cpp - base-class for audio-device-classes which write
 *                       their output into a file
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

#include <cassert>

#include <QMessageBox>

#include "AudioFileDevice.h"
#include "AudioEngine.h"
#include "ExportProjectDialog.h"
#include "GuiApplication.h"
#include "endian_handling.h"
#include "lmms_constants.h"

namespace lmms
{

AudioFileDevice::AudioFileDevice( OutputSettings const & outputSettings,
					const ch_cnt_t _channels,
					const QString & _file,
					AudioEngine*  _audioEngine ) :
	AudioDevice( _channels, _audioEngine ),
	m_outputFile( _file ),
	m_outputSettings(outputSettings)
{
	using gui::ExportProjectDialog;

	setSampleRate( outputSettings.getSampleRate() );

	if( m_outputFile.open( QFile::WriteOnly | QFile::Truncate ) == false )
	{
		QString title, message;
		title = ExportProjectDialog::tr( "Could not open file" );
		message = ExportProjectDialog::tr( "Could not open file %1 "
						"for writing.\nPlease make "
						"sure you have write "
						"permission to the file and "
						"the directory containing the "
						"file and try again!"
								).arg( _file );

		if (gui::getGUI() != nullptr)
		{
			QMessageBox::critical( nullptr, title, message,
						QMessageBox::Ok,
						QMessageBox::NoButton );
		}
		else
		{
			fprintf( stderr, "%s\n", message.toUtf8().constData() );
			exit( EXIT_FAILURE );
		}
	}
}




AudioFileDevice::~AudioFileDevice()
{
	m_outputFile.close();
}




void AudioFileDevice::toInt16leInterleavedForFile(std::span<const SampleFrame> src, std::span<int_sample_t> dst)
{
	if (!m_outputSettings.dither())
	{
		toInt16leInterleaved(src, dst);
		return;
	}

	const auto dithered = [this](sample_t sample) {
		return byteswapIfBE(roundToInt16(AudioEngine::clip(sample) * OUTPUT_SAMPLE_MULTIPLIER + ditherTpdf()));
	};
	assert(channels() <= 2);
	if (channels() == 2)
	{
		assert(dst.size() == src.size() * 2);
		for (std::size_t f = 0; f < src.size(); ++f)
		{
			dst[DEFAULT_CHANNELS * f + 0] = dithered(src[f].left());
			dst[DEFAULT_CHANNELS * f + 1] = dithered(src[f].right());
		}
	}
	else if (channels() == 1)
	{
		assert(dst.size() == src.size());
		for (std::size_t f = 0; f < src.size(); ++f)
		{
			dst[f] = dithered(src[f].average());
		}
	}
}




float AudioFileDevice::ditherTpdf()
{
	// Two uniform draws in [-0.5, 0.5) from the top 24 bits of a 32-bit draw - exact in a float
	const auto uniform = [this] { return static_cast<float>(m_ditherNoise() >> 8) * (1.0f / 16777216.0f) - 0.5f; };
	const float first = uniform();
	return first + uniform();
}




int AudioFileDevice::writeData( const void* data, int len )
{
	if( m_outputFile.isOpen() )
	{
		return m_outputFile.write( (const char *) data, len );
	}

	return -1;
}

} // namespace lmms
