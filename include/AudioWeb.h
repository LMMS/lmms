/*
 * AudioWeb.h - sound output for the browser build: Web Audio, on the browser's audio thread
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

#ifndef LMMS_AUDIO_WEB_H
#define LMMS_AUDIO_WEB_H

#include "lmmsconfig.h"

#ifdef LMMS_BUILD_WASM

#include <QThread>
#include <atomic>
#include <cstdint>
#include <vector>

#include "AudioDevice.h"
#include "AudioDeviceSetupWidget.h"

namespace lmms
{

/**
 * Sound for the browser. A thread of ours renders LMMS's audio into a ring buffer in the program's memory; an
 * AudioWorklet on the browser's audio thread reads it straight from that memory and plays it. Nothing waits on
 * the page's main thread, which LMMS's engine may itself be waiting on (SDL's browser output calls back on the
 * main thread, which can deadlock). Browsers only start sound after a click or a key press.
 */
class AudioWeb : public QThread, public AudioDevice
{
	Q_OBJECT
public:
	AudioWeb(bool& successful, AudioEngine* audioEngine);
	~AudioWeb() override;

	inline static QString name()
	{
		return QT_TRANSLATE_NOOP("AudioDeviceSetupWidget", "Browser (Web Audio)");
	}

	class setupWidget : public gui::AudioDeviceSetupWidget
	{
	public:
		setupWidget(QWidget* parent) : gui::AudioDeviceSetupWidget(AudioWeb::name(), parent) {}
		void saveSettings() override {}
		void show() override
		{
			parentWidget()->hide();
			QWidget::show();
		}
	};

	//! Shared with the AudioWorklet: read and write positions in frames, then the frames (interleaved stereo).
	struct Ring
	{
		std::atomic<std::int32_t> read{0};
		std::atomic<std::int32_t> write{0};
		std::int32_t capacity = 0; // in frames
		float* frames = nullptr;
	};

private:
	void startProcessingImpl() override;
	void stopProcessingImpl() override;
	void run() override;

	std::vector<float> m_storage;
	Ring m_ring;
	int m_target = 0; // frames kept ready for the browser: enough to ride out a busy moment, little enough to keep latency low
};

} // namespace lmms

#endif // LMMS_BUILD_WASM

#endif // LMMS_AUDIO_WEB_H
