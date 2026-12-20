/*
 * RecentProjectsMenu.h
 *
 * Copyright (c) 2004-Present Tobias Junghans <tobydox/at/veyon/dot/io> et al; see doc/CONTRIBUTORS.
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

#ifndef LMMS_GUI_RECENT_PROJECTS_MENU_H
#define LMMS_GUI_RECENT_PROJECTS_MENU_H

#include <QMenu>

namespace lmms::gui
{


class RecentProjectsMenu : public QMenu
{
	Q_OBJECT
public:
	RecentProjectsMenu(QWidget *parent = nullptr);

private slots:
	void fillMenu();
	void openProject(QAction * _action );
};


} // namespace lmms::gui

#endif // LMMS_GUI_RECENT_PROJECTS_MENU_H
