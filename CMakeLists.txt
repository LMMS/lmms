CMAKE_MINIMUM_REQUIRED(VERSION 3.13)
SET(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Set the given policy to NEW. If it does not exist, it will not be set. If it
# is already set to NEW (most likely due to predating the minimum required CMake
# version), a developer warning is emitted indicating that the policy need no
# longer be explicitly set.
function(enable_policy_if_exists id)
	if(POLICY "${id}")
		cmake_policy(GET "${id}" current_value)
		if(current_value STREQUAL "NEW")
			message(AUTHOR_WARNING "${id} is now set to NEW by default, and no longer needs to be explicitly set.")
		else()
			cmake_policy(SET "${id}" NEW)
		endif()
	endif()
endfunction()

enable_policy_if_exists(CMP0092) # MSVC warning flags are not in CMAKE_<LANG>_FLAGS by default.
# Needed for ccache support with MSVC
enable_policy_if_exists(CMP0141) # MSVC debug information format flags are selected by an abstraction.

# Stops our CI builds from breaking until we can fix our use of deprecated non-target directives.
if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.5)
	cmake_diagnostic(SET CMD_NON_TARGET_DIRECTIVE WARN)
endif()

PROJECT(lmms)

SET(CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake/modules" ${CMAKE_MODULE_PATH})
SET(LMMS_BINARY_DIR ${CMAKE_BINARY_DIR})
SET(LMMS_SOURCE_DIR ${CMAKE_SOURCE_DIR})

# Import of windows.h breaks min()/max()
ADD_DEFINITIONS(-DNOMINMAX)

# Set symbol visibility
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

# CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES is not set correctly for MinGW until
# CMake 3.14.1, so avoid specifying system include directories on affected
# versions. Normal include directories are safe, since GCC ignores them if they
# are already in the built-in search path.
if(MINGW AND CMAKE_VERSION VERSION_LESS "3.14.1")
	set(CMAKE_NO_SYSTEM_FROM_IMPORTED TRUE)
endif()

# The WebAssembly preset must be active before PluginList chooses its default
# plugin set. Qt 6 is required because Qt 5 has no supported WebAssembly target.
if(EMSCRIPTEN OR CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
	set(LMMS_MINIMAL ON CACHE BOOL "Build a minimal list of plug-ins" FORCE)
	set(WANT_QT6 ON CACHE BOOL "Build with Qt 6" FORCE)

	include(FetchContent)

	# Build the two required audio libraries with the same Emscripten toolchain.
	# Keep their optional codecs/tests disabled for the first browser target.
	set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
	# All static dependencies linked into the Emscripten MAIN_MODULE must use PIC.
	# Set this before FetchContent creates their targets so CMake compiles C and C++
	# objects with position-independent relocations (required by wasm-ld).
	set(CMAKE_POSITION_INDEPENDENT_CODE ON)
	set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
	set(LIBSAMPLERATE_EXAMPLES OFF CACHE BOOL "" FORCE)
	set(LIBSAMPLERATE_INSTALL OFF CACHE BOOL "" FORCE)
	FetchContent_Declare(libsamplerate
		URL https://github.com/libsndfile/libsamplerate/archive/refs/tags/0.2.2.tar.gz
		DOWNLOAD_EXTRACT_TIMESTAMP TRUE
	)
	FetchContent_MakeAvailable(libsamplerate)

	set(ENABLE_EXTERNAL_LIBS OFF CACHE BOOL "" FORCE)
	set(ENABLE_MPEG OFF CACHE BOOL "" FORCE)
	set(BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
	set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
	set(ENABLE_CPACK OFF CACHE BOOL "" FORCE)
	set(BUILD_REGTEST OFF CACHE BOOL "" FORCE)
	FetchContent_Declare(libsndfile
		URL https://github.com/libsndfile/libsndfile/archive/refs/tags/1.2.2.tar.gz
		DOWNLOAD_EXTRACT_TIMESTAMP TRUE
	)
	FetchContent_MakeAvailable(libsndfile)

	# LMMS currently requests FFTW3 single precision unconditionally. Build that
	# exact variant; SIMD and thread backends are not needed on wasm32.
	set(ENABLE_FLOAT ON CACHE BOOL "" FORCE)
	set(ENABLE_LONG_DOUBLE OFF CACHE BOOL "" FORCE)
	set(ENABLE_QUAD_PRECISION OFF CACHE BOOL "" FORCE)
	set(ENABLE_THREADS OFF CACHE BOOL "" FORCE)
	set(ENABLE_OPENMP OFF CACHE BOOL "" FORCE)
	set(ENABLE_SSE OFF CACHE BOOL "" FORCE)
	set(ENABLE_SSE2 OFF CACHE BOOL "" FORCE)
	set(ENABLE_AVX OFF CACHE BOOL "" FORCE)
	set(ENABLE_AVX2 OFF CACHE BOOL "" FORCE)
	set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
	FetchContent_Declare(fftw3
		URL https://www.fftw.org/fftw-3.3.10.tar.gz
		DOWNLOAD_EXTRACT_TIMESTAMP TRUE
	)
	FetchContent_MakeAvailable(fftw3)
	# FFTW is linked into the WebAssembly MAIN_MODULE. Its static objects must
	# use PIC relocations or wasm-ld rejects function/data address relocations.
	set_target_properties(fftw3f PROPERTIES POSITION_INDEPENDENT_CODE ON)

	set(FFTW3F_LIBRARIES fftw3f)
	set(FFTW3F_INCLUDE_DIRS "${fftw3_SOURCE_DIR}/api" "${fftw3_BINARY_DIR}")
	# FFTW only declares its header for installed consumers. FetchContent builds
	# need the source-tree API directory exported to every target that links FFTW.
	target_include_directories(fftw3f INTERFACE
		"$<BUILD_INTERFACE:${fftw3_SOURCE_DIR}/api>"
	)
	# Keep the path available to LMMS targets that include Oscillator.h directly.
	include_directories(SYSTEM ${FFTW3F_INCLUDE_DIRS})
	if(NOT TARGET SampleRate::samplerate OR NOT TARGET SndFile::sndfile OR NOT TARGET fftw3f)
		message(FATAL_ERROR "The WebAssembly audio dependencies were not created.")
	endif()
endif()

INCLUDE(PluginList)
INCLUDE(CheckSubmodules)
INCLUDE(AddFileDependencies)
INCLUDE(CheckIncludeFiles)
INCLUDE(FindPkgConfig)
INCLUDE(GenerateExportHeader)
include(StaticDependencies)

STRING(TOUPPER          "${CMAKE_PROJECT_NAME}" PROJECT_NAME_UCASE)

SET(PROJECT_YEAR 2026)

SET(PROJECT_AUTHOR      "LMMS Developers")
SET(PROJECT_URL         "https://lmms.io")
SET(PROJECT_EMAIL       "lmms-devel@lists.sourceforge.net")
SET(PROJECT_DESCRIPTION "${PROJECT_NAME_UCASE} - Free music production software")
SET(PROJECT_COPYRIGHT   "2008-${PROJECT_YEAR} ${PROJECT_AUTHOR}")
SET(VERSION_MAJOR       "1")
SET(VERSION_MINOR       "3")
SET(VERSION_RELEASE     "0")
SET(VERSION_STAGE       "alpha")
SET(VERSION_BUILD       "")
SET(VERSION             "${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_RELEASE}")
IF(VERSION_STAGE)
	SET(VERSION     "${VERSION}-${VERSION_STAGE}")
ENDIF()
IF(VERSION_BUILD)
	SET(VERSION     "${VERSION}-${VERSION_BUILD}")
ENDIF()

# Override version information for non-base builds
INCLUDE(VersionInfo)
INCLUDE(DetectMachine)

OPTION(WANT_ALSA	"Include ALSA (Advanced Linux Sound Architecture) support" ON)
OPTION(WANT_CALF	"Include CALF LADSPA plugins" ON)
OPTION(WANT_CAPS	"Include C* Audio Plugin Suite (LADSPA plugins)" ON)
OPTION(WANT_CARLA	"Include Carla plugin" ON)
OPTION(WANT_CMT		"Include Computer Music Toolkit LADSPA plugins" ON)
OPTION(WANT_JACK	"Include JACK (Jack Audio Connection Kit) support" ON)
OPTION(WANT_WEAKJACK	"Loosely link JACK libraries" ON)
OPTION(WANT_LV2		"Include Lv2 plugins" ON)
OPTION(WANT_SUIL	"Include SUIL for LV2 plugin UIs" ON)
OPTION(WANT_MP3LAME	"Include MP3/Lame support" ON)
OPTION(WANT_OGGVORBIS	"Include OGG/Vorbis support" ON)
OPTION(WANT_PULSEAUDIO	"Include PulseAudio support" ON)
OPTION(WANT_PORTAUDIO	"Include PortAudio support" ON)
OPTION(WANT_SNDIO	"Include sndio support" ON)
OPTION(WANT_SDL		"Include SDL (Simple DirectMedia Layer) support" ON)
OPTION(WANT_SF2		"Include SoundFont2 player plugin" ON)
OPTION(WANT_GIG		"Include GIG player plugin" ON)
option(WANT_SID		"Include Sid instrument" ON)
OPTION(WANT_STK		"Include Stk (Synthesis Toolkit) support" ON)
OPTION(WANT_SWH		"Include Steve Harris's LADSPA plugins" ON)
OPTION(WANT_TAP		"Include Tom's Audio Processing LADSPA plugins" ON)
OPTION(WANT_VST		"Include VST support" ON)
OPTION(WANT_VST_32	"Include 32-bit Windows VST support" ON)
OPTION(WANT_VST_64	"Include 64-bit Windows VST support" ON)
OPTION(WANT_WINMM	"Include WinMM MIDI support" OFF)
OPTION(WANT_DEBUG_FPE	"Debug floating point exceptions" OFF)
option(WANT_ASAN 	"Enable AddressSanitizer" OFF)
option(WANT_TSAN 	"Enable ThreadSanitizer" OFF)
option(WANT_MSAN 	"Enable MemorySanitizer" OFF)
option(WANT_UBSAN 	"Enable UndefinedBehaviorSanitizer" OFF)
option(WANT_RTSAN 	"Enable RealtimeSanitizer" OFF)
option(WANT_DEBUG_GPROF	"Enable gprof profiler" OFF)
OPTION(BUNDLE_QT_TRANSLATIONS	"Install Qt translation files for LMMS" OFF)
option(WANT_DEBUG_CPACK "Show detailed logs for packaging commands" OFF)
option(WANT_CPACK_TARBALL "Request CPack to create a tarball instead of an installer" OFF)
option(WANT_QT6 "Build with experimental Qt6 support" OFF)


# Set the target microarchitecture
if(TARGET_UARCH_FLAGS)
	if(TARGET_UARCH AND NOT TARGET_UARCH STREQUAL "custom")
		message(WARNING "Ignoring TARGET_UARCH since TARGET_UARCH_FLAGS was set")
	endif()

	set(_default_target_uarch "custom")
	message(STATUS "Setting target microarchitecture to 'custom'")
	message(STATUS "Target microarchitecture flags: ${TARGET_UARCH_FLAGS}")
elseif(TARGET_UARCH)
	message(STATUS "Setting target microarchitecture to '${TARGET_UARCH}'")
else()
	set(_default_target_uarch "none")
	message(STATUS "Setting target microarchitecture to 'none' since TARGET_UARCH was not set")
endif()

if(NOT TARGET_UARCH)
	set(TARGET_UARCH ${_default_target_uarch} CACHE STRING "Choose the target microarchitecture" FORCE)
	# Accepted options:
	# - "none":     No microarchitecture is set. Uses the compiler default.
	# - "official": Targets the baseline microarchitecture of official LMMS releases.
	# - "custom":   Targets the microarchitecture specified by TARGET_UARCH_FLAGS.
	# - "native":   Targets the highest microarchitecture level supported by the build machine.
	set_property(CACHE TARGET_UARCH PROPERTY STRINGS "none" "official" "custom" "native")
endif()

if(TARGET_UARCH STREQUAL "custom" OR TARGET_UARCH_FLAGS)
	add_compile_options(${TARGET_UARCH_FLAGS})
elseif(TARGET_UARCH STREQUAL "none")
	# Do nothing, use the compiler default
elseif(TARGET_UARCH STREQUAL "official")
	if(LMMS_HOST_X86_64)
		if(MSVC)
			# MSVC doesn't have /arch:x86-64-v2, but this is pretty close
			add_compile_options(/arch:SSE4.2)
		else()
			add_compile_options(-march=x86-64-v2)
		endif()
	elseif(LMMS_HOST_ARM64)
		if(LMMS_BUILD_WIN64)
			# Using Windows 11 minimum requirements
			# https://learn.microsoft.com/en-us/windows-hardware/design/minimum/minimum-hardware-requirements-overview
			if(MSVC)
				add_compile_options(/arch:armv8.1)
			else()
				add_compile_options(-march=armv8.1-a)
			endif()
		elseif(LMMS_BUILD_APPLE)
			# Chosen for Apple M1 support
			add_compile_options(-march=armv8.4-a)
		else()
			# Chosen for Raspberry Pi 4 support
			add_compile_options(-march=armv8-a)
		endif()
	else()
		message(WARNING "There are no official releases for the target architecture, so there is no official baseline microarchitecture")
	endif()
elseif(TARGET_UARCH STREQUAL "native")
	if(CMAKE_CROSSCOMPILING)
		message(FATAL_ERROR "Cannot target native microarchitecture while cross-compiling")
	endif()

	if(MSVC)
		include(CheckCPUFeatures)
		determine_msvc_native_arch(_arch_option)
		if(NOT "${_arch_option}" STREQUAL "")
			add_compile_options(${_arch_option})
		endif()
	else()
		add_compile_options(-march=native -mtune=native)
	endif()
endif()

IF(LMMS_BUILD_APPLE)
	# Fix linking on 10.14+. See issue #4762 on github
	LINK_DIRECTORIES("${APPLE_PREFIX}/lib")
	SET(WANT_ALSA OFF)
	SET(WANT_PULSEAUDIO OFF)
	SET(WANT_VST OFF)
	SET(STATUS_ALSA "<not supported on this platform>")
	SET(STATUS_PULSEAUDIO "<not supported on this platform>")
	SET(STATUS_APPLEMIDI "OK")
ELSE(LMMS_BUILD_APPLE)
	SET(STATUS_APPLEMIDI "<not supported on this platform>")
ENDIF(LMMS_BUILD_APPLE)


IF(LMMS_BUILD_WIN32 OR LMMS_BUILD_CYGWIN)
	SET(WANT_ALSA OFF)
	SET(WANT_PULSEAUDIO OFF)
	SET(WANT_SNDIO OFF)
	SET(WANT_WINMM ON)
	SET(BUNDLE_QT_TRANSLATIONS ON)
	SET(LMMS_HAVE_WINMM TRUE)
	if(NOT LMMS_BUILD_WIN64)
		set(WANT_VST_64 OFF)
	endif()
	SET(STATUS_ALSA "<not supported on this platform>")
	SET(STATUS_PULSEAUDIO "<not supported on this platform>")
	SET(STATUS_SNDIO "<not supported on this platform>")
	SET(STATUS_WINMM "OK")
	SET(STATUS_APPLEMIDI "<not supported on this platform>")
ELSE()
	SET(STATUS_WINMM "<not supported on this platform>")
ENDIF()

IF(LMMS_BUILD_OPENBSD)
	# LMMS finds SDL and compiles fine with it enabled, but it doesn't
	# appear as an option when choosing an audio backend in settings for
	# some reason. This might be fixable, but the OpenBSD ports
	# maintainers have also explicitly disabled SDL since 2010-10-28.
	# https://cvsweb.openbsd.org/checkout/ports/audio/lmms/Makefile?rev=1.1
	SET(WANT_SDL OFF)
	SET(STATUS_SDL "<not supported on this platform>")
	# “explicitly disable pulseaudio in these ports so they won't pick
	# it up when it becomes available.”
	# https://cvsweb.openbsd.org/checkout/ports/audio/lmms/Makefile?rev=1.5
	SET(WANT_PULSEAUDIO OFF)
	SET(STATUS_PULSEAUDIO "<not supported on this platform>")
	# OpenBSD does not and never will have WINE, which is necessary for
	# Windows VST support.
	# TODO: Is Linux VST support on OpenBSD possible?
	SET(WANT_VST OFF)
	SET(STATUS_VST "<not supported on this platform>")
	SET(STATUS_VST_32 "<not supported on this platform>")
	SET(STATUS_VST_64 "<not supported on this platform>")
ENDIF()

if(LMMS_BUILD_WASM)
	# The browser sandbox has no host audio/MIDI APIs. SDL2's Emscripten port
	# supplies the Web Audio output path; host backends and native plugin hosts
	# are not part of the wasm target.
	set(WANT_ALSA OFF)
	set(WANT_JACK OFF)
	set(WANT_WEAKJACK OFF)
	set(WANT_SNDIO OFF)
	set(WANT_PORTAUDIO OFF)
	set(WANT_PULSEAUDIO OFF)
	set(WANT_WINMM OFF)
	set(WANT_VST OFF)
	set(WANT_VST_32 OFF)
	set(WANT_VST_64 OFF)
	set(WANT_LV2 OFF)
	set(WANT_SUIL OFF)
	set(WANT_CARLA OFF)
	set(WANT_CALF OFF)
	set(WANT_CAPS OFF)
	set(WANT_CMT OFF)
	set(WANT_SWH OFF)
	set(WANT_TAP OFF)
	set(WANT_SF2 OFF)
	set(WANT_GIG OFF)
	set(WANT_STK OFF)
	set(WANT_SID OFF)
	set(WANT_MP3LAME OFF)
	set(WANT_OGGVORBIS OFF)
	set(WANT_SDL ON)

	# Emscripten port flags must reach both compilation and final linking.
	add_compile_options(-sUSE_SDL=2)
	add_link_options(-sUSE_SDL=2)
endif()

SET(CMAKE_CXX_STANDARD_REQUIRED ON)

CHECK_INCLUDE_FILES(pthread.h LMMS_HAVE_PTHREAD_H)
CHECK_INCLUDE_FILES(semaphore.h LMMS_HAVE_SEMAPHORE_H)
CHECK_INCLUDE_FILES(unistd.h LMMS_HAVE_UNISTD_H)
CHECK_INCLUDE_FILES(sys/ipc.h LMMS_HAVE_SYS_IPC_H)
CHECK_INCLUDE_FILES(sys/times.h LMMS_HAVE_SYS_TIMES_H)
CHECK_INCLUDE_FILES(sys/prctl.h LMMS_HAVE_SYS_PRCTL_H)
CHECK_INCLUDE_FILES(sched.h LMMS_HAVE_SCHED_H)
CHECK_INCLUDE_FILES(sys/soundcard.h LMMS_HAVE_SYS_SOUNDCARD_H)
CHECK_INCLUDE_FILES(soundcard.h LMMS_HAVE_SOUNDCARD_H)
CHECK_INCLUDE_FILES(fcntl.h LMMS_HAVE_FCNTL_H)
CHECK_INCLUDE_FILES(sys/ioctl.h LMMS_HAVE_SYS_IOCTL_H)
CHECK_INCLUDE_FILES(process.h LMMS_HAVE_PROCESS_H)

include(CheckLibraryExists)
check_library_exists(rt shm_open "" LMMS_HAVE_LIBRT)

LIST(APPEND CMAKE_PREFIX_PATH "${CMAKE_INSTALL_PREFIX}")

if(WANT_QT6)
	set(QT_VERSION_MAJOR 6)
	if(MSVC)
		set(LMMS_QT_MIN_VERSION 6.8.0)
	else()
		set(LMMS_QT_MIN_VERSION 6.0.0)
	endif()
	set(STATUS_QT6 "Enabled")
else()
	set(QT_VERSION_MAJOR 5)
	set(LMMS_QT_MIN_VERSION 5.15.0)
	set(STATUS_QT6 "Disabled")
endif()

find_package(Qt${QT_VERSION_MAJOR} ${LMMS_QT_MIN_VERSION} COMPONENTS Core Gui Widgets Xml Svg REQUIRED)
find_package(Qt${QT_VERSION_MAJOR} COMPONENTS LinguistTools QUIET)

message(STATUS "Using Qt version: ${Qt${QT_VERSION_MAJOR}_VERSION}")

include_directories(SYSTEM
	${Qt${QT_VERSION_MAJOR}Core_INCLUDE_DIRS}
	${Qt${QT_VERSION_MAJOR}Gui_INCLUDE_DIRS}
	${Qt${QT_VERSION_MAJOR}Widgets_INCLUDE_DIRS}
	${Qt${QT_VERSION_MAJOR}Xml_INCLUDE_DIRS}
)

set(QT_LIBRARIES
	Qt${QT_VERSION_MAJOR}::Core
	Qt${QT_VERSION_MAJOR}::Gui
	Qt${QT_VERSION_MAJOR}::Widgets
	Qt${QT_VERSION_MAJOR}::Xml
	Qt${QT_VERSION_MAJOR}::Svg
)

IF(LMMS_BUILD_LINUX AND WANT_VST AND NOT WANT_QT6)
    FIND_PACKAGE(Qt5 COMPONENTS X11Extras REQUIRED)
    LIST(APPEND QT_LIBRARIES Qt5::X11Extras)
ENDIF()

# Resolve qmake to full path for use in packaging scripts
if(TARGET Qt${QT_VERSION_MAJOR}::qmake)
	get_target_property(QT_QMAKE_EXECUTABLE Qt${QT_VERSION_MAJOR}::qmake IMPORTED_LOCATION)
endif()

# Find the location of Qt translation files when qmake is available.
if(QT_QMAKE_EXECUTABLE)
	execute_process(COMMAND ${QT_QMAKE_EXECUTABLE} -query QT_INSTALL_TRANSLATIONS
		OUTPUT_VARIABLE QT_TRANSLATIONS_DIR
		OUTPUT_STRIP_TRAILING_WHITESPACE
		ERROR_QUIET
	)
endif()
IF(EXISTS "${QT_TRANSLATIONS_DIR}")
	MESSAGE("-- Found Qt translations in ${QT_TRANSLATIONS_DIR}")
	ADD_DEFINITIONS("-DQT_TRANSLATIONS_DIR=\"${QT_TRANSLATIONS_DIR}\"")
ENDIF()

FIND_PACKAGE(Qt${QT_VERSION_MAJOR}Test)
SET(QT_QTTEST_LIBRARY Qt${QT_VERSION_MAJOR}::Test)

# check for libsndfile
if(LMMS_BUILD_WASM)
	set(SNDFILE_FOUND TRUE)
	set(SndFile_FOUND TRUE)
	set(SndFile_VERSION 1.2.2)
	set(SndFile_INCLUDE_DIRS "${libsndfile_SOURCE_DIR}/include")
	set(STATUS_SNDFILE "Bundled for WebAssembly")
else()
	FIND_PACKAGE(SndFile REQUIRED)
endif()
IF(SNDFILE_FOUND)
	IF(LMMS_BUILD_WASM)
		SET(LMMS_HAVE_SNDFILE_MP3 FALSE)
		SET(STATUS_SNDFILE_MP3 "Disabled for WebAssembly")
	ELSEIF(SndFile_VERSION VERSION_GREATER_EQUAL "1.1.0")
		SET(LMMS_HAVE_SNDFILE_MP3 TRUE)
	ELSE()
		MESSAGE("libsndfile version is < 1.1.0; MP3 import disabled")
		SET(LMMS_HAVE_SNDFILE_MP3 FALSE)
	ENDIF()
ELSE()
	MESSAGE(FATAL_ERROR "LMMS requires libsndfile1 and libsndfile1-dev >= 1.0.18 - please install, remove CMakeCache.txt and try again!")
ENDIF()
# check if we can use SFC_SET_COMPRESSION_LEVEL
INCLUDE(CheckCXXSourceCompiles)
CHECK_CXX_SOURCE_COMPILES(
	"#include <sndfile.h>
		int main() {SFC_SET_COMPRESSION_LEVEL;}"
	LMMS_HAVE_SF_COMPLEVEL
)

# check for perl
if(LMMS_BUILD_APPLE)
	# Prefer system perl over Homebrew, MacPorts, etc
	set(Perl_ROOT "/usr/bin")
endif()
find_package(Perl)

if(WANT_LV2)
	find_package(Lilv)
	if(Lilv_FOUND)
		set(LMMS_HAVE_LV2 TRUE)
		set(STATUS_LV2 "OK")
	else()
		set(STATUS_LV2 "not found, install lilv or set PKG_CONFIG_PATH appropriately")
	endif()
else()
	set(STATUS_LV2 "not built as requested")
endif()

IF(WANT_SUIL)
	IF(PKG_CONFIG_FOUND)
		PKG_CHECK_MODULES(SUIL suil-0)
		IF(SUIL_FOUND)
			SET(LMMS_HAVE_SUIL TRUE)
			SET(STATUS_SUIL "OK")
			find_package(SuilModules)
		ELSE()
			SET(STATUS_SUIL "not found, install it or set PKG_CONFIG_PATH appropriately")
		ENDIF()
	ELSE()
		SET(STATUS_SUIL "not found, requires pkg-config")
	ENDIF()
ELSE(WANT_SUIL)
	SET(STATUS_SUIL "not built as requested")
ENDIF(WANT_SUIL)

IF(WANT_CALF)
	SET(LMMS_HAVE_CALF TRUE)
	SET(STATUS_CALF "OK")
ELSE(WANT_CALF)
	SET(STATUS_CALF "not built as requested")
ENDIF(WANT_CALF)

IF(WANT_CAPS)
	SET(LMMS_HAVE_CAPS TRUE)
	SET(STATUS_CAPS "OK")
ELSE(WANT_CAPS)
	SET(STATUS_CAPS "not built as requested")
ENDIF(WANT_CAPS)

IF(WANT_CMT)
	SET(LMMS_HAVE_CMT TRUE)
	SET(STATUS_CMT "OK")
ELSE(WANT_CMT)
	SET(STATUS_CMT "not built as requested")
ENDIF(WANT_CMT)

IF(WANT_SWH)
	IF(PERL_FOUND)
		SET(LMMS_HAVE_SWH TRUE)
		SET(STATUS_SWH "OK")
	ELSE()
		SET(STATUS_SWH "Skipping, perl is missing")
	ENDIF()
ELSE(WANT_SWH)
	SET(STATUS_SWH "not built as requested")
ENDIF(WANT_SWH)

IF(WANT_TAP)
	SET(LMMS_HAVE_TAP TRUE)
	SET(STATUS_TAP "OK")
ELSE(WANT_TAP)
	SET(STATUS_TAP "not built as requested")
ENDIF(WANT_TAP)


# check for CARLA
IF(WANT_CARLA)
	PKG_CHECK_MODULES(CARLA carla-native-plugin)
	# look for carla under old name
	IF(NOT CARLA_FOUND)
		PKG_CHECK_MODULES(CARLA carla-standalone>=1.9.5)
	ENDIF()
	IF(CARLA_FOUND)
		SET(LMMS_HAVE_CARLA TRUE)
		SET(STATUS_CARLA "OK")
	ELSE(CARLA_FOUND)
		SET(LMMS_HAVE_WEAKCARLA TRUE)
		SET(STATUS_CARLA "OK (weak linking enabled)")
	ENDIF(CARLA_FOUND)
ENDIF(WANT_CARLA)


# check for SDL2
IF(WANT_SDL)
	FIND_PACKAGE(SDL2)
	IF(SDL2_FOUND)
		SET(LMMS_HAVE_SDL TRUE)
		SET(STATUS_SDL "OK")
		SET(SDL2_LIBRARY "SDL2::SDL2")
	ELSE()
		SET(STATUS_SDL "not found, please install libsdl2-dev (or similar) if you require SDL support")
		SET(SDL2_LIBRARY "")
	ENDIF()
ENDIF()

# check for Sid
if(WANT_SID)
	if(PERL_FOUND)
		set(LMMS_HAVE_SID TRUE)
		set(STATUS_SID "OK")
	else()
		set(STATUS_SID "not found, please install perl if you require the Sid instrument")
	endif()
endif()

# check for Stk
IF(WANT_STK)
	FIND_PACKAGE(STK)
	IF(STK_FOUND)
		SET(LMMS_HAVE_STK TRUE)
		SET(STATUS_STK "OK")
	ELSE(STK_FOUND)
		SET(STK_INCLUDE_DIR "")
		SET(STATUS_STK "not found, please install libstk-dev or libstk0-dev (or similar)"
			"if you require the Mallets instrument")
	ENDIF(STK_FOUND)
ENDIF(WANT_STK)


# check for PortAudio
IF(WANT_PORTAUDIO)
	FIND_PACKAGE(Portaudio)
	IF(Portaudio_FOUND)
		SET(LMMS_HAVE_PORTAUDIO TRUE)
		SET(STATUS_PORTAUDIO "OK")
	ELSE()
		SET(STATUS_PORTAUDIO "not found, please install portaudio19-dev (or similar, version >= 1.9) "
			"if you require PortAudio support")
	ENDIF()
ENDIF(WANT_PORTAUDIO)

# check for PulseAudio
IF(WANT_PULSEAUDIO)
	FIND_PACKAGE(PulseAudio)
	IF(PULSEAUDIO_FOUND)
		SET(LMMS_HAVE_PULSEAUDIO TRUE)
		SET(STATUS_PULSEAUDIO "OK")
	ELSE(PULSEAUDIO_FOUND)
		SET(STATUS_PULSEAUDIO "not found, please install libpulse-dev (or similar) "
			"if you require PulseAudio support")
	ENDIF(PULSEAUDIO_FOUND)
ENDIF(WANT_PULSEAUDIO)
IF(NOT LMMS_HAVE_PULSEAUDIO)
	SET(PULSEAUDIO_INCLUDE_DIR "")
	SET(PULSEAUDIO_LIBRARIES "")
ENDIF(NOT LMMS_HAVE_PULSEAUDIO)


# check for MP3/Lame-libraries
IF(WANT_MP3LAME)
	FIND_PACKAGE(Lame)
	IF(LAME_FOUND)
		SET(LMMS_HAVE_MP3LAME TRUE)
		SET(STATUS_MP3LAME "OK")
	ELSE(LAME_FOUND)
		SET(STATUS_MP3LAME "not found, please install libmp3lame-dev (or similar)")
	ENDIF(LAME_FOUND)
ELSE(WANT_MP3LAME)
	SET(STATUS_MP3LAME "Disabled for build")
ENDIF(WANT_MP3LAME)

# check for OGG/Vorbis-libraries
IF(WANT_OGGVORBIS)
	FIND_PACKAGE(OggVorbis)
	IF(OGGVORBIS_FOUND)
		SET(LMMS_HAVE_OGGVORBIS TRUE)
		SET(STATUS_OGGVORBIS "OK")
	ELSE(OGGVORBIS_FOUND)
		SET(STATUS_OGGVORBIS "not found, libogg-dev and libvorbis-dev (or similar) "
			"is highly recommended")
	ENDIF(OGGVORBIS_FOUND)
ENDIF(WANT_OGGVORBIS)


# check for ALSA
IF(WANT_ALSA)
	FIND_PACKAGE(Alsa)
	IF(ALSA_FOUND)
		SET(LMMS_HAVE_ALSA TRUE)
		SET(STATUS_ALSA "OK")
	ELSE(ALSA_FOUND)
		SET(STATUS_ALSA "not found, please install libasound2-dev (or similar) "
			"if you require ALSA support")
	ENDIF(ALSA_FOUND)
ENDIF(WANT_ALSA)
IF(NOT LMMS_HAVE_ALSA)
	SET(ASOUND_LIBRARY "")
ENDIF(NOT LMMS_HAVE_ALSA)


# check for JACK
IF(WANT_JACK)
	IF(WANT_WEAKJACK)
		SET(LMMS_HAVE_WEAKJACK TRUE)
		SET(STATUS_JACK "OK (weak linking enabled)")
		set(JACK_INCLUDE_DIRS "")
		set(JACK_LIBRARIES weakjack)
		SET(LMMS_HAVE_JACK TRUE)
		SET(LMMS_HAVE_JACK_PRENAME TRUE)
		SET(JACK_FOUND TRUE)
	ELSE()
		PKG_CHECK_MODULES(JACK jack>=0.77)
		IF(JACK_FOUND)
			SET(LMMS_HAVE_JACK TRUE)
			SET(STATUS_JACK "OK")
			SET(CMAKE_REQUIRED_LIBRARIES_BACKUP "${CMAKE_REQUIRED_LIBRARIES}")
			SET(CMAKE_REQUIRED_LIBRARIES "${JACK_LIBRARIES}")
			CHECK_LIBRARY_EXISTS(jack jack_port_rename "" LMMS_HAVE_JACK_PRENAME)
			SET(CMAKE_REQUIRED_LIBRARIES "${CMAKE_REQUIRED_LIBRARIES_BACKUP}")
			UNSET(CMAKE_REQUIRED_LIBRARIES_BACKUP)
		ENDIF()
	ENDIF()

	IF(NOT JACK_FOUND)
		SET(JACK_INCLUDE_DIRS "")
		SET(STATUS_JACK "not found")
	ENDIF()
ENDIF(WANT_JACK)

# check for FFTW3F-library
if(NOT LMMS_BUILD_WASM)
	FIND_PACKAGE(FFTW COMPONENTS fftw3f REQUIRED)
endif()

# check for FLTK
set(FLTK_SKIP_OPENGL TRUE)
set(FLTK_SKIP_FORMS TRUE)
set(FLTK_SKIP_IMAGES TRUE)
set(FLTK_SKIP_MATH TRUE)
if(MINGW_PREFIX)
	set(FLTK_SKIP_FLUID TRUE)
endif()
FIND_PACKAGE(FLTK)
IF(FLTK_FOUND)
	SET(STATUS_ZYN "OK")
ELSE()
	SET(STATUS_ZYN "not found, please install fltk")
ENDIF()

# check for FluidSynth
if(WANT_SF2)
	find_package(FluidSynth 2.2.0)
	if(FluidSynth_FOUND)
		set(LMMS_HAVE_FLUIDSYNTH TRUE)
		set(STATUS_FLUIDSYNTH "OK")
	else()
		set(STATUS_FLUIDSYNTH "not found, libfluidsynth-dev (or similar)"
			"is highly recommended")
	endif()
endif()

# check for libgig
If(WANT_GIG)
	PKG_CHECK_MODULES(GIG gig)
	IF(GIG_FOUND)
		SET(LMMS_HAVE_GIG TRUE)
		SET(STATUS_GIG "OK")
	ELSE(GIG_FOUND)
		SET(STATUS_GIG "not found, libgig needed for decoding .gig files")
	ENDIF(GIG_FOUND)
ENDIF(WANT_GIG)

# check for pthreads
IF(LMMS_BUILD_LINUX OR LMMS_BUILD_APPLE OR LMMS_BUILD_OPENBSD OR LMMS_BUILD_FREEBSD OR LMMS_BUILD_HAIKU)
	FIND_PACKAGE(Threads)
ENDIF(LMMS_BUILD_LINUX OR LMMS_BUILD_APPLE OR LMMS_BUILD_OPENBSD OR LMMS_BUILD_FREEBSD OR LMMS_BUILD_HAIKU)

# check for sndio (roaraudio won't work yet)
IF(WANT_SNDIO)
	FIND_PACKAGE(Sndio)
	IF(SNDIO_FOUND)
		SET(LMMS_HAVE_SNDIO TRUE)
        	SET(STATUS_SNDIO "OK")
    	ELSE()
        	SET(STATUS_SNDIO "<not found or not supported on this platform>")
	ENDIF(SNDIO_FOUND)
ENDIF(WANT_SNDIO)

# check for WINE
if(WANT_VST)
	if((WANT_VST_32 OR WANT_VST_64) AND NOT LMMS_BUILD_WIN32)
		find_package(Wine)
		include(CheckWineGcc)
	endif()
	macro(check_vst bits)
		if(NOT WANT_VST_${bits})
			set(STATUS_VST_${bits} "Not built, as requested")
		elseif(LMMS_BUILD_WIN32)
			set(STATUS_VST_${bits} "OK")
			set(LMMS_HAVE_VST_${bits} TRUE)
		elseif(NOT WINE_FOUND)
			set(STATUS_VST_${bits} "not found, please install (lib)wine-dev (or similar) - 64 bit systems additionally need gcc-multilib and g++-multilib")
		else()
			CheckWineGcc("${bits}" "${WINEGCC}" WINEGCC_WORKING)
			if(WINEGCC_WORKING)
				set(LMMS_HAVE_VST_${bits} TRUE)
				if(WINE_LIBRARY_FIX)
					set(STATUS_VST_${bits} "OK, with workaround linking ${WINE_LIBRARY_FIX}")
				else()
					set(STATUS_VST_${bits} "OK")
				endif()
			else()
				set(STATUS_VST_${bits} "winegcc fails to compile ${bits}-bit binaries, please make sure you have ${bits}-bit GCC libraries")
			endif()
		endif()
	endmacro()
	check_vst(32)
	check_vst(64)
	if(LMMS_HAVE_VST_32 OR LMMS_HAVE_VST_64 OR LMMS_BUILD_LINUX)
		set(LMMS_HAVE_VST TRUE)
		set(STATUS_VST "OK")
	else()
		set(STATUS_VST "No hosts selected and available")
	endif()
	if(WINE_ASLR_ENABLED)
		set(STATUS_VST_64 "${STATUS_VST_64}\n\tWARNING: You are using wine ${WINE_VERSION} which cannot disable ASLR, please consider upgrading to wine 10.14 or higher.  ASLR may cause crashes with older VSTs.")
	endif()
endif()

IF(WANT_DEBUG_FPE)
	IF(LMMS_BUILD_LINUX OR LMMS_BUILD_APPLE)
		SET(LMMS_DEBUG_FPE TRUE)
		SET (STATUS_DEBUG_FPE "Enabled")
	ELSE()
		SET (STATUS_DEBUG_FPE "Wanted but disabled due to unsupported platform")
	ENDIF()
ELSE()
	SET (STATUS_DEBUG_FPE "Disabled")
ENDIF(WANT_DEBUG_FPE)

if(WANT_DEBUG_CPACK)
	if((LMMS_BUILD_WIN32 AND CMAKE_VERSION VERSION_LESS "3.19") OR WANT_CPACK_TARBALL)
		set(STATUS_DEBUG_CPACK "Wanted but disabled due to unsupported configuration")
	else()
		set(CPACK_DEBUG TRUE)
		set(STATUS_DEBUG_CPACK "Enabled")
	endif()
else()
	set(STATUS_DEBUG_CPACK "Disabled")
endif()

# check for libsamplerate
if(LMMS_BUILD_WASM)
	set(Samplerate_FOUND TRUE)
	set(SampleRate_FOUND TRUE)
	set(Samplerate_VERSION 0.2.2)
	set(STATUS_SAMPLERATE "Bundled for WebAssembly")
else()
	FIND_PACKAGE(Samplerate 0.1.8 MODULE REQUIRED)
endif()

IF(NOT CMAKE_BUILD_TYPE)
	message(STATUS "Setting build type to 'Release' as none was specified.")
	set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build." FORCE)
	# Set the possible values of build type for cmake-gui
	SET_PROPERTY(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release"
		"MinSizeRel" "RelWithDebInfo")
ENDIF()

SET(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} -DLMMS_DEBUG")
SET(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -DLMMS_DEBUG")

if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
	add_compile_definitions(NDEBUG)
	SET(STATUS_ASSERTIONS "Disabled")
else()
	remove_definitions(-DNDEBUG)
	SET(STATUS_ASSERTIONS "Enabled")
endif()

if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.16")
	set(NOOP_COMMAND "${CMAKE_COMMAND}" "-E" "true")
else()
	set(NOOP_COMMAND "${CMAKE_COMMAND}" "-E" "echo")
endif()

if(STRIP)
	# TODO CMake 3.19: Now that CONFIG generator expressions support testing for
	# multiple configurations, combine the OR into a single CONFIG expression.
	set(STRIP_COMMAND "$<IF:$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>,${NOOP_COMMAND},${STRIP}>")
else()
	set(STRIP_COMMAND "${NOOP_COMMAND}")
endif()

# people simply updating git will still have this and mess up build with it
FILE(REMOVE include/lmmsconfig.h)

FILE(GLOB LMMS_INCLUDES "${CMAKE_SOURCE_DIR}/include/*.h")
if(LMMS_BUILD_WASM)
	# RemotePlugin owns a native QProcess and is not available in Qt WebAssembly.
	# Exclude its header from the source list so AUTOMOC does not generate moc code.
	list(FILTER LMMS_INCLUDES EXCLUDE REGEX "/RemotePlugin\\.h$")
endif()
LIST(SORT LMMS_INCLUDES)

# Get list of all committers from git history, ordered by number of commits.
# The CONTRIBUTORS file is used by AboutDialog. This information can be provided
# with -DCONTRIBUTORS=/path/to/CONTRIBUTORS instead. For instance, to generate
# this file for version 1.2.2, the command is:
#   git shortlog -sne v1.2.2 | cut -c8-
if(NOT CONTRIBUTORS)
	set(CONTRIBUTORS "${CMAKE_BINARY_DIR}/CONTRIBUTORS")
	find_package(Git)
	if(Git_FOUND)
		# See https://stackoverflow.com/a/73086566/8704745
		message(STATUS "Using Git to generate the CONTRIBUTORS file")
		execute_process(
			COMMAND "${GIT_EXECUTABLE}" log
			COMMAND "${GIT_EXECUTABLE}" shortlog -sne
			OUTPUT_VARIABLE _contributors
			WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
			RESULT_VARIABLE _result
			ERROR_VARIABLE _error
			TIMEOUT 5
		)
		if(_result EQUAL 0)
			string(REGEX REPLACE "[0-9\t ]+([^\r\n]+)" "\\1" _contributors "${_contributors}")
			file(WRITE "${CONTRIBUTORS}" "${_contributors}")
		else()
			message(WARNING "Failed to generate the CONTRIBUTORS file, so copying doc/CONTRIBUTORS instead\n${_error}")
			file(COPY "${CMAKE_SOURCE_DIR}/doc/CONTRIBUTORS" DESTINATION "${CMAKE_BINARY_DIR}")
		endif()
	else()
		message(WARNING "Git was not found, so we'll copy doc/CONTRIBUTORS instead of generating it")
		file(COPY "${CMAKE_SOURCE_DIR}/doc/CONTRIBUTORS" DESTINATION "${CMAKE_BINARY_DIR}")
	endif()
else()
	message(STATUS "A CONTRIBUTORS file was provided, so we'll use that instead of generating it")
endif()

# we somehow have to make LMMS-binary depend on MOC-files
ADD_FILE_DEPENDENCIES("${CMAKE_BINARY_DIR}/lmmsconfig.h")

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT WIN32)
	set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fPIC -DPIC")
	set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -DPIC")
elseif(MSVC)
	# Use UTF-8 as the source and execution character set
	add_compile_options("/utf-8")
ENDIF()

# gcc builds support gprof for profiling
# clang too seems to support gprof, but i couldn't get it working.
# if needed, change the if condition to "GNU|CLANG"
if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU")
	set(STATUS_GPROF ", NOT SUPPORTED BY THIS COMPILER")
	set(WANT_DEBUG_GPROF OFF)
endif()

if(WANT_DEBUG_GPROF)
	add_compile_options(-pg)
	add_link_options(-pg)
	set(STATUS_GPROF "OK")
else()
	set(STATUS_GPROF "Disabled ${STATUS_GPROF}")
endif()

function(add_sanitizer sanitizer supported_compilers want_flag status_flag)
	if(NOT ${want_flag})
		set(${status_flag} "Disabled" PARENT_SCOPE)
		return()
	endif()

	if(NOT (CMAKE_CXX_COMPILER_ID MATCHES "${supported_compilers}"))
		set(${status_flag} "Wanted but disabled due to unsupported compiler" PARENT_SCOPE)
		return()
	endif()

	set("${status_flag}" "Enabled" PARENT_SCOPE)
	string(REPLACE ";" " " additional_flags "${ARGN}")

	add_compile_options(-fsanitize=${sanitizer} ${additional_flags})
	add_link_options(-fsanitize=${sanitizer} ${additional_flags})
endfunction()

add_sanitizer(address "GNU|Clang|MSVC" WANT_ASAN STATUS_ASAN)
add_sanitizer(thread "GNU|Clang" WANT_TSAN STATUS_TSAN)
add_sanitizer(memory "Clang" WANT_MSAN STATUS_MSAN -fno-omit-frame-pointer)
add_sanitizer(realtime "Clang" WANT_RTSAN STATUS_RTSAN)

# UBSan does not link with vptr enabled due to a problem with references from PeakControllerEffect
# not being found by PeakController
add_sanitizer(undefined "GNU|Clang" WANT_UBSAN STATUS_UBSAN -fno-sanitize=vptr)

# Add warning and error flags
include(ErrorFlags)

# use ccache
include(CompileCache)

# make sub-directories
ADD_SUBDIRECTORY(cmake)
ADD_SUBDIRECTORY(src)
ADD_SUBDIRECTORY(plugins)

if(LMMS_BUILD_WASM)
	get_property(LMMS_WASM_PLUGIN_TARGETS GLOBAL PROPERTY LMMS_WASM_PLUGIN_TARGETS)
	set(_lmms_wasm_plugin_names "")
	foreach(_plugin IN LISTS LMMS_WASM_PLUGIN_TARGETS)
		string(APPEND _lmms_wasm_plugin_names "\"$<TARGET_FILE_NAME:${_plugin}>\",")
	endforeach()
	file(WRITE "${CMAKE_BINARY_DIR}/lmms-wasm-plugin-loader.js.in"
		"var LMMS_WASM_PLUGIN_FILES = [${_lmms_wasm_plugin_names}];\n"
		"Module.preRun = Module.preRun || [];\n"
		"Module.preRun.push(function() {\n"
		"  var files = LMMS_WASM_PLUGIN_FILES;\n"
		"  var base = new URL('lib/lmms/', document.baseURI).href;\n"
		"  try { FS.mkdir('/lib'); } catch (e) {}\n"
		"  try { FS.mkdir('/lib/lmms'); } catch (e) {}\n"
		"  files.forEach(function(name) {\n"
		"    var dependency = 'lmms-plugin-' + name;\n"
		"    Module.addRunDependency(dependency);\n"
		"    fetch(base + encodeURIComponent(name)).then(function(response) {\n"
		"      if (!response.ok) throw new Error('HTTP ' + response.status + ' loading ' + name);\n"
		"      return response.arrayBuffer();\n"
		"    }).then(function(buffer) { FS.writeFile('/lib/lmms/' + name, new Uint8Array(buffer)); })\n"
		"      .catch(function(error) { console.error(error); })\n"
		"      .finally(function() { Module.removeRunDependency(dependency); });\n"
		"  });\n"
		"});\n")
	file(GENERATE
		OUTPUT "${CMAKE_BINARY_DIR}/lmms-wasm-plugin-loader.js"
		INPUT "${CMAKE_BINARY_DIR}/lmms-wasm-plugin-loader.js.in"
	)
	if(TARGET lmms)
		target_link_options(lmms PRIVATE
			# Use Emscripten's standard HTML bootstrap. Qt's wasm toolchain adds
			# MODULARIZE=1 and a custom EXPORT_NAME, but the default shell.html
			# cannot bootstrap that custom factory name.
			"-sMODULARIZE=0"
			"-sEXPORT_NAME=Module"
			"-sMAIN_MODULE=2"
			"-sALLOW_MEMORY_GROWTH=1"
			"-sFORCE_FILESYSTEM=1"
			"-sEXIT_RUNTIME=1"
			"SHELL:--pre-js ${CMAKE_BINARY_DIR}/lmms-wasm-plugin-loader.js"
			"SHELL:--preload-file ${CMAKE_SOURCE_DIR}/data@/usr/local/share/lmms"
		)
	endif()
endif()

if(NOT LMMS_BUILD_WASM)
	ADD_SUBDIRECTORY(tests)
endif()
ADD_SUBDIRECTORY(data)

# install tasks
if(NOT LMMS_BUILD_WASM)
	ADD_SUBDIRECTORY(cmake/install)
endif()

# install headers

IF(LMMS_BUILD_LINUX)
	INSTALL(FILES ${LMMS_INCLUDES}
		"${CMAKE_BINARY_DIR}/lmmsconfig.h"
		"${CMAKE_BINARY_DIR}/lmmsversion.h"
		"${CMAKE_SOURCE_DIR}/src/gui/embed.cpp"
		DESTINATION "include/lmms/")
ENDIF(LMMS_BUILD_LINUX)

#
# add distclean-target
#
ADD_CUSTOM_TARGET(distclean
			COMMAND make clean
			COMMAND rm -rf `find -name cmake_install.cmake` `find -name Makefile` `find -type d -name CMakeFiles` CMakeCache.txt lmmsconfig.h)

#
# add tarball-target
#
SET(TMP "lmms-${VERSION}")
ADD_CUSTOM_TARGET(dist
			COMMAND make clean
			COMMAND rm -rf "${TMP}"
			COMMAND mkdir -p "${TMP}"
			COMMAND cp CMakeLists.txt LICENSE.txt INSTALL.txt README.md "${TMP}"
			COMMAND cp -r buildtools cmake data doc include plugins src "${TMP}"
			COMMAND rm -rf `find "${TMP}" -name cmake_install.cmake` `find "${TMP}" -name Makefile` `find "${TMP}" -type d -name CMakeFiles` "${TMP}/CMakeCache.txt"
			COMMAND tar cjf lmms-${VERSION}-src.tar.bz2 "${TMP}"
			COMMAND rm -rf "${TMP}")


#
# add uninstall-target
#
ADD_CUSTOM_TARGET(uninstall
	COMMAND ${CMAKE_COMMAND} -DCMAKE_INSTALL_PREFIX="${CMAKE_INSTALL_PREFIX}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/uninstall.cmake"
)

#
# display configuration information
#

MESSAGE("\n"
"Installation Summary\n"
"--------------------\n"
"* Install Directory           : ${CMAKE_INSTALL_PREFIX}\n"
)

MESSAGE(
"Supported audio interfaces\n"
"--------------------------\n"
"* ALSA                        : ${STATUS_ALSA}\n"
"* JACK                        : ${STATUS_JACK}\n"
"* Sndio                       : ${STATUS_SNDIO}\n"
"* PortAudio                   : ${STATUS_PORTAUDIO}\n"
"* PulseAudio                  : ${STATUS_PULSEAUDIO}\n"
"* SDL                         : ${STATUS_SDL}\n"
)

MESSAGE(
"Supported MIDI interfaces\n"
"-------------------------\n"
"* ALSA                        : ${STATUS_ALSA}\n"
"* Sndio                       : ${STATUS_SNDIO}\n"
"* JACK                        : ${STATUS_JACK}\n"
"* WinMM                       : ${STATUS_WINMM}\n"
"* AppleMidi                   : ${STATUS_APPLEMIDI}\n"
)

MESSAGE(
"Supported file formats for project export\n"
"-----------------------------------------\n"
"* WAVE                        : OK\n"
"* FLAC                        : OK\n"
"* OGG/VORBIS                  : ${STATUS_OGGVORBIS}\n"
"* MP3/Lame                    : ${STATUS_MP3LAME}\n"
)

MESSAGE(
"Optional plugins\n"
"----------------\n"
"* Lv2 plugins                 : ${STATUS_LV2}\n"
"* SUIL for plugin UIs         : ${STATUS_SUIL}\n"
"* ZynAddSubFX instrument      : ${STATUS_ZYN}\n"
"* Carla Patchbay & Rack       : ${STATUS_CARLA}\n"
"* SoundFont2 player           : ${STATUS_FLUIDSYNTH}\n"
"* Sid instrument              : ${STATUS_SID}\n"
"* Stk Mallets                 : ${STATUS_STK}\n"
"* VST plugin host             : ${STATUS_VST}\n"
"  * 32-bit Windows host       : ${STATUS_VST_32}\n"
"  * 64-bit Windows host       : ${STATUS_VST_64}\n"
"* CALF LADSPA plugins         : ${STATUS_CALF}\n"
"* CAPS LADSPA plugins         : ${STATUS_CAPS}\n"
"* CMT LADSPA plugins          : ${STATUS_CMT}\n"
"* TAP LADSPA plugins          : ${STATUS_TAP}\n"
"* SWH LADSPA plugins          : ${STATUS_SWH}\n"
"* GIG player                  : ${STATUS_GIG}\n"
)

MESSAGE(
"Developer options\n"
"-----------------------------------------\n"
"* Debug FP exceptions               : ${STATUS_DEBUG_FPE}\n"
"* Debug packaging commands          : ${STATUS_DEBUG_CPACK}\n"
"* Profile using GNU profiler        : ${STATUS_GPROF}\n"
"* Sanitize using AddressSanitizer   : ${STATUS_ASAN}\n"
"* Sanitize using ThreadSanitizer    : ${STATUS_TSAN}\n"
"* Sanitize using MemorySanitizer    : ${STATUS_MSAN}\n"
"* Sanitize using UBSanitizer        : ${STATUS_UBSAN}\n"
"* Sanitize using RealtimeSanitizer  : ${STATUS_RTSAN}\n"
"* Debug assertions                  : ${STATUS_ASSERTIONS}\n"
"* Experimental Qt6 support          : ${STATUS_QT6}\n"
)

MESSAGE(
"\n"
"-----------------------------------------------------------------\n"
"IMPORTANT:\n"
"after installing missing packages, remove CMakeCache.txt before\n"
"running cmake again!\n"
"-----------------------------------------------------------------\n"
"\n\n")

SET(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION "${BIN_DIR}")
if(MSVC)
	# We can't set this on the install time according to the configuration
	SET(CMAKE_INSTALL_DEBUG_LIBRARIES TRUE)
	SET(CMAKE_INSTALL_UCRT_LIBRARIES TRUE)
endif()
if(NOT LMMS_BUILD_WASM)
	INCLUDE(InstallRequiredSystemLibraries)
endif()
