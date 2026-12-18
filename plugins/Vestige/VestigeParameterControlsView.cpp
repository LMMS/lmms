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
#include "MainWindow.h"
#include "StringPairDrag.h"
#include "SubWindow.h"
#include "Vestige.h"
#include "VstPlugin.h"
#include "embed.h"

namespace lmms::gui {

VestigeParameterControlsView::VestigeParameterControlsView(Vestige* vestigeInstrument, QWidget* parent)
	: InstrumentViewFixedSize(vestigeInstrument, parent)
{
	m_scrollArea = new QScrollArea(this);
	widget = new QWidget(this);
	l = new QGridLayout(this);

	m_subWindow = getGUI()->mainWindow()->addWindowedWidget(m_scrollArea);
	m_scrollArea->setFixedWidth(960);
	m_scrollArea->setMinimumHeight(300);
	m_subWindow->setWindowTitle(instrument()->instrumentTrack()->name() + tr(" - VST plugin control"));
	m_subWindow->setWindowIcon(PLUGIN_NAME::getIconPixmap("logo"));
	m_subWindow->setAttribute(Qt::WA_DeleteOnClose, false);

	l->setContentsMargins(20, 10, 10, 10);
	l->setVerticalSpacing(10);
	l->setHorizontalSpacing(23);

	m_syncButton = new QPushButton(tr("VST Sync"), this);
	connect(m_syncButton, &QPushButton::clicked, this, &VestigeParameterControlsView::syncParameters);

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

	instrument()->reloadParameters();
	m_vstKnobs.resize(instrument()->numParameters());

	for (int i = 0; i < instrument()->numParameters(); i++)
	{
		const auto name = instrument()->parameter(i)->displayName();
		m_vstKnobs[i] = new VstPluginKnob{instrument()->plugin(), i, name, this};
		m_vstKnobs[i]->setModel(instrument()->parameter(i));
	}

	int i = 0;
	for (int lrow = 1; lrow < (int(instrument()->numParameters() / 10) + 1) + 1; lrow++)
	{
		for (int lcolumn = 0; lcolumn < 10; lcolumn++)
		{
			if (i < instrument()->numParameters()) { l->addWidget(m_vstKnobs[i], lrow, lcolumn, Qt::AlignCenter); }
			i++;
		}
	}

	l->setRowStretch((int(instrument()->numParameters() / 10) + 1), 1);
	l->setColumnStretch(10, 1);

	widget->setLayout(l);
	widget->setAutoFillBackground(true);

	m_scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
	m_scrollArea->setPalette(QApplication::palette(m_scrollArea));
	m_scrollArea->setMinimumHeight(64);
	m_scrollArea->setWidget(widget);
}

void VestigeParameterControlsView::closeWindow()
{
	m_subWindow->hide();
}

void VestigeParameterControlsView::toggleView()
{
	if (!m_subWindow->widget()->isVisible())
	{
		m_scrollArea->show();
		m_subWindow->show();
	}
	else
	{
		m_scrollArea->hide();
		m_subWindow->hide();
	}
}

void VestigeParameterControlsView::displayAutomatedOnly()
{
	bool isAuto = QString::compare(m_displayAutomatedOnly->text(), tr("Automated")) == 0;

	for (int i = 0; i < instrument()->numParameters(); i++)
	{
		if (!(instrument()->parameter(i)->isAutomated() || instrument()->parameter(i)->controllerConnection()))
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
	for (int i = 0; i < instrument()->numParameters(); i++)
	{
		delete m_vstKnobs[i];
	}

	delete m_subWindow;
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
		instrument()->loadFile(value);
		_de->accept();
		return;
	}
	_de->ignore();
}

void VestigeParameterControlsView::paintEvent(QPaintEvent*)
{
	m_subWindow->setWindowTitle(instrument()->instrumentTrack()->name() + tr(" - VST plugin control"));
}

Vestige* VestigeParameterControlsView::instrument()
{
	return castModel<Vestige>();
}

void VestigeParameterControlsView::syncParameters()
{
	instrument()->reloadParameters();
	assert(m_vstKnobs.size() == instrument()->numParameters());

	for (int i = 0; i < instrument()->numParameters(); ++i)
	{
		const auto parameter = instrument()->parameter(i);
		m_vstKnobs[i]->setModel(parameter);
		m_vstKnobs[i]->setLabel(parameter->displayName());
	}
}

} // namespace lmms::gui
