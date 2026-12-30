/*
 * AudioResampler.h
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

#ifndef LMMS_AUDIO_RESAMPLER_H
#define LMMS_AUDIO_RESAMPLER_H

#include <memory>
#include <vector>

#include "AudioBufferView.h"
#include "AudioEngine.h"
#include "lmms_export.h"

namespace lmms {

/**
 * @class AudioResampler
 * @brief A utility class for resampling interleaved audio buffers using various resampling algorithms.
 *
 * This class provides support for zero-order hold, linear, and several levels of sinc-based resampling.
 */
class LMMS_EXPORT AudioResampler
{
public:
	/**
	 * @enum Mode
	 * @brief Defines the resampling method to use.
	 */
	enum class Mode
	{
		ZOH,		 //!< Zero Order Hold (nearest-neighbor) interpolation.
		Linear,		 //!< Linear interpolation.
		SincFastest, //!< Fastest sinc-based resampling.
		SincMedium,	 //!< Medium quality sinc-based resampling.
		SincBest	 //!< Highest quality sinc-based resampling.
	};

	/**
	 * @struct Result
	 * @brief Result of a resampling operation.
	 */
	struct Result
	{
		f_cnt_t inputFramesUsed;	   //!< The number of input frames used during processing.
		f_cnt_t outputFramesGenerated; //!< The number of output frames generated during processing.
	};

	/**
	 * @class StagingBuffer
	 * @brief A buffer for staging input audio before processing.
	 * This class can be used to hold input audio before resampling.
	 * Useful when resampling audio that is generated incrementally.
	 **/
	class StagingBuffer
	{
	public:
		/**
		 * @brief Creates a staging buffer.
		 * @param channels Number of channels the buffer should have.
		 * @param frames Number of frames the buffer holds. Defaults to @ref DEFAULT_BUFFER_SIZE.
		 */
		StagingBuffer(ch_cnt_t channels, f_cnt_t frames = DEFAULT_BUFFER_SIZE)
			: m_buffer(frames * channels)
			, m_view{m_buffer.data(), channels, 0}
		{
		}

		/**
		 * @brief Mark @a frames frames as being written into the buffer, extending the view.
		 * @param frames The number of frames that were committed.
		 */
		void commit(f_cnt_t frames) { m_view = {m_buffer.data(), m_view.channels(), frames}; }

		/**
		 * @brief Mark @a frames frames as being read from the buffer, shrinking the view.
		 * @param frames The number of frames that were consumed.
		 */
		void consume(f_cnt_t frames) { m_view = m_view.subspan(frames); }

		/**
		 * @brief Checks if the staging buffer has no frames.
		 */
		auto empty() const -> bool { return m_view.empty(); }

		/**
		 * @brief Returns a view spanning the entire buffer.
		 */
		auto buffer() -> InterleavedBufferView<float>
		{ return {m_buffer.data(), m_view.channels(), m_buffer.size() / m_view.channels()}; }

		/**
		 * @brief Returns a view of the frames within the buffer.
		 */
		auto view() -> InterleavedBufferView<const float> { return m_view; }

		/**
		 * @brief Return the number of channels.
		 */
		auto channels() const -> ch_cnt_t { return m_view.channels(); }

	private:
		std::vector<float> m_buffer;
		InterleavedBufferView<float> m_view;
	};

	/**
	 * @brief Constructs a resampler.
	 * @param mode The resampling mode to use.
	 * @param channels Number of audio channels. Defaults to 2 (stereo).
	 */
	AudioResampler(Mode mode, ch_cnt_t channels = 2);

	/**
	 * @brief Resamples a fixed block of input into a fixed block of output.
	 *
	 * @param input The interleaved audio input.
	 * @param output The interleaved audio output.
	 *
	 * @pre input.channels() == channels()
	 * @pre output.channels() == channels()
	 *
	 * @note This function is stateless and directly resamples as much @a input as possible into @a output. Not all the
	 * input given may be used, so callers are responsible for ensuring proper management of it.
	 *
	 * @returns the result of the resampling process. See @ref Result for more details.
	 */
	[[nodiscard]] auto process(InterleavedBufferView<const float> input, InterleavedBufferView<float> output) -> Result;

	/**
	 * @brief Resamples a periodic signal into @a output.
	 *
	 * This function resamples @a input into @a output, but treats @a input as being a periodic signal. If more input is
	 * required during resampling, @a input is reused by wrapping around the buffer.
	 *
	 * @param input The input signal.
	 * @param output The fixed output buffer.
	 */
	void processWave(InterleavedBufferView<const float> input, InterleavedBufferView<float> output);

	/**
	 * @brief Process the audio stream generated from a callback incrementally.
	 *
	 * @param input The callback to refill the staging buffer with. The callback must write data into the view
	 * given and return the number of frames it wrote.
	 *
	 * @param stagingBuffer The staging buffer. It will store input generated from @a input which is to be resampled in
	 * a loop.
	 *
	 * @param output The output to write into. Processing stops when all output has been written, an error occurred, or
	 * no more input is available.
	 *
	 * @see StagingBuffer
	 */
	template <typename InputCallback>
		requires(std::is_invocable_r_v<f_cnt_t, InputCallback, InterleavedBufferView<float>>)
	auto processStream(InputCallback input, StagingBuffer& stagingBuffer, InterleavedBufferView<float> output)
		-> f_cnt_t
	{
		assert(output.channels() == m_channels && "invalid channel count");
		assert(stagingBuffer.channels() == m_channels && "invalid channel count");

		auto outputFramesGenerated = f_cnt_t{0};
		while (outputFramesGenerated < output.frames())
		{
			if (stagingBuffer.empty())
			{
				const auto framesRendered = input(stagingBuffer.buffer());
				if (framesRendered > 0) { stagingBuffer.commit(framesRendered); }
			}

			const auto result = process(stagingBuffer.view(), output.subspan(outputFramesGenerated));
			if (stagingBuffer.empty() && result.inputFramesUsed == 0 && result.outputFramesGenerated == 0) { break; }

			stagingBuffer.consume(result.inputFramesUsed);
			outputFramesGenerated += result.outputFramesGenerated;
		}

		return outputFramesGenerated;
	}

	/**
	 * @brief Resets the internal resampler state.
	 * Useful when working with unreleated pieces of audio.
	 */
	void reset();

	/**
	 * @brief Sets the resampling ratio to `ratio`.
	 * @param ratio Output sample rate divided by input sample rate.
	 */
	void setRatio(double ratio) { m_ratio = ratio; }

	/**
	 * @brief Sets the resampling ratio to `output / input`.
	 * @param input Input sample rate.
	 * @param output Output sample rate.
	 */
	void setRatio(sample_rate_t input, sample_rate_t output) { m_ratio = static_cast<double>(output) / input; }

	//! @returns the resampling ratio.
	auto ratio() const -> double { return m_ratio; }

	//! @returns the number of channels expected by the resampler.
	auto channels() const -> ch_cnt_t { return m_channels; }

	//! @returns the interpolation mode used by this resampler.
	auto mode() const -> Mode { return m_mode; }

private:
	struct LMMS_EXPORT StateDeleter { void operator()(void* state); };
	std::unique_ptr<void, StateDeleter> m_state;
	Mode m_mode;
	ch_cnt_t m_channels = 0;
	double m_ratio = 1.0;
	int m_error = 0;
};

} // namespace lmms

#endif // LMMS_AUDIO_RESAMPLER_H
