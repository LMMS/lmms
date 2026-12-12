/*
 * VestigeView.cpp - instrument VeSTige for hosting VST-plugins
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

#include "VestigeView.h"

#include <QDragEnterEvent>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>

#include "AudioEngine.h"
#include "Clipboard.h"
#include "ConfigManager.h"
#include "Engine.h"
#include "FileDialog.h"
#include "FontHelper.h"
#include "InstrumentTrack.h"
#include "TextFloat.h"
#include "VestigeParameterControlsView.h"
#include "Midi.h"
#include "MidiEvent.h"
#include "PathUtil.h"
#include "PixmapButton.h"
#include "StringPairDrag.h"
#include "Vestige.h"
#include "VstPlugin.h"
#include "embed.h"

namespace lmms::gui {

VestigeView::VestigeView(Vestige* instrument, QWidget* parent)
	: InstrumentViewFixedSize(instrument, parent)
	, lastPosInMenu(0)
{
	m_openPluginButton = new PixmapButton(this, "");
	m_openPluginButton->setCheckable(false);
	m_openPluginButton->setCursor(Qt::PointingHandCursor);
	m_openPluginButton->move(216, 81);
	m_openPluginButton->setActiveGraphic(PLUGIN_NAME::getIconPixmap("select_file_active"));
	m_openPluginButton->setInactiveGraphic(PLUGIN_NAME::getIconPixmap("select_file"));
	connect(m_openPluginButton, SIGNAL(clicked()), this, SLOT(openPlugin()));
	m_openPluginButton->setToolTip(tr("Open VST plugin"));

	m_managePluginButton = new PixmapButton(this, "");
	m_managePluginButton->setCheckable(false);
	m_managePluginButton->setCursor(Qt::PointingHandCursor);
	m_managePluginButton->move(216, 101);
	m_managePluginButton->setActiveGraphic(PLUGIN_NAME::getIconPixmap("controls_active"));
	m_managePluginButton->setInactiveGraphic(PLUGIN_NAME::getIconPixmap("controls"));
	connect(m_managePluginButton, SIGNAL(clicked()), this, SLOT(managePlugin()));
	m_managePluginButton->setToolTip(tr("Control VST plugin from LMMS host"));

	m_openPresetButton = new PixmapButton(this, "");
	m_openPresetButton->setCheckable(false);
	m_openPresetButton->setCursor(Qt::PointingHandCursor);
	m_openPresetButton->move(200, 224);
	m_openPresetButton->setActiveGraphic(embed::getIconPixmap("project_open", 20, 20));
	m_openPresetButton->setInactiveGraphic(embed::getIconPixmap("project_open", 20, 20));
	connect(m_openPresetButton, SIGNAL(clicked()), this, SLOT(openPreset()));
	m_openPresetButton->setToolTip(tr("Open VST plugin preset"));

	m_rolLPresetButton = new QPushButton(this);
	m_rolLPresetButton->setObjectName("btn-stepper-left");
	m_rolLPresetButton->setCursor(Qt::PointingHandCursor);
	m_rolLPresetButton->move(190, 201);
	connect(m_rolLPresetButton, SIGNAL(clicked()), this, SLOT(previousProgram()));
	m_rolLPresetButton->setToolTip(tr("Previous (-)"));

	m_rolLPresetButton->setShortcut(Qt::Key_Minus);

	m_savePresetButton = new PixmapButton(this, "");
	m_savePresetButton->setCheckable(false);
	m_savePresetButton->setCursor(Qt::PointingHandCursor);
	m_savePresetButton->move(224, 224);
	m_savePresetButton->setActiveGraphic(embed::getIconPixmap("project_save", 20, 20));
	m_savePresetButton->setInactiveGraphic(embed::getIconPixmap("project_save", 20, 20));
	connect(m_savePresetButton, SIGNAL(clicked()), this, SLOT(savePreset()));
	m_savePresetButton->setToolTip(tr("Save preset"));

	m_rolRPresetButton = new QPushButton(this);
	m_rolRPresetButton->setObjectName("btn-stepper-right");
	m_rolRPresetButton->setCursor(Qt::PointingHandCursor);
	m_rolRPresetButton->move(209, 201);
	connect(m_rolRPresetButton, SIGNAL(clicked()), this, SLOT(nextProgram()));
	m_rolRPresetButton->setToolTip(tr("Next (+)"));

	m_rolRPresetButton->setShortcut(Qt::Key_Plus);

	m_selPresetButton = new QPushButton(this);
	m_selPresetButton->setObjectName("btn-stepper-down");
	m_selPresetButton->setCursor(Qt::PointingHandCursor);
	m_selPresetButton->move(228, 201);

	auto menu = new QMenu;

	connect(menu, SIGNAL(aboutToShow()), this, SLOT(updateMenu()));

	m_selPresetButton->setMenu(menu);

	m_toggleGUIButton = new QPushButton(tr("Show/hide GUI"), this);
	m_toggleGUIButton->setGeometry(20, 130, 200, 24);
	m_toggleGUIButton->setIcon(embed::getIconPixmap("zoom"));
	m_toggleGUIButton->setFont(adjustedToPixelSize(m_toggleGUIButton->font(), LARGE_FONT_SIZE));
	connect(m_toggleGUIButton, SIGNAL(clicked()), this, SLOT(toggleGUI()));

	auto note_off_all_btn = new QPushButton(tr("Turn off all "
											   "notes"),
		this);
	note_off_all_btn->setGeometry(20, 160, 200, 24);
	note_off_all_btn->setIcon(embed::getIconPixmap("stop"));
	note_off_all_btn->setFont(adjustedToPixelSize(note_off_all_btn->font(), LARGE_FONT_SIZE));
	connect(note_off_all_btn, SIGNAL(clicked()), this, SLOT(noteOffAll()));

	setAcceptDrops(true);
}

void VestigeView::managePlugin()
{
	if (instrument()->m_plugin != nullptr && instrument()->m_subWindow == nullptr)
	{
		instrument()->p_subWindow = new VestigeParameterControlsView(instrument(), parentWidget());
	}
	else if (instrument()->m_subWindow != nullptr)
	{
		if (instrument()->m_subWindow->widget()->isVisible() == false)
		{
			instrument()->m_scrollArea->show();
			instrument()->m_subWindow->show();
		}
		else
		{
			instrument()->m_scrollArea->hide();
			instrument()->m_subWindow->hide();
		}
	}
}

void VestigeView::updateMenu()
{

	// get all presets -
	if (instrument()->m_plugin != nullptr)
	{
		instrument()->m_plugin->loadProgramNames();
		QWidget::update();

		QString str = instrument()->m_plugin->allProgramNames();

		QStringList list1 = str.split("|");

		QMenu* to_menu = m_selPresetButton->menu();
		to_menu->clear();

		QVector<QAction*> presetActions(list1.size());

		for (int i = 0; i < list1.size(); i++)
		{
			presetActions[i] = new QAction(this);
			connect(presetActions[i], SIGNAL(triggered()), this, SLOT(selPreset()));

			presetActions[i]->setText(QString("%1. %2").arg(QString::number(i + 1), list1.at(i)));
			presetActions[i]->setData(i);
			if (i == lastPosInMenu) { presetActions[i]->setIcon(embed::getIconPixmap("sample_file", 16, 16)); }
			else
				presetActions[i]->setIcon(embed::getIconPixmap("edit_copy", 16, 16));
			to_menu->addAction(presetActions[i]);
		}
	}
}

Vestige* VestigeView::instrument()
{
	return castModel<Vestige>();
}

void VestigeView::openPlugin()
{
	FileDialog ofd(nullptr, tr("Open VST plugin"));

	// set filters
	QStringList types;
#if defined(LMMS_BUILD_WIN32)
	types << tr("VST2 files (*.dll)");
#elif defined(LMMS_BUILD_LINUX)
#if defined(LMMS_HAVE_VST_32) || defined(LMMS_HAVE_VST_64)
	types << tr("All VST files (*.dll *.so)") << tr("Windows VST2 files (*.dll)");
#endif
	types << tr("LinuxVST files (*.so)");
#endif

	ofd.setNameFilters(types);

	if (instrument()->m_pluginDLL != "")
	{
		QString f = PathUtil::toAbsolute(instrument()->m_pluginDLL);
		ofd.setDirectory(QFileInfo(f).absolutePath());
		ofd.selectFile(QFileInfo(f).fileName());
	}
	else
	{
		ofd.setDirectory(ConfigManager::inst()->vstDir());
	}

	if (ofd.exec() == QDialog::Accepted)
	{
		if (ofd.selectedFiles().isEmpty()) { return; }
		Engine::audioEngine()->requestChangeInModel();

		if (instrument()->p_subWindow != nullptr)
		{
			delete instrument()->p_subWindow;
			instrument()->p_subWindow = nullptr;
		}

		const auto loadMessage = std::unique_ptr<TextFloat>{gui::TextFloat::displayMessage(tr("Loading plugin"),
			tr("Please wait while loading the VST plugin..."), PLUGIN_NAME::getIconPixmap("logo", 24, 24), 0)};
		instrument()->loadFile(ofd.selectedFiles()[0]);

		Engine::audioEngine()->doneChangeInModel();
		if (instrument()->m_plugin && instrument()->m_plugin->pluginWidget())
		{
			instrument()->m_plugin->pluginWidget()->setWindowIcon(PLUGIN_NAME::getIconPixmap("logo"));
		}
	}
}

void VestigeView::openPreset()
{

	if (instrument()->m_plugin != nullptr)
	{
		instrument()->m_plugin->openPreset();
		bool converted;
		QString str = instrument()->m_plugin->currentProgramName().section("/", 0, 0);
		if (str != "") lastPosInMenu = str.toInt(&converted, 10) - 1;
		QWidget::update();
	}
}

void VestigeView::savePreset()
{

	if (instrument()->m_plugin != nullptr)
	{
		instrument()->m_plugin->savePreset();
		/*    		bool converted;
					QString str = instrument()->m_plugin->presetString().section("/", 0, 0);
					if (str != "")
					lastPosInMenu = str.toInt(&converted, 10) - 1;
				QWidget::update();*/
	}
}

void VestigeView::nextProgram()
{

	if (instrument()->m_plugin != nullptr)
	{
		instrument()->m_plugin->rotateProgram(1);
		bool converted;
		QString str = instrument()->m_plugin->currentProgramName().section("/", 0, 0);
		if (str != "") lastPosInMenu = str.toInt(&converted, 10) - 1;
		QWidget::update();
	}
}

void VestigeView::previousProgram()
{

	if (instrument()->m_plugin != nullptr)
	{
		instrument()->m_plugin->rotateProgram(-1);
		bool converted;
		QString str = instrument()->m_plugin->currentProgramName().section("/", 0, 0);
		if (str != "") lastPosInMenu = str.toInt(&converted, 10) - 1;
		QWidget::update();
	}
}

void VestigeView::selPreset()
{
	auto action = qobject_cast<QAction*>(sender());
	if (action && instrument()->m_plugin != nullptr)
	{
		lastPosInMenu = action->data().toInt();
		instrument()->m_plugin->setProgram(action->data().toInt());
		QWidget::update();
	}
}

void VestigeView::toggleGUI()
{
	if (instrument() == nullptr || instrument()->m_plugin == nullptr) { return; }
	instrument()->m_plugin->toggleUI();
}

void VestigeView::noteOffAll()
{
	instrument()->m_pluginMutex.lock();
	if (instrument()->m_plugin != nullptr)
	{
		for (int key = 0; key <= MidiMaxKey; ++key)
		{
			instrument()->m_plugin->processMidiEvent(MidiEvent(MidiNoteOff, 0, key, 0), 0);
		}
	}
	instrument()->m_pluginMutex.unlock();
}

void VestigeView::dragEnterEvent(QDragEnterEvent* event)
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

void VestigeView::dropEvent(QDropEvent* event)
{
	QString type = StringPairDrag::decodeKey(event);
	QString value = StringPairDrag::decodeValue(event);
	if (type == "vstplugin")
	{
		instrument()->loadFile(value);
		event->accept();
		return;
	}
	event->ignore();
}

void VestigeView::paintEvent(QPaintEvent* event)
{
	QPainter p(this);

	static auto s_artwork = PLUGIN_NAME::getIconPixmap("artwork");
	p.drawPixmap(0, 0, s_artwork);

	QString plugin_name = (instrument()->m_plugin != nullptr) ? instrument()->m_plugin->name() /* + QString::number(
																 m_plugin->version() )*/
													  : tr("No VST plugin loaded");
	QFont f = p.font();
	f.setBold(true);
	p.setFont(adjustedToPixelSize(f, DEFAULT_FONT_SIZE));
	p.setPen(QColor(255, 255, 255));
	p.drawText(10, 100, plugin_name);

	p.setPen(QColor(50, 50, 50));
	p.drawText(10, 211, tr("Preset"));

	//	m_pluginMutex.lock();
	if (instrument()->m_plugin != nullptr)
	{
		p.setPen(QColor(0, 0, 0));
		f.setBold(false);
		p.setFont(adjustedToPixelSize(f, SMALL_FONT_SIZE));
		p.drawText(10, 114, tr("by ") + instrument()->m_plugin->vendorString());
		p.setPen(QColor(255, 255, 255));
		p.drawText(10, 225, instrument()->m_plugin->currentProgramName());
	}

	if (instrument()->m_subWindow != nullptr)
	{
		instrument()->m_subWindow->setWindowTitle(instrument()->instrumentTrack()->name() + tr(" - VST plugin control"));
	}
	//	m_pluginMutex.unlock();
}

} // namespace lmms::gui