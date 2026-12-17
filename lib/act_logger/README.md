<!-- SPDX-FileCopyrightText: 2026 Théo Magne <theo.magne@allcircuits.com> -->

<!-- SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1 -->

# act_logger

Logging infrastructure library providing logger managers, external loggers, console output, and
helper utilities for consistent logging across modules. It implements the logger interface of
act_foundation (`AbsLogger`, `LogsLevel`, `LoggerStream`).

## Dependencies

- act_foundation
- act_os
- act_text, except on a microcontroller
- [ETL](https://www.etlcpp.com/) 20.49, only when `ACT_TEXT` is `fixed`

## Features

- **Constants:** Logging level constants
- **Helpers:** Logger helper, multi-external logger, sub-logger helper
- **Printers:** Abstract external logger interface, standard console logger
- **Services:** Abstract logger manager, logger manager implementation
- **Text:** The text of a message, built with or without heap
- **Loggers:** `Logger`, `LogManager`, `LogLevelRule`, with the outputs and layouts of the project
- **Console:** `ConsoleLogOutput`, in the target `act_logger_console`

## Loggers

`Logger` works on a PC and on a microcontroller. It allocates nothing when `ACT_TEXT` is `fixed`.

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

Without an OS, the library holds only these classes, not the older helpers, printers and services.
Set `ACT_TEXT` to `fixed` there: `std` does not build without exceptions.

Each object is declared before those that use it, and outlives them. Destroying a logger before its
children is an `assert()`. On a microcontroller, the one of newlib links `printf` and the heap: define
`NDEBUG`, or give your own `__assert_func()`.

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

## Building a text

The CMake option `ACT_TEXT` chooses, for the whole build, how `act_logger/text.hpp` builds the
text of a message. It takes a keyword and not a target, as the engines belong to this library:

| `ACT_TEXT`        | Built with                             | Length                        |
| ----------------- | -------------------------------------- | ----------------------------- |
| `std`, by default | `std::format` and `std::ostringstream` | Any                           |
| `fixed`           | ETL, without heap, exception or RTTI   | `ACT_LOG_MESSAGE_LENGTH`, 160 |

With `fixed`, a longer message is cut and ends with `...`. The project provides ETL as the CMake
package `etl`.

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
