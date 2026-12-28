/*
 * SamplePlayHandle.cpp - implementation of class SamplePlayHandle
 *
 * Copyright (c) 2005-2014 Tobias Doerffel <tobydox/at/users.sourceforge.net>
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

#include "SamplePlayHandle.h"

#include "AudioBusHandle.h"
#include "AudioEngine.h"
#include "Engine.h"
#include "PatternTrack.h"
#include "SampleClip.h"
#include "SampleTrack.h"

namespace lmms
{

SamplePlayHandle::SamplePlayHandle(std::shared_ptr<const SampleBuffer> buffer)
	: PlayHandle(Type::SamplePlayHandle)
	, m_player{std::move(buffer), AudioResampler::Mode::Linear}
	, m_parameters{SampleBufferPlayer::Parameters{.startFrame = 0, .endFrame = m_player.buffer()->frames()}}
	, m_audioBusHandle{std::make_unique<AudioBusHandle>("SamplePlayHandle", false)}
{
	setAudioBusHandle(m_audioBusHandle.get());
}

SamplePlayHandle::SamplePlayHandle(SampleClip* clip)
	: PlayHandle(Type::SamplePlayHandle)
	, m_player{clip->shareSampleBuffer(), AudioResampler::Mode::Linear}
	, m_parameters(SampleBufferPlayer::Parameters{
		  .startFrame = clip->startFrame(), .endFrame = clip->endFrame(), .reversed = clip->isReversed()})
	, m_track{clip->getTrack()}
{
	setAudioBusHandle(static_cast<SampleTrack*>(m_track)->audioBusHandle());
}

void SamplePlayHandle::play( SampleFrame* buffer )
{
	const f_cnt_t fpp = Engine::audioEngine()->framesPerPeriod();
	//play( 0, _try_parallelizing );
	if( framesDone() >= totalFrames() )
	{
		zeroSampleFrames(buffer, fpp);
		return;
	}

	SampleFrame* workingBuffer = buffer;
	f_cnt_t frames = fpp;

	// apply offset for the first period
	if( framesDone() == 0 )
	{
		zeroSampleFrames(buffer, offset());
		workingBuffer += offset();
		frames -= offset();
	}

	if( !( m_track && m_track->isMuted() )
				&& !(m_patternTrack && m_patternTrack->isMuted()))
	{
/*		StereoVolumeVector v =
			{ { m_volumeModel->value() / DefaultVolume,
				m_volumeModel->value() / DefaultVolume } };*/
		// SamplePlayHandle always plays the sample at its original pitch;
		// it is used only for previews, SampleTracks and the metronome.
		if (!m_player.play(workingBuffer, frames, m_parameters))
		{
			zeroSampleFrames(workingBuffer, frames);
		}
	}

	m_frame += frames;
}




bool SamplePlayHandle::isFinished() const
{
	return framesDone() >= totalFrames() && m_autoFinish;
}




bool SamplePlayHandle::isFromTrack( const Track * _track ) const
{
	return m_track == _track || m_patternTrack == _track;
}




f_cnt_t SamplePlayHandle::totalFrames() const
{
	return (m_parameters.endFrame - m_parameters.startFrame)
		* (static_cast<float>(Engine::audioEngine()->outputSampleRate()) / m_player.buffer()->sampleRate());
}

} // namespace lmms
