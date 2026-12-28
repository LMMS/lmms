/*
 * SampleBufferPlayer.cpp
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

#include "SampleBufferPlayer.h"
#include "AudioEngine.h"
#include "Engine.h"

namespace lmms {

SampleBufferPlayer::SampleBufferPlayer(std::shared_ptr<const SampleBuffer> buffer, AudioResampler::Mode interpolationMode, f_cnt_t frameIndex)
	: m_buffer{std::move(buffer)}
	, m_stagingBuffer(DEFAULT_BUFFER_SIZE)
	, m_resampler(interpolationMode, DEFAULT_CHANNELS)
	, m_frameIndex(frameIndex)
{
}

bool SampleBufferPlayer::play(SampleFrame* dst, f_cnt_t frames, const Parameters& parameters)
{
	if (!m_buffer || m_buffer->empty()) { return false; }

	const auto sampleRateRatio = static_cast<double>(Engine::audioEngine()->outputSampleRate()) / m_buffer->sampleRate();
	m_resampler.setRatio(parameters.ratio * sampleRateRatio);

	auto framesRendered = f_cnt_t{0};
	while (frames > 0)
	{
		const auto inView = InterleavedBufferView{m_stagingBufferView.data(), m_stagingBufferView.size()};
		const auto outView = InterleavedBufferView{dst, frames};
		const auto resamplerResult = m_resampler.process(inView, outView);

		if (resamplerResult.inputFramesUsed == 0 && resamplerResult.outputFramesGenerated == 0)
		{
			const auto framesRendered = render(m_stagingBuffer.data(), m_stagingBuffer.size(), parameters);

			// If both the resampler and the render function gave nothing, we are done with playback
			if (framesRendered == 0)
			{
				std::fill_n(dst, frames, SampleFrame{});
				break;
			}

			m_stagingBufferView = {m_stagingBuffer.data(), framesRendered};
			continue;
		}

		m_stagingBufferView = m_stagingBufferView.subspan(resamplerResult.inputFramesUsed);
		dst += resamplerResult.outputFramesGenerated;
		frames -= resamplerResult.outputFramesGenerated;
		framesRendered += resamplerResult.outputFramesGenerated;
	}

	return framesRendered > 0;
}

f_cnt_t SampleBufferPlayer::render(SampleFrame* dst, f_cnt_t frames, const Parameters& parameters)
{
	if (parameters.startFrame >= parameters.endFrame) { return 0; }

	m_frameIndex = std::max(parameters.startFrame, m_frameIndex);

	// Assume that the loop markers are in [startFrame, endFrame]
	if (parameters.loopMode != LoopMode::Off)
	{
		assert(parameters.loopStartFrame >= parameters.startFrame && parameters.loopEndFrame <= parameters.endFrame);
		assert(parameters.loopStartFrame >= parameters.startFrame && parameters.loopEndFrame <= parameters.endFrame);
	}

	// If no frames are between [loopStartFrame, loopEndFrame), then looping is disabled
	const auto loopMode = parameters.loopStartFrame >= parameters.loopEndFrame ? LoopMode::Off : parameters.loopMode;

	for (auto i = f_cnt_t{0}; i < frames; ++i)
	{
		switch (loopMode)
		{
		case LoopMode::Off:
			if (m_backwards) { m_backwards = false; }
			if (m_frameIndex >= parameters.endFrame) { return i; }
			break;
		case LoopMode::On:
			if (m_frameIndex >= parameters.loopEndFrame) { m_frameIndex = parameters.loopStartFrame; }
			break;
		case LoopMode::PingPong:
			if (m_frameIndex >= parameters.loopEndFrame)
			{
				m_frameIndex = parameters.loopEndFrame - 1;
				m_backwards = true;
			}
			else if (m_frameIndex <= parameters.loopStartFrame && m_backwards)
			{
				m_frameIndex = parameters.loopStartFrame;
				m_backwards = false;
			}
			break;
		}

		const auto frame = m_buffer->frame(parameters.reversed ? m_buffer->frames() - 1 - m_frameIndex : m_frameIndex);

		// TODO: This channel conversion is a bit improper (does not take into account the particular channel layout)
		// and should be improved later
		if (m_buffer->channels() == 1)
		{
			dst[i][0] = frame[0] * parameters.amplification;
			dst[i][1] = frame[0] * parameters.amplification;
		}
		else if (m_buffer->channels() >= 2)
		{
			dst[i][0] = frame[0] * parameters.amplification;
			dst[i][1] = frame[1] * parameters.amplification;
		}

		m_backwards ? --m_frameIndex : ++m_frameIndex;
	}

	return frames;
}

} // namespace lmms
