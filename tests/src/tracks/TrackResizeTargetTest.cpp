/*
 * TrackResizeTargetTest.cpp
 *
 * Copyright (c) 2026 Goldloli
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

#include <QtTest>

#include "TrackContainerView.h"

// A shift-drag resizes a track by dragging its bottom edge, and the press may land on either
// side of the divider between two tracks. These tests pin down which bottom edge a cursor
// grabs: the nearest one when it is within the resize grip, and none otherwise so that the
// caller keeps resizing the track the cursor is over.
class TrackResizeTargetTest : public QObject
{
	Q_OBJECT
private slots:
	void noTracksHasNoTarget()
	{
		QCOMPARE(lmms::gui::TrackContainerView::indexOfClosestBottomEdge({}, 10, 6), -1);
	}

	void singleTrackIsGrabbedNearItsEdge()
	{
		const QVector<int> edges{32};
		QCOMPARE(lmms::gui::TrackContainerView::indexOfClosestBottomEdge(edges, 32, 6), 0);
		QCOMPARE(lmms::gui::TrackContainerView::indexOfClosestBottomEdge(edges, 27, 6), 0);
		QCOMPARE(lmms::gui::TrackContainerView::indexOfClosestBottomEdge(edges, 38, 6), 0);
	}

	// Away from every bottom edge nothing is grabbed, so the caller keeps its old behaviour.
	void cursorInTheMiddleOfATrackGrabsNothing()
	{
		const QVector<int> edges{32, 64};
		QCOMPARE(lmms::gui::TrackContainerView::indexOfClosestBottomEdge(edges, 16, 6), -1);
		QCOMPARE(lmms::gui::TrackContainerView::indexOfClosestBottomEdge(edges, 48, 6), -1);
	}

	// Two tracks of 32px. A press just below the divider is still within the grip of the first
	// track's bottom edge, which is the reported bug: the cursor was over the second track there
	// and resized it although the user grabbed the first track's edge.
	void cursorJustBelowDividerGrabsFirstTrack()
	{
		const QVector<int> edges{32, 64};
		QCOMPARE(lmms::gui::TrackContainerView::indexOfClosestBottomEdge(edges, 33, 6), 0);
	}

	void cursorJustAboveDividerGrabsFirstTrack()
	{
		const QVector<int> edges{32, 64};
		QCOMPARE(lmms::gui::TrackContainerView::indexOfClosestBottomEdge(edges, 29, 6), 0);
	}

	void cursorOnSecondDividerGrabsSecondTrack()
	{
		const QVector<int> edges{32, 64};
		QCOMPARE(lmms::gui::TrackContainerView::indexOfClosestBottomEdge(edges, 64, 6), 1);
		QCOMPARE(lmms::gui::TrackContainerView::indexOfClosestBottomEdge(edges, 60, 6), 1);
	}

	// Tracks are not all the same height once they have been resized.
	void unevenTracksGrabTheNearestEdge()
	{
		const QVector<int> edges{10, 100, 130};
		QCOMPARE(lmms::gui::TrackContainerView::indexOfClosestBottomEdge(edges, 8, 6), 0);
		QCOMPARE(lmms::gui::TrackContainerView::indexOfClosestBottomEdge(edges, 97, 6), 1);
		QCOMPARE(lmms::gui::TrackContainerView::indexOfClosestBottomEdge(edges, 127, 6), 2);
	}
};

QTEST_MAIN(TrackResizeTargetTest)
#include "TrackResizeTargetTest.moc"
