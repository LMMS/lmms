/*
 * PatternClip.cpp - implementation of class PatternClip
 *
 * Copyright (c) 2004-2014 Tobias Doerffel <tobydox/at/users.sourceforge.net>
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
 
#include "PatternClip.h"
 
#include <QDomElement>
 
#include "Engine.h"
#include "PatternClipView.h"
#include "PatternStore.h"
#include "PatternTrack.h"

namespace lmms
{


PatternClip::PatternClip(Track* track) :
	Clip(track)
{
	bar_t t = Engine::patternStore()->lengthOfPattern(patternIndex());
	if( t > 0 )
	{
		saveJournallingState( false );
		changeLength( TimePos( t, 0 ) );
		restoreJournallingState();
	}
}

void PatternClip::saveSettings(QDomDocument& doc, QDomElement& element)
{
	element.setAttribute( "name", name() );
	if( element.parentNode().nodeName() == "clipboard" )
	{
		element.setAttribute( "pos", -1 );
	}
	else
	{
		element.setAttribute( "pos", startPosition() );
	}
	element.setAttribute( "len", length() );
	element.setAttribute("off", startTimeOffset());
	element.setAttribute( "muted", isMuted() );
	element.setAttribute("autoresize", QString::number(getAutoResize()));
	if (const auto& c = color())
	{
		element.setAttribute("color", c->name());
	}
}




void PatternClip::loadSettings(const QDomElement& element)
{
	setName( element.attribute( "name" ) );
	if( element.attribute( "pos" ).toInt() >= 0 )
	{
		movePosition( element.attribute( "pos" ).toInt() );
	}
	changeLength( element.attribute( "len" ).toInt() );
	setAutoResize(element.attribute("autoresize", "1").toInt());
	setStartTimeOffset(element.attribute("off").toInt());
	if (static_cast<bool>(element.attribute("muted").toInt()) != isMuted())
	{
		toggleMute();
	}
	
	// "usestyle", present and non-zero, meant "ignore any custom color and
	// use the track's default style"; it is never written by current code.
	// The saved color's own format (see Clip::colorFromSavedValue) tells us
	// how to parse it -- "usestyle" being absent is not a reliable sign that
	// the file is new enough to use the hex format.
	if (element.hasAttribute("color")
		&& (!element.hasAttribute("usestyle") || element.attribute("usestyle").toUInt() == 0))
	{
		setColor(Clip::colorFromSavedValue(element.attribute("color")));
	}
}



int PatternClip::patternIndex()
{
	return dynamic_cast<PatternTrack*>(getTrack())->patternIndex();
}



gui::ClipView* PatternClip::createView(gui::TrackView* tv)
{
	return new gui::PatternClipView(this, tv);
}


} // namespace lmms
