/*
 * SampleThumbnailRenderer.cpp
 *
 * Copyright (c) 2026 Khoi Dau <casboi86@gmail.com>
 * Copyright (c) 2026 saker <sakertooth@gmail.com>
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

#include "SampleThumbnailRenderer.h"

#include <QFileInfo>
#include <QPainter>

#include "SampleThumbnailCache.h"

namespace lmms::gui {

void SampleThumbnailRenderer::visualize(
	QPainter& painter, const SampleThumbnailCache& cache, VisualizeParameters parameters)
{
	assert(parameters.sampleStart >= 0 && parameters.sampleStart <= 1 && "invalid sample range");
	assert(parameters.sampleEnd >= 0 && parameters.sampleEnd <= 1 && "invalid sample range");
	assert(parameters.sampleStart <= parameters.sampleEnd && "invalid sample range");

	if (parameters.rect.width() == 0) { return; }

	const auto yScale = parameters.rect.height() / 2 * parameters.amplification;
	const auto yCenter = parameters.rect.center().y();

	// Draw a line in the middle representing silence when there are no samples
	if (cache.sampleCount() == 0)
	{
		painter.drawLine(parameters.rect.x(), yCenter, parameters.rect.width(), yCenter);
		return;
	}

	// Get the number of samples that will be drawn in this rectangle
	const auto numSamples = (parameters.sampleEnd - parameters.sampleStart) * cache.sampleCount();

	// For our rectangle, how many samples each pixel has
	const auto samplesPerPixel = std::max(1., numSamples / parameters.rect.width());

	// We want a thumbnail that has the same SPP as our own rectangle
	// However, it needs to cover the full sample
	const auto nearestThumbnail = cache.nearestThumbnailForWidth(std::round(cache.sampleCount() / samplesPerPixel));

	// Calculate how far along we should be in the thumbnail based on where we begin and end in the sample
	const auto nearestThumbnailStart = parameters.sampleStart * nearestThumbnail->size();
	const auto nearestThumbnailEnd = parameters.sampleEnd * nearestThumbnail->size();
	const auto nearestThumbnailRange = nearestThumbnailEnd - nearestThumbnailStart;

	painter.save();
	painter.setRenderHint(QPainter::Antialiasing, true);

	for (double out = 0; out < parameters.rect.width(); ++out)
	{
		const auto peakStart = nearestThumbnailStart + (out / parameters.rect.width()) * nearestThumbnailRange;
		const auto peakEnd = nearestThumbnailStart + ((out + 1) / parameters.rect.width()) * nearestThumbnailRange;

		const auto peak = parameters.reversed
			? std::accumulate(nearestThumbnail->rbegin() + peakStart, nearestThumbnail->rbegin() + peakEnd,
				  SampleThumbnailCache::Thumbnail::Peak{})
			: std::accumulate(nearestThumbnail->begin() + peakStart, nearestThumbnail->begin() + peakEnd,
				  SampleThumbnailCache::Thumbnail::Peak{});

		const auto yMin = yCenter - peak.min * yScale;
		const auto yMax = yCenter - peak.max * yScale;
		const auto x = parameters.rect.x() + out;
		painter.drawLine(x, yMin, x, yMax);
	}

	painter.restore();
}

} // namespace lmms::gui
