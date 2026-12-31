/*
 * SfzPlayerView.cpp - GUI for SfzPlayer
 *
 * Copyright (c) 2026 Keratin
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

#include "SfzPlayerView.h"

#include <QDropEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QListWidget>
#include <QLabel>
#include <QTextEdit>

#include "InstrumentView.h"
#include "Knob.h"
#include "LedCheckBox.h"
#include "PixmapButton.h"
#include "SfzPlayer.h"
#include "StringPairDrag.h"
#include "embed.h"
#include "ConfigManager.h"
#include "FileDialog.h"
#include "PathUtil.h"
#include "embed.h"
#include "InstrumentTrack.h"
#include "GuiApplication.h"
#include "MainWindow.h"

namespace lmms {

namespace gui {

SfzPlayerView::SfzPlayerView(SfzPlayer* instrument, QWidget* parent)
	: InstrumentView(instrument, parent)
	, m_instrument(instrument)
	, m_statusLabel(new QLabel(this))
	, m_generalInfoLabel(new QLabel(this))
	, m_switchKeysList(new QListWidget(this))
	, m_infoLabelsWidget(new QWidget(this))
	, m_controlsWidget(new QWidget(this))
	, m_knobLayout(new QGridLayout(m_controlsWidget))
	, m_logWindow(new QTextEdit(this))
{
	setAcceptDrops(true);
	setAutoFillBackground(true);

	setMaximumSize(QSize(10000, 10000));
	setMinimumSize(QSize(500, 250));

	auto layout1 = new QVBoxLayout(this);

	auto openFileButton = new QPushButton(embed::getIconPixmap("folder"), tr("Open SFZ File"), this);
	connect(openFileButton, &QPushButton::clicked, this, &SfzPlayerView::openFile);
	layout1->addWidget(openFileButton);

	layout1->addWidget(new QLabel("This SFZ Player is in beta! Not all opcodes are supported yet.", this));

	layout1->addWidget(m_statusLabel);

	layout1->addWidget(m_infoLabelsWidget);

	LedCheckBox* preloadAllSamplesCheck = new LedCheckBox("Preload All Samples", this, tr("Preload All Samples"), LedCheckBox::LedColor::Green);
	preloadAllSamplesCheck->setModel(&m_instrument->m_preloadAllSamplesModel);
	layout1->addWidget(preloadAllSamplesCheck);

	layout1->addWidget(m_generalInfoLabel);
	layout1->addWidget(m_switchKeysList);

	layout1->addWidget(m_controlsWidget);

	// Add a button to show the log to see parsing errors and other debug info
	// Copied from FrequencyShifterControlDialog.cpp
#if (QT_VERSION < QT_VERSION_CHECK(5,12,0))
	// Bug workaround: https://codereview.qt-project.org/c/qt/qtbase/+/225348
	using ::operator|;
#endif
	m_logWindow->setWindowTitle(tr("SFZ Player Log"));
	m_logWindow->setTextInteractionFlags(Qt::TextSelectableByKeyboard | Qt::TextSelectableByMouse);
	getGUI()->mainWindow()->addWindowedWidget(m_logWindow);
	m_logWindow->parentWidget()->setAttribute(Qt::WA_DeleteOnClose, false);

	auto logWindowButton = new QPushButton(tr("Show Log"), this);
	connect(logWindowButton, &QPushButton::clicked, [this]()
	{
		m_logWindow->show();
		m_logWindow->setText(m_instrument->m_logText);
	});
	layout1->addWidget(logWindowButton);

	// Whenever a new SFZ file is loaded, set the default CC values and update the info text
	connect(m_instrument, &SfzPlayer::fileLoaded, [this](){ onFileLoaded(); }); // this lambda is so bad, but it doesn't work as a slot for some reason

	// Instead of sending a signal from the plugin every time a note is pressed (that seemed to cause odd crashes), simply update things periodically
	connect(getGUI()->mainWindow(), SIGNAL(periodicUpdate()), this, SLOT(periodicUpdate()));

	onFileLoaded();

	update();
}


void SfzPlayerView::onFileLoaded()
{
	// Remove any old knobs
	delete m_controlsWidget;
	m_controlsWidget = new QWidget(this);
	m_knobLayout = new QGridLayout(m_controlsWidget);
	layout()->addWidget(m_controlsWidget);

	// Initialize new knobs
	int activeControlCount = 0;
	for (int i = 0; i < NumMidiCCs; ++i)
	{
		// Only add a knob if the control is actually used
		if (m_instrument->m_controlsConfig.activeMidiCCs().at(i))
		{
			const QString& controlLabel = m_instrument->m_controlsConfig.m_label_cc.at(i).value_or(tr("CC %1").arg(i));
			auto ccKnob = new Knob(KnobType::Bright26, controlLabel, m_controlsWidget);
			ccKnob->setModel(m_instrument->m_parentTrack->midiCCModel(i));
			m_knobLayout->addWidget(ccKnob, activeControlCount / 8, activeControlCount % 8);
			activeControlCount++;
		}
	}
	// If we are using midi CC's make sure to enable them in the instrument track
	if (activeControlCount > 0)
	{
		m_instrument->m_parentTrack->midiCCEnableModel()->setValue(true, true);
	}

	// Update the switch key list
	QStringList switchKeyLabels;
	for (const auto& [key, info] : m_instrument->m_controlsConfig.switchKeyInfo())
	{
		QString label = QString("- %1 %2 [range: %3 - %4]")
			.arg(keyNumToString(key))
			.arg(info.swLabel)
			.arg(keyNumToString(info.swLokey))
			.arg(keyNumToString(info.swHikey));
		if (info.swDefault != std::nullopt)
		{
			label += QString(" default: %1").arg(keyNumToString(info.swDefault.value()));
		}
		switchKeyLabels.push_back(label);
	}

	m_switchKeysList->clear();
	if (switchKeyLabels.size() > 0)
	{
		m_switchKeysList->addItems(switchKeyLabels);
	}
	else
	{
		m_switchKeysList->setVisible(false);
	}

	// Update the log window
	m_logWindow->setText(m_instrument->m_logText);
}

void SfzPlayerView::periodicUpdate()
{
	if (!isVisible()) { return; }

	m_statusLabel->setText(m_instrument->m_statusText);

	// Update general info every frame, since when loading other SfzPlayers, the number of loaded samples changes. There might be a better way to do this.
	if (m_instrument->m_regionManager != nullptr)
	{
		m_generalInfoLabel->setText(
			QString("File: %1\nRegions: %2")
				.arg(QFileInfo(m_instrument->m_sfzFilePath).fileName())
				.arg(m_instrument->m_regionManager->allRegions().size())
		);
	}
}


void SfzPlayerView::openFile()
{
	auto openFileDialog = FileDialog(nullptr, QObject::tr("Open SFZ File"));
	if(m_instrument->m_sfzFilePath != "")
	{
		QString path = PathUtil::toAbsolute(m_instrument->m_sfzFilePath);
		openFileDialog.setDirectory(QFileInfo(path).absolutePath());
		openFileDialog.selectFile(QFileInfo(path).fileName());
	}
	else
	{
		openFileDialog.setDirectory(ConfigManager::inst()->sfzDir());
	}
	if (openFileDialog.exec() == QDialog::Accepted)
	{
		if (openFileDialog.selectedFiles().isEmpty()) { return; }
		m_instrument->loadFile(openFileDialog.selectedFiles()[0]);
	}
}


void SfzPlayerView::dragEnterEvent(QDragEnterEvent* dee)
{
	QString value = StringPairDrag::decodeValue(dee);
	if (value.endsWith(".sfz")) 
	{
		dee->accept();
		return;
	}
	dee->ignore();
}

void SfzPlayerView::dropEvent(QDropEvent* de)
{
	QString value = StringPairDrag::decodeValue(de);
	if (value.endsWith(".sfz")) 
	{
		de->accept();
		m_instrument->loadFile(value);
		return;
	}
	de->ignore();
}

} // namespace gui
} // namespace lmms
