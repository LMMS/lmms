// TemplatesMenu.h
// Copyright © 2004 Tobias Junghans <tobydox/at/veyon/dot/io> et al.
// License: GNU General Public License v2.0 or later
// See LICENSE.txt & doc/CONTRIBUTORS.

#ifndef LMMS_GUI_TEMPLATES_MENU_H
#define LMMS_GUI_TEMPLATES_MENU_H

#include <QDir>
#include <QMenu>


namespace lmms::gui
{


class TemplatesMenu : public QMenu
{
	Q_OBJECT
public:
	TemplatesMenu(QWidget *parent = nullptr);
	~TemplatesMenu() override = default;

private slots:
	static void createNewProjectFromTemplate(QAction * _action);
	void fillTemplatesMenu();
	void addTemplatesFromDir( const QDir& dir );

};


} // namespace lmms::gui

#endif // LMMS_GUI_TEMPLATES_MENU_H
