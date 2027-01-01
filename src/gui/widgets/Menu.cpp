/*
 * Menu.cpp - A subclass of QMenu used to fix unexpected behavior of
 *           the QMenu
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

#include "Menu.h"

#include <QApplication>
#include <QKeyEvent>


namespace lmms::gui
{

void Menu::keyReleaseEvent(QKeyEvent* event)
{
	QKeyEvent e(
		event->type(),
		event->key(),
		event->modifiers(),
		event->nativeScanCode(),
		event->nativeVirtualKey(),
		event->nativeModifiers(),
		event->text(),
		event->isAutoRepeat(),
		event->count()
	);
	QApplication::sendEvent(parentWidget(), &e);
}

} // namespace lmms::gui
