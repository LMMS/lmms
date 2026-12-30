/*
 * stereodelay.cpp - defination of StereoDelay class.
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

#include "StereoDelay.h"

#include "SampleFrame.h"

namespace lmms
{


StereoDelay::StereoDelay(int maxTime, sample_rate_t sampleRate)
	: m_maxTime{static_cast<float>(maxTime)}
{
	setSampleRate(sampleRate);
	m_length = static_cast<float>(m_maxLength); // m_maxLength set by setSampleRate()
}


void StereoDelay::tick(SampleFrame& frame)
{
	++m_writeIndex %= m_maxLength;
	const auto len = static_cast<f_cnt_t>(m_length);
	const auto readIndex = m_writeIndex - len + (len > m_writeIndex ? m_maxLength : 0);
	const auto out = m_buffer[readIndex];
	m_buffer[m_writeIndex] = frame + out * m_feedback;
	frame = out;
}


void StereoDelay::setSampleRate(sample_rate_t sampleRate)
{
	m_maxLength = static_cast<f_cnt_t>(sampleRate * m_maxTime);
	m_buffer = std::make_unique<SampleFrame[]>(m_maxLength);
}


} // namespace lmms
