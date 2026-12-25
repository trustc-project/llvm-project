# libtc SDK

libtc provides TrustC library interfaces, including safe output, containers and
resource management. Its implementation also uses the host C library. TrustC
sources use `.tc` and headers use `.th`; the archive is `libstdtc.a`.

## Supported environment and compatibility

The installation workflow is validated on native x86-64 Ubuntu 24.04, including
Ubuntu under WSL. Other architectures, Windows native builds, macOS and cross
compilation have not been validated. The SDK does not bundle a compiler, its
resource headers, or the system libc. Install a matching TrustC compiler first.

`VERSION` currently declares **0.1.0**, a development SDK packaging version,
not a TrustC language version or an LLVM ABI version. CMake version requests
use exact-version compatibility. The package records its compiler identity,
source revision, system and architecture in `share/libtc/sdk-info.txt`.
CMake consumers reject a different system/processor or compiler identity;
rebuild libtc with the intended toolchain instead of mixing binaries.
These checks cannot establish full ABI compatibility: compiler target options,
system libc versions and experimental features must also match.
The pkg-config route supplies flags only; it does not perform these CMake checks.

The old cbs runtime symbols and file suffixes are not compatible with this
package. Rebuild old applications with the current compiler and headers.

## Build and install

Requirements: matching TrustC compiler with resource headers, CMake 3.16 or
newer, Ninja, and a native C development environment. Python 3 and pkg-config
are needed for the SDK integration test. Use the compiler from the same source
revision as the library for releases.

From the repository root:

```sh
cmake -S libtc -B build-libtc -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=/path/to/trustc/bin/clang \
  -DCMAKE_INSTALL_PREFIX=/path/to/trustc-sdk \
  -DCMAKE_INSTALL_LIBDIR=lib
cmake --build build-libtc --target stdtc
cmake --install build-libtc
```

The configuration checks that the compiler understands TrustC and can find
`tc_type_traits.th`. The installation preserves module directories:

```text
trustc-sdk/
  include/libtc/<module>/*.th
  lib/libstdtc.a
  lib/cmake/LibTC/
  lib/pkgconfig/libtc.pc
  share/libtc/sdk-info.txt
  share/libtc/examples/hello/
  share/libtc/LICENSE.TXT
  share/libtc/README.md
```

Use relative GNUInstallDirs destinations. For nondefault library directories, adjust the pkg-config search path and,
if required, set LibTC_DIR to the installed CMake package directory. Compiler resource headers
remain part of the compiler installation. Do not flatten library headers.

## Compile without CMake

Once the SDK is installed, an application does not need CMake. For a single
TrustC source file on Linux:

```sh
export PKG_CONFIG_PATH="/path/to/trustc-sdk/lib/pkgconfig"
pkg-config --modversion libtc
/path/to/trustc/bin/clang -std=c11 main.tc \
  $(pkg-config --cflags --libs --static libtc) -o hello
./hello
```

pkg-config reads libtc.pc and supplies the module include directories, static
library and thread flags. Check that pkg-config succeeds before compiling.
The shell command above assumes SDK paths without whitespace. For paths with
spaces, use CMake or parse pkg-config output into arguments (for example,
Python shlex.split); do not use eval on generated flags.

The compiler is still selected explicitly, and the source file is placed
before the library flags. No source-tree or library build-tree paths are needed.
For runtime dependencies, the host still needs a compatible C library.
Linking libstdtc.a does not make the entire executable statically linked.

## Use CMake in an existing project

```cmake
cmake_minimum_required(VERSION 3.16)
project(hello LANGUAGES C)
find_package(LibTC CONFIG REQUIRED)
add_executable(hello)
trustc_target_sources(hello main.tc)
target_link_libraries(hello PRIVATE TrustC::stdtc)
```

`trustc_target_sources` handles .tc files and explicitly enables TrustC language
mode. `TrustC::stdtc` supplies library usage requirements. They are separate:
language configuration does not force a standard-library dependency.
For a small program, `libtc_add_executable(hello main.tc)` remains available as
a shortcut for the last three lines.

```sh
cmake -S libtc/examples/hello -B build-hello -G Ninja \
  -DCMAKE_C_COMPILER=/path/to/trustc/bin/clang \
  -DCMAKE_PREFIX_PATH=/path/to/trustc-sdk
cmake --build build-hello
./build-hello/hello
```

Expected output: `Hello, TrustC!`. A consumer requiring this exact development
package can use `find_package(LibTC 0.1.0 EXACT CONFIG REQUIRED)`.
Reconfigure a fresh consumer build when moving the SDK or changing compiler.

## Validate and package

Run these from the repository root after configuring the standalone build:

```sh
cmake --build build-libtc --target stdtc libtc-safety-tests
(cd build-libtc && ctest -R libtc-sdk-install --output-on-failure)
cmake --build build-libtc --target package
```

The test installs to a temporary prefix, moves it to a path containing spaces,
builds and runs an external program via CMake and pkg-config, checks rejection
of incompatible package versions, compilers and platforms, and tests the
extracted archive. It uses real TrustC compilation and linking.

CPack produces `libtc-sdk-0.1.0-Linux-x86_64.tar.gz` and a `.sha256` file in the
build directory for the tested platform. This is a standard-library SDK archive;
it does not contain LLVM build intermediates or the compiler. Verify the checksum
and extract the archive, then point CMAKE_PREFIX_PATH or PKG_CONFIG_PATH at the
extracted package. Only distribute a release built and tested with its matching
compiler; locally creating this archive does not publish a release.

The CMake package follows the official
[import/export guide](https://cmake.org/cmake/help/latest/guide/importing-exporting/index.html),
[package configuration helpers](https://cmake.org/cmake/help/latest/module/CMakePackageConfigHelpers.html)
and [CPack installation rules](https://cmake.org/cmake/help/latest/module/CPack.html).
