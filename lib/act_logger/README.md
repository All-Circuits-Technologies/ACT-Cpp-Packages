<!-- SPDX-FileCopyrightText: 2026 Théo Magne <theo.magne@allcircuits.com> -->

<!-- SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1 -->

# act_logger

Logging infrastructure library providing logger managers, external loggers, console output, and
helper utilities for consistent logging across modules. It implements the logger interface of
act_foundation (`AbsLogger`, `LogsLevel`, `LoggerStream`).

## Dependencies

- act_foundation
- act_text
- [ETL](https://www.etlcpp.com/) 20.49, only when `ACT_TEXT` is `fixed`

## Features

- **Constants:** Logging level constants
- **Helpers:** Logger helper, multi-external logger, sub-logger helper
- **Printers:** Abstract external logger interface, standard console logger
- **Services:** Abstract logger manager, logger manager implementation
- **Text:** The text of a message, built with or without heap

## Building a text

The CMake option `ACT_TEXT` chooses, for the whole build, how `act_logger/text.hpp` builds the
text of a message. It takes a keyword and not a target, as the engines belong to this library:

| `ACT_TEXT`        | Built with                             | Length                        |
| ----------------- | ------------------------------------- | ----------------------------- |
| `std`, by default | `std::format` and `std::ostringstream` | Any                           |
| `fixed`           | ETL, without heap, exception or RTTI   | `ACT_LOG_MESSAGE_LENGTH`, 160 |

With `fixed`, a longer message is cut and ends with `...`. The project provides ETL as the CMake
package `etl`.

Both write texts, integers, `char`, `bool` and floats. Only `std` writes the types that have an
`operator<<(std::ostream &)`, and takes the manipulators such as `std::hex`.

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
