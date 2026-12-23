<!-- SPDX-FileCopyrightText: 2026 Théo Magne <theo.magne@allcircuits.com> -->

<!-- SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1 -->

# act_logger

The logger of the ACT C++ modules: loggers that form a tree, whose lines go to the outputs of the
project, on Linux as on a microcontroller.

## Dependencies

- act_foundation
- act_os
- [ETL](https://www.etlcpp.com/) 20.49, only when `ACT_TEXT` is `fixed`

## Features

- **Text:** The text of a message, built with or without heap
- **Loggers:** `Logger`, `LogManager`, `LogLevelRule`, with the outputs and layouts of the project
- **Console:** `ConsoleLogOutput`, in the target `act_logger_console`
- **C:** `logger.h`, for the components in C of the same program

## Loggers

`Logger` works on Linux and on a microcontroller. It allocates nothing when `ACT_TEXT` is `fixed`.

```cpp
#include "act_logger/console_log_output.hpp"
#include "act_logger/default_log_layout.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/logger.hpp"

int main()
{
    const act::logger::DefaultLogLayout layout;
    act::logger::ConsoleLogOutput console(layout);
    act::logger::LogManager manager;
    manager.addOutput(console);

    const act::logger::Logger app("app", manager);
    const act::logger::Logger motor("motor", app);

    app.info("started");                // [INFO] [app] started
    motor.error("stalled at {} mm", 3); // [ERROR] [app/motor] stalled at 3 mm
}
```

The console is a target of its own:

```cmake
target_link_libraries(my_program PRIVATE act_logger act_logger_console)
```

Each object is declared before those that use it, and outlives them. Destroying a logger before its
children is an `assert()`.

A name holds 32 characters and a path 96: what does not fit is cut.

### Writing a line

Three ways, for each of the levels `trace`, `debug`, `info`, `warning`, `error` and `fatal`. The last
one does not stop the program.

```cpp
logger.info(text);                      // A text, where a brace is an ordinary character
logger.info("v {} {}", speed, unit);    // A format, checked when it is compiled
logger.infoStream() << "v " << speed;   // A stream, written at the end of the statement

auto stream = logger.infoStream();      // Or at the end of the scope of a variable
stream << "v ";
stream << speed;
```

`log(level, ...)` and `logStream(level)` do the same with a level known at run time.

- When the level is off, the arguments are evaluated, but not formatted.
- A stream checks its level once, when it is created. An empty one writes nothing.
- Arguments without a `{}` are dropped without an error, as `std::format` does.
- Cast an `enum class` to an integer to log it.
- A line never throws. If the `operator<<` of a value does, the line keeps what came before.
- With `std`, `getStream()` gives the `std::ostringstream` of a stream.

### Minimum level of the build

The CMake option `ACT_LOG_MIN_LEVEL` is `TRACE` (default), `DEBG`, `INFO`, `WARNING`, `ERR`, `FATAL`
or `NONE`. Below it, nothing is logged. The calls named after a level leave neither code nor text in
a binary built with `-Os` or `-O2`, and are still checked by the compiler.

- It is the same for the whole program: set it with CMake, not in a source file.
- `log(level, ...)` and `logStream(level)` follow it when the program runs: their code stays.
- Below it, `debugStream()` returns another class than `LoggerStream`: keep a stream with `auto`.

### Levels

A root starts at `INFO`. A child follows its parent until it has its own level, from one of these:

- `Logger::setLevel()`
- `LogManager::setLevel("app/motor", level)`, which returns `false` when no logger has this path
- A `LogLevelRule`, given to `LogManager::addRule()`. It also applies to the loggers created later,
  and to the paths that start with its own: `app/gpio` applies to `app/gpio/led`. The rule with the
  longest path wins.

A rule added later replaces the level a logger had, except when a longer rule applies to it, or when
the rule already applies to its parent. `setLevel()` always replaces it.

A path above 96 characters matches nothing: `setLevel()` returns `false`, and the rule is ignored.

### Outputs and layouts

An output derives from `AbsLogOutput` and sends whole lines, one at a time. It has a layout and a
minimum level. A layout derives from `AbsLogLayout` and writes the line: it adds the time, if any.

`ConsoleLogOutput` writes to stdout, and to stderr from `ERR`, or from another level given to its
constructor. It flushes each line. It is a CMake target of its own, `act_logger_console`, which links
`act_logger` and does not exist on a microcontroller.

- **They must not log**, nor call code that logs: the thread would block.
- With `std`, what they throw is dropped, and the line with it. With `fixed`, they must not throw.
- With `fixed`, a layout can add 48 characters to the path and the message.

### Logging from C

`logger.h` lets a component in C write its lines through a `Logger` of the C++ part, with its path,
levels, layouts and outputs. The component only keeps a pointer:

```c
#include "act_logger/logger.h"

static const logger_t *pump_logger;

void pump_init(const logger_t *logger)
{
    pump_logger = logger;
}

void pump_start(int speed)
{
    LOGGER_INFO(pump_logger, "started at %d rpm", speed); // [INFO] [app/pump] started at 12 rpm
}
```

The C++ part owns the logger, which must outlive the use of its handle. The handle is never null: do
not log before the call that gives it.

```cpp
const act::logger::Logger pump("pump", app);
pump_init(act::logger::toHandle(pump));
```

The macros are `LOGGER_TRACE`, `LOGGER_DEBUG`, `LOGGER_INFO`, `LOGGER_WARNING`, `LOGGER_ERROR` and
`LOGGER_FATAL`. `logger_log(logger, level, ...)` does the same with a level known at run time.

- **Never log from an interrupt or a critical section:** a line takes a mutex.
- The format is the one of `printf`, checked by the compiler. A message above
  `ACT_LOG_MESSAGE_LENGTH` is cut and ends with `...`, with `std` too. It is empty when
  `vsnprintf()` refuses the format.
- When the level of the logger is off, the arguments are evaluated, but not formatted. Below
  `ACT_LOG_MIN_LEVEL`, a macro does not evaluate them, and leaves neither code nor text in the
  binary, even without optimisation.
- A macro named `TRACE`, `DEBG`, `INFO`, `WARNING`, `ERR`, `FATAL` or `NONE`, defined before the
  `#include`, can stop the build: `ACT_LOG_MIN_LEVEL` holds one of these words.
- **newlib-nano** knows neither `%hh`, `%ll`, `%z`, `%j` nor `%t`: it writes their letters, and the
  next arguments are wrong. Cast to `int` or `long` instead. It writes nothing for a float, and reads
  the address 0 for a null `%s`.
- **Heap:** the `vsnprintf()` of newlib-nano links `malloc()`, but does not call it. With
  `-u _printf_float`, a float does.
- **Stack:** on a Cortex-M4, with GCC 13 and `-Os`, a line takes 860 bytes, and 960 with `-Og`, plus
  what the output calls.
- **Flash:** a firmware that only logs from C takes 4.6 KB more. One that never does links nothing of
  it.

### On a microcontroller

A program for FreeRTOS on a Cortex-M4, with an output of its own. `main.cpp`:

```cpp
#include "act_foundation/logger/logs_level.hpp"
#include "act_logger/abs_log_layout.hpp"
#include "act_logger/abs_log_output.hpp"
#include "act_logger/default_log_layout.hpp"
#include "act_logger/log_manager.hpp"
#include "act_logger/logger.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <string_view>

namespace
{

// Put the data register of your UART here, and wait in write() until it is free
volatile char uartData = 0;

class UartOutput final : public act::logger::AbsLogOutput
{
  public:
    explicit UartOutput(const act::logger::AbsLogLayout &layout) : AbsLogOutput(layout) {}

    void write(act::foundation::LogsLevel::Enum /*level*/, std::string_view line) override
    {
        for (const char character : line)
        {
            uartData = character;
        }
        uartData = '\n';
    }
};

const act::logger::DefaultLogLayout layout;
UartOutput uart(layout);
act::logger::LogManager manager;
const act::logger::Logger app("app", manager);
const act::logger::Logger motor("motor", app);

constexpr unsigned StackSize = 512; // In words: 2048 bytes
StackType_t stack[StackSize];
StaticTask_t task;

void Run(void * /*parameters*/)
{
    app.info("started");
    for (int position = 0;; position++)
    {
        motor.info("at {} mm", position);
        vTaskDelay(1000);
    }
}

} // namespace

int main()
{
    manager.addOutput(uart);
    xTaskCreateStatic(Run, "motor", StackSize, nullptr, 1, stack, &task);
    vTaskStartScheduler();
}
```

`CMakeLists.txt`, where `path/to` is a folder of the project:

```cmake
cmake_minimum_required(VERSION 3.23)
project(firmware LANGUAGES C CXX)

add_subdirectory(path/to/etl)

# The kernel, with the folder of your FreeRTOSConfig.h. This one is an example
set(FREERTOS_PORT GCC_ARM_CM4F)
add_library(freertos_config INTERFACE)
target_include_directories(freertos_config INTERFACE
    path/to/act_cpp_packages/tests/embedded/config)
add_subdirectory(path/to/FreeRTOS-Kernel)

set(ACT_OS_PORT act_os_freertos)
add_subdirectory(path/to/act_cpp_packages/lib/act_foundation)
add_subdirectory(path/to/act_cpp_packages/lib/act_os)
add_subdirectory(path/to/act_cpp_packages/lib/act_logger)

add_executable(firmware main.cpp)
target_link_libraries(firmware PRIVATE act_logger freertos_kernel)
target_link_options(firmware PRIVATE
    -Wl,--gc-sections
    # Enough to link. To run, give the startup file and the linker script of your board instead
    --specs=nosys.specs -nostartfiles -Wl,--entry=main)
```

```bash
cmake -B build -DCMAKE_BUILD_TYPE=MinSizeRel \
    --toolchain path/to/act_cpp_packages/cmake/toolchains/cortex-m4.cmake
cmake --build build
```

- **Never log from an interrupt:** it cannot take the mutex.
- **Stack:** with GCC 14 and `-Os`, a line takes up to 970 bytes of the stack of its task, plus what
  the output calls. The task above takes 1170 in all, and 208 more when the kernel switches to
  another one: it has 2048, as the one of [`tests/embedded/`](../../tests/embedded/). Without
  optimisation, a line takes about 1500.
- **Start:** the startup file must run the constructors of the globals, as that of most boards does.
- **Kernel:** what `FreeRTOSConfig.h` must hold is in the
  [README of act_os](../act_os/README.md#freertos).
- **`assert()`:** the one of newlib links `printf` and the heap. Define `NDEBUG`, as `MinSizeRel`
  does, or give your own `__assert_func()`.
- **Contents:** without an OS, the library holds no console, and `ACT_TEXT` is `fixed`.

## Building a text

The CMake option `ACT_TEXT` chooses, for the whole build, how `act_logger/text.hpp` builds the
text of a message. It takes a keyword and not a target, as the engines belong to this library:

| `ACT_TEXT`        | Built with                             | Length                        |
| ----------------- | -------------------------------------- | ----------------------------- |
| `std`             | `std::format` and `std::ostringstream` | Any                           |
| `fixed`           | ETL, without heap, exception or RTTI   | `ACT_LOG_MESSAGE_LENGTH`, 160 |

The default is `std`, and `fixed` without an OS, where `std` does not build. A project for a
microcontroller that sets `std` gets an error when CMake configures it.

With `fixed`, a longer message is cut and ends with `...`. The project provides ETL as the CMake
package `etl`, or adds its sources with `add_subdirectory()` before `act_logger`, which then uses the
target `etl::etl` it finds.

Both write texts, integers, `char`, `bool` and floats. Only `std` writes the types that have an
`operator<<(std::ostream &)`, and takes the manipulators such as `std::hex`.

### Size with `fixed`

On a Cortex-M4, with GCC 14 and `-Os`, beyond a firmware that has the kernel and a mutex:

| Use                  | Flash       |
| -------------------- | ----------- |
| Texts and streams    | 3.7 KB      |
| Formats too          | 7.5 KB      |
| A float, in a format | 3.7 KB more |

### Formats with `fixed`

A float is written with three decimals by `{}`, six by `{:f}`, and N, from 0 to 9, by `{:.Nf}`. From
1e15 it is written `>=1e15` or `<=-1e15`.

ETL formats the other values. What it would write wrongly, or almost without end, does not build:

| Refused                                       | Example           |
| --------------------------------------------- | ----------------- |
| Any other format of a float                   | `{:e}`, `{:8.2f}` |
| A width or a precision taken from an argument | `{:{}}`, `{:.{}}` |
| A width padded with zeros above 10            | `{:012}`          |
| A width above `ACT_LOG_MESSAGE_LENGTH`        | `{:1000}`         |
| An alignment character used as the fill       | `{:<<5}`          |
| A number or a `bool` written as a character   | `{:c}`            |

These build, with another result than `std::format`:

| Format                                  | With `fixed`                                         |
| --------------------------------------- | ---------------------------------------------------- |
| `{:06}` of a negative number, `{:#06x}` | The sign and the prefix are not counted in the width |
| `{:#010x}`, above 8 digits              | Padded with spaces                                   |
| `{:<05}`                                | Padded with zeros, the alignment is ignored          |
| `{:7}` of a `bool`                      | Aligned to the right                                 |
| `{:.2f}` of -0.001                      | `0.00`, without sign                                 |

When the project defines `DEBUG` or `ETL_DEBUG`, ETL checks the format again with `assert()`, which
stops the program on these:

- `{:s}` of a `char`
- A sign, `#` or `0` for a `char` written as a character: `{:05}`, `{:+c}`
- A precision for a `char` written as a number: `{:.3d}`

On a microcontroller, the `assert()` of newlib also links `printf` and the heap, unless the project
gives its own `__assert_func()`.

## Moving from the previous classes

`Logger` and `LogManager` replace `AbsLogger`, `LoggerHelper`, `LoggerManager` and the external
loggers:

| Before                                                                    | Now                                                                                                  |
| ------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------- |
| `info(text)`, `infoStream() << x`                                         | The same                                                                                             |
| `const AbsLogger &`, `LoggerHelper &` or `LoggerManager &` in a signature | `const Logger &`, by search and replace                                                              |
| `class AbsLogger;`, `class LoggerHelper;`                                 | `class Logger;`, in `act::logger`                                                                    |
| `std::shared_ptr<LoggerHelper>`                                           | `Logger`, or `std::shared_ptr<Logger>` to keep the `->`                                              |
| `parent.createSubLogger("x")`                                             | `Logger("x", parent)`, or `std::make_shared<Logger>(...)`                                            |
| `parent.createSubLogger("x", level)`                                      | The same, then `setLevel(level)`                                                                     |
| `parent.createSubLogger(level)`                                           | `Logger("", parent)`, which keeps the path, then `setLevel(level)`                                   |
| `LoggerManager` and its console                                           | A `LogManager`, a layout, a root `Logger` and `ConsoleLogOutput`, of the target `act_logger_console` |
| A class derived from `AbsExternalLogger`                                  | One derived from `AbsLogOutput`, with a layout, see [Outputs and layouts](#outputs-and-layouts)      |
| `MultiExternalLogger`                                                     | Several `addOutput()`                                                                                |
| `setCslMinLogLevel()`, the level of a console                             | `setLevel()` on the root, `INFO` by default as before                                                |
| A level by category name, wherever it is                                  | A level by full path, see [Levels](#levels)                                                          |
| A class that overrides a logger, in tests                                 | An output that records the lines                                                                     |
| `#include` of `abs_logger.hpp`                                            | `act_logger/logger.hpp`, and link `act_logger`                                                       |
| `Finally<F>`, written with its type                                       | `Finally`, deduced, or `Finally<F, const Logger>`                                                    |

A root without name leaves the paths as they were:

```cpp
// Before
act::logger::LoggerManager loggerManager;
loggerManager.init();
const auto motor = loggerManager.createSubLogger("motor");

// Now
const act::logger::DefaultLogLayout layout;
act::logger::ConsoleLogOutput console(layout);
act::logger::LogManager manager;
manager.addOutput(console);
const act::logger::Logger root("", manager);
const act::logger::Logger motor("motor", root);
```

What changes without an error from the compiler:

- A `bool` prints `true` or `false` in a stream, no longer `1` or `0`.
- An 8-bit integer prints as a number in a stream, no longer as a raw character.
- A logger refers to its parent, and must not outlive it.
- A name is cut at 32 characters, and a path at 96.
- The level of a child replaces the one of its parent, even to write more. Before, a line also had
  to pass the level of the console.

The values of `LogsLevel` are the same.
