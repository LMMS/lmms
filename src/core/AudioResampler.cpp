/*
 * AudioResampler.cpp
 *
 * Copyright (c) 2025 saker <sakertooth@gmail.com>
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

#include "AudioResampler.h"

#include <samplerate.h>
#include <stdexcept>

#ifdef LMMS_DEBUG
#include <iostream>
#endif

namespace lmms {

namespace {

constexpr auto converterType(AudioResampler::Mode mode) -> int
{
	switch (mode)
	{
	case AudioResampler::Mode::ZOH:
		return SRC_ZERO_ORDER_HOLD;
	case AudioResampler::Mode::Linear:
		return SRC_LINEAR;
	case AudioResampler::Mode::SincFastest:
		return SRC_SINC_FASTEST;
	case AudioResampler::Mode::SincMedium:
		return SRC_SINC_MEDIUM_QUALITY;
	case AudioResampler::Mode::SincBest:
		return SRC_SINC_BEST_QUALITY;
	default:
		throw std::invalid_argument{"Invalid interpolation mode"};
	}
}
} // namespace

AudioResampler::AudioResampler(Mode mode, ch_cnt_t channels)
	: m_state{src_new(converterType(mode), channels, &m_error)}
	, m_mode{mode}
	, m_channels{channels}
{
	if (channels <= 0) { throw std::logic_error{"Invalid channel count"}; }
	if (!m_state) { throw std::runtime_error{src_strerror(m_error)}; }
}

auto AudioResampler::process(InterleavedBufferView<const float> input, InterleavedBufferView<float> output) -> Result
{
	assert(input.channels() == m_channels && "invalid channel count");
	assert(output.channels() == m_channels && "invalid channel count");

	auto data = SRC_DATA{.data_in = input.data(),
		.data_out = output.data(),
		.input_frames = static_cast<long>(input.frames()),
		.output_frames = static_cast<long>(output.frames()),
		.end_of_input = 0,
		.src_ratio = m_ratio};

	if ((m_error = src_process(static_cast<SRC_STATE*>(m_state.get()), &data)))
	{
#ifdef LMMS_DEBUG
		std::cerr << "[AudioResampler::process]: " << src_strerror(m_error) << '\n';
#endif
		return {0, 0};
	}

	return {static_cast<f_cnt_t>(data.input_frames_used), static_cast<f_cnt_t>(data.output_frames_gen)};
}

void AudioResampler::processWave(InterleavedBufferView<const float> input, InterleavedBufferView<float> output)
{
	if (input.empty() || output.empty()) { return; }

	auto srcIndex = f_cnt_t{0};
	auto outIndex = f_cnt_t{0};

	while (outIndex < output.frames())
	{
		const auto result = process(input.subspan(srcIndex), output.subspan(outIndex));
		if (m_error) { return; }

		srcIndex = (srcIndex + result.inputFramesUsed) % input.frames();
		outIndex += result.outputFramesGenerated;
	}
}

void AudioResampler::reset()
{
	if ((m_error = src_reset(static_cast<SRC_STATE*>(m_state.get()))))
	{
#ifdef LMMS_DEBUG
		std::cerr << "[AudioResampler::reset]: " << src_strerror(m_error) << '\n';
#endif
	}
}

void AudioResampler::StateDeleter::operator()(void* state)
{
	src_delete(static_cast<SRC_STATE*>(state));
}

} // namespace lmms
