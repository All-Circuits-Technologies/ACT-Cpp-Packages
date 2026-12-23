<!-- SPDX-FileCopyrightText: 2026 Théo Magne <theo.magne@allcircuits.com> -->

<!-- SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1 -->

# ACT C++ Libraries <!-- omit from toc -->

A collection of modular, reusable C++ libraries for embedded Linux systems and general-purpose
applications developed by All-Circuits Technologies.

## Table of content <!-- omit from toc -->

- [Overview](#overview)
- [Libraries](#libraries)
- [Requirements](#requirements)
  - [Dependencies](#dependencies)
- [Building](#building)
  - [Build All Libraries](#build-all-libraries)
  - [Build Options](#build-options)
  - [Run the Tests](#run-the-tests)
  - [Build for a Cortex-M4](#build-for-a-cortex-m4)
  - [Build for ESP-IDF](#build-for-esp-idf)
  - [Use Individual Libraries](#use-individual-libraries)
- [Development](#development)
  - [Development Container](#development-container)
  - [Continuous Integration](#continuous-integration)
  - [Code Style](#code-style)
- [License](#license)
- [Contributing](#contributing)
- [Maintainers](#maintainers)

## Overview

This repository is a collection of modular, reusable C++ libraries for embedded Linux systems and
general-purpose applications developed by All-Circuits Technologies.

## Libraries

| Library                                                    | Description                                                                                  |
| ---------------------------------------------------------- | -------------------------------------------------------------------------------------------- |
| [`act_ao`](lib/act_ao/README.md)                           | Active objects: a thread and its queue of messages, on Linux and under FreeRTOS.             |
| [`act_archive`](lib/act_archive/README.md)                 | Archive writing and reading (ZIP in memory, nested archives), with safe paths and limits.    |
| [`act_db_core`](lib/act_db_core/README.md)                 | Database engine-agnostic core with connection management, query execution, and transactions. |
| [`act_db_sqlite`](lib/act_db_sqlite/README.md)             | SQLite database management with abstraction layer.                                           |
| [`act_files`](lib/act_files/README.md)                     | File system operations and file management utilities.                                        |
| [`act_foundation`](lib/act_foundation/README.md)           | Foundational base classes, constants, and design patterns (no dependencies).                 |
| [`act_linux_io`](lib/act_linux_io/README.md)               | Linux-specific I/O for GPIO control and LED management.                                      |
| [`act_logger`](lib/act_logger/README.md)                   | Logging infrastructure with flexible output backends.                                        |
| [`act_num`](lib/act_num/README.md)                         | Numeric utilities for float, double and integer values.                                      |
| [`act_os`](lib/act_os/README.md)                           | Services of the operating system, such as the mutex, with a port per OS.                     |
| [`act_property_core`](lib/act_property_core/README.md)     | Engine-agnostic persistent configuration: typed properties, codecs, store interface.         |
| [`act_property_sqlite`](lib/act_property_sqlite/README.md) | Property store backed by a key/value table of a SQLite database.                             |
| [`act_stream`](lib/act_stream/README.md)                   | Event and state streams, without heap, on Linux and under FreeRTOS.                          |
| [`act_system`](lib/act_system/README.md)                   | System-level utilities for multi-process synchronization, reboots, and command execution.    |
| [`act_text`](lib/act_text/README.md)                       | Text and string processing utilities.                                                        |
| [`act_threading`](lib/act_threading/README.md)             | Threading utilities and synchronization primitives.                                          |
| [`act_timer`](lib/act_timer/README.md)                     | Timers called in the thread of a manager, without heap, on Linux and under FreeRTOS.         |

## Requirements

- **C++ Standard:** C++20 or later
- **CMake:** Version 3.23 or later (3.25 or later to use the presets)
- **Compiler:** GCC 13+ or Clang 18+
- **OS:** Linux (some libraries are Linux-specific), FreeRTOS for `act_os`, `act_ao`, `act_stream`,
  `act_timer` and `act_logger`, and ESP-IDF for the first four

### Dependencies

Each library has its own dependencies. Refer to individual library READMEs for specific requirements.

Common external dependencies:

- libgpiod v2.x (for `act_linux_io`)
- SQLiteCpp (for `act_db_sqlite` and `act_property_sqlite`)
- ETL (for `act_logger` when `ACT_TEXT` is `fixed`, and its unit tests)
- GoogleTest (for the unit tests only, see [Run the Tests](#run-the-tests))

The Debian packages that provide them are listed in the toolchain image's
[`Dockerfile`](.devcontainer/image/Dockerfile), under "Package dependencies".

## Building

### Build All Libraries

```bash
mkdir build
cd build
cmake ..
make
```

### Build Options

- `BUILD_DEMOS`: Build demo applications (default: OFF)
- `BUILD_TESTS`: Build the unit tests (default: OFF)
- `ACT_OS_PORT`: CMake target of the port of `act_os` to use (default: `act_os_std`, for
  Linux), see [its README](lib/act_os/README.md#choosing-the-port)
- `ACT_TEXT`: how `act_logger` builds a text, `std` (default) or `fixed`, without heap, see
  [its README](lib/act_logger/README.md#building-a-text). `act_threading`, `act_system` and
  `act_db_core`, and the libraries that use them, need `std`
- `ACT_LOG_MESSAGE_LENGTH`: characters of a message when `ACT_TEXT` is `fixed` (default: 160)
  or when it comes from C, with both engines
- `ACT_LOG_MIN_LEVEL`: the lowest level of `act_logger` kept in the binary (default: `TRACE`), see
  [its README](lib/act_logger/README.md#minimum-level-of-the-build)

Example:

```bash
cmake -DBUILD_DEMOS=ON -DBUILD_TESTS=ON ..
make
```

### Run the Tests

The unit tests use [GoogleTest](https://github.com/google/googletest) and are registered with
CTest. Each library has its own test executable, built from `tests/<module>_tests/test_*.cpp`.

The `dev` preset of [`CMakePresets.json`](CMakePresets.json) builds the libraries and the tests in
`build/dev/`. It fetches pinned releases of GoogleTest, of the FreeRTOS kernel and of ETL through
the dependency provider of
[`cmake/dependencies/fetch_provider.cmake`](cmake/dependencies/fetch_provider.cmake), so only the
dependencies of the libraries themselves need to be installed (see the package dependencies of
[`.devcontainer/image/Dockerfile`](.devcontainer/image/Dockerfile)):

```bash
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

A build configured without the presets (`cmake -DBUILD_TESTS=ON ..`) looks for GoogleTest on the
system instead, and skips the tests that need the FreeRTOS kernel or ETL if it does not find them.

The CI runs the same three commands on every push.

### Build for a Cortex-M4

The `cortex-m4` preset builds the libraries that support a microcontroller in `build/cortex-m4/`:
`act_foundation`, `act_os` with its FreeRTOS port, `act_ao`, `act_stream`, `act_timer`, and
`act_logger` with the `fixed` text engine and the minimum level `INFO`.

```bash
cmake --preset cortex-m4
cmake --build --preset cortex-m4
ctest --preset cortex-m4
```

It fetches the FreeRTOS kernel and ETL, and needs the `arm-none-eabi` GCC on the `PATH`, with newlib
and libstdc++. The dev container does not have them, for their size. On Debian:

```bash
sudo apt-get install gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib
```

The tests run on the PC: they check that the images of [`tests/embedded/`](tests/embedded/), linked
as a firmware is, hold no function of the heap, that `act_logger` stays small, and that the lines
below the minimum level are left out. The image that logs from C may hold `malloc()` and `free()`,
which `vsnprintf()` links, but neither `new` nor `delete`. The CI runs these commands on every push
too.

### Build for ESP-IDF

[`tests/espidf/`](tests/espidf/) is an ESP-IDF project for the ESP32 that runs the same libraries
with the ESP-IDF port of `act_os`, on both cores. With ESP-IDF installed and its `export.sh` sourced:

```bash
cd tests/espidf
idf.py set-target esp32
idf.py build
./run_in_qemu.sh
```

`run_in_qemu.sh` runs it in the QEMU of Espressif, which ESP-IDF installs with
`idf_tools.py install qemu-xtensa`, and fails unless every check passed. The CI runs these commands
on every push in the image `espressif/idf`, and builds the project for the ESP32-C3 too.

### Use Individual Libraries

Each library can be integrated into your CMake project using `add_subdirectory()`:

```cmake
add_subdirectory(path/to/act_cpp_packages/lib/act_foundation act_foundation)
add_subdirectory(path/to/act_cpp_packages/lib/act_logger act_logger)
add_subdirectory(path/to/act_cpp_packages/lib/act_os act_os)
target_link_libraries(your_target PRIVATE act_logger)
```

A library does not add those it depends on: add them too, in any order. Every library that logs
needs `act_logger`, and so `act_os`. A missing one shows as a header that is not found.

## Development

### Development Container

The [dev container](.devcontainer/) runs the toolchain image the CI publishes,
`ghcr.io/all-circuits-technologies/act-cpp-packages:dev`, built from
[`.devcontainer/image/Dockerfile`](.devcontainer/image/Dockerfile): the C++ toolchain, LLVM 21
(clang-format, clang-tidy, clangd), cpp-linter and the libraries the packages link against. Nothing
is built on your machine, and a check that passes in the container passes in the CI. The image is
refreshed before every start; offline, the container starts on the image you already have.

### Continuous Integration

Every push to `master` and every pull request runs [`ci.yml`](.github/workflows/ci.yml): it builds
and publishes the toolchain image when its Dockerfile changed, then formats and analyzes every
source inside it with cpp-linter. The findings are posted on the pull request.

### Code Style

- Code formatting: `.clang-format`
- Static analysis: `.clang-tidy`
- Markdown linting: `.markdownlint.yaml`

## License

This project is licensed under the AllCircuits ACT License 1.1. See
[LICENSES/LicenseRef-ALLCircuits-ACT-1.1.txt](LICENSES/LicenseRef-ALLCircuits-ACT-1.1.txt) for
details.

## Contributing

This is an internal All-Circuits Technologies repository. For contribution guidelines, please
contact the development team.

## Maintainers

- Théo Magne <theo.magne@allcircuits.com>
- All-Circuits Technologies team
