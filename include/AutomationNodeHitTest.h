/*
 * AutomationNodeHitTest.h - helpers for automation node hit testing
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

#ifndef LMMS_GUI_AUTOMATION_NODE_HIT_TEST_H
#define LMMS_GUI_AUTOMATION_NODE_HIT_TEST_H

#include <algorithm>

namespace lmms::gui {

constexpr int automationNodeRadius(int pixelsPerBar, int quantization)
{
	return std::clamp((pixelsPerBar * quantization) / 576, 3, 5);
}

constexpr int automationNodeX(int nodeTick, int currentPosition, int pixelsPerBar, int ticksPerBar)
{
	return (nodeTick - currentPosition) * pixelsPerBar / ticksPerBar;
}

inline bool isInsideAutomationNode(
	int x, int y, int nodeTick, float nodeY, int currentPosition, int pixelsPerBar, int ticksPerBar, int radius)
{
	const int nodeX = automationNodeX(nodeTick, currentPosition, pixelsPerBar, ticksPerBar);

	return x >= nodeX - radius && x <= nodeX + radius && y >= nodeY - radius && y <= nodeY + radius;
}

} // namespace lmms::gui

#endif // LMMS_GUI_AUTOMATION_NODE_HIT_TEST_H
