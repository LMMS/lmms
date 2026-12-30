/*
 * PathUtilTest.cpp
 *
 * Copyright (c) 2017 Tres Finocchiaro <tres/dot/finocchiaro/at/gmail.com>
 * Copyright (c) 2026      Dalton Messmer <messmer.dalton/at/gmail.com>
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

// TODO: QResource prefixed path test

#include <QDebug>
#include <QDir>
#include <QObject>
#include <QtTest>
#include <algorithm> // IWYU pragma: keep

#include "ConfigManager.h"
#include "PathUtil.h"

using namespace lmms;

class PathUtilTest : public QObject
{
	Q_OBJECT

private slots:
	//! Test UTF-8 encoded std::string --> std::filesystem:path conversion
	void StringToPathTest()
	{
		const auto qPath = QString::fromUtf16(u"/fake/音楽.wav");
		const std::filesystem::path expected = qPath.toStdU16String();

		const std::filesystem::path actual = PathUtil::stringToPath(qPath.toStdString());

		const auto actualComparable = QString::fromStdU16String(actual.u16string());
		const auto expectedComparable = QString::fromStdU16String(expected.u16string());
		QCOMPARE(actualComparable, expectedComparable);
	}

	//! Test QString --> std::filesystem:path conversion
	void QStringToPathTest()
	{
		const auto qPath = QString::fromUtf16(u"/fake/音楽.wav");
		const std::filesystem::path expected = qPath.toStdU16String();

		const std::filesystem::path actual = PathUtil::stringToPath(qPath);

		const auto actualComparable = QString::fromStdU16String(actual.u16string());
		const auto expectedComparable = QString::fromStdU16String(expected.u16string());
		QCOMPARE(actualComparable, expectedComparable);
	}

	//! Test std::filesystem:path --> UTF-8 encoded std::string conversion
	void PathToStringTest()
	{
		const auto expected = QString::fromUtf16(u"/fake/音楽.wav");
		const std::filesystem::path filePath = expected.toStdU16String();

		const std::string actual = PathUtil::pathToString(filePath);

		const auto actualComparable = QString::fromStdString(actual);
		QCOMPARE(actualComparable, expected);
	}

	//! Test std::filesystem:path --> QString conversion
	void PathToQStringTest()
	{
		const auto expected = QString::fromUtf16(u"/fake/音楽.wav");
		const std::filesystem::path filePath = expected.toStdU16String();

		const QString actual = PathUtil::pathToQString(filePath);
		QCOMPARE(actual, expected);
	}

	//! Test that a file some other tests depend on actually exists
	void BaseLocation_FileExistsTest()
	{
		auto str = PathUtil::baseLocation(PathUtil::Base::FactorySample);
		QVERIFY(str.has_value());
		auto fi = QFileInfo{QString::fromStdString(str.value())};
		QVERIFY(fi.exists());
		fi = QFileInfo{QString::fromStdString(str.value() + "drums/kick01.ogg")};
		QVERIFY(fi.exists());
	}

	void HasBase_EmptyPathIsAbsoluteTest()
	{
		QVERIFY(PathUtil::hasBase("", PathUtil::Base::Absolute));
		QVERIFY(PathUtil::hasBase(std::string_view{}, PathUtil::Base::Absolute));
	}

	void HasBase_UnrecognizedPathIsAbsoluteTest()
	{
		QVERIFY(PathUtil::hasBase("a/b/c", PathUtil::Base::Absolute));
		QVERIFY(PathUtil::hasBase("abc:def", PathUtil::Base::Absolute));
		QVERIFY(PathUtil::hasBase(":", PathUtil::Base::Absolute));

		// The following prefixes are valid QResource prefixes but are deliberately not recognized by PathUtil
		QVERIFY(PathUtil::hasBase("data:foo/bar", PathUtil::Base::Absolute));
		QVERIFY(PathUtil::hasBase("plugins:foo/bar", PathUtil::Base::Absolute));
		QVERIFY(PathUtil::hasBase("artwork:foo/bar", PathUtil::Base::Absolute));
		QVERIFY(PathUtil::hasBase("resources:foo/bar", PathUtil::Base::Absolute));
	}

	void HasBase_RecognizedPathTest()
	{
		QVERIFY(PathUtil::hasBase("factorypreset:foo/bar", PathUtil::Base::FactoryPresets));
		QVERIFY(PathUtil::hasBase("userprojects:foo/bar", PathUtil::Base::ProjectDir));
		QVERIFY(PathUtil::hasBase("internal:foo/bar", PathUtil::Base::Internal));
	}

	void CleanName_EmptyPathTest()
	{
		QCOMPARE(PathUtil::cleanName(QString{}), "");
		QCOMPARE(PathUtil::cleanName(std::filesystem::path{}), "");
		QCOMPARE(PathUtil::cleanName(std::string_view{}), "");
	}

	void CleanName_AbsolutePathTest()
	{
		QString kickQ = ConfigManager::inst()->factorySamplesDir() + "/drums/kick01.ogg";
		auto kick = kickQ.toStdString();

		QCOMPARE(PathUtil::cleanName(kickQ), "kick01");
		QCOMPARE(PathUtil::cleanName(PathUtil::stringToPath(kick)), "kick01");
		QCOMPARE(PathUtil::cleanName(std::string_view{kick}), "kick01");
	}

	void CleanName_PrefixedPathTest()
	{
		auto testQ = QString{"usersample:foo/success.abc.def.ghi"};
		auto test = testQ.toStdString();

		QCOMPARE(PathUtil::cleanName(testQ), "success.abc.def");
		QCOMPARE(PathUtil::cleanName(PathUtil::stringToPath(test)), "success.abc.def");
		QCOMPARE(PathUtil::cleanName(std::string_view{test}), "success.abc.def");
	}

	void CleanName_NoBaseNamePathTest()
	{
		auto noBaseNameQ = QString{"foo/bar/.extension"};
		auto noBaseName = noBaseNameQ.toStdString();

		QCOMPARE(PathUtil::cleanName(noBaseNameQ), "");
		QCOMPARE(PathUtil::cleanName(PathUtil::stringToPath(noBaseName)), "");
		QCOMPARE(PathUtil::cleanName(std::string_view{noBaseName}), "");
	}

	void CleanName_NoExtensionPathTest()
	{
		auto noExtensionQ = QString{"../../meow"};
		auto noExtension = noExtensionQ.toStdString();

		QCOMPARE(PathUtil::cleanName(noExtensionQ), "meow");
		QCOMPARE(PathUtil::cleanName(PathUtil::stringToPath(noExtension)), "meow");
		QCOMPARE(PathUtil::cleanName(std::string_view{noExtension}), "meow");
	}

	void Deserialize_EmptyPathTest()
	{
		auto abs1 = PathUtil::deserialize(std::string_view{""});
		QVERIFY(!abs1.has_value());

		auto abs2 = PathUtil::deserialize(std::string_view{});
		QVERIFY(!abs2.has_value());

		auto abs3 = PathUtil::deserializeToPath(std::string_view{""});
		QVERIFY(!abs3.has_value());
	}

	void Deserialize_BasicTest()
	{
		const auto rel = std::string{"factorysample:drums/kick01.ogg"};

		auto abs = PathUtil::deserialize(rel);
		QVERIFY(abs.has_value());
		QCOMPARE((int)abs.value().base, (int)PathUtil::Base::FactorySample);
		QVERIFY(std::filesystem::exists(abs.value().path));
		QVERIFY(std::filesystem::path{abs.value().path}.is_absolute());

		const auto expected = PathUtil::baseLocation(PathUtil::Base::FactorySample).value() + "drums/kick01.ogg";
		QCOMPARE(QString::fromStdString(abs.value().path), QString::fromStdString(expected));
	}

	void Deserialize_WeirdButValidPathTest()
	{
		const auto rel = std::string{"factorysample:drums/.///kick01.ogg"};

		auto abs = PathUtil::deserialize(rel);
		QVERIFY(abs.has_value());
		QCOMPARE((int)abs.value().base, (int)PathUtil::Base::FactorySample);
		QVERIFY(std::filesystem::exists(abs.value().path));
		QVERIFY(std::filesystem::path{abs.value().path}.is_absolute());

		const auto expected = PathUtil::baseLocation(PathUtil::Base::FactorySample).value() + "drums/kick01.ogg";
		QCOMPARE(QString::fromStdString(abs.value().path), QString::fromStdString(expected));
	}

	void Deserialize_AbsolutePathsUnmodifiedTest()
	{
		const auto abs = PathUtil::baseLocation(PathUtil::Base::FactorySample).value() + "drums/kick01.ogg";
		const auto deserialized = PathUtil::deserialize(abs).value();
		QCOMPARE((int)deserialized.base, (int)PathUtil::Base::Absolute);
		QCOMPARE(QString::fromStdString(deserialized.path), QString::fromStdString(abs));
	}

	void Deserialize_InternalPathBasicTest()
	{
		// Can deserialize internal paths to a string...
		auto data1 = PathUtil::deserialize(std::string_view{"internal:foo/bar"});
		QVERIFY(data1.has_value());
		QCOMPARE((int)data1->base, (int)PathUtil::Base::Internal);
		QCOMPARE(QString::fromStdString(data1->path), QString("foo/bar"));

		// ...but they cannot be deserialized to a std::filesystem::path
		auto data2 = PathUtil::deserializeToPath(std::string_view{"internal:foo/bar"});
		QVERIFY(!data2.has_value());
	}

	void Deserialize_InternalPathUnmodifiedTest()
	{
		// Internal paths can be any string and that string remains unmodified when deserialized
		constexpr auto internal = std::string_view{"internal:abc//\\\\def$&:foo"};

		auto data1 = PathUtil::deserialize(internal);
		QVERIFY(data1.has_value());
		QCOMPARE((int)data1->base, (int)PathUtil::Base::Internal);
		QCOMPARE(QString::fromStdString(data1->path), QString("abc//\\\\def$&:foo"));

		auto data2 = PathUtil::deserializeToPath(std::string_view{"internal:abc//\\\\def$&:foo"});
		QVERIFY(!data2.has_value());
	}

	void Deserialize_UpgradesOldRelativePathTest()
	{
		auto abs = PathUtil::deserialize(std::string_view{"drums/kick01.ogg"});
		QVERIFY(abs.has_value());
		QCOMPARE(abs->base, PathUtil::Base::FactorySample);
		QVERIFY(abs->path.ends_with("drums/kick01.ogg"));

		auto fi = QFileInfo{QString::fromStdString(abs.value().path)};
		QVERIFY(fi.exists());
		QVERIFY(fi.isAbsolute());

		auto path = PathUtil::stringToPath(abs.value().path);
		QVERIFY(std::filesystem::exists(path));
		QVERIFY(path.is_absolute());
	}

	void Deserialize_AlreadyDeserializedPassthroughTest()
	{
		const auto rel = std::string{"factorysample:drums/kick01.ogg"};

		auto abs1 = PathUtil::deserialize(rel).value().path;
		const auto expected = PathUtil::baseLocation(PathUtil::Base::FactorySample).value() + "drums/kick01.ogg";
		QCOMPARE(QString::fromStdString(abs1), QString::fromStdString(expected));

		auto abs2 = PathUtil::deserialize(abs1).value().path;
		QCOMPARE(QString::fromStdString(abs2), QString::fromStdString(abs1));
	}

#ifdef _WIN32
	void Deserialize_WindowsNativeDirectorySeparatorsTest()
	{
		// A serialized path should use `/` for directory separators, but the deserialized path
		// should only use the OS's preferred path separators.
		constexpr auto absolute = std::string_view{"C:/fake/path/to/file.wav"};
		constexpr auto prefixed = std::string_view{"userprojects:fake/path/to/file.wav"};
		constexpr auto legacy   = std::string_view{"drums/./kick01.ogg"};

		auto absoluteDeserialized = PathUtil::deserialize(absolute);
		QVERIFY(absoluteDeserialized.has_value());

		QCOMPARE(std::ranges::count(absoluteDeserialized.value().path, '/'), 0);

		auto prefixedDeserialized = PathUtil::deserialize(prefixed);
		QVERIFY(prefixedDeserialized.has_value());

		QCOMPARE(std::ranges::count(prefixedDeserialized.value().path, '/'), 0);

		auto legacyDeserialized = PathUtil::deserialize(legacy);
		QVERIFY(legacyDeserialized.has_value());

		QCOMPARE(std::ranges::count(legacyDeserialized.value().path, '/'), 0);
	}
#endif

	void Serialize_EmptyPathTest()
	{
		QVERIFY(PathUtil::serialize(std::string_view{""}).isEmpty());
		QVERIFY(PathUtil::serialize(std::string_view{}).isEmpty());
		QVERIFY(PathUtil::serialize(QString{}).isEmpty());
	}

	void Serialize_BasicTest()
	{
		auto abs = PathUtil::baseLocation(PathUtil::Base::FactorySample).value() + "drums/kick01.ogg";
		QCOMPARE(PathUtil::serialize(std::string_view{abs}), QString("factorysample:drums/kick01.ogg"));
	}

	void Serialize_WeirdButValidPathTest()
	{
		auto abs = PathUtil::baseLocation(PathUtil::Base::FactorySample).value() + "drums/.///kick01.ogg";
		QCOMPARE(PathUtil::serialize(std::string_view{abs}), QString("factorysample:drums/kick01.ogg"));
	}

	void Serialize_UpgradesOldRelativePathTest()
	{
		auto rel = std::string_view{"drums/kick01.ogg"};
		QCOMPARE(PathUtil::serialize(rel), QString("factorysample:drums/kick01.ogg"));
	}
};

QTEST_GUILESS_MAIN(PathUtilTest)
#include "PathUtilTest.moc"
