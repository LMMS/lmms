/*
 * SendButtonIndicator.cpp
 *
 * Copyright (c) 2014-Present Tobias Junghans <tobydox/at/veyon/dot/io> et al; see doc/CONTRIBUTORS.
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

#include "SendButtonIndicator.h"

#include "Engine.h"
#include "Mixer.h"
#include "MixerChannelView.h"
#include "MixerView.h"

namespace lmms::gui
{

SendButtonIndicator:: SendButtonIndicator(QWidget* parent, MixerChannelView* owner, MixerView* mv) :
	QLabel(parent),
	m_parent(owner),
	m_mv(mv)
{
	// don't do any initializing yet, because the MixerView and MixerChannelView
	// that were passed to this constructor are not done with their constructors
	// yet.
	setPixmap(m_qpmOff);
}

void SendButtonIndicator::mousePressEvent(QMouseEvent* e)
{
	Mixer* mix = Engine::mixer();
	int from = m_mv->currentMixerChannel()->channelIndex();
	int to = m_parent->channelIndex();
	FloatModel* sendModel = mix->channelSendModel(from, to);
	if (sendModel == nullptr)
	{
		// not sending. create a mixer send.
		mix->createChannelSend(from, to);
	}
	else
	{
		// sending. delete the mixer send.
		mix->deleteChannelSend(from, to);
	}

	m_mv->updateMixerChannel(m_parent->channelIndex());
	updateLightStatus();
}

FloatModel* SendButtonIndicator::getSendModel()
{
	Mixer* mix = Engine::mixer();
	return mix->channelSendModel(m_mv->currentMixerChannel()->channelIndex(), m_parent->channelIndex());
}

void SendButtonIndicator::updateLightStatus()
{
	setPixmap(!getSendModel() ? m_qpmOff : m_qpmOn);
}


} // namespace lmms::gui
