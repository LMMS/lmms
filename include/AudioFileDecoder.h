/*
 * AudioFileDecoder.h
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

#ifndef LMMS_AUDIO_FILE_DECODER_H
#define LMMS_AUDIO_FILE_DECODER_H

#include <filesystem>
#include <optional>

#include "AudioBufferView.h"

namespace lmms {

/**
 * @brief A class that can be used to decode audio files.
 *
 * AudioFileDecoder is a class that can decode audio files from various formats. The decoder supports many common
 * formats, as well as some more uncommon ones like DrumSynth (.DS) files.
 *
 */
class AudioFileDecoder
{
public:
	/**
	 * @brief Specifies the different choices for the offset when seeking.
	 *
	 */
	enum class Whence
	{
		Set, //!< The offset is set to the start of the audio data in the file
		Cur, //!< The offset is set to the current location in the audio file
		End	 //!< The offset is set to the end of the audio data in the file
	};

	/**
	 * @brief Structure containing the name and extension for a given audio format.
	 *
	 */
	struct Format
	{
		const char* name;	   //!< The audio format's name (e.g., WAV, OGG, FLAC)
		const char* extension; //!< The extension associated with the audio format (e.g. wav, ogg, flac)
	};

	AudioFileDecoder() = delete;

	/**
	 * @brief Returns the officially supported formats that can be decoded. The decoder may support additional formats
	 * that are not listed here.
	 */
	static auto supportedFormats() -> std::span<const Format>;

	/**
	 * @brief Creates a decoder assigned to the audio file at @a path.
	 *
	 * @param path The path to the audio file.
	 * @return Returns the decoder on success, or std::nullopt on failure to create the decoder (because of an
	 * unsupported format, corrupted file, etc)
	 */
	static auto open(const std::filesystem::path& path) -> std::optional<AudioFileDecoder>;

	/**
	 * @brief Reads interleaved data from the audio file and writes it into @a dst. @a dst is expected to have the same
	 * number of channels as that of the audio file.
	 *
	 * @param dst Where the audio file data is read into.
	 * @return The number of audio frames read. May be less than the number of frames in @a src if EOF is reached.
	 */
	auto read(InterleavedBufferView<float> dst) -> f_cnt_t;

	/**
	 * @brief Writes interleaved audio data from @a src into the audio file. @a src is expected to have the same number
	 * of channels as that of the audio file.
	 *
	 * @param src The interleaved source buffer containing the data to write.
	 * @return The number of audio frames written. May be less than the number of frames in @a src if EOF is reached.
	 */
	auto write(InterleavedBufferView<const float> src) -> f_cnt_t;

	/**
	 * @brief Moves within the audio file by @a frames audio frames, with an offset based on the @a whence
	 * parameter. If the request to seek is outside the bounds of the audio file, this function does nothing.
	 *
	 * @param frames The number of audio frames to move forward by.
	 * @param whence Specifies the offset applied to @a frames when moving within the audio file.
	 * @returns The current position within the audio file after the seeking operation.
	 *
	 * @see Whence
	 */
	auto seek(f_cnt_t frames, Whence whence) -> f_cnt_t;

	//! @brief Returns the number of channels in the audio file.
	auto channels() const -> ch_cnt_t;

	//! @brief Returns the audio file's sample rate.
	auto sampleRate() const -> sample_rate_t;

	//! @brief Returns the total number of frames within the audio file.
	auto frames() const -> f_cnt_t;

private:
	AudioFileDecoder(void* backend);

	struct BackendDeleter { void operator()(void* ptr); };
	using BackendPtr = std::unique_ptr<void, BackendDeleter>;
    BackendPtr m_backend;
};
} // namespace lmms

#endif // LMMS_AUDIO_FILE_DECODER_H
