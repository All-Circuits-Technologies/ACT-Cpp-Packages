<!-- SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com> -->

<!-- SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1 -->

# act_os

Services of the operating system, with the same interface on every OS.

## Description

Each class is declared and documented once. A port, chosen by the project, gives the native type of
its OS and the body of the methods: a method that is missing or different in a port does not build.

## Contents

- **Mutex:** Mutual exclusion between threads, for `std::scoped_lock` and `std::unique_lock`

## Dependencies

None.

## Usage

Link `act_os`, never a port:

```cmake
target_link_libraries(your_target PRIVATE act_os)
```

```cpp
#include "act_os/mutex.hpp"

#include <mutex>

const std::scoped_lock lock(m_mutex); // m_mutex is an act::os::Mutex
```

A mutex is neither copied nor moved. It can be a global, even one used before `main`.

## Choosing the port

`ACT_OS_PORT` is the name of the CMake target of the port.

| Port         | OS                           |
| ------------ | ---------------------------- |
| `act_os_std` | A PC and Linux (the default) |

To use another one, set it before adding the library:

```cmake
set(ACT_OS_PORT my_os_port)
add_subdirectory(path/to/act_cpp_packages/lib/act_os)
```

The target itself may be declared later. The configuration fails if it does not exist.

`act_os_std` is not declared when `CMAKE_SYSTEM_NAME` is `Generic`, the value for a microcontroller:
such a project must set `ACT_OS_PORT`.

## Adding a port

A port can live in the repository of the project. It is a library target that:

- gives `act_os_port/native_mutex.hpp`, which defines the type `act::os::NativeMutex`, with a
  `constexpr` default constructor
- defines the methods of `act::os::Mutex`
- exposes to its users the `include/` directory of `act_os` and the one that holds `act_os_port/`

[`std/`](std/) is an example.

## Mistakes of the caller

With `act_os_std`, none of these is detected:

- taking a mutex twice in the same thread, which usually blocks
- giving it back without holding it
- destroying it while a thread holds it

## License

LicenseRef-ALLCircuits-ACT-1.1
