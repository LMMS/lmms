// MicroTimer.h — simple high-precision timer
// Copyright © 2005 Tobias Junghans <tobydox/at/veyon/dot/io> et al.
// License: GNU General Public License v2.0 or later
// See LICENSE.txt & doc/CONTRIBUTORS.

#ifndef LMMS_MICRO_TIMER_H
#define LMMS_MICRO_TIMER_H

#include <chrono>

namespace lmms
{

class MicroTimer
{
	using time_point = std::chrono::steady_clock::time_point;

public:
	MicroTimer();
	~MicroTimer() = default;

	void reset();
	int elapsed() const;

private:
	time_point begin;
} ;


} // namespace lmms

#endif // LMMS_MICRO_TIMER_H
