#include "ValueBuffer.h"

#include <algorithm>
#include <cmath>

namespace lmms
{


ValueBuffer::ValueBuffer(int length)
	: std::vector<float>(length)
{}


float ValueBuffer::value(int offset) const
{
	return at(offset % size());
}


void ValueBuffer::interpolate(float start, float end_)
{
	float i = 0;
	std::generate(begin(), end(), [&]() { return std::lerp(start, end_, i++ / size()); });
}


} // namespace lmms
