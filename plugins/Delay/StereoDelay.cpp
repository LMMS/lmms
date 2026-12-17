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


StereoDelay::~StereoDelay() { delete[] m_buffer; }


void StereoDelay::tick( SampleFrame& frame )
{
	m_writeIndex = ( m_writeIndex + 1 ) % ( int )m_maxLength;
	int readIndex = m_writeIndex - static_cast<int>(m_length);
	if (readIndex < 0 ) { readIndex += m_maxLength; }
	float lOut = m_buffer[ readIndex ][ 0 ];
	float rOut = m_buffer[ readIndex ] [1 ];
	m_buffer[ m_writeIndex ][ 0 ] = frame[ 0 ] + ( lOut * m_feedback );
	m_buffer[ m_writeIndex ][ 1 ] = frame[ 1 ] + ( rOut * m_feedback );
	frame[ 0 ] = lOut;
	frame[ 1 ] = rOut;
}


void StereoDelay::setSampleRate(sample_rate_t sampleRate)
{
	delete[] m_buffer;
	m_maxLength = static_cast<sample_rate_t>(sampleRate * m_maxTime);
	m_buffer = new SampleFrame[m_maxLength]{};
}


} // namespace lmms
