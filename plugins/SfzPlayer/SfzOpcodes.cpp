/*
 * SfzOpcodes.cpp - Template specializations for parsing different opcode types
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

#include "SfzOpcodes.h"

#include <QRegularExpression>
#include <cmath>

namespace lmms
{

template<>
bool FloatOpcode::parseFromString(const QString& opcodeName, const QString& opcodeValue, QTextStream& logStream)
{
	// Check if the name matches one of this opcode's aliases
	if (std::find(m_opcodeNames.begin(), m_opcodeNames.end(), opcodeName) == m_opcodeNames.end()) { return false; }
	bool successful = false;
	m_value = opcodeValue.toFloat(&successful);
	if (!successful) { logStream << "Unable to parse float opcode: " << QString("%1=%2").arg(opcodeName, opcodeValue) << "\n"; }
	return true; // Return true if the opcode name was recognized; the value may not have been parsed, but the opcode is not unknown.
}

template<>
bool KeyOpcode::parseFromString(const QString& opcodeName, const QString& opcodeValue, QTextStream& logStream)
{
	if (std::find(m_opcodeNames.begin(), m_opcodeNames.end(), opcodeName) == m_opcodeNames.end()) { return false; }
	bool successful = false;
	m_value = opcodeValue.toInt(&successful);
	// Integer opcodes can also define keys, which can be specified either by a key number or by a string like e4 or c#5
	if (!successful) { m_value = stringToKeyNum(opcodeValue, logStream); }
	if (!successful && m_value == -1) { logStream << "Unable to parse int opcode: " << QString("%1=%2").arg(opcodeName, opcodeValue) << "\n"; }
	return true;
}

template<>
bool StringOpcode::parseFromString(const QString& opcodeName, const QString& opcodeValue, QTextStream& logStream)
{
	if (std::find(m_opcodeNames.begin(), m_opcodeNames.end(), opcodeName) == m_opcodeNames.end()) { return false; }
	m_value = opcodeValue;
	return true;
}

// Modulatable Opcodes are a type of float opcode which can be adjusted based on different midi CC knob values
// They have both an initial value defined by their: opcodename=value
// but also modulation defined by: opcodename_oncc123=modulation_amount
// or opcodename_cc123=modulation_amount
// or opcodenamecc123=modulation_amount
// which will make the value be increased proportional to modulation_amount when the midi CC knob 123 is turned up
bool ModulatableOpcode::parseFromString(const QString& opcodeName, const QString& opcodeValue, QTextStream& logStream)
{
	bool opcodeNameMatched = false;
	for (QString alias : m_opcodeNames)
	{
		bool successful = false;
		if (opcodeName == alias)
		{
			m_value = opcodeValue.toFloat(&successful);
			if (!successful) { logStream << "Unable to parse modulatable float opcode: " << QString("%1=%2").arg(opcodeName, opcodeValue) << "\n"; }
			opcodeNameMatched = true;
		}
		else if (opcodeName.startsWith(alias + "_oncc") || opcodeName.startsWith(alias + "_cc") || opcodeName.startsWith(alias + "cc"))
		{
			value_oncc.at(ccNumberFromOpcode(opcodeName, logStream)) = opcodeValue.toFloat(&successful);
			if (!successful) { logStream << "Unable to parse modulatable float opcode cc modulation: " << QString("%1=%2").arg(opcodeName, opcodeValue) << "\n"; }
			opcodeNameMatched = true;
		}
		else if (opcodeName.startsWith(alias + "_curvecc"))
		{
			value_curvecc.at(ccNumberFromOpcode(opcodeName, logStream)) = opcodeValue.toInt(&successful);
			if (!successful) { logStream << "Unable to parse modulatable float opcode cc curve: " << QString("%1=%2").arg(opcodeName, opcodeValue) << "\n"; }
			opcodeNameMatched = true;
		}
		else if (opcodeName.startsWith(alias + "_mod"))
		{
			if (opcodeValue == "add") { modulationType = ModulationType::Add; }
			else if (opcodeValue == "mult") { modulationType = ModulationType::Mult; }
			else { logStream << "Warning: Unknown Modulation Type: " << opcodeValue << "\n"; }
			opcodeNameMatched = true;
		}
	}
	return opcodeNameMatched; // Retrun true since the opcode was recognized (the value may not have been parsed, but the name is known)
}


// The modulation of Modulatable opcodes can change whenever a midi CC knob changes. There are 128 of them,
// which is a bit much to keep checking every single frame when generating audio.
// Instead, the current modulation value is only calculated and cached each time a midi CC event is sent, which saves a lot of compute.
void ModulatableOpcode::updateCachedModulation(const std::array<int, NumMidiCCs>& ccValues)
{
	// Reset the modulation amount and recompute it
	// Depending on the modulation type, the initial modulation should be 0 for addition (add nothing) or 1 for multiplication (multiply by identity).
	switch (modulationType.value_or(ModulationType::Add))
	{
	case ModulationType::Add:
		cachedModulation = 0.0f;
		break;
	case ModulationType::Mult:
		cachedModulation = 1.0f;
		break;
	}

	// TODO this may be optimized if we only loop through the CC's which are actually used by the region
	for (int i = 0; i < NumMidiCCs; ++i)
	{
		if (value_oncc.at(i) == 0.0f) { continue; } // Skip unused CC's. This helps with the multiply modulation type, since multiplying by the default 0 values would not be great.
		float scaledModulationValue = 0.0f;
		switch (value_curvecc.at(i).value_or(0))
		{
		case CurveType::Default:
			scaledModulationValue = value_oncc.at(i) * (ccValues.at(i) / 127.0f);
			break;
		case CurveType::Bipolar:
			scaledModulationValue = value_oncc.at(i) * (2.0f * ccValues.at(i) / 127.0f - 1.0f);
			break;
		case CurveType::Inverted:
			scaledModulationValue = value_oncc.at(i) * (1.0f - ccValues.at(i) / 127.0f);
			break;
		case CurveType::BipolarInverted:
			scaledModulationValue = value_oncc.at(i) * (1.0f - 2.0f * ccValues.at(i) / 127.0f);
			break;
		default:
			// Unknown/custom curve type. These have not yet been implemented, so default to Default
			scaledModulationValue = value_oncc.at(i) * ccValues.at(i) / 127.0f;
			break;
		}
		// Depending on the modulation type, add or multiply the modulation value.
		switch (modulationType.value_or(ModulationType::Add))
		{
		case ModulationType::Add:
			cachedModulation += scaledModulationValue;
			break;
		case ModulationType::Mult:
			cachedModulation *= scaledModulationValue / 100; // Divide by 100, since most SFZ's seem to use percents
			break;
		}
	}
}




// Envelope Generator Opcodes
bool EnvelopeOpcodes::parseEnvelopeGeneratorOpcode(const QString& opcode, const QString& value, QTextStream& logStream)
{
	// Pass the opcode name/value to all of the bundled opcodes.
	// If it matches one of them, that's great. If not, they will return false and nothing will happen.
	bool opcodeNameMatched = false;
	opcodeNameMatched |= delay.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= attack.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= hold.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= decay.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= sustain.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= release.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= depth.parseFromString(opcode, value, logStream);

	opcodeNameMatched |= vel2delay.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= vel2attack.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= vel2hold.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= vel2decay.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= vel2sustain.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= vel2release.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= vel2depth.parseFromString(opcode, value, logStream);
	return opcodeNameMatched;
}


// LFO Opcodes
bool LfoOpcodes::parseLfoGeneratorOpcode(const QString& opcode, const QString& value, QTextStream& logStream)
{
	bool opcodeNameMatched = false;
	opcodeNameMatched |= delay.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= fade.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= freq.parseFromString(opcode, value, logStream);
	opcodeNameMatched |= depth.parseFromString(opcode, value, logStream);
	return opcodeNameMatched;
}



//
// Specialized Enum-like Opcodes
//

template<>
bool Opcode<TriggerType>::parseFromString(const QString& opcodeName, const QString& opcodeValue, QTextStream& logStream)
{
	if (std::find(m_opcodeNames.begin(), m_opcodeNames.end(), opcodeName) == m_opcodeNames.end()) { return false; }

	if (opcodeValue == "attack") { m_value = TriggerType::Attack; }
	else if (opcodeValue == "release") { m_value = TriggerType::Release; }
	//else if (opcodeValue == "first") { m_value = TriggerType::First; } // TODO To be implemented
	//else if (opcodeValue == "legato") { m_value = TriggerType::Legato; } // TODO To be implemented
	//else if (opcodeValue == "release_key") { m_value = TriggerType::ReleaseKey; } // TODO To be implemented
	else
	{
		logStream << "Unknown trigger: " << QString("%1=%2").arg(opcodeName, opcodeValue) << "\n";
	}
	return true;
}


template<>
bool Opcode<LoopMode>::parseFromString(const QString& opcodeName, const QString& opcodeValue, QTextStream& logStream)
{
	if (std::find(m_opcodeNames.begin(), m_opcodeNames.end(), opcodeName) == m_opcodeNames.end()) { return false; }

	if (opcodeValue == "no_loop") { m_value = LoopMode::NoLoop; }
	else if (opcodeValue == "one_shot") { m_value = LoopMode::OneShot; }
	//else if (opcodeValue == "loop_continuous") { m_value = LoopMode::LoopContinuous; } // Not implemented yet, since we don't currently have a way to get loop point data from sample files
	//else if (opcodeValue == "loop_sustain") { m_value = LoopMode::LoopSustain; }
	else
	{
		logStream << "Unknown loop_mode: " << QString("%1=%2").arg(opcodeName, opcodeValue) << "\n";
	}
	return true;
}


template<>
bool Opcode<FilterType>::parseFromString(const QString& opcodeName, const QString& opcodeValue, QTextStream& logStream)
{
	if (std::find(m_opcodeNames.begin(), m_opcodeNames.end(), opcodeName) == m_opcodeNames.end()) { return false; }

	if (opcodeValue == "lpf_1p") { m_value = FilterType::Lowpass1Pole; }
	else if (opcodeValue == "lpf_2p") { m_value = FilterType::Lowpass2Pole; }
	else if (opcodeValue == "hpf_1p") { m_value = FilterType::Highpass1Pole; }
	else if (opcodeValue == "hpf_2p") { m_value = FilterType::Highpass2Pole; }
	else if (opcodeValue == "bpf_2p") { m_value = FilterType::Bandpass2Pole; }
	else if (opcodeValue == "brf_2p") { m_value = FilterType::Bandstop2Pole; }
	else
	{
		logStream << "Unknown filter type: " << QString("%1=%2").arg(opcodeName, opcodeValue) << "\n";
	}
	return true;
}







//
// Helper Functions
//

int ccNumberFromOpcode(const QString& opcode, QTextStream& logStream)
{
	// Match for `ccN` where N is a number
	QRegularExpression re("cc\\d+");
	QRegularExpressionMatch match = re.match(opcode);
	if (!match.hasMatch()) { logStream << "Unable to find CC number in opcode: " << opcode << "\n"; return 0; }
	// Get the number from that string
	QString numberPart = match.captured(0).split("cc")[1];
	bool successfulToInt = false;
	int ccNumber = numberPart.toInt(&successfulToInt);
	if (!successfulToInt) { logStream << "Unable to convert CC number to int: " << opcode << "\n"; return 0; }
	// Normal midi lets you choose between 0-127 for the CC number. According to the SFZ format website, ARIA and SFZ 2 allow for extended CC numbers. Most have not been implemented here, so to keep things safe, we cap it and give a warning.
	if (ccNumber < 0 || ccNumber > NumMidiCCs) { logStream << "Midi CC number " << ccNumber << " is out of range 0-127. This is not yet implmented.\n"; return 0;}
	return ccNumber;
}


int stringToKeyNum(QString keyString, QTextStream& logStream)
{
	keyString = keyString.toLower();
	// Match for a number at the end (potentially including a "-" at the start)
	QRegularExpression octaveRE("(-)?\\d+$");
	QRegularExpressionMatch octaveMatch = octaveRE.match(keyString);
	if (!octaveMatch.hasMatch()) { logStream << "Unable to parse octave from key string: " << keyString << "\n"; return -1; }
	bool successfulToInt = false;
	int octave = octaveMatch.captured(0).toInt(&successfulToInt);
	if (!successfulToInt) { logStream << "Unable to convert octave to integer from key string: " << keyString << "\n"; return -1; }
	// Match for the letters at the start (including #)
	QRegularExpression keyRE("^[a-zA-Z#]+");
	QRegularExpressionMatch keyMatch = keyRE.match(keyString);
	if (!keyMatch.hasMatch()) { logStream << "Unable to parse key from key string: " << keyString << "\n"; return -1; }
	QString key = keyMatch.captured(0);

	int keyOffset = 0;

	if (key == "c") { keyOffset = 0; } // C is 0 since that's where the octaves change
	else if (key == "c#" || key == "db") { keyOffset = 1; }
	else if (key == "d") { keyOffset = 2; }
	else if (key == "d#" || key == "eb") { keyOffset = 3; }
	else if (key == "e") { keyOffset = 4; }
	else if (key == "f") { keyOffset = 5; }
	else if (key == "f#" || key == "gb") { keyOffset = 6; }
	else if (key == "g") { keyOffset = 7; }
	else if (key == "g#" || key == "ab") { keyOffset = 8; }
	else if (key == "a") { keyOffset = 9; }
	else if (key == "a#" || key == "bb") { keyOffset = 10; }
	else if (key == "b") { keyOffset = 11; }
	else
	{
		logStream << "Unable to parse key string, invalid key: " << keyString << "\n";
		return -1;
	}
	// For some reason, C1 is midi key 24, so eveything is offset by 24
	return 24 + keyOffset + 12 * (octave - 1);
}


QString keyNumToString(int keyNum)
{
	QString octave = QString::number(std::floor(static_cast<float>(keyNum - 24) / 12) + 1);
	QString key = "";
	switch (keyNum % 12)
	{
	case 0:
		key = "C";
		break;
	case 1:
		key = "C#";
		break;
	case 2:
		key = "D";
		break;
	case 3:
		key = "D#";
		break;
	case 4:
		key = "E";
		break;
	case 5:
		key = "F";
		break;
	case 6:
		key = "F#";
		break;
	case 7:
		key = "G";
		break;
	case 8:
		key = "G#";
		break;
	case 9:
		key = "A";
		break;
	case 10:
		key = "A#";
		break;
	case 11:
		key = "B";
		break;
	}
	return key + octave;
}


} // namespace lmms
