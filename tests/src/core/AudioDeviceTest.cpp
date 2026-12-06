/*
 * AudioDeviceTest.cpp
 *
 * Copyright (c) 2026 parvarco ellobo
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

#include <QObject>
#include <QtTest>

#include "AudioDevice.h"
#include "AudioEngine.h"

namespace
{
//! Reaches the protected conversion without making a device
struct Conversion : lmms::AudioDevice
{
	using AudioDevice::roundToInt16;
};
} // namespace

class AudioDeviceTest : public QObject
{
	Q_OBJECT
private slots:
	void roundToInt16RoundsToTheNearestStep()
	{
		// A cast cut toward zero: 0.6 became 0 and -0.6 became 0 - a dead zone two steps wide around silence
		QCOMPARE(Conversion::roundToInt16(0.4f), lmms::int_sample_t{0});
		QCOMPARE(Conversion::roundToInt16(0.6f), lmms::int_sample_t{1});
		QCOMPARE(Conversion::roundToInt16(-0.4f), lmms::int_sample_t{0});
		QCOMPARE(Conversion::roundToInt16(-0.6f), lmms::int_sample_t{-1});
		QCOMPARE(Conversion::roundToInt16(1234.7f), lmms::int_sample_t{1235});
		QCOMPARE(Conversion::roundToInt16(-1234.7f), lmms::int_sample_t{-1235});
	}

	void roundToInt16IsSymmetric()
	{
		for (float scaled = -300.0f; scaled <= 300.0f; scaled += 0.37f)
		{
			QCOMPARE(Conversion::roundToInt16(-scaled), static_cast<lmms::int_sample_t>(-Conversion::roundToInt16(scaled)));
		}
	}

	void roundToInt16StaysInRange()
	{
		// Dither may push a full-scale sample past the edge: it stops there, and never wraps around
		const auto limit = static_cast<lmms::int_sample_t>(lmms::OUTPUT_SAMPLE_MULTIPLIER);
		QCOMPARE(Conversion::roundToInt16(lmms::OUTPUT_SAMPLE_MULTIPLIER), limit);
		QCOMPARE(Conversion::roundToInt16(lmms::OUTPUT_SAMPLE_MULTIPLIER + 0.9f), limit);
		QCOMPARE(Conversion::roundToInt16(-lmms::OUTPUT_SAMPLE_MULTIPLIER - 0.9f), static_cast<lmms::int_sample_t>(-limit));
		QCOMPARE(Conversion::roundToInt16(1.0e6f), limit);
		QCOMPARE(Conversion::roundToInt16(-1.0e6f), static_cast<lmms::int_sample_t>(-limit));
	}
};

QTEST_GUILESS_MAIN(AudioDeviceTest)
#include "AudioDeviceTest.moc"
