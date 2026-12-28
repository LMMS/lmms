/*
 * SampleClip.cpp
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
 
#include "SampleClip.h"

#include <QDomElement>
#include <QFileInfo>

#include "PatternStore.h"
#include "PathUtil.h"
#include "SampleCache.h"
#include "SampleClipView.h"
#include "SampleTrack.h"
#include "Song.h"
#include "lmms_math.h"

namespace lmms
{

SampleClip::SampleClip(Track* track)
	: Clip(track)
	, m_sampleBuffer(SampleBuffer::emptyBuffer())
{
	saveJournallingState( false );
	setSampleFile( "" );
	restoreJournallingState();

	// we need to receive bpm-change-events, because then we have to
	// change length of this Clip
	connect(Engine::getSong(), &Song::tempoChanged, this, &SampleClip::tempoChanged, Qt::DirectConnection);
	connect(Engine::getSong(), &Song::timeSignatureChanged, this, &SampleClip::updateLength);

	//playbutton clicked or space key / on Export Song set isPlaying to false
	connect( Engine::getSong(), SIGNAL(playbackStateChanged()),
			this, SLOT(playbackPositionChanged()), Qt::DirectConnection );
	//care about loops and jumps
	connect(Engine::getSong(), &Song::playbackPositionJumped,
			this, &SampleClip::playbackPositionChanged, Qt::DirectConnection);
	//care about mute Clips
	connect( this, SIGNAL(dataChanged()), this, SLOT(playbackPositionChanged()));
	//care about mute track
	connect( getTrack()->getMutedModel(), SIGNAL(dataChanged()),
			this, SLOT(playbackPositionChanged()), Qt::DirectConnection );
	//care about Clip position
	connect( this, SIGNAL(positionChanged()), this, SLOT(updateTrackClips()));

	connect(this, &SampleClip::lengthChanged, this, &SampleClip::updateTrackClips);
	connect(this, &SampleClip::wasReversed, this, &SampleClip::updateTrackClips);

	updateTrackClips();
}

SampleClip::SampleClip(const SampleClip& orig) :
	Clip(orig),
	m_sampleBuffer(orig.m_sampleBuffer),
	m_sampleThumbnailCache(orig.m_sampleThumbnailCache),
	m_startFrameOffset(orig.m_startFrameOffset),
	m_isPlaying(orig.m_isPlaying),
	m_isReversed(orig.m_isReversed)
{
	saveJournallingState( false );
	setSampleFile( "" );
	restoreJournallingState();

	if (orig.m_nameSet) { setName(orig.getName()); }

	// we need to receive bpm-change-events, because then we have to
	// change length of this Clip
	connect(Engine::getSong(), &Song::tempoChanged, this, &SampleClip::tempoChanged, Qt::DirectConnection);
	connect( Engine::getSong(), SIGNAL(timeSignatureChanged(int,int)),
					this, SLOT(updateLength()));

	//playbutton clicked or space key / on Export Song set isPlaying to false
	connect( Engine::getSong(), SIGNAL(playbackStateChanged()),
			this, SLOT(playbackPositionChanged()), Qt::DirectConnection );
	//care about loops and jumps
	connect(Engine::getSong(), &Song::playbackPositionJumped,
			this, &SampleClip::playbackPositionChanged, Qt::DirectConnection);
	//care about mute Clips
	connect( this, SIGNAL(dataChanged()), this, SLOT(playbackPositionChanged()));
	//care about mute track
	connect( getTrack()->getMutedModel(), SIGNAL(dataChanged()),
			this, SLOT(playbackPositionChanged()), Qt::DirectConnection );
	//care about Clip position
	connect( this, SIGNAL(positionChanged()), this, SLOT(updateTrackClips()));

	connect(this, &SampleClip::lengthChanged, this, &SampleClip::updateTrackClips);
	connect(this, &SampleClip::wasReversed, this, &SampleClip::updateTrackClips);

	updateTrackClips();
}




SampleClip::~SampleClip()
{
	auto sampletrack = dynamic_cast<SampleTrack*>(getTrack());
	if ( sampletrack )
	{
		sampletrack->updateClips();
	}
}




void SampleClip::changeLength( const TimePos & _length )
{
	Clip::changeLength(std::max(static_cast<int>(_length), 1));
}



QString SampleClip::sampleFile() const
{
	return PathUtil::toShortestRelative(PathUtil::pathToQString(m_sampleBuffer->path()));
}

bool SampleClip::hasSampleFileLoaded(const QString & filename) const
{
	return m_sampleBuffer->path() == PathUtil::stringToPath(PathUtil::toAbsolute(filename));
}

void SampleClip::setSampleBuffer(SampleBuffer buffer)
{
	{
		const auto guard = Engine::audioEngine()->requestChangesGuard();
		m_sampleBuffer = std::make_shared<SampleBuffer>(std::move(buffer));
	}

	m_sampleThumbnailCache = std::make_shared<SampleThumbnailCache>(*m_sampleBuffer);

	updateLength();
	emit sampleChanged();
	Engine::getSong()->setModified();
}

QString SampleClip::getName() const
{
	return m_name;
}

const QString& SampleClip::getNameRef() const
{
	return m_name;
}

void SampleClip::setSampleFile(const QString& sf)
{
	if (sf.isEmpty())
	{
		// If there is no sample, make the clip a bar long
		float nom = Engine::getSong()->getTimeSigModel().getNumerator();
		float den = Engine::getSong()->getTimeSigModel().getDenominator();
		changeLength(DefaultTicksPerBar * (nom / den));
		return;
	}
	else
	{
		const auto path = PathUtil::stringToPath(PathUtil::toAbsolute(sf));

		// TODO: Return an error value back to the caller (via std::expected or our own polyfill)
		auto buffer = SampleCache::instance().fetchBuffer(path);
		if (!buffer) { return; }

		// TODO: Return an error value back to the caller (via std::expected or our own polyfill)
		auto thumbnailCache = SampleCache::instance().fetchThumbnailCache(path);
		if (!thumbnailCache) { return; }

		// Keep the trim of a manually resized clip
		if (getAutoResize()) { setStartTimeOffset(0); }

		{
			const auto guard = Engine::audioEngine()->requestChangesGuard();
			m_sampleBuffer = std::move(buffer);
		}

		m_sampleThumbnailCache = std::move(thumbnailCache);

		updateLength();
		fileChanged(PathUtil::pathToQString(m_sampleBuffer->path()));
	}

	emit sampleChanged();
	emit playbackPositionChanged();
}




void SampleClip::toggleRecord()
{
	m_recordModel.setValue( !m_recordModel.value() );
	emit dataChanged();
}




void SampleClip::playbackPositionChanged()
{
	Engine::audioEngine()->removePlayHandlesOfTypes( getTrack(), PlayHandle::Type::SamplePlayHandle );
	auto st = dynamic_cast<SampleTrack*>(getTrack());
	st->setPlayingClips( false );
}




void SampleClip::updateTrackClips()
{
	auto sampletrack = dynamic_cast<SampleTrack*>(getTrack());
	if( sampletrack)
	{
		sampletrack->updateClips();
	}
}

void SampleClip::updateLength()
{
	// If the clip has already been manually resized, don't automatically resize it.
	if (getAutoResize())
	{
		if (getTrack()->trackContainer() == Engine::patternStore())
		{
			changeLength(TimePos::ticksPerBar() * Engine::patternStore()->lengthOfPattern(getTrack()->getClipNum(this)));
			return;
		}
		changeLength(sampleLength());
		setStartTimeOffset(0);
	}

	emit sampleChanged();
}


void SampleClip::tempoChanged()
{
	Clip::setStartTimeOffset(std::round(1.0f * m_startFrameOffset / Engine::framesPerTick()));
	updateLength();
	emit sampleChanged();
}

void SampleClip::setStartTimeOffset(const TimePos& startTimeOffset)
{
	m_startFrameOffset = startTimeOffset * Engine::framesPerTick();
	Clip::setStartTimeOffset(startTimeOffset);
}


TimePos SampleClip::sampleLength() const
{
	return safeDivide(m_sampleBuffer->frames(), Engine::framesPerTick(m_sampleBuffer->sampleRate()));
}

void SampleClip::saveSettings( QDomDocument & _doc, QDomElement & _this )
{
	if( _this.parentNode().nodeName() == "clipboard" )
	{
		_this.setAttribute( "pos", -1 );
	}
	else
	{
		_this.setAttribute( "pos", startPosition() );
	}
	_this.setAttribute( "len", length() );
	_this.setAttribute( "muted", isMuted() );
	_this.setAttribute( "src", sampleFile() );
	_this.setAttribute( "off", startTimeOffset() );
	_this.setAttribute("autoresize", QString::number(getAutoResize()));
	if( sampleFile() == "" )
	{
		QString s;
		_this.setAttribute("data", m_sampleBuffer->toBase64());
	}

	_this.setAttribute("sample_rate", m_sampleBuffer->sampleRate());
	if (const auto& c = color())
	{
		_this.setAttribute("color", c->name());
	}
	if (m_isReversed)
	{
		_this.setAttribute("reversed", "true");
	}
	// TODO: start- and end-frame

	if (m_nameSet) // Only if it's changed from the filename
	{
		_this.setAttribute("name", m_name);
	}
}




void SampleClip::loadSettings( const QDomElement & _this )
{
	if( _this.attribute( "pos" ).toInt() >= 0 )
	{
		movePosition( _this.attribute( "pos" ).toInt() );
	}

	if (const auto srcFile = _this.attribute("src"); !srcFile.isEmpty())
	{
		if (QFileInfo(PathUtil::toAbsolute(srcFile)).exists())
		{
			setSampleFile(srcFile);
		}
		else { Engine::getSong()->collectError(QString("%1: %2").arg(tr("Sample not found"), srcFile)); }
	}

	if( sampleFile().isEmpty() && _this.hasAttribute( "data" ) )
	{
		const auto sampleRate = _this.hasAttribute("sample_rate") ? _this.attribute("sample_rate").toInt()
																  : Engine::audioEngine()->outputSampleRate();

		if (auto buffer = SampleBuffer::fromBase64(_this.attribute("data"), DEFAULT_CHANNELS, sampleRate))
		{
			setSampleBuffer(std::move(*buffer));
		}
		else
		{
			Engine::getSong()->collectError(tr("Failed to load Base64 sample"));
		}
	}

	changeLength( _this.attribute( "len" ).toInt() );
	setMuted( _this.attribute( "muted" ).toInt() );
	setStartTimeOffset( _this.attribute( "off" ).toInt() );

	/* Check if the clip has a user-defined length/offset to determine if we CAN enable autoresize.
	 *
	 * Fixes this bug:
	 * setAutoResize(true) does NOT immediatly change the length of the clip. If updateLength() is called later,
	 * like during a tempo change, the clip length will reset then. This happens on old projects that have no autoresize
	 * value, or projects that have been saved with an incorrect autoresize=1.
	 *
	 * TODO correct bug fix:
	 * Perform length check in getAutoResize() instead, and have setAutoResize() actually change the clip length.
	 * Though, this opens a can of compatibility worms when it comes to the Pattern editor...
	 */
	bool hasDefaultLength = startTimeOffset() == 0 && length() == sampleLength();
	setAutoResize(hasDefaultLength ? _this.attribute("autoresize", "1").toInt() : false);

	if (_this.hasAttribute("color"))
	{
		setColor(QColor{_this.attribute("color")});
	}

	if(_this.hasAttribute("reversed"))
	{
		setIsReversed(true);
	}

	if (_this.hasAttribute("name"))
	{
		setName(_this.attribute("name"));
	}
}




gui::ClipView * SampleClip::createView( gui::TrackView * _tv )
{
	return new gui::SampleClipView( this, _tv );
}



void SampleClip::resetName()
{
	m_name = m_origName;
	m_nameSet = false;
}


void SampleClip::setName(const QString& name)
{
	m_name = name;
	m_nameSet = true;
}

void SampleClip::setIsReversed(bool isReversed)
{
	if (m_isReversed == isReversed) { return; }

	m_isReversed = isReversed;
	emit wasReversed();
}

void SampleClip::fileChanged(const QString& fileName)
{
	m_origName = PathUtil::cleanName(fileName);
	if (!m_nameSet)
	{
		// If file changed but name already modified, keep old name. (Prefer user-set over filename)
		m_name = m_origName;
	}
}


} // namespace lmms
