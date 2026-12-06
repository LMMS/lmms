#!/usr/bin/env bash
# Libraries LMMS needs, compiled to WebAssembly with Emscripten (run inside an emsdk environment).
#   bash buildtools/web/build-deps.sh PREFIX
# libsndfile (no external codecs), libsamplerate and FFTW (single precision). SDL2 comes from Emscripten itself.
set -euo pipefail
PREFIX=${1:?prefix}
WORK=${WORK:-$PWD/web-deps-src}
mkdir -p "$PREFIX" "$WORK"
cd "$WORK"
common=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" -DBUILD_SHARED_LIBS=OFF -DCMAKE_C_FLAGS="-pthread" -DCMAKE_CXX_FLAGS="-pthread")

[ -d libsamplerate ] || git clone -q --depth 1 --branch 0.2.2 https://github.com/libsndfile/libsamplerate
emcmake cmake -S libsamplerate -B libsamplerate/build "${common[@]}" -DLIBSAMPLERATE_EXAMPLES=OFF -DBUILD_TESTING=OFF
cmake --build libsamplerate/build && cmake --install libsamplerate/build

[ -d libsndfile ] || git clone -q --depth 1 --branch 1.2.2 https://github.com/libsndfile/libsndfile
emcmake cmake -S libsndfile -B libsndfile/build "${common[@]}" -DENABLE_EXTERNAL_LIBS=OFF -DENABLE_MPEG=OFF \
  -DBUILD_PROGRAMS=OFF -DBUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF -DENABLE_CPACK=OFF -DINSTALL_PKGCONFIG_MODULE=ON
cmake --build libsndfile/build && cmake --install libsndfile/build

if [ ! -d fftw-3.3.10 ]; then curl -sSfL https://www.fftw.org/fftw-3.3.10.tar.gz | tar xz; fi
emcmake cmake -S fftw-3.3.10 -B fftw-3.3.10/build "${common[@]}" -DENABLE_FLOAT=ON -DBUILD_TESTS=OFF -DENABLE_THREADS=OFF \
  -DENABLE_OPENMP=OFF -DENABLE_SSE=OFF -DENABLE_SSE2=OFF -DENABLE_AVX=OFF -DENABLE_AVX2=OFF
cmake --build fftw-3.3.10/build && cmake --install fftw-3.3.10/build
echo "libraries in $PREFIX"; ls "$PREFIX/lib"
