/*
 * ClipTest.cpp
 *
 * Copyright (c) 2026 LMMS contributors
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

#include "Clip.h"

using namespace lmms;

class ClipTest : public QObject
{
	Q_OBJECT
private slots:
	//! Pre-1.3 project files saved a clip/track color as the raw QRgb
	//! integer behind QColor (e.g. "4294901760", from a file made with
	//! LMMS 0.3.0 -- see issue #8744). That value has no leading '#' and
	//! must round-trip to the same color QColor(QRgb) would build, not be
	//! treated as an (invalid) named color.
	void legacyIntegerColorIsParsedAsRgb()
	{
		const QColor legacy = Clip::colorFromSavedValue("4294901760");
		QVERIFY(legacy.isValid());
		QCOMPARE(legacy, QColor{4294901760u});
	}

	//! From 1.3 onward, QColor::name() (always "#RRGGBB") is what gets
	//! saved, and must still be parsed as a named/hex color.
	void modernHexColorIsParsedAsHex()
	{
		const QColor modern = Clip::colorFromSavedValue("#ff0000");
		QVERIFY(modern.isValid());
		QCOMPARE(modern, QColor{"#ff0000"});
	}

	//! An empty value is neither a valid integer nor a valid color name;
	//! it must fall through to the (invalid) string constructor rather
	//! than being misread as the integer 0.
	void emptyValueIsInvalid()
	{
		const QColor empty = Clip::colorFromSavedValue("");
		QVERIFY(!empty.isValid());
	}
};

QTEST_GUILESS_MAIN(ClipTest)
#include "ClipTest.moc"
