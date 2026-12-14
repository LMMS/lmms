/*
 * Scrolling.cpp - scroll step counter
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

#include "Scrolling.h"

#include <algorithm>
#include <QWheelEvent>


namespace lmms::gui
{

QWheelEvent* Scrolling::s_event = nullptr;
QPoint Scrolling::s_total;
int Scrolling::s_depth;




int Scrolling::get(const float denominator, const Flags flags)
{
	if (s_event == nullptr) { return 0; }

	const QPoint oldTotal = s_total - s_event->angleDelta();

	/* This is the important part, where the rounding happens.
	 *
	 * We don't have to think about storing the division remainder or worry about acumulating rounding errors,
	 * since we store the running total of angleDelta. And we can use that together with the old value to correctly
	 * calculate the number of steps for any denominator, on demand.
	 *
	 * Note the use int() here. If we don't use it, QPoint will use round() internally which is not what we want.
	 * We want a FULL step to be reached before returning it. One side effect of int() is that it rounds in
	 * different directions for positive/negative which creates a gap around zero. This is never noticed though,
	 * since s_total never PASSES from positive to negative - it resets to zero as soon as direction changes.
	 */
	const float stepSize = WHEEL_STEP / std::max(1.f, denominator);
	const QPoint roundedTotal(int(s_total.x() / stepSize), int(s_total.y() / stepSize));
	const QPoint oldRoundedTotal(int(oldTotal.x() / stepSize), int(oldTotal.y() / stepSize));
	const QPoint delta = roundedTotal - oldRoundedTotal;

	return getAdjustedDelta(delta, flags);
}




int Scrolling::get(const Flags flags)
{
	return get(1, flags);
}




int Scrolling::getAdjustedDelta(const QPoint& angleDelta, const Flags flags)
{
	if (s_event == nullptr) { return 0; }

	const bool disableNatural = flags.testFlag(Scrolling::Flag::DisableNatural);
	const bool horizontalModEnabled = flags.testFlag(Scrolling::Flag::HorizontalMods);
	const bool horizontalModPressed = maybeHorizontal();
	const bool wantHorizontal = flags.testFlag(Scrolling::Flag::Horizontal);

	int result = wantHorizontal ? angleDelta.x() : angleDelta.y();

	if (horizontalModPressed)
	{
		if (horizontalModEnabled && !wantHorizontal) { return 0; }
		if (wantHorizontal && !horizontalModEnabled) { return 0; }

		// Since there is so much ambiguity around how the X/Y swap modifier works,
		// instead of guessing, we just take the biggest value.
		// The user is probably scrolling in a single direction when holding a modifier.
		result = abs(angleDelta.x()) > abs(angleDelta.y()) ? angleDelta.x() : angleDelta.y();
	}

	if (disableNatural && s_event->inverted()) { return -result; }

	return result;
}




bool Scrolling::maybeHorizontal()
{
	if (s_event == nullptr) { return false; }

	// On some (or maybe most) systems Qt will swap X/Y orientation when Alt is pressed.
	// Shift is the defacto swap modifier in most other software.
	// Rumor has it that macOS performs this swap at system level when Shift is pressed.
	// We support both modifiers - matching other Qt widgets and user expectations.
	return s_event->modifiers() & (Qt::ShiftModifier | Qt::AltModifier);
}




void Scrolling::beginWheelEventProcessing(QWheelEvent* e)
{
	s_depth++;

	// If this is called recursively, don't add to the total
	if (s_depth > 1) { return; }

	s_event = e;

	// If scroll changes direction, reset the running total.
	// This prevents it from growing infinitely and rolling over.
	// It's also required by the logic in Scrolling::get() to avoid weird rounding.
	if (e->angleDelta().x() * s_total.x() < 0)
	{
		s_total.setX(0);
	}
	if (e->angleDelta().y() * s_total.y() < 0)
	{
		s_total.setY(0);
	}

	s_total += e->angleDelta();
}




void Scrolling::endWheelEventProcessing()
{
	s_depth--;

	if (s_depth == 0) { s_event = nullptr; }
}


} // namespace lmms::gui
