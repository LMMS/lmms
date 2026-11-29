/*
 * SfzRegionPlayState.cpp - Handles generating audio for a single voice based on the configuration of its parent SfzRegion
 *
 * Copyright (c) 2026 Keratin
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

#include "SfzRegionPlayState.h"

#include "SfzRegion.h"

#include "AudioEngine.h"
#include "Engine.h"
#include "interpolation.h"
#include "lmms_math.h"
#include "MicroTimer.h"

#include <QDebug>

namespace lmms
{

SfzRegionPlayState::SfzRegionPlayState(SfzRegion* region, const SfzTrigger& trigger, const SfzGlobalState* globalState)
	: m_active(true)
	, m_lmmsSampleRate(Engine::audioEngine()->outputSampleRate())
	, m_filter(m_lmmsSampleRate)
	, m_trigger(trigger)
	, m_region(region)
	, m_globalState(globalState)
	, m_sampleObject(region->sample())
{
	// Make sure the parent region's modulations are up to date
	m_region->recalculateTotalCCModulation(*m_globalState);
	// Calculate the base pitch and amplitude so that we don't need to every buffer
	precomputeBaseValues();
	// Delay the start of the playback by the trigger offset
	m_frameCount -= trigger.frameOffset();
	// And by the delay opcode in seconds
	m_frameCount -= region->m_delay * m_lmmsSampleRate;
	// And any random delay amount
	m_frameCount -= fastRand(1.0f) * region->m_delay_random * m_lmmsSampleRate;

	// Set initial sample start frame offset
	m_sampleFrame += m_region->m_offset;

	// Setup the filter
	switch (m_region->m_fil_type)
	{
	// This is not correct! I'm using the default filters from BasicFilters, but I don't believe they necessarily match the 1 pole vs 2 pole specifications for sfz.
	// For example, the default lowpass is a biquad, which I believe has 2 poles. For now I'm using it for both lowpass types, but it should probably be changed in the future.
	case FilterType::Lowpass1Pole:
		m_filter.setFilterType(BasicFilters<2>::FilterType::LowPass);
		break;
	case FilterType::Lowpass2Pole:
		m_filter.setFilterType(BasicFilters<2>::FilterType::LowPass);
		break;
	case FilterType::Highpass1Pole:
		m_filter.setFilterType(BasicFilters<2>::FilterType::HiPass);
		break;
	case FilterType::Highpass2Pole:
		m_filter.setFilterType(BasicFilters<2>::FilterType::HiPass);
		break;
	case FilterType::Bandpass2Pole:
		m_filter.setFilterType(BasicFilters<2>::FilterType::BandPass_CSG); // I am not well versed in the difference between BandPass_CSG and BandPass_CZPG. It seems to be something about how it uses Q/resonance? I'm not sure.
		break;
	case FilterType::Bandstop2Pole:
		m_filter.setFilterType(BasicFilters<2>::FilterType::Notch);
		break;
	}
}



void SfzRegionPlayState::precomputeBaseValues()
{
	// Helper variable
	const float normalizedVelocity = m_trigger.velocity() / 127.0f;

	// Compute the base pitch
	// The pitch env/lfo will be applied on top of this, as those are calcualted per frame

	// Calculate pitch difference relative to original sample
	const float semitoneDifference = m_trigger.key() - m_region->m_pitch_keycenter;
	// The base pitch depends on 1. the key offset, 2. the fine `tune` adjustment, 3. the velocity, if pitch_veltrack is nonzero
	// These are all in cents, so divide by 100 to get semitones
	const float pitch = semitoneDifference * m_region->m_pitch_keytrack / 100.0f
		+ m_region->m_tune / 100.0f
		+ normalizedVelocity * m_region->m_pitch_veltrack / 100.0f;
	m_baseFreqRatio = std::exp2(pitch / 12.0f);

	// Sample rate of sample
	const float sampleSampleRate = m_sampleObject != nullptr
		? m_sampleObject->sampleRate()
		: m_lmmsSampleRate; // If we are using a basic wave instead of a sample, set it to LMMS's sample rate
	// Play the sample faster/slower to match the correct sample rate
	m_baseFreqRatio *= sampleSampleRate / m_lmmsSampleRate;


	// Compute the base amplitude

	// Amplitude opcode
	const float amplitude = m_region->m_amplitude / 100.0f; // Amplitude is stored as a percent

	// Amplitude due to velocity
	// If amp_keytrack is 100, then 0 velocity = 0 amp, and 127 velocity = 1.0f amp (as expected)
	// If amp_keytrack is -100, it's the reverse. If amp_keytrack is 0, the volume is not affected by the velocity.
	// Essentially this means lerping between y = x, y = 1, and y = 1 - x, if you think of y being the amp and x being vel/127
	const float ampVelocity = m_region->m_amp_veltrack > 0
		? (normalizedVelocity) * (m_region->m_amp_veltrack / 100) + 1.0f * (1.0f - m_region->m_amp_veltrack / 100)
		: (1.0f - normalizedVelocity) * (m_region->m_amp_veltrack / -100) + 1.0f * (1.0f - m_region->m_amp_veltrack / -100);

	// Amplitude due to volume/gain
	const float ampVolume = dbfsToAmp(m_region->m_volume);

	// Panning
	const float pan = m_region->m_pan / 100;
	const float rightPanAmp = std::min(1.0f, 1.0f + pan);
	const float leftPanAmp = std::min(1.0f, 1.0f - pan);

	m_baseAmplitudeLeft = amplitude * ampVelocity * ampVolume * leftPanAmp;
	m_baseAmplitudeRight = amplitude * ampVelocity * ampVolume * rightPanAmp;
}


// Helper function for envelope shapes
float SfzRegionPlayState::envelopeGenerator(const f_cnt_t delay, const f_cnt_t attack, const f_cnt_t hold, const f_cnt_t decay, const float sustain, const f_cnt_t release) const
{
	// If the note hasn't started yet, don't do anything
	if (m_frameCount < 0) { return 0.0f; }
	// There is the possibility that the note may have released during attack, decay, etc, so we may need to multiply the release and the normal env values together to get a smooth output
	float normalValue = 1.0f;
	float releaseValue = 1.0f;
	// Calculate the normal envelope value
	if (static_cast<f_cnt_t>(m_frameCount) < delay)
	{
		normalValue = 0.f;
	}
	else if (static_cast<f_cnt_t>(m_frameCount) < delay + attack)
	{
		normalValue = static_cast<float>(m_frameCount - delay) / attack;
	}
	else if (static_cast<f_cnt_t>(m_frameCount) < delay + attack + hold)
	{
		normalValue = 1.0f;
	}
	else if (static_cast<f_cnt_t>(m_frameCount) < delay + attack + hold + decay)
	{
		// Follow an exponential curve from 0 to -90 dB, but stop at the sustain value
		normalValue = std::max(sustain, dbfsToAmp(-90 * static_cast<float>(m_frameCount - (delay + attack + hold)) / decay));
	}
	else
	{
		normalValue = sustain;
	}
	// If the note has already been released, find the release amplitude
	if (m_released && m_frameCount > m_releaseFrame)
	{
		// According to https://sfzformat.com/tutorials/envelope_generators/, release and decay follow exponential curves (linear in dB) which go from 0 to -90 dB
		releaseValue = dbfsToAmp(-90 * static_cast<float>(m_frameCount - m_releaseFrame) / release);
	}
	return releaseValue * normalValue;
}



// Helper function for LFOs
float SfzRegionPlayState::lfoGenerator(const f_cnt_t delay, const f_cnt_t fade, const float freq) const
{
	// If the note hasn't started yet, don't do anything
	if (m_frameCount < 0) { return 0.0f; }

	if (static_cast<f_cnt_t>(m_frameCount) < delay) { return 0.0f; }

	float lfoValue = std::sin(static_cast<float>(m_frameCount - delay) / m_lmmsSampleRate * freq * 2 * std::numbers::pi);

	// Make the lfo ramp up to its max amplitude during the fade frames
	if (static_cast<f_cnt_t>(m_frameCount) < delay + fade)
	{
		return static_cast<float>(m_frameCount - delay) / fade * lfoValue;
	}
	else
	{
		return lfoValue;
	}
}



// Helper function for hermite interpolation of the sample buffer data
float SfzRegionPlayState::interpolatedSample(const float index, const size_t channel) const
{
	if (index < 0 || index >= m_sampleObject->size()) { return 0.0f; }

	const std::int64_t indexFloor = static_cast<std::int64_t>(index);

	float frac = index - indexFloor;

	// Use a signed data type like std::int64_t rather than f_cnt_t to prevent -1 causing it to underflow around to some huge number.
	const std::int64_t i0 = indexFloor - 1;
	const std::int64_t i1 = indexFloor;
	const std::int64_t i2 = indexFloor + 1;
	const std::int64_t i3 = indexFloor + 2;

	// If any of the indices are outside of the sample data range, have their values be zero.
	float v0 = i0 < 0 ? 0 : m_sampleObject->data()[i0][channel];
	float v1 = m_sampleObject->data()[i1][channel];
	float v2 = i2 > static_cast<std::int64_t>(m_sampleObject->size()) - 1 ? 0 : m_sampleObject->data()[i2][channel];
	float v3 = i3 > static_cast<std::int64_t>(m_sampleObject->size()) - 1 ? 0 : m_sampleObject->data()[i3][channel];

	return hermiteInterpolate(v0, v1, v2, v3, frac);
}




bool SfzRegionPlayState::play(SampleFrame* buffer, const f_cnt_t frames)
{
	// If the sound is not active (note was released, off_by triggered, etc) then don't render any audio
	if (!m_active) { return false; }

	// If the initial m_frameCount is negative, that means the note hasn't started yet
	if (m_frameCount < -static_cast<int>(frames)) { m_frameCount += frames; return false; } // If the note doesn't start in this buffer, don't play anything

	// If no sample has been loaded yet (and no basic wave was specified), don't play anything, and end the note because no sound will ever come.
	// This caused an odd bug where spamming keys which had NoteOff samples while the samples were being loaded would make the voices last forever (playing silence, but filling up the active voice array).
	if (m_sampleObject == nullptr && m_region->basicWaveShape() == SfzBasicWaves::Shape::Silence) { m_active = false; return false; }

	// Helper variable
	const float normalizedVelocity = m_trigger.velocity() / 127.0f;

	// Pitch difference due to pitchbending/microtuning. This is provided by the NotePlayHandle every buffer. The NPH might not have been the one which created this voice (SFZ is a midi based format and doesn't really work well with the NPH system of lmms), so we just get the freq of the last NPH on the same key as the event which triggered this voice.
	const float notePlayHandleFreqRatio = m_globalState->nphKeyFreqRatio(m_trigger.key()); // TODO can this ever be 0.0f, like if the midi event is processed before the note play handle and it doesn't get set in time? I don't think so but I'm not 100% sure.
	// Panning from the NotePlayHandle
	const float notePlayHandlePanning = m_globalState->nphKeyPanning(m_trigger.key());
	const float nphPanningLeftAmp = std::min(1.0f, 1.0f - notePlayHandlePanning / 100.0f);
	const float nphPanningRightAmp = std::min(1.0f, 1.0f + notePlayHandlePanning / 100.0f);

	// Amplitude Envelope Parameters
	const f_cnt_t ampegDelayFrames = m_region->m_ampeg.delay * m_lmmsSampleRate;
	const f_cnt_t ampegAttackFrames = m_region->m_ampeg.attack * m_lmmsSampleRate;
	const f_cnt_t ampegHoldFrames = m_region->m_ampeg.hold * m_lmmsSampleRate;
	const f_cnt_t ampegDecayFrames = m_region->m_ampeg.decay * m_lmmsSampleRate;
	const float ampegSustain = m_region->m_ampeg.sustain / 100.0f; // Sustain is stored in percent, so divide by 100 to get ratio
	const f_cnt_t ampegReleaseFrames = m_region->m_ampeg.release * m_lmmsSampleRate;

	// Amplitude LFO parameters
	const f_cnt_t amplfoDelayFrames = m_region->m_amplfo.delay * m_lmmsSampleRate;
	const f_cnt_t amplfoFadeFrames = m_region->m_amplfo.fade * m_lmmsSampleRate;
	const float amplfoFreq = m_region->m_amplfo.freq;
	const float amplfoDepth = m_region->m_amplfo.depth;

	// Pitch Envelope Parameters
	const f_cnt_t pitchegDelayFrames = m_region->m_pitcheg.delay * m_lmmsSampleRate;
	const f_cnt_t pitchegAttackFrames = m_region->m_pitcheg.attack * m_lmmsSampleRate;
	const f_cnt_t pitchegHoldFrames = m_region->m_pitcheg.hold * m_lmmsSampleRate;
	const f_cnt_t pitchegDecayFrames = m_region->m_pitcheg.decay * m_lmmsSampleRate;
	const float pitchegSustain = m_region->m_pitcheg.sustain / 100.0f; // Sustain is stored in percent, so divide by 100 to get ratio
	const f_cnt_t pitchegReleaseFrames = m_region->m_pitcheg.release * m_lmmsSampleRate;
	const float pitchegDepth = m_region->m_pitcheg.depth;

	// Pitch LFO parameters
	const f_cnt_t pitchlfoDelayFrames = m_region->m_pitchlfo.delay * m_lmmsSampleRate;
	const f_cnt_t pitchlfoFadeFrames = m_region->m_pitchlfo.fade * m_lmmsSampleRate;
	const float pitchlfoFreq = m_region->m_pitchlfo.freq;
	const float pitchlfoDepth = m_region->m_pitchlfo.depth;


	// Filter
	const bool filterEnabled = m_region->m_cutoff != std::nullopt;
	// For performance, only update the cutoff frequency/resonance once per buffer
	if (filterEnabled)
	{
		// The cutoff frequency is in hertz, but things like fil_veltrack are defined in cents, so we have to convert them
		const float filterCutoffPitchOffset = normalizedVelocity * m_region->m_fil_veltrack;
		const float filterCutoff = m_region->m_cutoff * std::exp2(filterCutoffPitchOffset / 1200.0f);
		// SFZ has the resonance given in decibals, which is not the same as the resonance passed to the filter, so we have to convert it
		const float q = std::sqrt(2.0f) * dbfsToAmp(m_region->m_resonance); // TODO is this equation correct? I'm sort of basing it off https://www.musicdsp.org/en/latest/Filters/180-cool-sounding-lowpass-with-decibel-measured-resonance.html but I'm not sure.
		m_filter.calcFilterCoeffs(filterCutoff, q);
	}

	// Now render the audio
	for (f_cnt_t f = 0; f < frames; ++f)
	{
		// Compute the current envelope/lfo values
		const float ampeg = envelopeGenerator(ampegDelayFrames, ampegAttackFrames, ampegHoldFrames, ampegDecayFrames, ampegSustain, ampegReleaseFrames);
		const float amplfo = amplfoDepth != 0.0f // Only compute the amplitude lfo if the depth is nonzero
			? dbfsToAmp(lfoGenerator(amplfoDelayFrames, amplfoFadeFrames, amplfoFreq) * amplfoDepth) // amplfo depth is in decibels, so convert to amplitude
			: 1.0f;
		const float pitcheg = pitchegDepth != 0.0f // Only compute the pitch envelope if the depth is nonzero
			? envelopeGenerator(pitchegDelayFrames, pitchegAttackFrames, pitchegHoldFrames, pitchegDecayFrames, pitchegSustain, pitchegReleaseFrames) * pitchegDepth
			: 0.0f;
		const float pitchlfo = pitchlfoDepth != 0.0f // Only compute the pitch lfo if the depth is nonzero
			? lfoGenerator(pitchlfoDelayFrames, pitchlfoFadeFrames, pitchlfoFreq) * pitchlfoDepth
			: 0.0f;
		const float pitchmodFreqRatio = (pitcheg + pitchlfo != 0) // Only calculate the pitch per-frame if the pitch envelope/lfo is actually active
			? std::exp2((pitcheg + pitchlfo) / 1200)
			: 1.0f;

		// If a sample file was loaded, use the buffer to get the audio data
		// Otherwise, if a basic wave shape is being used (like *sine, *saw, *silence, etc) use a function to generate the shape
		float sampleLeftValue = 0.0f;
		float sampleRightValue = 0.0f;
		if (m_sampleObject != nullptr) // TODO: should this check be outside of the loop?
		{
			sampleLeftValue = interpolatedSample(m_sampleFrame, 0);
			sampleRightValue = interpolatedSample(m_sampleFrame, 1);
		}
		else
		{
			sampleLeftValue = SfzBasicWaves::generate(m_region->basicWaveShape(), m_lmmsSampleRate, m_sampleFrame);
			sampleRightValue = SfzBasicWaves::generate(m_region->basicWaveShape(), m_lmmsSampleRate, m_sampleFrame);
		}

		if (filterEnabled) // TODO does this if statement make it faster?
		{
			buffer[f][0] += m_filter.update(sampleLeftValue * m_baseAmplitudeLeft * nphPanningLeftAmp * ampeg * amplfo, 0);
			buffer[f][1] += m_filter.update(sampleRightValue * m_baseAmplitudeRight * nphPanningRightAmp * ampeg * amplfo, 1);
		}
		else
		{
			buffer[f][0] += sampleLeftValue * m_baseAmplitudeLeft * nphPanningLeftAmp * ampeg * amplfo;
			buffer[f][1] += sampleRightValue * m_baseAmplitudeRight * nphPanningRightAmp * ampeg * amplfo;
		}
		// Increment the frame count. If we are using a sample, make sure to stop at the end, but if we are using a basic wave like *sine or *saw, there's no need
		if (m_frameCount >= 0) // Do not start playing the sample until we reach frame 0 (start of note), otherwise the sample frame will start moving even though it's not outputting any audio, causing the note to start partway through the sample (often with a discontinuity)
		{
			const double frameIncrement = m_baseFreqRatio * notePlayHandleFreqRatio * pitchmodFreqRatio; // Apply the pitch modulation by speeding up/slowing down the playback
			m_sampleFrame = m_sampleObject != nullptr
				? std::min(static_cast<double>(m_sampleObject->size()), m_sampleFrame + frameIncrement)
				: m_sampleFrame + frameIncrement;
		}
		m_frameCount++;
	}


	// Deactive the voice if it has been released and the release has finished
	if (m_released && static_cast<f_cnt_t>(m_frameCount - m_releaseFrame) > ampegReleaseFrames)
	{
		m_active = false;
	}

	// If the end of the sample is reached and the region's loop mode does not loop, deactivate this voice.
	if ((m_region->m_loop_mode == LoopMode::OneShot || m_region->m_loop_mode == LoopMode::NoLoop) && m_sampleObject != nullptr && m_sampleFrame >= m_sampleObject->size())
	{
		m_active = false; // TODO should this forcefully decative or just release?
	}

	return true;
}


void SfzRegionPlayState::processTrigger(const SfzTrigger& trigger)
{
	if (m_released) { return; } // If we already released, don't do anything

	if (trigger.type() == SfzTrigger::Type::NoteOff)
	{
		if (m_region->m_loop_mode == LoopMode::OneShot) { return; } // If one_shot looping is enabled, the whole sample will play regardless of if the note is released

		if (trigger.key() == m_trigger.key())
		{
			m_released = true;
			m_releaseFrame = m_frameCount;
		}
	}
	// Since the base pitch and amplitude are precomputed in the constructor, they need to be re-computed if any of the CC modulations may have changed
	// For simplicity, if any CC trigger occurs, recompute everything
	if (trigger.type() == SfzTrigger::Type::ControlChange)
	{
		m_region->recalculateTotalCCModulation(*m_globalState);
		precomputeBaseValues();
	}
}

} // namespace lmms
