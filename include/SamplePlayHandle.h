
/*
 * SamplePlayHandle.h - play-handle for playing a sample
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

#ifndef LMMS_SAMPLE_PLAY_HANDLE_H
#define LMMS_SAMPLE_PLAY_HANDLE_H

#include "AudioBusHandle.h"
#include "PlayHandle.h"
#include "SampleBufferPlayer.h"

namespace lmms
{


class PatternTrack;
class SampleClip;


class LMMS_EXPORT SamplePlayHandle : public PlayHandle
{
public:
	explicit SamplePlayHandle(std::shared_ptr<const SampleBuffer> buffer);
	explicit SamplePlayHandle(SampleClip* clip);

	inline bool affinityMatters() const override
	{
		return true;
	}


	void play( SampleFrame* buffer ) override;
	bool isFinished() const override;

	bool isFromTrack( const Track * _track ) const override;

	f_cnt_t totalFrames() const;
	inline f_cnt_t framesDone() const
	{
		return( m_frame );
	}

	void setAutoFinish(bool _enable)
	{
		m_autoFinish = _enable;
	}

	void setPatternTrack(PatternTrack* pt)
	{
		m_patternTrack = pt;
	}

private:
	SampleBufferPlayer m_player;
	SampleBufferPlayer::Parameters m_parameters;
	std::unique_ptr<AudioBusHandle> m_audioBusHandle;
	f_cnt_t m_frame = 0;
	Track* m_track = nullptr;
	PatternTrack* m_patternTrack = nullptr;
	bool m_autoFinish = true;
} ;


} // namespace lmms

#endif // LMMS_SAMPLE_PLAY_HANDLE_H
