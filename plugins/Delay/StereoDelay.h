/*
 * stereodelay.h - declaration of StereoDelay class.
 *
 * Copyright (c) 2014 David French <dave/dot/french3/at/googlemail/dot/com>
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

#ifndef STEREODELAY_H
#define STEREODELAY_H

#include <memory>

#include "LmmsTypes.h"

namespace lmms
{

class SampleFrame;

class StereoDelay
{
public:
	StereoDelay(int maxLength, sample_rate_t sampleRate);
	inline void setLength( float length )
	{
		if( length <= m_maxLength && length >= 0 )
		{
			m_length = length;
		}
	}

	inline void setFeedback( float feedback )
	{
		m_feedback = feedback;
	}

	void tick( SampleFrame& frame );
	void setSampleRate(sample_rate_t sampleRate);

private:
	// FIXME(rubiefawn): This should be a std::vector<SampleFrame>,
	// which would obviate m_maxLength (use m_buffer.size() instead).
	// Not possible as of 2026-12-30 due to evil linker errors
	std::unique_ptr<SampleFrame[]> m_buffer;
	f_cnt_t m_maxLength;
	f_cnt_t m_writeIndex = 0;
	float m_length;
	float m_feedback = 0.f;
	float m_maxTime;
};


} // namespace lmms

#endif // STEREODELAY_H
