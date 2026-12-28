/*
 * SampleBufferPlayer.h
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

#ifndef LMMS_SAMPLE_BUFFER_PLAYER_H
#define LMMS_SAMPLE_BUFFER_PLAYER_H

#include "AudioResampler.h"
#include "SampleBuffer.h"
#include "lmms_export.h"

namespace lmms {

/**
 * @brief A playback voice for a @ref SampleBuffer.
 *
 * SampleVoice provides playback functionality for a @ref SampleBuffer.
 * Each instance maintains its own playback state and can render audio
 * into a destination buffer using the specified playback parameters.
 *
 * Multiple voices can share the same @ref SampleBuffer while maintaining
 * independent playback state.
 */
class LMMS_EXPORT SampleBufferPlayer
{
public:
	//! @brief Specifies the different loop configurations the buffer can play.
	enum class LoopMode
	{
		Off,	 //!< Disable looping.
		On,		 //!< Enable looping.
		PingPong //!< Loop back and forth.
	};

	//! @brief Specifies the playback configuration for the voice.
	struct Parameters
	{
		//!< Where in the buffer the voice should start playing (inclusive).
		f_cnt_t startFrame = 0;

		//!< Where in the buffer the voice should stop playing (exclusive).
		f_cnt_t endFrame = 0;

		//!< If looping is enabled, this specifies where the playback should begin after reaching @a loopEndFrame (inclusive).
		//!< This is ignored when looping is disabled.
		f_cnt_t loopStartFrame = 0;

		//!< If looping is enabled, this specifies when the playback should loop back to @a loopStartFrame (exclusive).
		//!< This is ignored when looping is disabled.
		f_cnt_t loopEndFrame = 0;

		//!< The specified loop mode. @see LoopMode
		LoopMode loopMode = LoopMode::Off;

		//! How much amplification to apply to the buffer.
		float amplification = 1.0f;

		//!< The resampling ratio the buffer should be played at.
		//!< Ratios greater than 1 are slower, and ratios smaller than 1 are faster.
		double ratio = 1.0;

		//!< If the buffer should be played in reverse.
		bool reversed = false;
	};

	//! @brief Creates a voice from the given @a buffer.
	SampleBufferPlayer(
		std::shared_ptr<const SampleBuffer> buffer, AudioResampler::Mode interpolationMode, f_cnt_t frameIndex = 0);

	/**
	 * @brief Renders audio from the buffer into the destination.
	 *
	 * Plays the buffer according to the specified playback parameters,
	 * writing up to @a frames frames into @a dst. If the voice stops mid buffer, the rest of the buffer is filled with
	 * silence.
	 *
	 * @param dst The destination buffer.
	 * @param frames The number of frames to render.
	 * @param parameters The playback configuration.
	 *
	 * @returns True if audio was played into @a dst, false otherwise.
	 */
	bool play(SampleFrame* dst, f_cnt_t frames, const Parameters& parameters);

	//! @brief Gets the buffer associated with this player.
	const SampleBuffer* buffer() const { return m_buffer.get(); }

	//! @brief Creates another shared reference to the buffer.
	std::shared_ptr<const SampleBuffer> shareSampleBuffer() { return m_buffer; }

	//! @brief Gets the frame index.
	f_cnt_t frameIndex() const { return m_frameIndex; }

	//! @brief Checks if the voice is playing backwards or not.
	bool backwards() const { return m_backwards; }

	//! @brief Sets the frame index to play at within the buffer.
	void setFrameIndex(f_cnt_t index) { m_frameIndex = index; }

	//! @brief Configure the voice to play backwards or forwards.
	void setBackwards(bool backwards) { m_backwards = backwards; }

private:
	f_cnt_t render(SampleFrame* dst, f_cnt_t frames, const Parameters& parameters);
	std::shared_ptr<const SampleBuffer> m_buffer;
	std::vector<SampleFrame> m_stagingBuffer;
	std::span<const SampleFrame> m_stagingBufferView;
	AudioResampler m_resampler;
	f_cnt_t m_frameIndex = 0;
	bool m_backwards = false;
};

} // namespace lmms

#endif // LMMS_SAMPLE_BUFFER_PLAYER_H
