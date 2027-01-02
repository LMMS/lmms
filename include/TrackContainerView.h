/*
 * TrackContainerView.h - view-component for TrackContainer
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

#ifndef LMMS_GUI_TRACK_CONTAINER_VIEW_H
#define LMMS_GUI_TRACK_CONTAINER_VIEW_H

#include <QVector>
#include <QScrollArea>
#include <QWidget>
#include <QThread>

#include "JournallingObject.h"
#include "ModelView.h"
#include "Rubberband.h"
#include "TimePos.h"


class QVBoxLayout;

namespace lmms
{

class InstrumentTrack;
class Track;
class TrackContainer;

class InstrumentLoaderThread : public QThread
{
Q_OBJECT
public:
	InstrumentLoaderThread( QObject *parent = 0, InstrumentTrack *it = 0,
		QString name = "" );

	void run() override;

private:
	InstrumentTrack *m_it;
	QString m_name;
	QThread *m_containerThread;
};

namespace gui
{

class TrackView;

class TrackContainerView : public QWidget, public ModelView,
						public JournallingObject,
						public SerializingObjectHook
{
	Q_OBJECT
public:
	TrackContainerView( TrackContainer* tc );
	~TrackContainerView() override;

	void saveSettings( QDomDocument & _doc, QDomElement & _this ) override;
	void loadSettings( const QDomElement & _this ) override;

	QScrollArea * contentWidget()
	{
		return m_scrollArea;
	}

	inline const TimePos & currentPosition() const
	{
		return m_currentPosition;
	}

	virtual bool fixedClips() const
	{
		return false;
	}

	inline float pixelsPerBar() const
	{
		return m_ppb;
	}

	void setPixelsPerBar( int ppb );

	const TrackView * trackViewAt( const int _y ) const;

	//! @brief Find the track whose bottom edge is closest to a global y coordinate.
	//!
	//! A vertical resize can start on either side of the boundary between two tracks, so
	//! picking the track under the cursor resizes the wrong one whenever the press lands
	//! just below a divider. The closest bottom edge is unambiguous for both sides.
	//!
	//! @param _globalY The y coordinate in global (screen) coordinates.
	//! @param _maxDistance The largest distance that still counts as grabbing the edge.
	//! @return The track view with the nearest bottom edge within @a _maxDistance, or nullptr.
	TrackView * trackViewClosestToBottomEdge( const int _globalY, const int _maxDistance ) const;

	//! @brief Index of the bottom edge nearest to @a _y in a column of stacked tracks.
	//!
	//! @param _bottomEdges The bottom edge of every track, in ascending order.
	//! @param _y The y coordinate to match.
	//! @param _maxDistance The largest distance that still counts as matching the edge.
	//! @return The index of the nearest bottom edge within @a _maxDistance, or -1 when none.
	static int indexOfClosestBottomEdge( const QVector<int>& _bottomEdges, const int _y, const int _maxDistance );

	virtual bool allowRubberband() const;
	virtual bool knifeMode() const;

	inline bool rubberBandActive() const
	{
		return m_rubberBand->isEnabled() && m_rubberBand->isVisible();
	}

	inline QVector<selectableObject *> selectedObjects()
	{
		return m_rubberBand->selectedObjects();
	}


	TrackContainer* model()
	{
		return m_tc;
	}

	const TrackContainer* model() const
	{
		return m_tc;
	}

	const QList<TrackView *> & trackViews() const
	{
		return( m_trackViews );
	}

	void moveTrackView( TrackView * trackView, int indexTo );
	void moveTrackViewUp( TrackView * trackView );
	void moveTrackViewDown( TrackView * trackView );
	void scrollToTrackView( TrackView * _tv );

	// -- for usage by trackView only ---------------
	TrackView * addTrackView( TrackView * _tv );
	void removeTrackView( TrackView * _tv );
	// -------------------------------------------------------

	/**
	 * @brief Get the width of the track's header, which is the area to the left of the track's timeline content.
	 * 
	 * This is essentially a sum of both the TrackOperationsWidget width and the track's settings widget width.
	 * 
	 * @return int The width of the track header in pixels.
	 */
	int trackHeadWidth() const { return m_trackHeadWidth; }

	/**
	 * @brief Set the width of the track's header
	 * 
	 * @param width The width of the track header in pixels
	 * @see trackHeadWidth()
	 */
	void setTrackHeadWidth(int width);

	/**
	 * @brief Set the maximum width of the track header
	 *
	 * @note This maximum bound on the width only exists because the pattern editor cannot yet handle scrolling,
	 * so the track header cannot be extended too far or it will cause clips to have 0 width. Once proper scrolling and
	 * zooming is implemented, this can be removed.
	 *
	 * @param maxWidth
	 */
	void setMaxTrackHeadWidth(int maxWidth);

	void clearAllTracks();

	QString nodeName() const override
	{
		return "trackcontainerview";
	}

	unsigned int totalHeightOfTracks() const;

	RubberBand *rubberBand() const;

public slots:
	void realignTracks();
	lmms::gui::TrackView * createTrackView( lmms::Track * _t );
	void deleteTrackView( lmms::gui::TrackView * _tv );

	void dropEvent( QDropEvent * _de ) override;
	void dragEnterEvent( QDragEnterEvent * _dee ) override;

	///
	/// \brief stopRubberBand
	/// Removes the rubber band from display when finished with.
	void stopRubberBand();


protected:
	static const int DEFAULT_PIXELS_PER_BAR = 128;

	TimePos m_currentPosition;


private:
	class scrollArea : public QScrollArea
	{
	public:
		scrollArea( TrackContainerView* parent );
		~scrollArea() override = default;

	protected:
		void wheelEvent( QWheelEvent * _we ) override;

	private:
		TrackContainerView* m_trackContainerView;

	} ;
	friend class TrackContainerView::scrollArea;

	TrackContainer* m_tc;
	using trackViewList = QList<TrackView*>;
	trackViewList m_trackViews;

	scrollArea * m_scrollArea;
	QVBoxLayout * m_scrollLayout;

	float m_ppb;

	int m_trackHeadWidth;

	// TODO: This variable can be removed once the Pattern Editor supports scrolling.
	int m_maxTrackHeadWidth = -1;

	RubberBand * m_rubberBand;

signals:
	void positionChanged( const lmms::TimePos & _pos );
	void tracksRealigned();
	void trackHeadWidthChanged(int width);


} ;


} // namespace gui

} // namespace lmms

#endif // LMMS_GUI_TRACK_CONTAINER_VIEW_H
