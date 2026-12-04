/*
 * AutomationNodeHitTestTest.cpp
 *
 * Copyright (c) 2026 Sanket Patel <sanpatel323/at/gmail.com>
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

#include <QtTest>

#include "AutomationNodeHitTest.h"

class AutomationNodeHitTestTest : public QObject
{
	Q_OBJECT
private slots:
	void hitTestIncludesLeftHalfAtHighZoom()
	{
		using namespace lmms::gui;

		constexpr int ticksPerBar = 192;
		constexpr int pixelsPerBar = ticksPerBar * 8;
		constexpr int nodeTick = 16;
		constexpr int nodeX = nodeTick * pixelsPerBar / ticksPerBar;
		constexpr int radius = automationNodeRadius(pixelsPerBar, 1);

		for (int x = nodeX - radius; x <= nodeX + radius; ++x)
		{
			QVERIFY2(isInsideAutomationNode(x, 50, nodeTick, 50.f, 0, pixelsPerBar, ticksPerBar, radius),
				qPrintable(QString("x=%1").arg(x)));
		}
	}

	void hitTestStopsOutsideDrawnRadiusAtHighZoom()
	{
		using namespace lmms::gui;

		constexpr int ticksPerBar = 192;
		constexpr int pixelsPerBar = ticksPerBar * 8;
		constexpr int nodeTick = 16;
		constexpr int nodeX = nodeTick * pixelsPerBar / ticksPerBar;
		constexpr int radius = automationNodeRadius(pixelsPerBar, 1);

		QVERIFY(!isInsideAutomationNode(nodeX - radius - 1, 50, nodeTick, 50.f, 0,
			pixelsPerBar, ticksPerBar, radius));
		QVERIFY(!isInsideAutomationNode(nodeX + radius + 1, 50, nodeTick, 50.f, 0,
			pixelsPerBar, ticksPerBar, radius));
	}
};

QTEST_GUILESS_MAIN(AutomationNodeHitTestTest)
#include "AutomationNodeHitTestTest.moc"
