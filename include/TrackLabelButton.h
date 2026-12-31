/*
 * TrackLabelButton.h - class trackLabelButton
 *
 * Copyright (c) 2004-2008 Tobias Doerffel <tobydox/at/users.sourceforge.net>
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

#ifndef LMMS_GUI_TRACK_LABEL_BUTTON_H
#define LMMS_GUI_TRACK_LABEL_BUTTON_H

#include <string>

#include <QToolButton>

namespace lmms::gui
{

class TrackView;

class TrackRenameLineEdit;


class TrackLabelButton : public QToolButton
{
	Q_OBJECT
public:
	TrackLabelButton( TrackView * _tv, QWidget * _parent );
	~TrackLabelButton() override = default;


public slots:
	void rename();
	void renameFinished();
	void nameChanged();


protected:
	void dragEnterEvent( QDragEnterEvent * _dee ) override;
	void dropEvent( QDropEvent * _de ) override;
	void mousePressEvent( QMouseEvent * _me ) override;
	void mouseDoubleClickEvent( QMouseEvent * _me ) override;
	void mouseReleaseEvent( QMouseEvent * _me ) override;
	void paintEvent(QPaintEvent* pe) override;
	void resizeEvent( QResizeEvent * _re ) override;

private:
	//! @brief Determine whether there is meaningfully enough room to display the track label text
	bool isInCompactMode() const;

	//! @brief Hides name entirely if there isn't enough room for it
	//!
	//! If the name has been elided to the point it is nearly just ellipsis, elide it entirely and instead put the full
	//! track label in a tooltip. If this is not the case, removes the tooltip.
	//!
	//! @see @ref isInCompactMode()
	QString elideName(const QString& name);

private:
	TrackView * m_trackView;
	std::string m_iconName;
	TrackRenameLineEdit * m_renameLineEdit;
	QRect m_buttonRect;

};


} // namespace lmms::gui

#endif // LMMS_GUI_TRACK_LABEL_BUTTON_H
