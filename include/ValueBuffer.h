// ValueBuffer.h — container class for passing buffers of model values around
// Copyright © 2014 Vesa Kivimäki <contact/dot/diizy/at/nbl/dot/fi> et al.
// License: GNU General Public License v2.0 or later
// See LICENSE.txt & doc/CONTRIBUTORS.

#ifndef LMMS_VALUE_BUFFER_H
#define LMMS_VALUE_BUFFER_H

#include <vector>

#include "lmms_export.h"

namespace lmms
{


class LMMS_EXPORT ValueBuffer : public std::vector<float>
{
public:
	ValueBuffer() = default;
	ValueBuffer(int length);

	void fill(float value);

	float value(int offset ) const;

	const float * values() const;
	float * values();
	
	int length() const;

	void interpolate(float start, float end);
};


} // namespace lmms

#endif // LMMS_VALUE_BUFFER_H
