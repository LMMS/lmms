// RecentProjectsMenu.h
// Copyright © 2004 Tobias Junghans <tobydox/at/veyon/dot/io> et al.
// License: GNU General Public License v2.0 or later
// See LICENSE.txt & doc/CONTRIBUTORS.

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
