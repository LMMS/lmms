/*
 * PathUtil.cpp
 *
 * Copyright (c) 2019-2022 Spekular <Spekularr@gmail.com>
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

#include "PathUtil.h"

#include <QDir>
#include <QFileInfo>
#include <algorithm>
#include <cassert>
#include <filesystem>
#include <stdexcept>

#include "ConfigManager.h"
#include "Engine.h"
#include "lmmsconfig.h" // IWYU pragma: keep
#include "Song.h"

namespace lmms::PathUtil
{
	namespace
	{
		constexpr auto relativeBases = std::array {
			Base::ProjectDir,
			Base::FactoryProjects,
			Base::FactorySample,
			Base::UserSample,
			Base::UserVST,
			Base::Preset,
			Base::FactoryPresets,
			Base::UserLADSPA,
			Base::DefaultLADSPA,
			Base::UserSoundfont,
			Base::DefaultSoundfont,
			Base::UserGIG,
			Base::DefaultGIG,
			Base::LocalDir,
//			Base::Data,
//			Base::Plugins,
//			Base::Artwork,
//			Base::Resources,
			Base::Internal
		};

		//! Heuristically determines the base of an old non-prefixed relative path, returning the assumed base
		auto oldRelativeBase(std::string& path) -> Base
		{
			if (path.empty()) { return Base::Absolute; }
//			if (path.find(':') != std::string_view::npos) { return; }

			// First check if the path is already absolute
			// NOTE: Paths starting with a colon (:) are always considered absolute,
			//       as they denote a QResource. (See QFileInfo::isAbsolute())
#if 1
			if (QFileInfo(QString::fromStdString(path)).isAbsolute())
#else
			if (path.starts_with(':') || stringToPath(path).is_absolute())
#endif
			{
				return Base::Absolute;
			}

			auto assumedBase = Base::Absolute;

			// Check if it could be a user sample
			if (auto userSampleDir = baseLocation(Base::UserSample))
			{
				const auto potentialPath = stringToPath(*userSampleDir + path);
				if (std::error_code ec; std::filesystem::exists(potentialPath, ec))
				{
					assumedBase = Base::UserSample;
				}
			}

			// Check if it could be a factory sample
			if (auto factorySampleDir = baseLocation(Base::FactorySample))
			{
				const auto potentialPath = stringToPath(*factorySampleDir + path);
				if (std::error_code ec; std::filesystem::exists(potentialPath, ec))
				{
					assumedBase = Base::FactorySample;
				}
			}

			// Check if it could be a VST
			if (auto userVstDir = baseLocation(Base::UserVST))
			{
				const auto potentialPath = stringToPath(*userVstDir + path);
				if (std::error_code ec; std::filesystem::exists(potentialPath, ec))
				{
					assumedBase = Base::UserVST;
				}
			}

			return assumedBase;
		}

		auto deserialize(Base base, std::string_view noPrefix) -> std::optional<PathData>
		{
			// Handle old relative paths which have no prefix, upgrading them to a prefixed relative path,
			// and also handle paths that are already absolute
			Base determinedBase = base;
			if (base == Base::Absolute)
			{
				auto inputStr = pathToString(stringToPath(noPrefix).lexically_normal()); // make normal
				determinedBase = oldRelativeBase(inputStr);
				if (determinedBase == Base::Absolute)
				{
					// Path is assumed to already be absolute
					// TODO: Resolve ':'-prefixed QResource paths here? (See QFileInfo::isAbsolute())
					return PathData{determinedBase, std::move(inputStr)};
				}

				// Combine base location + old relative path
				auto path = baseLocation(determinedBase).value();
				path.append(inputStr);
				return PathData{determinedBase, std::move(path)};
			}

			// Try to convert relative path to absolute path
			auto path = baseLocation(base);
			if (!path) { return std::nullopt; }

			path->append(noPrefix);

			// return with normalized path
			return PathData{determinedBase, pathToString(stringToPath(*std::move(path)).lexically_normal())};
		}

		//! Return the directory associated with a given base as a std::filesystem::path.
		//! Will return std::nullopt if the prefix could not be resolved.
		auto baseDir(Base base) -> std::optional<std::filesystem::path>
		{
			if (base == Base::Absolute)
			{
				return std::filesystem::current_path().root_path();
			}

			if (auto loc = baseLocation(base))
			{
				return stringToPath(*loc);
			}

			return std::nullopt;
		}
	} // namespace

	auto baseLocation(Base base) -> std::optional<std::string>
	{
		QString loc;
		switch (base)
		{
			case Base::ProjectDir       : loc = ConfigManager::inst()->userProjectsDir(); break;
			case Base::FactoryProjects  :
			{
				const auto fpd = QDir{ConfigManager::inst()->factoryProjectsDir()};
				loc = fpd.absolutePath();
				break;
			}
			case Base::FactorySample    :
			{
				const auto fsd = QDir{ConfigManager::inst()->factorySamplesDir()};
				loc = fsd.absolutePath();
				break;
			}
			case Base::UserSample       : loc = ConfigManager::inst()->userSamplesDir(); break;
			case Base::UserVST          : loc = ConfigManager::inst()->userVstDir(); break;
			case Base::Preset           : loc = ConfigManager::inst()->userPresetsDir(); break;
			case Base::FactoryPresets   :
			{
				const auto fpd = QDir{ConfigManager::inst()->factoryPresetsDir()};
				loc = fpd.absolutePath();
				break;
			}
			case Base::UserLADSPA       : loc = ConfigManager::inst()->ladspaDir(); break;
			case Base::DefaultLADSPA    : loc = ConfigManager::inst()->userLadspaDir(); break;
			case Base::UserSoundfont    : loc = ConfigManager::inst()->sf2Dir(); break;
			case Base::DefaultSoundfont : loc = ConfigManager::inst()->userSf2Dir(); break;
			case Base::UserGIG          : loc = ConfigManager::inst()->gigDir(); break;
			case Base::DefaultGIG       : loc = ConfigManager::inst()->userGigDir(); break;
			case Base::LocalDir:
			{
				const Song* s = Engine::getSong();
				if (!s) { return std::nullopt; }

				QString projectPath = s->projectFileName();
				if (projectPath.isEmpty()) { return std::nullopt; }

				// We resolved it properly if we had an open Song and the project
				// filename wasn't empty
				loc = QFileInfo{projectPath}.path();
				break;
			}
			case Base::Internal:
				return std::string{};
			default:
				return std::string{};
		}
		return (QDir::cleanPath(loc) + '/').toStdString();
	}

	auto basePrefix(Base base) -> std::string_view
	{
		switch (base)
		{
			case Base::Absolute         : return "";
			case Base::ProjectDir       : return "userprojects:";
			case Base::FactoryProjects  : return "factoryprojects:";
			case Base::FactorySample    : return "factorysample:";
			case Base::UserSample       : return "usersample:";
			case Base::UserVST          : return "uservst:";
			case Base::Preset           : return "preset:";
			case Base::FactoryPresets   : return "factorypreset:";
			case Base::UserLADSPA       : return "userladspa:";
			case Base::DefaultLADSPA    : return "defaultladspa:";
			case Base::UserSoundfont    : return "usersoundfont:";
			case Base::DefaultSoundfont : return "defaultsoundfont:";
			case Base::UserGIG          : return "usergig:";
			case Base::DefaultGIG       : return "defaultgig:";
			case Base::LocalDir         : return "local:";
//			case Base::Data             : return "data:";
//			case Base::Plugins          : return "plugins:";
//			case Base::Artwork          : return "artwork:";
//			case Base::Resources        : return "resources:";
			case Base::Internal         : return "internal:";
			default                     : throw std::invalid_argument{"PathUtil::basePrefix: Invalid base"};
		}
	}

	auto hasBase(std::string_view path, Base base) -> bool
	{
		if (base == Base::Absolute)
		{
			// Assume it's absolute if it's not a recognized relative path
			return parsePath(path).first == Base::Absolute;
		}

		auto prefix = basePrefix(base);
		return path.starts_with(prefix);
	}

	auto parsePath(std::string_view path) -> std::pair<Base, std::string_view>
	{
		if (path.empty())
		{
			// avoid loop
			return {Base::Absolute, path};
		}

		for (auto base : relativeBases)
		{
			auto prefix = basePrefix(base);
			if (path.starts_with(prefix))
			{
				path.remove_prefix(prefix.length());
				return {base, path};
			}
		}

		// None of our recognized base prefixes are present, so assume it's absolute
		return {Base::Absolute, path};
	}

	auto cleanName(const QString& path) -> QString
	{
		if (path.isEmpty()) { return path; }

		const auto stripPrefix = [](const QString& input) -> QString {
			if (input.isEmpty()) { return input; }

			auto inputStr = input.toStdString();
			return input.mid(basePrefix(parsePath(inputStr).first).length());
		};

		return stripPrefix(QFileInfo(path).completeBaseName());
	}

	auto cleanName(const std::filesystem::path& path) -> QString
	{
		if (path.empty()) { return QString{}; }

		auto stem = pathToQString(path.stem());

		// If the path has no base name and is all extension (for example, "/path/.ext"),
		// the stem will be the entire filename and start with "." or "..".
		if (!stem.isEmpty() && stem.startsWith('.')) { return QString{}; }

		return stem;
	}

	auto cleanName(std::string_view path) -> QString
	{
		return cleanName(stringToPath(path));
	}

	auto toAbsolute(const QString& input, bool* error /* = nullptr*/) -> QString
	{
		if (const auto result = deserialize(input.toStdString()))
		{
			if (error) { *error = false; }
			return QString::fromStdString(result->path);
		}

		if (error) { *error = true; }
		return QString{};
	}

	auto deserialize(std::string_view input) -> std::optional<PathData>
	{
		// 1) Check if empty
		if (input.empty()) { return std::nullopt; }

		// 2) Check if it's an internal path
		auto [base, noPrefix] = parsePath(input);
		if (base == Base::Internal)
		{
			// return the internal path unchanged, just without the "internal:" prefix
			return PathData{base, std::string{noPrefix}};
		}

		// 3) Perform the remaining deserialization work
		return deserialize(base, noPrefix);
	}

	auto deserializeToPath(std::string_view input) -> std::optional<std::filesystem::path>
	{
		// 1) Check if empty (empty paths cannot be opened by file APIs)
		if (input.empty()) { return std::nullopt; }

		// 2) Check if it's an internal path (internal paths cannot be opened by file APIs)
		auto [base, noPrefix] = parsePath(input);
		if (base == Base::Internal) { return std::nullopt; }

		// 3) Perform the remaining deserialization work
		auto deserialized = deserialize(base, noPrefix);
		if (!deserialized) { return std::nullopt; }

		// 4) Convert to std::filesystem::path
		auto deserializedPath = stringToPath(std::move(deserialized->path));
		if (!deserializedPath.is_absolute()) { return std::nullopt; }

		// 5) Normalize the path (lexical normalization since the path may not exist and that's ok)
		return deserializedPath.lexically_normal();
	}

	auto deserializeToPath(const QString& input) -> std::optional<std::filesystem::path>
	{
		return deserializeToPath(input.toStdString());
	}

	auto serialize(const QString& input, bool allowLocal /* = false*/) -> QString
	{
		return serialize(std::string_view{input.toStdString()}, allowLocal);
	}

	auto serialize(const std::filesystem::path& input, bool allowLocal /* = false*/) -> QString
	{
		return serialize(std::string_view{pathToString(input)}, allowLocal);
	}

	auto serialize(std::string_view input, bool allowLocal /* = false*/) -> QString
	{
		auto inputStr = QString::fromUtf8(input.data(), input.size());
		if (input.empty()) { return inputStr; }

		// Check if it's an internal path since they can never be modified
		auto [originalBase, noPrefix] = parsePath(input);
		if (originalBase == Base::Internal) { return inputStr; }

		auto absolute = deserialize(originalBase, noPrefix);
		if (!absolute)
		{
			// There's no hope of finding a shortest relative path
			// if the absolute path cannot be found.
			// TODO: Return std::nullopt?
			return inputStr;
		}

		auto absolutePath = stringToPath(std::move(absolute->path));
		if (std::error_code ec; !absolutePath.is_absolute() || !std::filesystem::exists(absolutePath, ec))
		{
			// There's no hope of finding a shortest relative path
			// if the path doesn't exist or isn't absolute.
			// TODO: Return std::nullopt?
			return inputStr;
		}

		auto makeRelativeTo = [](const std::filesystem::path& absolutePath, Base base) -> std::optional<std::filesystem::path> {
			assert(base != Base::Absolute);

			// No path can be made internal if it isn't already
			if (base == Base::Internal) { return std::nullopt; }

			const auto bd = baseDir(base);
			if (!bd) { return std::nullopt; }

			std::error_code ec;
			const auto relativePath = std::filesystem::relative(absolutePath, *bd, ec);
			if (ec) { return std::nullopt; }

			// Check if the path starts with ".." which would indicate `absolutePath`
			// is not contained within the base directory
#if defined(LMMS_BUILD_WIN32)
			if (relativePath.native().starts_with(L".."))
#else
			if (relativePath.native().starts_with(".."))
#endif
			{
				return std::nullopt;
			}

			// The relative path resolved properly
			assert(relativePath.is_relative());
			return relativePath;
		};

		auto shortestBase = Base::Absolute;
		std::optional<std::filesystem::path> shortestPath;

		for (auto base : relativeBases)
		{
			// Skip local paths when searching for the shortest relative if those
			// are not allowed for that resource
			if (base == Base::LocalDir && !allowLocal) { continue; }

			if (auto relativePath = makeRelativeTo(absolutePath, base))
			{
				if (!shortestPath)
				{
					shortestBase = base;
					shortestPath = *std::move(relativePath);
				}
				else if (relativePath->native().length() < shortestPath->native().length())
				{
					shortestBase = base;
					shortestPath = *std::move(relativePath);
				}
			}
		}

		if (!shortestPath)
		{
			// TODO: Return std::nullopt if a shortest relative path was not found?
			return pathToQString(absolutePath);
		}

		const auto prefix = basePrefix(shortestBase);
		return QString::fromUtf8(prefix.data(), prefix.size()) + pathToQString(*shortestPath);
	}

	auto toShortestRelative(const QString& input, bool allowLocal /* = false*/) -> QString
	{
		return serialize(input, allowLocal);
	}

	auto toShortestRelative(std::string_view input, bool allowLocal /* = false*/) -> QString
	{
		return serialize(input, allowLocal);
	}

	auto toStdString(std::u8string_view input) -> std::string
	{
		return !input.empty()
			? std::string{reinterpret_cast<const char*>(input.data()), input.size()}
			: std::string{};
	}

	auto toStdStringView(std::u8string_view input) -> std::string_view
	{
		return !input.empty()
			? std::string_view{reinterpret_cast<const char*>(input.data()), input.size()}
			: std::string_view{};
	}

	auto stringToPath(std::string_view path) -> std::filesystem::path
	{
#if defined(LMMS_BUILD_WIN32)
		return std::u8string_view {
			reinterpret_cast<const char8_t*>(path.data()),
			path.size()
		};
#else
		// Assume UTF-8 is the narrow encoding on non-Windows
		return path;
#endif
	}

	auto stringToPath(std::string&& path) -> std::filesystem::path
	{
#if defined(LMMS_BUILD_WIN32)
		return std::u8string_view {
			reinterpret_cast<const char8_t*>(path.data()),
			path.size()
		};
#else
		// Assume UTF-8 is the narrow encoding on non-Windows
		return std::move(path);
#endif
	}

	auto stringToPath(const QString& path) -> std::filesystem::path
	{
#if (QT_VERSION >= QT_VERSION_CHECK(6, 7, 0))
		return static_cast<std::u16string_view>(path);
#else
		// Cast QString's UTF-16 encoded QChar* to char16_t*
		return std::u16string_view {
			reinterpret_cast<const char16_t*>(path.unicode()),
			static_cast<std::size_t>(path.size())
		};
#endif
	}

	auto pathToString(const std::filesystem::path& path) -> std::string
	{
#if defined(LMMS_BUILD_WIN32)
		const auto utf8String = path.u8string();
		return {reinterpret_cast<const char*>(utf8String.c_str()), utf8String.size()};
#else
		// Assume UTF-8 is the narrow encoding on non-Windows
		return path.string();
#endif
	}

	auto pathToQString(const std::filesystem::path& path) -> QString
	{
#if defined(LMMS_BUILD_WIN32)
		return QString::fromStdWString(path.native());
#else
		return QString::fromStdString(path.native());
#endif
	}

} // namespace lmms::PathUtil
