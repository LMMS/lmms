/*
 * Metronome.cpp
 *
 * Copyright (c) 2024 saker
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

#include "Metronome.h"

#include "AudioEngine.h"
#include "Engine.h"
#include "PathUtil.h"
#include "SamplePlayHandle.h"

namespace lmms {

Metronome::Metronome()
{
	static auto s_initFlag = std::once_flag{};
	std::call_once(s_initFlag, [&] {
		// We have to lazily initialize the buffers because QString cannot be used before the QApplication is created
		// The metronome sounds should always load successfully, otherwise somthing is wrong with the installation
		// We opt to throw an exception instead of handling the error in this case

		const auto strongBeatPath = PathUtil::stringToPath(PathUtil::toAbsolute(QString{"misc/metronome02.ogg"}));
		s_strong = std::make_shared<SampleBuffer>(SampleBuffer::fromFile(strongBeatPath).value());

		const auto weakBeatPath = PathUtil::stringToPath(PathUtil::toAbsolute(QString{"misc/metronome01.ogg"}));
		s_weak = std::make_shared<SampleBuffer>(SampleBuffer::fromFile(weakBeatPath).value());
	});
}

void Metronome::processTick(int currentTick, int ticksPerBar, int beatsPerBar, tick_t bufferOffset)
{
	const auto ticksPerBeat = ticksPerBar / beatsPerBar;
	if (currentTick % ticksPerBeat != 0 || !m_active) { return; }

	const auto handle = currentTick % ticksPerBar == 0 ? new SamplePlayHandle{s_strong}
													   : new SamplePlayHandle{s_weak};
	handle->setOffset(bufferOffset);
	Engine::audioEngine()->addPlayHandle(handle);
}

void Metronome::processBeat(int currentBeat, int numBeats)
{
	const auto handle = currentBeat % numBeats == 0 ? new SamplePlayHandle{s_strong}
													: new SamplePlayHandle{s_weak};
	Engine::audioEngine()->addPlayHandle(handle);
}

} // namespace lmms
