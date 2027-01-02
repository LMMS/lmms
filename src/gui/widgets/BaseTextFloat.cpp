/*
 * BaseTextFloat.cpp - Base text float widget that is bound to 
 *                     its current screen
 *
 * Copyright (c) 2026 Joey Lintner <jlintgod/at/gmail.com>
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

#include "BaseTextFloat.h"

#include <QGuiApplication>
#include <QScreen>

#include "GuiApplication.h"
#include "MainWindow.h"

namespace lmms::gui
{

BaseTextFloat::BaseTextFloat() :
    QWidget(getGUI()->mainWindow(), Qt::ToolTip)
{}

void BaseTextFloat::moveGlobal(const QWidget* w, const QPoint& offset)
{
	auto position = w->mapToGlobal(QPoint(0, 0)) + offset;
	
	// Find the screen the new position is in
	const QScreen* screen = QGuiApplication::screenAt(position);
	if (screen == nullptr)
	{
		// Fallback to the text float's current screen if the position's out of any screen bounds
		screen = w->screen();
	}

	// Then clamp position to screen before moving it there
	const auto screenOrigin = screen->availableGeometry().topLeft();
	const auto screenSize = screen->availableGeometry().size();

	constexpr int screenMargin = 4;
	position.setX(std::clamp(
		position.x(),
		screenOrigin.x() + screenMargin,
		screenOrigin.x() + screenSize.width() - width() - screenMargin
	));
	position.setY(std::clamp(
		position.y(),
		screenOrigin.y() + screenMargin,
		screenOrigin.y() + screenSize.height() - height() - screenMargin
	));

	move(position);
}

} // namespace lmms::gui