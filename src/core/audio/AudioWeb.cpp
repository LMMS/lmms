/*
 * AudioWeb.cpp - sound output for the browser build: Web Audio, on the browser's audio thread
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

#include "AudioWeb.h"

#ifdef LMMS_BUILD_WASM

#include <algorithm>
#include <emscripten.h>
#include <unistd.h>

#include "AudioEngine.h"

namespace lmms
{

namespace
{

// The AudioWorklet and its wiring, run on the page's main thread when the device is made.
// It reads the ring buffer in the program's (shared) memory: positions are Int32 at ring, ring+4; capacity at
// ring+8; the frames' address at ring+12.
EM_JS(void, lmms_web_audio_start, (void* ring, int sampleRate), {
	const worklet = `
class LmmsOut extends AudioWorkletProcessor {
	constructor(options) {
		super();
		const o = options.processorOptions;
		this.idx = new Int32Array(o.memory, o.ring, 4);
		this.cap = this.idx[2];
		this.frames = new Float32Array(o.memory, this.idx[3], this.cap * 2);
	}
	process(inputs, outputs) {
		const out = outputs[0], l = out[0], r = out[1] || out[0];
		let read = Atomics.load(this.idx, 0);
		const write = Atomics.load(this.idx, 1);
		let ready = (write - read + this.cap) % this.cap;
		for (let i = 0; i < l.length; i++) {
			if (ready > 0) {
				l[i] = this.frames[read * 2];
				r[i] = this.frames[read * 2 + 1];
				read = (read + 1) % this.cap;
				ready--;
			} else {
				l[i] = 0; r[i] = 0;
			}
		}
		Atomics.store(this.idx, 0, read);
		return true;
	}
}
registerProcessor("lmms-out", LmmsOut);`;
	const memory = HEAPU8.buffer;
	(async () => {
		try {
			const ctx = new AudioContext({ sampleRate: sampleRate, latencyHint: "interactive" });
			const url = URL.createObjectURL(new Blob([worklet], { type: "text/javascript" }));
			await ctx.audioWorklet.addModule(url);
			const node = new AudioWorkletNode(ctx, "lmms-out", {
				numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [2],
				processorOptions: { memory: memory, ring: ring },
			});
			node.connect(ctx.destination);
			// Browsers only start sound after the person clicks or presses a key.
			const wake = () => { if (ctx.state !== "running") ctx.resume(); };
			for (const ev of ["pointerdown", "keydown", "touchstart"]) {
				document.addEventListener(ev, wake, { capture: true });
			}
			wake();
			globalThis.lmmsAudioContext = ctx;
		} catch (e) {
			console.error("LMMS: couldn't start Web Audio:", e);
		}
	})();
});

} // namespace


AudioWeb::AudioWeb(bool& successful, AudioEngine* audioEngine) :
	AudioDevice(DEFAULT_CHANNELS, audioEngine)
{
	setSampleRate(audioEngine->outputSampleRate());
	const int period = static_cast<int>(audioEngine->framesPerPeriod());
	m_target = std::max(2048, period * 4);
	m_ring.capacity = m_target * 2 + period;
	m_storage.assign(static_cast<std::size_t>(m_ring.capacity) * 2, 0.0f);
	m_ring.frames = m_storage.data();
	static_assert(sizeof(std::atomic<std::int32_t>) == 4, "the worklet reads the positions as Int32");
	lmms_web_audio_start(&m_ring, static_cast<int>(sampleRate()));
	successful = true;
}

AudioWeb::~AudioWeb()
{
	stopProcessing();
}

void AudioWeb::startProcessingImpl()
{
	start(QThread::HighestPriority);
}

void AudioWeb::stopProcessingImpl()
{
	stopProcessingThread(this);
}

void AudioWeb::run()
{
	const int cap = m_ring.capacity;
	while (AudioDevice::isRunning())
	{
		const int read = m_ring.read.load(std::memory_order_acquire);
		int write = m_ring.write.load(std::memory_order_relaxed);
		const int ready = (write - read + cap) % cap;
		if (ready >= m_target)
		{
			usleep(1000); // the browser has enough; check again shortly
			continue;
		}
		const auto period = audioEngine()->renderNextPeriod();
		for (const auto& frame : period)
		{
			m_ring.frames[write * 2] = frame.left();
			m_ring.frames[write * 2 + 1] = frame.right();
			write = (write + 1) % cap;
		}
		m_ring.write.store(write, std::memory_order_release);
	}
}

} // namespace lmms

#endif // LMMS_BUILD_WASM
