/*
 * SongAutomationTest.cpp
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

#include <QtTest>

#include "AudioEngine.h"
#include "AutomationClip.h"
#include "AutomationTrack.h"
#include "Engine.h"
#include "Mixer.h"
#include "Song.h"

class SongAutomationTest : public QObject
{
	Q_OBJECT
private:
	//! Renders enough periods for the song to process automations at least once
	static void renderSomePeriods()
	{
		using namespace lmms;
		for (int i = 0; i < 8; ++i)
		{
			Engine::getSong()->processNextBuffer();
		}
	}

private slots:
	void initTestCase()
	{
		using namespace lmms;
		Engine::init(true);
	}

	void cleanupTestCase()
	{
		using namespace lmms;
		Engine::destroy();
	}

	//! Deleting an automated mixer send during playback must not leave a
	//! dangling model in the song's automation state
	void testDeleteAutomatedSend()
	{
		using namespace lmms;

		// Keep the dummy audio thread out of the way; we render manually
		const auto guard = Engine::audioEngine()->requestChangesGuard();

		auto song = Engine::getSong();
		auto mixer = Engine::mixer();
		const auto from = mixer->createChannel();
		const auto to = mixer->createChannel();
		mixer->createChannelSend(from, to);
		FloatModel* sendModel = mixer->channelSendModel(from, to);
		QVERIFY(sendModel != nullptr);

		AutomationTrack track(song);
		auto clip = new AutomationClip(&track);
		clip->putValue(0, 0.5f, false);
		clip->changeLength(TimePos{4, 0});
		clip->addObject(sendModel);

		song->setPlayPos(0, Song::PlayMode::Song);
		song->playSong();
		renderSomePeriods();
		QCOMPARE(sendModel->value(), 0.5f);

		mixer->deleteChannelSend(from, to);
		QVERIFY(mixer->channelSendModel(from, to) == nullptr);
		renderSomePeriods();

		song->stop();
		delete clip;
		mixer->deleteChannel(to);
		mixer->deleteChannel(from);
	}

	//! Same as above, but the model is automated by a clip that was copied
	//! from another one, e.g. by splitting it with the knife tool
	void testDeleteModelAutomatedByCopiedClip()
	{
		using namespace lmms;

		const auto guard = Engine::audioEngine()->requestChangesGuard();

		auto song = Engine::getSong();
		auto model = new FloatModel(0.f, 0.f, 1.f, 0.01f);

		AutomationTrack track(song);
		auto clip = new AutomationClip(&track);
		clip->putValue(0, 0.5f, false);
		clip->changeLength(TimePos{4, 0});
		clip->addObject(model);

		// Mimic ClipView::splitClip(), then remove the left half
		const auto splitPos = TimePos{1, 0};
		auto rightClip = clip->clone();
		rightClip->movePosition(splitPos);
		rightClip->changeLength(TimePos{3, 0});
		rightClip->setStartTimeOffset(-splitPos.getTicks());
		delete clip;

		song->setPlayPos(splitPos.getTicks(), Song::PlayMode::Song);
		song->playSong();
		renderSomePeriods();
		QCOMPARE(model->value(), 0.5f);

		delete model;
		renderSomePeriods();

		song->stop();
		delete rightClip;
	}

	//! A copied clip must also forget models deleted while the original
	//! clip is still around, or it would report automation for a null model
	void testCopiedClipForgetsDeletedModel()
	{
		using namespace lmms;

		const auto guard = Engine::audioEngine()->requestChangesGuard();

		auto song = Engine::getSong();
		auto model = new FloatModel(0.f, 0.f, 1.f, 0.01f);

		AutomationTrack track(song);
		auto clip = new AutomationClip(&track);
		clip->putValue(0, 0.5f, false);
		clip->addObject(model);

		auto copy = clip->clone();
		QCOMPARE(copy->objects().size(), std::size_t{1});

		delete model;
		QVERIFY(clip->objects().empty());
		QVERIFY(copy->objects().empty());

		const auto values = song->automatedValuesAt(0);
		QVERIFY(!values.contains(nullptr));

		delete copy;
		delete clip;
	}
};

QTEST_GUILESS_MAIN(SongAutomationTest)
#include "SongAutomationTest.moc"
