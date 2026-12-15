/*
 * VestigeView.h - instrument VeSTige for hosting VST-plugins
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

#ifndef LMMS_VESTIGE_INSTRUMENT_VIEW_H
#define LMMS_VESTIGE_INSTRUMENT_VIEW_H

#include "InstrumentView.h"

class QPushButton;

namespace lmms {
class Vestige;
}

namespace lmms::gui {
class PixmapButton;
class VestigeParameterControlsView;

class VestigeView : public InstrumentViewFixedSize
{
	Q_OBJECT
public:
	VestigeView(Vestige* instrument, QWidget* parent);
	virtual ~VestigeView() = default;

protected slots:
	void updateMenu();
	void openPlugin();
	void managePlugin();
	void openPreset();
	void savePreset();
	void nextProgram();
	void previousProgram();
	void selPreset();
	void toggleGUI();
	void noteOffAll();

protected:
	void dragEnterEvent(QDragEnterEvent* event) override;
	void dropEvent(QDropEvent* event) override;
	void paintEvent(QPaintEvent* event) override;

private:
	void modelChanged() override;
	Vestige* instrument();
	PixmapButton* m_openPluginButton;
	PixmapButton* m_openPresetButton;
	QPushButton* m_rolLPresetButton;
	QPushButton* m_rolRPresetButton;
	QPushButton* m_selPresetButton;
	QPushButton* m_toggleGUIButton;
	QPushButton* m_silenceAllNotesButton;
	PixmapButton* m_managePluginButton;
	PixmapButton* m_savePresetButton;
	VestigeParameterControlsView* m_parametersControlView = nullptr;
	int lastPosInMenu;
};
} // namespace lmms::gui

#endif