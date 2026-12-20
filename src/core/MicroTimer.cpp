/*
 * MicroTimer.cpp
 *
 * Copyright (c) 2004-Present Tobias Junghans <tobydox/at/veyon/dot/io> et al; see doc/CONTRIBUTORS.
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

#include "MicroTimer.h"

namespace lmms
{

using namespace std;
using namespace std::chrono;

static_assert(ratio_less_equal<steady_clock::duration::period, micro>::value, 
	"MicroTimer: steady_clock doesn't support microsecond resolution");

MicroTimer::MicroTimer()
{
	reset();
}

void MicroTimer::reset()
{
	begin = steady_clock::now();
}

int MicroTimer::elapsed() const
{
	auto now = steady_clock::now();
	return std::chrono::duration_cast<std::chrono::duration<int, std::micro>>(now - begin).count();
}

} // namespace lmms
