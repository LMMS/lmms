/*
 * Vestige.h - instrument VeSTige for hosting VST-plugins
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


#ifndef _VESTIGE_H
#define _VESTIGE_H


#include <QMutex>

#include "Instrument.h"

namespace lmms
{

class FloatModel;
class VstPlugin;

namespace gui
{
class VestigeParameterControlsView;
class VestigeView;
} // namespace gui


class Vestige : public Instrument
{
	Q_OBJECT
public:
	Vestige( InstrumentTrack * _instrument_track );
	virtual ~Vestige();

	void play(SampleFrame* _working_buffer) override;

	void saveSettings(QDomDocument& _doc, QDomElement& _parent) override;
	void loadSettings(const QDomElement& _this) override;

	QString nodeName() const override;

	void loadFile(const QString& _file) override;

	void refreshParameters();

	void noteOffAll();

	FloatModel* parameter(int index) { return m_parameters[index].get(); }
	QString parameterName(int index) { return m_parameterNames[index]; }
	int numParameters() { return m_parameters.size(); }

	bool handleMidiEvent(const MidiEvent& event, const TimePos& time, f_cnt_t offset = 0) override;

	gui::PluginView* instantiateView(QWidget* _parent) override;

	VstPlugin* plugin() { return m_plugin; }
	QString pluginPath() { return m_pluginDLL; }

protected slots:
	void setParameter( lmms::Model * action );
	void handleConfigChange( QString cls, QString attr, QString value );
	void reloadPlugin();

private:
	void closePlugin();

	VstPlugin * m_plugin;
	QMutex m_pluginMutex;

	QString m_pluginDLL;
	std::vector<std::unique_ptr<FloatModel>> m_parameters;
	std::vector<QString> m_parameterNames;

	friend class gui::VestigeView;
};

} // namespace lmms

#endif
