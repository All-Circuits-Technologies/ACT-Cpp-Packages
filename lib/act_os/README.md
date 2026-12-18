<!-- SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com> -->

<!-- SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1 -->

# act_os

Services of the operating system, with the same interface on every OS.

## Description

Each class is declared and documented once. A port, chosen by the project, gives the native type of
its OS and the body of the methods: a method that is missing or different in a port does not build.

## Contents

- **Mutex:** Mutual exclusion between threads, for `std::lock_guard`
- **RecursiveMutex:** The same, but the thread that holds it can take it again
- **ACT_OS_ASSERT:** The assertion of the port, for the checks of a library

## Dependencies

None, except for the FreeRTOS port, which needs the kernel of the project.

## Usage

Link `act_os`, never a port:

```cmake
target_link_libraries(your_target PRIVATE act_os)
```

```cpp
#include "act_os/mutex.hpp"

#include <mutex>

const std::lock_guard lock(m_mutex); // m_mutex is an act::os::Mutex
```

A mutex is neither copied nor moved. It can be a global, even one used before `main`.

Use `Mutex`, unless the same thread must take it again, for example when a callback called under the
lock calls back the object. `RecursiveMutex` then serves, and is free once given back as many times
as taken. Elsewhere it hides a mistake that `Mutex` can detect. It has no `try_lock()`.

`std::lock_guard` exists with every toolchain. `std::scoped_lock` does not: since GCC 14, libstdc++
leaves it out when the toolchain has no threads, like `arm-none-eabi`.

`std::unique_lock` also works, but avoid it on a microcontroller. It refers to `std::system_error`,
which can add about 7 KB and the heap functions to the image, or fail to link with an undefined
`__dso_handle` in a project that does not use the start files of the compiler. Use
`std::lock_guard`, and `try_lock()` with `unlock()` to take the mutex without waiting.

### ACT_OS_ASSERT

```cpp
#include "act_os/assert.hpp"

ACT_OS_ASSERT(delay >= MIN_DELAY && "a delay is 1 ms at least");
```

- It is `assert()` on Linux, and `configASSERT` under FreeRTOS: the handler of the project gets the
  failure, and the C library is not pulled, nor its heap.
- A library that checks its callers with it has the same checks on both ports, without a word of
  FreeRTOS.
- Its condition is not evaluated where the port drops it: with `NDEBUG` on Linux, without a
  `configASSERT` in `FreeRTOSConfig.h`. So it has no side effect.

## Choosing the port

`ACT_OS_PORT` is the name of the CMake target of the port. It is chosen once for the whole build,
when CMake configures it, for example in a preset: the classes hold the native type of the port,
so each library that uses `act_os` is compiled for it. It names a target rather than a keyword so
that a project can give its own port, see [Adding a port](#adding-a-port).

| Port              | OS                  |
| ----------------- | ------------------- |
| `act_os_std`      | Linux (the default) |
| `act_os_freertos` | FreeRTOS            |

To use another one, set it before adding the library:

```cmake
set(ACT_OS_PORT my_os_port)
add_subdirectory(path/to/act_cpp_packages/lib/act_os)
```

The target itself may be declared later. The configuration fails if it does not exist.

`act_os_std` is only declared, and installed, when `ACT_OS_PORT` names it or with the unit tests of
this repository. It never is when `CMAKE_SYSTEM_NAME` is `Generic`, the value for a microcontroller:
such a project must set `ACT_OS_PORT`.

### FreeRTOS

`act_os_freertos` is only declared when the target `freertos_kernel`, the name the official kernel
gives itself, exists before this library is added:

```cmake
add_subdirectory(path/to/FreeRTOS-Kernel)
set(ACT_OS_PORT act_os_freertos)
add_subdirectory(path/to/act_cpp_packages/lib/act_os)
```

`FreeRTOSConfig.h` must set these to 1:

- `configSUPPORT_STATIC_ALLOCATION`
- `configUSE_MUTEXES`
- `configUSE_RECURSIVE_MUTEXES`
- `INCLUDE_xTaskGetSchedulerState`
- `INCLUDE_xSemaphoreGetMutexHolder`

What it guarantees:

- Nothing is allocated: the memory of the kernel mutex is in the object, and it is created at the
  first use.
- Before the scheduler starts, `lock()` and `unlock()` do nothing and `try_lock()` returns true.
- A task that holds a mutex is raised to the priority of the highest one that waits for it.

`act_os_freertos` is not installed by `cmake --install`.

## Adding a port

A port can live in the repository of the project. It is a library target that:

- gives `act_os_port/native_mutex.hpp`, which defines the type `act::os::NativeMutex`, and
  `act_os_port/native_recursive_mutex.hpp`, which defines `act::os::NativeRecursiveMutex`, each with
  a `constexpr` default constructor
- gives `act_os_port/native_assert.hpp`, which defines the macro `ACT_OS_ASSERT(condition)`
- defines the methods of `act::os::Mutex` and `act::os::RecursiveMutex`
- exposes to its users the `include/` directory of `act_os` and the one that holds `act_os_port/`

[`std/`](std/) and [`freertos/`](freertos/) are examples.

## Mistakes of the caller

| Mistake                                                               | `act_os_std`                 | `act_os_freertos`           |
| --------------------------------------------------------------------- | ---------------------------- | --------------------------- |
| Taking a `Mutex` twice in the same thread                             | `assert()`                   | `configASSERT`              |
| Giving it back without holding it, or more times than taken           | `assert()`                   | `configASSERT`              |
| Taking it before the scheduler starts, giving it back after           | -                            | `configASSERT`              |
| Calling `lock()` while the scheduler is suspended, even if it is free | -                            | `configASSERT`              |
| Taking it in an interrupt                                             | -                            | `configASSERT` on Cortex-M4 |
| Destroying it while a thread holds it                                 | Not detected                 | Not detected                |

For `std::mutex` and `std::recursive_mutex`, the first two are undefined behaviour: the Linux port
remembers the thread that holds the mutex to turn them into an `assert()`. A build with `NDEBUG`
detects none of them, nor a FreeRTOS project that does not define `configASSERT`.

## License

LicenseRef-ALLCircuits-ACT-1.1
