/*
 * ProjectRendererTest.cpp
 *
 * Copyright (c) 2026 parvarco ellobo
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

#include <cmath>
#include <limits>
#include <vector>

#include <QObject>
#include <QtTest>

#include "ProjectRenderer.h"
#include "SampleFrame.h"

class ProjectRendererTest : public QObject
{
	Q_OBJECT
private slots:
	void replaceNonFiniteSilencesOnlyWhatIsNotFinite()
	{
		using namespace lmms;
		constexpr auto nan = std::numeric_limits<float>::quiet_NaN();
		constexpr auto inf = std::numeric_limits<float>::infinity();

		auto frames = std::vector<SampleFrame>{
			SampleFrame{0.5f, -0.25f},
			SampleFrame{nan, 1.5f},
			SampleFrame{-inf, inf},
			SampleFrame{-1.0f, 1.0f},
			SampleFrame{std::numeric_limits<float>::denorm_min(), -std::numeric_limits<float>::max()},
		};

		QCOMPARE(ProjectRenderer::replaceNonFinite(frames), std::size_t{3});

		// What is not finite becomes silence ...
		QCOMPARE(frames[1].left(), 0.0f);
		QCOMPARE(frames[2].left(), 0.0f);
		QCOMPARE(frames[2].right(), 0.0f);

		// ... and every finite sample stays as it was, even out of range: clipping is the encoder's job
		QCOMPARE(frames[0].left(), 0.5f);
		QCOMPARE(frames[0].right(), -0.25f);
		QCOMPARE(frames[1].right(), 1.5f);
		QCOMPARE(frames[3].left(), -1.0f);
		QCOMPARE(frames[3].right(), 1.0f);
		QCOMPARE(frames[4].left(), std::numeric_limits<float>::denorm_min());
		QCOMPARE(frames[4].right(), -std::numeric_limits<float>::max());
	}

	void replaceNonFiniteLeavesAFiniteBufferUntouched()
	{
		using namespace lmms;
		auto frames = std::vector<SampleFrame>{SampleFrame{0.1f, 0.2f}, SampleFrame{-0.3f, 0.4f}};
		const auto before = frames;

		QCOMPARE(ProjectRenderer::replaceNonFinite(frames), std::size_t{0});
		for (std::size_t i = 0; i < frames.size(); ++i)
		{
			QCOMPARE(frames[i].left(), before[i].left());
			QCOMPARE(frames[i].right(), before[i].right());
		}
	}
};

QTEST_GUILESS_MAIN(ProjectRendererTest)
#include "ProjectRendererTest.moc"
