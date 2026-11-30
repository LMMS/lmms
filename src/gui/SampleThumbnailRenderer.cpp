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

void SampleThumbnailRenderer::visualize(QPainter& painter, VisualizationParameters parameters)
{
	assert(parameters.sampleStart >= 0 && parameters.sampleStart <= 1 && "invalid sample range");
	assert(parameters.sampleEnd >= 0 && parameters.sampleEnd <= 1 && "invalid sample range");
	assert(parameters.sampleStart <= parameters.sampleEnd && "invalid sample range");

	if (parameters.viewport.isNull()) { parameters.viewport = parameters.rect; }
	if (!parameters.cache || parameters.rect.width() == 0 || parameters.viewport.isEmpty()) { return; }

	const auto yCenter = parameters.rect.center().y();

	// Draw a line in the middle representing silence when there are no samples
	if (parameters.cache->sampleCount() == 0)
	{
		painter.drawLine(parameters.rect.left(), yCenter, parameters.rect.right(), yCenter);
		return;
	}

	const auto drawRect = parameters.rect.intersected(parameters.viewport);
	if (drawRect.isEmpty()) { return; }

	// Get the number of samples that will be drawn in this rectangle
	const auto numSamples = (parameters.sampleEnd - parameters.sampleStart) * parameters.cache->sampleCount();

	// For our rectangle, how many samples each pixel has
	const auto samplesPerPixel = std::max(1., numSamples / parameters.rect.width());

	// We want a thumbnail that has the same SPP as our own rectangle
	// However, it needs to cover the full sample
	const auto nearestThumbnail
		= parameters.cache->nearestThumbnailForWidth(std::round(parameters.cache->sampleCount() / samplesPerPixel));

	// It should only be null when the associated buffer is empty, which was already handled
	assert(nearestThumbnail);

	// Get the sample range to draw with
	const auto nearestThumbnailStart = parameters.sampleStart * nearestThumbnail->size();
	const auto nearestThumbnailEnd = parameters.sampleEnd * nearestThumbnail->size();

	// Get the pixel range to draw in
	const auto drawStart = parameters.rect.x();
	const auto drawEnd = drawStart + std::min(numSamples, parameters.rect.width());
	const auto viewportDrawStart = drawRect.x();
	const auto viewportDrawEnd = viewportDrawStart + std::min(drawRect.width(), drawEnd);

	painter.save();
	painter.setRenderHint(QPainter::Antialiasing, true);

	const auto yScale = parameters.rect.height() / 2 * parameters.amplification;
	for (double out = viewportDrawStart; out < viewportDrawEnd; ++out)
	{
		const auto progressStart = (out - drawStart) / (drawEnd - drawStart);
		const auto peakStart = std::lerp(nearestThumbnailStart, nearestThumbnailEnd, progressStart);
		const auto peakStartIndex = static_cast<f_cnt_t>(std::floor(peakStart));

		const auto progressEnd = (out - drawStart + 1) / (drawEnd - drawStart);
		const auto peakEnd = std::lerp(nearestThumbnailStart, nearestThumbnailEnd, progressEnd);
		const auto peakEndIndex = static_cast<f_cnt_t>(std::ceil(peakEnd));

		constexpr auto initialPeak = SampleThumbnailCache::Thumbnail::Peak{};
		const auto peak = parameters.reversed ? std::accumulate(nearestThumbnail->rbegin() + peakStartIndex,
													nearestThumbnail->rbegin() + peakEndIndex, initialPeak)
											  : std::accumulate(nearestThumbnail->begin() + peakStartIndex,
													nearestThumbnail->begin() + peakEndIndex, initialPeak);

		const auto yMin = yCenter - peak.min * yScale;
		const auto yMax = yCenter - peak.max * yScale;
		painter.drawLine(out, yMin, out, yMax);
	}

	// Draw silence for the remainder of the rectangle
	if (viewportDrawEnd < drawRect.x() + drawRect.width())
	{
		painter.drawLine(viewportDrawEnd, yCenter, drawRect.x() + drawRect.width(), yCenter);
	}

	painter.restore();
}

} // namespace lmms::gui
