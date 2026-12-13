/*
 * VestigeParameterControlsView.h - instrument VeSTige for hosting VST-plugins
 *
 * Copyright (c) 2005-2014 Tobias Doerffel <tobydox/at/users.sourceforge.net>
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

#ifndef LMMS_MANAGE_VESTIGE_INSTRUMENT_VIEW_H
#define LMMS_MANAGE_VESTIGE_INSTRUMENT_VIEW_H

#include <QObject>

#include "InstrumentView.h"

class QPushButton;
class QGridLayout;
class QScrollArea;

namespace lmms {
class Vestige;
}

namespace lmms::gui {
class VstPluginKnob;
class VestigeView;
class SubWindow;

class VestigeParameterControlsView : public InstrumentViewFixedSize
{
	Q_OBJECT
public:
	VestigeParameterControlsView(Vestige* instrument, QWidget* parent);
	~VestigeParameterControlsView() override;
	
	void toggleView();

protected slots:
	void displayAutomatedOnly();
	void setParameter(lmms::Model* action);
	void closeWindow();

protected:
	void dragEnterEvent(QDragEnterEvent* event) override;
	void dropEvent(QDropEvent* event) override;
	void paintEvent(QPaintEvent* event) override;

private:
	Vestige* instrument();

	QWidget* widget;
	QGridLayout* l;
	QPushButton* m_syncButton;
	QPushButton* m_displayAutomatedOnly;
	QPushButton* m_closeButton;
	QScrollArea * m_scrollArea;
	SubWindow* m_subWindow;
	std::vector<VstPluginKnob*> m_vstKnobs;
};
} // namespace lmms::gui

#endif // LMMS_MANAGE_VESTIGE_INSTRUMENT_VIEW_H