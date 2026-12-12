/*
 * VestigeParameterControlsView.cpp - instrument VeSTige for hosting VST-plugins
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

#include "VestigeParameterControlsView.h"

#include <QApplication>
#include <QDragEnterEvent>
#include <QGridLayout>
#include <QMimeData>
#include <QPushButton>
#include <QScrollArea>

#include "Clipboard.h"
#include "GuiApplication.h"
#include "InstrumentTrack.h"
#include "LocaleHelper.h"
#include "MainWindow.h"
#include "StringPairDrag.h"
#include "Vestige.h"
#include "VstPlugin.h"
#include "embed.h"

namespace lmms::gui {

VestigeParameterControlsView::VestigeParameterControlsView(
	Instrument* _instrument, QWidget* _parent, Vestige* m_vi2)
	: InstrumentViewFixedSize(_instrument, _parent)
{
	m_vi = m_vi2;
	m_vi->m_scrollArea = new QScrollArea(this);
	widget = new QWidget(this);
	l = new QGridLayout(this);

	m_vi->m_subWindow = getGUI()->mainWindow()->addWindowedWidget(m_vi->m_scrollArea);
	m_vi->m_scrollArea->setFixedWidth(960);
	m_vi->m_scrollArea->setMinimumHeight(300);
	m_vi->m_subWindow->setWindowTitle(m_vi->instrumentTrack()->name() + tr(" - VST plugin control"));
	m_vi->m_subWindow->setWindowIcon(PLUGIN_NAME::getIconPixmap("logo"));
	m_vi->m_subWindow->setAttribute(Qt::WA_DeleteOnClose, false);

	l->setContentsMargins(20, 10, 10, 10);
	l->setVerticalSpacing(10);
	l->setHorizontalSpacing(23);

	m_syncButton = new QPushButton(tr("VST Sync"), this);
	connect(m_syncButton, SIGNAL(clicked()), this, SLOT(syncPlugin()));

	l->addWidget(m_syncButton, 0, 0, 1, 2, Qt::AlignLeft);

	m_displayAutomatedOnly = new QPushButton(tr("Automated"), this);
	connect(m_displayAutomatedOnly, SIGNAL(clicked()), this, SLOT(displayAutomatedOnly()));

	l->addWidget(m_displayAutomatedOnly, 0, 1, 1, 2, Qt::AlignLeft);

	m_closeButton = new QPushButton(tr("    Close    "), widget);
	connect(m_closeButton, SIGNAL(clicked()), this, SLOT(closeWindow()));

	l->addWidget(m_closeButton, 0, 2, 1, 7, Qt::AlignLeft);

	for (int i = 0; i < 10; i++)
	{
		l->addItem(new QSpacerItem(68, 45, QSizePolicy::Fixed, QSizePolicy::Fixed), 0, i);
	}

	const QMap<QString, QString>& dump = m_vi->m_plugin->parameterDump();
	m_vi->paramCount = dump.size();

	m_vstKnobs.reserve(m_vi->paramCount);

	bool hasKnobModel = true;
	if (m_vi->knobFModel == nullptr)
	{
		m_vi->knobFModel = new FloatModel*[m_vi->paramCount];
		hasKnobModel = false;
	}

	auto paramStr = std::array<char, 35>{};
	QStringList s_dumpValues;

	for (int i = 0; i < m_vi->paramCount; i++)
	{
		std::snprintf(paramStr.data(), paramStr.size(), "param%d", i);
		s_dumpValues = dump[paramStr.data()].split(":");

		const auto& description = s_dumpValues.at(1);

		auto knob = new VstPluginKnob{m_vi->m_plugin, i, description, this};
		m_vstKnobs.push_back(knob);

		if (!hasKnobModel)
		{
			std::snprintf(paramStr.data(), paramStr.size(), "%d", i);
			m_vi->knobFModel[i] = new FloatModel(LocaleHelper::toFloat(s_dumpValues.at(2)), 0.0f, 1.0f, 0.01f,
				castModel<Vestige>(), paramStr.data());
		}

		FloatModel* model = m_vi->knobFModel[i];
		connect(model, &FloatModel::dataChanged, this, [this, model]() { setParameter(model); }, Qt::DirectConnection);
		knob->setModel(model);
	}
	m_vi->m_plugin->loadParameterLabels();
	m_vi->m_plugin->loadParameterDisplays();

	int i = 0;
	for (int lrow = 1; lrow < (int(m_vi->paramCount / 10) + 1) + 1; lrow++)
	{
		for (int lcolumn = 0; lcolumn < 10; lcolumn++)
		{
			if (i < m_vi->paramCount) { l->addWidget(m_vstKnobs[i], lrow, lcolumn, Qt::AlignCenter); }
			i++;
		}
	}

	l->setRowStretch((int(m_vi->paramCount / 10) + 1), 1);
	l->setColumnStretch(10, 1);

	widget->setLayout(l);
	widget->setAutoFillBackground(true);

	m_vi->m_scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
	m_vi->m_scrollArea->setPalette(QApplication::palette(m_vi->m_scrollArea));
	m_vi->m_scrollArea->setMinimumHeight(64);

	m_vi->m_scrollArea->setWidget(widget);

	m_vi->m_subWindow->show();
}

void VestigeParameterControlsView::closeWindow()
{
	m_vi->m_subWindow->hide();
}

void VestigeParameterControlsView::syncPlugin(void)
{
	auto paramStr = std::array<char, 35>{};
	QStringList s_dumpValues;
	const QMap<QString, QString>& dump = m_vi->m_plugin->parameterDump();

	for (int i = 0; i < m_vi->paramCount; i++)
	{
		// only not automated knobs are synced from VST
		// those auto-setted values are not jurnaled, tracked for undo / redo
		if (!(m_vi->knobFModel[i]->isAutomated() || m_vi->knobFModel[i]->controllerConnection()))
		{
			std::snprintf(paramStr.data(), paramStr.size(), "param%d", i);
			s_dumpValues = dump[paramStr.data()].split(":");
			float f_value = LocaleHelper::toFloat(s_dumpValues.at(2));
			m_vi->knobFModel[i]->setValue(f_value, true);
			m_vi->knobFModel[i]->setInitValue(f_value);
		}
	}
	m_vi->m_plugin->loadParameterLabels();
	m_vi->m_plugin->loadParameterDisplays();
}

void VestigeParameterControlsView::displayAutomatedOnly(void)
{
	bool isAuto = QString::compare(m_displayAutomatedOnly->text(), tr("Automated")) == 0;

	for (int i = 0; i < m_vi->paramCount; i++)
	{

		if (!(m_vi->knobFModel[i]->isAutomated() || m_vi->knobFModel[i]->controllerConnection()))
		{
			if (m_vstKnobs[i]->isVisible() && isAuto)
			{
				m_vstKnobs[i]->hide();
				m_displayAutomatedOnly->setText("All");
			}
			else
			{
				m_vstKnobs[i]->show();
				m_displayAutomatedOnly->setText("Automated");
			}
		}
	}
}

VestigeParameterControlsView::~VestigeParameterControlsView()
{
	if (m_vi->knobFModel != nullptr)
	{
		for (int i = 0; i < m_vi->paramCount; i++)
		{
			delete m_vi->knobFModel[i];
			delete m_vstKnobs[i];
		}
	}

	if (m_vi->knobFModel != nullptr)
	{
		delete[] m_vi->knobFModel;
		m_vi->knobFModel = nullptr;
	}

	if (m_vi->m_scrollArea != nullptr)
	{
		delete m_vi->m_scrollArea;
		m_vi->m_scrollArea = nullptr;
	}

	if (m_vi->m_subWindow != nullptr)
	{
		delete m_vi->m_subWindow;
		m_vi->m_subWindow = nullptr;
	}

	m_vi->p_subWindow = nullptr;
}

void VestigeParameterControlsView::setParameter(Model* action)
{
	int knobUNID = action->displayName().toInt();

	if (m_vi->m_plugin != nullptr) { m_vi->m_plugin->setParam(knobUNID, m_vi->knobFModel[knobUNID]->value()); }
}

void VestigeParameterControlsView::dragEnterEvent(QDragEnterEvent* event)
{
	// For mimeType() and MimeType enum class
	using namespace Clipboard;

	if (event->mimeData()->hasFormat(mimeType(MimeType::StringPair)))
	{
		QString txt = event->mimeData()->data(mimeType(MimeType::StringPair));
		if (txt.section(':', 0, 0) == "vstplugin") { event->acceptProposedAction(); }
		else
		{
			event->ignore();
		}
	}
	else
	{
		event->ignore();
	}
}

void VestigeParameterControlsView::dropEvent(QDropEvent* _de)
{
	QString type = StringPairDrag::decodeKey(_de);
	QString value = StringPairDrag::decodeValue(_de);
	if (type == "vstplugin")
	{
		m_vi->loadFile(value);
		_de->accept();
		return;
	}
	_de->ignore();
}

void VestigeParameterControlsView::paintEvent(QPaintEvent*)
{
	m_vi->m_subWindow->setWindowTitle(m_vi->instrumentTrack()->name() + tr(" - VST plugin control"));
}

} // namespace lmms::gui