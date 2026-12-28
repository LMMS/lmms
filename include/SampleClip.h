/*
 * SampleClip.h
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

#ifndef LMMS_SAMPLE_CLIP_H
#define LMMS_SAMPLE_CLIP_H

#include <memory>

#include "Clip.h"

namespace lmms
{

class SampleBuffer;
class SampleThumbnailCache;

namespace gui
{

class SampleClipView;

} // namespace gui


class SampleClip : public Clip
{
	Q_OBJECT
	mapPropertyFromModel(bool,isRecord,setRecord,m_recordModel);
public:
	explicit SampleClip(Track* track);
	~SampleClip() override;

	SampleClip& operator=( const SampleClip& that ) = delete;

	void changeLength( const TimePos & _length ) override;
	void updateLength() override;

	QString sampleFile() const;
	bool hasSampleFileLoaded(const QString & filename) const;

	void saveSettings( QDomDocument & _doc, QDomElement & _parent ) override;
	void loadSettings( const QDomElement & _this ) override;
	inline QString nodeName() const override
	{
		return "sampleclip";
	}

	const SampleBuffer* sampleBuffer() const { return m_sampleBuffer.get(); }
	const SampleThumbnailCache* sampleThumbnailCache() const { return m_sampleThumbnailCache.get(); }

	std::shared_ptr<const SampleBuffer> shareSampleBuffer() { return m_sampleBuffer; }

	TimePos sampleLength() const;
	void setStartTimeOffset(const TimePos& startTimeOffset) override;
	gui::ClipView * createView( gui::TrackView * _tv ) override;

	f_cnt_t startFrame() const { return m_startFrame; }
	f_cnt_t endFrame() const { return m_endFrame; }
	bool isPlaying() const { return m_isPlaying; }
	bool isReversed() const { return m_isReversed; }

	void setStartFrame(f_cnt_t frame) { m_startFrame = frame; }
	void setEndFrame(f_cnt_t frame) { m_endFrame = frame; }
	void setIsPlaying(bool isPlaying) { m_isPlaying = isPlaying; }
	void setIsReversed(bool isReversed);

	void setSampleBuffer(SampleBuffer buffer);

	QString getName() const;
	const QString& getNameRef() const;

	void resetName();
	void setName(const QString& name);
	void fileChanged(const QString& fileName);

	SampleClip* clone() override
	{
		return new SampleClip(*this);
	}

public slots:
	void setSampleFile(const QString& sf);
	void toggleRecord();
	void playbackPositionChanged();
	void updateTrackClips();
	void tempoChanged();

protected:
	SampleClip( const SampleClip& orig );

private:
	std::shared_ptr<const SampleBuffer> m_sampleBuffer;
	std::shared_ptr<const SampleThumbnailCache> m_sampleThumbnailCache;
	BoolModel m_recordModel;
	tick_t m_startFrameOffset = 0;
	f_cnt_t m_startFrame = 0;
	f_cnt_t m_endFrame = 0;
	bool m_isPlaying = false;
	bool m_isReversed = false;

	QString m_name; //!< Display name
	QString m_origName;
	bool m_nameSet = false; //!< Whether m_name was set by the user

signals:
	void sampleChanged();
	void wasReversed();
} ;


} // namespace lmms

#endif // LMMS_SAMPLE_CLIP_H
