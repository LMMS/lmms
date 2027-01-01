/*
 * Scrolling.h - scroll step counter
 *
 * Copyright (c) 2026 Alex <allejok96@gmail.com>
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

#ifndef LMMS_SCROLLING_H
#define LMMS_SCROLLING_H

#include <QElapsedTimer>
#include <QPoint>

#include "Flags.h"
#include "lmms_export.h"


class QWheelEvent;


namespace lmms::gui
{

/*! \brief Scroll step counter
 *
 *  Never divide and round a wheel event:
 *
 *		int scrolledSteps = wheelEvent->angleDelta().y() / 30;
 *
 *  Never perform an action based on the wheel event's direction alone:
 *
 *		if (wheelEvent->angleDelta().y() > 0) { scrollUp(); }
 *
 *  Some trackpads and mice report very small values of angleDelta, compared to the standard 120 ("wheel step").
 *  In the worst case, the first example will always round down to 0, and the second will scroll like crazy.
 *
 *  Instead you should use this helper:
 *
 *		int scrolledSteps = Scrolling::get(4);
 *
 *  This will return 1 for every 1/4 step the wheel turns, correctly rounding to each step.
 *
 *  Note:
 *		This class relies on QWheelEvents going through the QApplication event loop.
 *		It does not support spawning new QWheelEvents inside a wheelEvent() handler.
 */
class LMMS_EXPORT Scrolling
{
public:
	Scrolling() = delete;

	//! Common scroll speed used in various editors
	static constexpr int PIXELS_PER_WHEEL_STEP = 36;

	//! angleDelta of a 15° wheel step
	static constexpr int WHEEL_STEP = 120;

	enum class Flag {
		NoFlag = 0x0,
		//! Return horizontal scroll
		//! Note that if Alt/Shift is pressed, this needs `HorizontalMods` to work.
		Horizontal = 0x1,
		//! Depending on OS, Alt or Shift may swap X/Y scroll direction.
		//! The default behavior here is to treat ANY scroll as vertical if Alt/Shift is pressed.
		//! With this flag, ANY scroll is treated as horizontal if Alt/Shift is pressed.
		HorizontalMods = 0x2,
		//! Change any natural/inverted/smartphone-esque scroll to regular scroll.
		//! This is useful for widgets like faders, where you want up to be up.
		//! Works only on macOS at this point (but that's where it's needed).
		DisableNatural = 0x4,

	};
	using Flags = lmms::Flags<Flag>;


	/*! \brief Return number of scrolled steps by some size
	 *
	 *  A large denominator results in fast scroll and high precision.
	 *
	 *  For example, get(4) will return `4` for every full wheel step,
	 *  or `1` for every 1/4 wheel step, if the mouse or trackpad supports it.
	 *
	 *  Denominators <= 1 will return `1` for every full wheel step.
	 *
	 *  The return value is positive when the finger is moving away from the hand.
	 */
	static int get(const float denominator, const Flags flags = Flag::NoFlag);


	/*! \brief Return number of scrolled "wheel steps"
	 *
	 *  The return value is positive when the finger is moving away from the hand.
	 */
	static int get(const Flags flags = Flag::NoFlag);


	//! True if a horizontal modifier is pressed (see `Flag::HorizontalMods`)
	static bool maybeHorizontal();

private:
	//! Called by MainApplication::notify
	static void beginWheelEventProcessing(QWheelEvent* e);
	//! Called by MainApplication::notify
	static void endWheelEventProcessing();

	//! Get one of the orientations according to flags
	static int getAdjustedValue(const QPoint& point, const Flags flags);


	//! Depth counter, to avoid double-counting when called recursively
	static int s_depth;

	//! Currently processed wheel event
	static QWheelEvent* s_event;

	//! Running total of angleDelta
	static QPoint s_total;

	//! Reset timer
	static QElapsedTimer s_timer;

	friend class MainApplication;
};

LMMS_DECLARE_OPERATORS_FOR_FLAGS(Scrolling::Flag)

} // namespace lmms::gui

#endif // LMMS_SCROLLING_H
