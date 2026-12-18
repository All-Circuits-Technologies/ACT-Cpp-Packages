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
- **CriticalSection:** Protects a few instructions, from an interrupt too under FreeRTOS and ESP-IDF
- **Notification:** Wakes a thread that waits, from an interrupt too under FreeRTOS and ESP-IDF, with
  a deadline or without
- **Clock:** A steady clock of `std::chrono`, in microseconds on every port
- **Thread:** Runs a lambda that captures `this`, or a function
- **ACT_OS_ASSERT:** The assertion of the port, for the checks of a library

## Dependencies

- act_foundation
- The FreeRTOS port also needs the kernel of the project
- The ESP-IDF port needs the components `freertos` and `esp_timer` of ESP-IDF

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

### CriticalSection

It is used as `Mutex`, and can be a global too. Under FreeRTOS, it masks the interrupts up to the
limit of the kernel, so an interrupt can take it. Under ESP-IDF, it also spins while the other core
holds it. What it protects must be short and must not call the kernel.

Prefer `Mutex`, unless an interrupt uses what is protected: a mutex only delays the threads that want
it, and a critical section delays everything. On Linux, both are a `std::mutex`.

`CriticalSection::CAN_ALLOCATE` tells a library if the port has a heap it can use: true on Linux and
under ESP-IDF, false under FreeRTOS.

### Notification

```cpp
#include "act_os/notification.hpp"

m_notification.wait();   // In the thread that waits

m_notification.notify(); // In any other one, or in an interrupt
```

- `notify()` made before `wait()` is not lost: `wait()` then returns at once. Several count as one.
- It carries no data. Set the data first, then notify. The thread that waits reads the data again
  each time it wakes.
- One thread at most waits on a `Notification`.
- That thread may destroy the object once `wait()` has returned, if nobody else will notify it.
- `notify()` is never called while a `CriticalSection` is held.

`waitUntil()` waits in the same way, but not after a deadline, a time of `Clock`:

```cpp
using namespace std::chrono_literals;

if (!m_notification.waitUntil(act::os::Clock::now() + 100ms))
{
    // The deadline came first
}
```

It returns `true` when notified, `false` once `Clock::now()` has reached the deadline, and at once
for a deadline already past. Its other rules are those of `wait()`.

### Clock

```cpp
#include "act_os/clock.hpp"

const act::os::Clock::time_point start = act::os::Clock::now();
// ...
const auto elapsed = act::os::Clock::now() - start; // act::os::Clock::duration
```

- It is a clock of `std::chrono`, so the durations and the literals of `std::chrono` work with it.
- Its `duration` is `std::chrono::microseconds` on every port, a signed number of 64 bits: it does
  not wrap in the life of a device.
- Its zero is near the start of the program: the first use of the clock on Linux, the start of the
  scheduler under FreeRTOS, the boot under ESP-IDF. It is not a date, nor the time of day: a change
  of the time of day does not move it.
- It never goes back.
- `now()` can be called from any thread, and under FreeRTOS and ESP-IDF from an interrupt and
  before the scheduler starts.
- `Clock::PRECISION` is the step of `now()`: the real time is ahead of what it returns by less than
  this. On Linux and under ESP-IDF, a microsecond. Under FreeRTOS, the tick: a delay counted from
  `now()` and rounded to the tick can be one tick shorter than asked, unless `PRECISION` is added to
  it.

### Thread

```cpp
#include "act_os/thread.hpp"

// On Linux: the name is optional, and cut to 15 characters
m_thread.start({.name = "motor"}, [this]() { run(); });

// Under FreeRTOS and ESP-IDF: without a priority or a stack, it does not build
static act::os::ThreadStack<2048> STACK; // In bytes
m_thread.start({.name = "motor", .priority = 3, .stack = STACK}, [this]() { run(); });

m_thread.join();
```

- The body holds one pointer at most, as a callback of
  [`PointerCallback`](../act_foundation/README.md). What it points at must outlive the thread.
- The thread ends when its body returns. Nothing can stop it from outside: give the body a way to
  know that it must return, then call `join()`.
- The destructor calls `join()`.
- On Linux, `start()` throws a `std::system_error` if the OS refuses the thread.
- After `join()`, the thread can be started again, with another body. Its memory, that of its stack
  included, can be used for something else at once.
- `isStarted()` is true from `start()` to the end of `join()`, even if the body has returned.
- `isCurrent()` tells if the caller runs in this thread.

`ThreadConfig` is given by the port, so only the program that starts the threads depends on it.

### ACT_OS_ASSERT

```cpp
#include "act_os/assert.hpp"

ACT_OS_ASSERT(delay >= MIN_DELAY && "a delay is 1 ms at least");
```

- It is `assert()` on Linux, and `configASSERT` under FreeRTOS and ESP-IDF: the handler of the
  project gets the failure, and under FreeRTOS the C library is not pulled, nor its heap.
- A library that checks its callers with it has the same checks on both ports, without a word of
  FreeRTOS.
- Its condition is not evaluated where the port drops it: with `NDEBUG` on Linux, without a
  `configASSERT` in `FreeRTOSConfig.h`. So it has no side effect.

## Choosing the port

`ACT_OS_PORT` is the name of the CMake target of the port. It is chosen once for the whole build,
when CMake configures it, for example in a preset: the classes hold the native type of the port,
so each library that uses `act_os` is compiled for it. It names a target rather than a keyword so
that a project can give its own port, see [Adding a port](#adding-a-port).

| Port              | OS                          |
| ----------------- | --------------------------- |
| `act_os_std`      | Linux (the default)         |
| `act_os_freertos` | FreeRTOS                    |
| `act_os_espidf`   | ESP-IDF, on one core or two |

To use another one, set it before adding the library:

```cmake
set(ACT_OS_PORT my_os_port)
add_subdirectory(path/to/act_cpp_packages/lib/act_foundation)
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
add_subdirectory(path/to/act_cpp_packages/lib/act_foundation)
add_subdirectory(path/to/act_cpp_packages/lib/act_os)
```

`FreeRTOSConfig.h` must set these to 1:

- `configSUPPORT_STATIC_ALLOCATION`
- `configUSE_MUTEXES`
- `configUSE_RECURSIVE_MUTEXES`
- `INCLUDE_xTaskGetSchedulerState`
- `INCLUDE_xSemaphoreGetMutexHolder`
- `INCLUDE_xTaskGetCurrentTaskHandle`
- `INCLUDE_vTaskDelete`
- `INCLUDE_vTaskSuspend`

And this one to 2 or more:

- `configTASK_NOTIFICATION_ARRAY_ENTRIES`

The kernel runs on one core: `configNUMBER_OF_CORES` is 1, its default value.

`act_os` keeps the last notification of each task, number
`configTASK_NOTIFICATION_ARRAY_ENTRIES - 1`. The project must not use that one. The others are free,
number 0 included.

`configTICK_RATE_HZ` must divide 1000000, for `Clock` to count the ticks in microseconds. `Clock`
extends the count of the kernel to 64 bits with the number of its overflows, whatever
`configTICK_TYPE_WIDTH_IN_BITS` is, and counts from `configINITIAL_TICK_COUNT`.

`act_os` calls `xPortIsInsideInterrupt()` to know if it runs in an interrupt. The ports of the kernel
for the Cortex-M have it. With another one, such as the POSIX port, the project declares it in
`FreeRTOSConfig.h`, as a C function without argument that returns a `BaseType_t`, and defines it to
return `pdTRUE` in an interrupt. `BaseType_t` is not declared yet in that file: write the type that
the port gives it. [The configuration of the tests](../../tests/act_os_tests/freertos/config/FreeRTOSConfig.h)
is an example.

Without the start files of the compiler, a global object with a destructor, such as a `Mutex`, only
links if the project is built with `-fno-use-cxa-atexit`: it needs `__dso_handle` otherwise.

What it guarantees:

- Nothing is allocated: the memory of the kernel mutex is in the object, and it is created at the
  first use. That of a thread is in the object too, except its stack.
- Before the scheduler starts, `lock()` and `unlock()` do nothing and `try_lock()` returns true.
- A task that holds a mutex is raised to the priority of the highest one that waits for it.
- A `CriticalSection`, `Notification::notify()` and `Clock::now()` can be used before the scheduler
  starts and in an interrupt, if its priority allows calls to the kernel. They leave the interrupts
  as they were.
- `notify()` in an interrupt asks for a switch to the task it wakes, if it is more urgent.
- A `Thread` can be started before the scheduler or after. Before, the kernel leaves the interrupts
  masked until the scheduler starts, so it comes last in `main`. ESP-IDF differs, see below.
- The task of a `Thread` is deleted by `join()`, without waiting for the idle task.

RAM on a Cortex-M4:

| Class             | Bytes |
| ----------------- | ----- |
| `CriticalSection` | 8     |
| `Notification`    | 20    |
| `Thread`          | 124   |

`Clock` has no object: it shares one critical section of 8 bytes with every caller.

88 bytes of a `Thread` are those of the kernel, with the configuration of
[`tests/embedded/`](../../tests/embedded/). Its stack is not counted.

The second notification also takes 4 bytes in each task.

`act_os_freertos` is not installed by `cmake --install`.

### ESP-IDF

`act_os_espidf` runs on the FreeRTOS that ESP-IDF builds, on one core or two. Its tests run on the
ESP32 and the ESP32-S3, both of two Xtensa cores, in the QEMU of Espressif, and are built for the
ESP32-C3, of one RISC-V core. The other chips are not checked.

It is declared when the targets `idf::freertos` and `idf::esp_timer` exist, as in a component of a
project that `idf.py` builds. One component of the project adds the libraries, here
`components/act/CMakeLists.txt`, each with a binary directory since they are outside of it:

```cmake
idf_component_register(REQUIRES esp_timer freertos)

set(ACT_OS_PORT act_os_espidf)
set(act_dir path/to/act_cpp_packages)
foreach(library IN ITEMS act_foundation act_os)
    add_subdirectory(${act_dir}/lib/${library} ${CMAKE_CURRENT_BINARY_DIR}/${library})
endforeach()
target_link_libraries(${COMPONENT_LIB} INTERFACE act_os)
```

`REQUIRES` names `esp_timer` and `freertos`, so that their targets exist. The libraries that use
`act_os` are added after it in the same list, and linked in the same way. A component that uses
them names `act` in its own `REQUIRES`. Only this one adds them: a library added twice fails the
configuration. [The component of the test app](../../tests/espidf/components/act/CMakeLists.txt) is
an example.

The `sdkconfig` of the project sets:

- `CONFIG_FREERTOS_TASK_NOTIFICATION_ARRAY_ENTRIES` to 2 or more: `act_os` keeps the last
  notification of each task, as with FreeRTOS
- `CONFIG_FREERTOS_SMP` off, its default value: the Amazon SMP kernel that ESP-IDF can build instead
  has another API

The build fails with a message that names the option otherwise. The rest of what `act_os` needs of
the kernel, ESP-IDF always sets. The mistakes below assert unless
`CONFIG_COMPILER_OPTIMIZATION_ASSERTIONS_DISABLE` is set.

`ThreadConfig` has a field more, the core of the thread:

```cpp
static act::os::ThreadStack<4096> STACK; // In bytes, in internal RAM
m_thread.start({.name = "motor", .priority = 3, .stack = STACK, .core = 1}, [this]() { run(); });
```

Without `.core`, the thread runs on any core. The stack holds `configMINIMAL_STACK_SIZE` bytes at
least.

What it guarantees, beside the guarantees of `act_os_freertos` above, but the one on a `Thread`
started before the scheduler:

- A `CriticalSection` is a spinlock of ESP-IDF, one in each object: it keeps out the other core and
  the interrupts of its own. It can be a global, ready before the global constructors run. Two
  different ones can be taken one inside the other.
- A `Thread` can be started by a global constructor, before the scheduler starts, or later: the
  interrupts are left as they were. `app_main()` runs once the scheduler has started.
- `Clock` reads `esp_timer_get_time()`, a counter of microseconds that goes on across both cores.
  Its zero is the boot, and it can be read before the global constructors run.
- `notify()` wakes a task on either core, from a task or an interrupt of either core.
- `waitUntil()` counts its wait in ticks, rounded up: it never returns `false` before `Clock::now()`
  has reached the deadline, whatever `CONFIG_FREERTOS_HZ` is.
- The task of a `Thread` that ends on the other core is deleted by `join()` as soon as it no longer
  runs there, a few instructions later: the memory of the thread can be used again at once.
- `CAN_ALLOCATE` is true: the heap of ESP-IDF is safe from every task. It is not used under a
  `CriticalSection`, nor in an interrupt: a library allocates before it takes the section, and frees
  after.

What it does not do:

- Run while the cache of the flash is disabled: its code is in flash, so an interrupt that runs
  then, one given `ESP_INTR_FLAG_IRAM`, does not call it.
- Serve an interrupt above the limit of the kernel, a high-level interrupt of the Xtensa: it cannot
  take a `CriticalSection`, and this is not detected.
- Run a thread whose stack is in external RAM, which ESP-IDF does not support: a static
  `ThreadStack` is in internal RAM, unless the project moves it with `EXT_RAM_BSS_ATTR`.

RAM on an ESP32, with the configuration of [the test app](../../tests/espidf/):

| Class             | Bytes |
| ----------------- | ----- |
| `CriticalSection` | 12    |
| `Notification`    | 24    |
| `Thread`          | 144   |

`Clock` has no object, nor any memory. 104 bytes of a `Thread` are those of the kernel.

`act_os_espidf` is not installed by `cmake --install`.

## Adding a port

A port can live in the repository of the project. It is a library target that:

- gives `act_os_port/native_mutex.hpp`, which defines the type `act::os::NativeMutex`, and
  `act_os_port/native_recursive_mutex.hpp`, which defines `act::os::NativeRecursiveMutex`, each with
  a `constexpr` default constructor
- gives in the same way `act_os_port/native_critical_section.hpp` for
  `act::os::NativeCriticalSection`, with its constant `CAN_ALLOCATE`, and
  `act_os_port/native_notification.hpp` for `act::os::NativeNotification`
- gives in the same way `act_os_port/native_thread.hpp` for `act::os::NativeThread`, and
  `act_os_port/thread_config.hpp` for `act::os::ThreadConfig`, whose first field is `name`
- gives `act_os_port/native_clock.hpp` for `act::os::NativeClock`, with its constant `PRECISION`, a
  `std::chrono::microseconds`
- gives `act_os_port/native_assert.hpp`, which defines the macro `ACT_OS_ASSERT(condition)`
- defines the methods of `act::os::Mutex`, `act::os::RecursiveMutex`, `act::os::CriticalSection`,
  `act::os::Notification`, `act::os::Thread` and `act::os::Clock`
- links `act_foundation` for its users too
- exposes to its users the `include/` directory of `act_os` and the ones that hold `act_os_port/`

[`std/`](std/) and [`freertos/`](freertos/) are examples. A port for another FreeRTOS can share the
code of [`freertos_common/`](freertos_common/), as `act_os_freertos` and `act_os_espidf` do: it then
gives the headers that this code includes, `act_os_port/kernel.hpp` and `kernel_state.hpp`, in a
directory of its own.

## Mistakes of the caller

| Mistake                                                               | `act_os_std`            | `act_os_freertos`           | `act_os_espidf`         |
| --------------------------------------------------------------------- | ----------------------- | --------------------------- | ----------------------- |
| Taking a `Mutex` twice in the same thread                             | `assert()`              | `configASSERT`              | `configASSERT`          |
| Giving it back without holding it, or more times than taken           | `assert()`              | `configASSERT`              | `configASSERT`          |
| Taking it before the scheduler starts, giving it back after           | -                       | `configASSERT`              | `configASSERT`          |
| Calling `lock()` while the scheduler is suspended, even if it is free | -                       | `configASSERT`              | `configASSERT`          |
| Taking it in an interrupt                                             | -                       | `configASSERT`              | `configASSERT`          |
| Taking it while the task holds a `CriticalSection`                    | Not detected            | `configASSERT`              | `configASSERT`          |
| Destroying it while a thread holds it                                 | Not detected            | Not detected                | Not detected            |
| Taking a `CriticalSection` twice                                      | `assert()`              | `configASSERT`              | `configASSERT`          |
| Giving it back without holding it                                     | `assert()`              | `configASSERT`              | `configASSERT`          |
| Two threads that take two of them in opposite orders                  | Not detected, can block | -                           | Not detected, can block |
| Taking it in an interrupt too urgent to call the kernel               | -                       | `configASSERT` on Cortex-M4 | Not detected            |
| Two threads that wait on a `Notification`                             | Not detected            | `configASSERT`              | `configASSERT`          |
| Waiting on it in an interrupt, or without the scheduler running       | -                       | `configASSERT`              | `configASSERT`          |
| Waiting or notifying while a `CriticalSection` is held                | Not detected            | Not detected                | Not detected            |
| Destroying a `Notification` while a thread waits on it                | Not detected            | Not detected                | Not detected            |
| Starting a `Thread` twice without a `join()`                          | `assert()`              | `configASSERT`              | `configASSERT`          |
| Joining it from its own body, or without a `start()`                  | `assert()`              | `configASSERT`              | `configASSERT`          |
| Joining it from two threads at once                                   | `assert()`              | `configASSERT`              | `configASSERT`          |
| Starting it in an interrupt                                           | -                       | `configASSERT`              | `configASSERT`          |
| Joining it before the scheduler starts                                | -                       | `configASSERT`              | `configASSERT`          |
| A priority, a stack or a core out of bounds                           | -                       | `configASSERT`              | `configASSERT`          |
| Two threads started with the same stack                               | -                       | Not detected                | Not detected            |

Taking a `std::mutex` twice in the same thread, or giving it back without holding it, is undefined
behaviour, as for `std::recursive_mutex`: the Linux port remembers the thread that holds a mutex or
a critical section to turn these mistakes into an `assert()`. Under FreeRTOS, two critical sections
taken one inside the other cannot block: the interrupts stay masked until the outer one is given
back. Under ESP-IDF, each is a spinlock: two cores that take two of them in opposite orders wait for
each other for ever. A FreeRTOS project that does not define `configASSERT` detects none of these
mistakes, nor does a Linux build with `NDEBUG`, nor an ESP-IDF one with its assertions disabled. Two
threads that join the same one can then wait for ever, or delete its task twice.

## License

LicenseRef-ALLCircuits-ACT-1.1
