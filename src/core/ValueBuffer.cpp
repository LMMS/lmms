// ValueBuffer.cpp — container class for passing buffers of model values around
// Copyright © 2014 Vesa Kivimäki <contact/dot/diizy/at/nbl/dot/fi> et al.
// License: GNU General Public License v2.0 or later
// See LICENSE.txt & doc/CONTRIBUTORS.

#include "ValueBuffer.h"

#include <algorithm>
#include <cmath>

namespace lmms
{


ValueBuffer::ValueBuffer(int length)
	: std::vector<float>(length)
{}

void ValueBuffer::fill(float value)
{
	std::ranges::fill(*this, value);
}

float ValueBuffer::value(int offset) const
{
	return at(offset % length());
}

const float *ValueBuffer::values() const
{
	return data();
}

float *ValueBuffer::values()
{
	return data();
}

int ValueBuffer::length() const
{
	return size();
}

void ValueBuffer::interpolate(float start, float end_)
{
	float i = 0;
	std::generate(begin(), end(), [&]() { return std::lerp(start, end_, i++ / length()); });
}


} // namespace lmms
