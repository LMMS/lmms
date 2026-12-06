/*
 * InstrumentMidiIOView.cpp - MIDI-IO-View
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

#include <QScrollArea>
#include <QToolButton>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include "InstrumentMidiIOView.h"
#include "MidiPortMenu.h"
#include "AudioEngine.h"
#include "ComboBox.h"
#include "Engine.h"
#include "embed.h"
#include "GroupBox.h"
#include "LcdSpinBox.h"
#include "MidiClient.h"

namespace lmms::gui
{


InstrumentMidiIOView::InstrumentMidiIOView( QWidget* parent ) :
	QWidget( parent ),
	ModelView( nullptr, this ),
	m_rpBtn( nullptr ),
	m_wpBtn( nullptr )
{
	// With the addition of MPE, the midi IO tab is too tall for the normal fixed-size instrument views,
	// so we put it in a scroll area to allow it to shrink a bit.
	auto* scrollArea = new QScrollArea;
	scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
	scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scrollArea->setFrameStyle(QFrame::NoFrame);
	// Widget to contain the actual contents of the scroll area
	auto* scrollWidget = new QWidget(this);
	scrollWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

	auto layout = new QVBoxLayout(scrollWidget);
	layout->setContentsMargins(5, 5, 5, 5);
	m_midiInputGroupBox = new GroupBox( tr( "ENABLE MIDI INPUT" ) );
	layout->addWidget( m_midiInputGroupBox );
	scrollWidget->setLayout(layout);

	auto midiInputLayout = new QHBoxLayout(m_midiInputGroupBox);
	midiInputLayout->setContentsMargins( 8, 18, 8, 8 );
	midiInputLayout->setSpacing( 4 );

	m_inputChannelSpinBox = new LcdSpinBox( 2, m_midiInputGroupBox );
	m_inputChannelSpinBox->addTextForValue( 0, "--" );
	/*: This string must be be short, its width must be less than
	 *  width of LCD spin-box of two digits */
	m_inputChannelSpinBox->setLabel( tr( "CHAN" ) );
	m_inputChannelSpinBox->setEnabled( false );
	midiInputLayout->addWidget( m_inputChannelSpinBox );

	m_fixedInputVelocitySpinBox = new LcdSpinBox( 3, m_midiInputGroupBox );
	m_fixedInputVelocitySpinBox->addTextForValue( -1, "---" );
	/*: This string must be be short, its width must be less than
	 *  width of LCD spin-box of three digits */
	m_fixedInputVelocitySpinBox->setLabel( tr( "VELOC" ) );
	m_fixedInputVelocitySpinBox->setEnabled( false );
	midiInputLayout->addWidget( m_fixedInputVelocitySpinBox );
	midiInputLayout->addStretch();

	connect( m_midiInputGroupBox->ledButton(), SIGNAL(toggled(bool)),
			m_inputChannelSpinBox, SLOT(setEnabled(bool)));
	connect( m_midiInputGroupBox->ledButton(), SIGNAL(toggled(bool)),
		m_fixedInputVelocitySpinBox, SLOT(setEnabled(bool)));



	m_midiOutputGroupBox = new GroupBox( tr( "ENABLE MIDI OUTPUT" ) );
	layout->addWidget( m_midiOutputGroupBox );

	auto midiOutputLayout = new QHBoxLayout(m_midiOutputGroupBox);
	midiOutputLayout->setContentsMargins( 8, 18, 8, 8 );
	midiOutputLayout->setSpacing( 4 );

	m_outputChannelSpinBox = new LcdSpinBox( 2, m_midiOutputGroupBox );
	m_outputChannelSpinBox->addTextForValue( 0, "--" );
	/*: This string must be be short, its width must be less than
	 *  width of LCD spin-box of two digits */
	m_outputChannelSpinBox->setLabel( tr( "CHAN" ) );
	midiOutputLayout->addWidget( m_outputChannelSpinBox );

	m_fixedOutputVelocitySpinBox = new LcdSpinBox( 3, m_midiOutputGroupBox );
	m_fixedOutputVelocitySpinBox->addTextForValue( -1, "---" );
	/*: This string must be be short, its width must be less than
	 *  width of LCD spin-box of three digits */
	m_fixedOutputVelocitySpinBox->setLabel( tr( "VELOC" ) );
	m_fixedOutputVelocitySpinBox->setEnabled( false );
	midiOutputLayout->addWidget( m_fixedOutputVelocitySpinBox );

	m_outputProgramSpinBox = new LcdSpinBox( 3, m_midiOutputGroupBox );
	/*: This string must be be short, its width must be less than the
	 *  width of LCD spin-box of three digits */
	m_outputProgramSpinBox->setLabel( tr( "PROG" ) );
	m_outputProgramSpinBox->setEnabled( false );
	midiOutputLayout->addWidget( m_outputProgramSpinBox );

	m_fixedOutputNoteSpinBox = new LcdSpinBox( 3, m_midiOutputGroupBox );
	m_fixedOutputNoteSpinBox->addTextForValue( -1, "---" );
	/*: This string must be be short, its width must be less than
	 *  width of LCD spin-box of three digits */
	m_fixedOutputNoteSpinBox->setLabel( tr( "NOTE" ) );
	m_fixedOutputNoteSpinBox->setEnabled( false );
	midiOutputLayout->addWidget( m_fixedOutputNoteSpinBox );
	midiOutputLayout->addStretch();

	connect(m_midiOutputGroupBox->ledButton(), &PixmapButton::toggled,
		m_fixedOutputVelocitySpinBox, &LcdSpinBox::setEnabled);
	connect(m_midiOutputGroupBox->ledButton(), &PixmapButton::toggled,
		m_outputProgramSpinBox, &LcdSpinBox::setEnabled);
	connect(m_midiOutputGroupBox->ledButton(), &PixmapButton::toggled,
		m_fixedOutputNoteSpinBox, &LcdSpinBox::setEnabled);

	if( !Engine::audioEngine()->midiClient()->isRaw() )
	{
		m_rpBtn = new QToolButton;
		m_rpBtn->setMinimumSize( 32, 32 );
		m_rpBtn->setText( tr( "MIDI devices to receive MIDI events from" ) );
		m_rpBtn->setIcon( embed::getIconPixmap( "piano" ) );
		m_rpBtn->setPopupMode( QToolButton::InstantPopup );
		midiInputLayout->insertSpacing( 0, 4 );
		midiInputLayout->insertWidget( 0, m_rpBtn );

		m_wpBtn = new QToolButton;
		m_wpBtn->setMinimumSize( 32, 32 );
		m_wpBtn->setText( tr( "MIDI devices to send MIDI events to" ) );
		m_wpBtn->setIcon( embed::getIconPixmap( "piano" ) );
		m_wpBtn->setPopupMode( QToolButton::InstantPopup );
		midiOutputLayout->insertSpacing( 0, 4 );
		midiOutputLayout->insertWidget( 0, m_wpBtn );
	}



	m_MPEGroupBox = new GroupBox(tr("ENABLE MPE"));
	m_MPEGroupBox->ledButton()->setToolTip(tr("MIDI Polyphonic Expression (MPE) automatically routes incoming notes to separate MIDI channels to allow per-note pitch bending/pressure/timbre control"));
	layout->addWidget(m_MPEGroupBox);

	auto mpeLayout = new QHBoxLayout(m_MPEGroupBox);
	mpeLayout->setContentsMargins(8, 18, 8, 8);
	mpeLayout->setSpacing(4);

	m_MPELowerZoneChannelsSpinBox = new LcdSpinBox(2, m_MPEGroupBox);
	m_MPELowerZoneChannelsSpinBox->addTextForValue(1, "--");
	m_MPELowerZoneChannelsSpinBox->setLabel(tr("LOWER"));
	m_MPELowerZoneChannelsSpinBox->setToolTip(tr("Number of channels to use for the upper zone, counting from 0"));
	mpeLayout->addWidget( m_MPELowerZoneChannelsSpinBox );

	m_MPEUpperZoneChannelsSpinBox = new LcdSpinBox(2, m_MPEGroupBox);
	m_MPEUpperZoneChannelsSpinBox->addTextForValue(1, "--");
	m_MPEUpperZoneChannelsSpinBox->setLabel(tr("UPPER"));
	m_MPEUpperZoneChannelsSpinBox->setToolTip(tr("Number of channels to use for the upper zone, counting back from 16"));
	mpeLayout->addWidget(m_MPEUpperZoneChannelsSpinBox);

	m_MPEPitchRangeSpinBox = new LcdSpinBox(2, m_MPEGroupBox);
	m_MPEPitchRangeSpinBox->setLabel(tr("RANGE"));
	m_MPEPitchRangeSpinBox->setToolTip(tr("Pitch bend range for all member channels, in semitones"));
	mpeLayout->addWidget(m_MPEPitchRangeSpinBox);

	m_MPEZoneComboBox = new ComboBox(m_MPEGroupBox);
	m_MPEZoneComboBox->setFixedSize(64, ComboBox::DEFAULT_HEIGHT);
	m_MPEZoneComboBox->setToolTip(tr("Zone selection"));
	mpeLayout->addWidget(m_MPEZoneComboBox);

	mpeLayout->addStretch();


	auto baseVelocityGroupBox = new GroupBox(tr("VELOCITY MAPPING"));
	baseVelocityGroupBox->setLedButtonShown(false);
	layout->addWidget( baseVelocityGroupBox );

	auto baseVelocityLayout = new QVBoxLayout(baseVelocityGroupBox);
	baseVelocityLayout->setContentsMargins( 8, 18, 8, 8 );
	baseVelocityLayout->setSpacing( 6 );

	m_baseVelocitySpinBox = new LcdSpinBox( 3, baseVelocityGroupBox );
	m_baseVelocitySpinBox->setLabel(tr("MIDI VELOCITY"));
	m_baseVelocitySpinBox->setToolTip(tr("MIDI notes at this velocity correspond to 100% note velocity."));
	baseVelocityLayout->addWidget( m_baseVelocitySpinBox );

	layout->addStretch();

	// Add the container widget to the scroll area to make all the contents scroll
	scrollArea->setWidget(scrollWidget);
	scrollArea->setWidgetResizable(true);

	// Layout to contain the scroll area
	auto mainLayout = new QVBoxLayout(this);
	mainLayout->addWidget(scrollArea);
	mainLayout->setContentsMargins(0, 0, 0, 0);
}





void InstrumentMidiIOView::modelChanged()
{
	auto mp = castModel<MidiPort>();

	m_midiInputGroupBox->setModel( &mp->m_readableModel );
	m_inputChannelSpinBox->setModel( &mp->m_inputChannelModel );
	m_fixedInputVelocitySpinBox->setModel( &mp->m_fixedInputVelocityModel );

	m_midiOutputGroupBox->setModel( &mp->m_writableModel );
	m_outputChannelSpinBox->setModel( &mp->m_outputChannelModel );
	m_fixedOutputVelocitySpinBox->setModel( &mp->m_fixedOutputVelocityModel );
	m_fixedOutputNoteSpinBox->setModel( &mp->m_fixedOutputNoteModel );
	m_outputProgramSpinBox->setModel( &mp->m_outputProgramModel );

	m_MPEGroupBox->setModel(&mp->m_MPEModel);
	m_MPELowerZoneChannelsSpinBox->setModel(&mp->m_MPELowerZoneChannelsModel);
	m_MPEUpperZoneChannelsSpinBox->setModel(&mp->m_MPEUpperZoneChannelsModel);
	m_MPEPitchRangeSpinBox->setModel(&mp->m_MPEPitchRangeModel);
	m_MPEZoneComboBox->setModel(&mp->m_MPEZoneModel);

	m_baseVelocitySpinBox->setModel( &mp->m_baseVelocityModel );

	if( m_rpBtn )
	{
		m_rpBtn->setMenu( mp->m_readablePortsMenu );
	}
	if( m_wpBtn )
	{
		m_wpBtn->setMenu( mp->m_writablePortsMenu );
	}
}


} // namespace lmms::gui
