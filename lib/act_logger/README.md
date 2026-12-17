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

The CMake option `ACT_TEXT` chooses how `act_logger/text.hpp` builds the text of a message:

| `ACT_TEXT`        | Built with                             | Length                        |
| ----------------- | ------------------------------------- | ----------------------------- |
| `std`, by default | `std::format` and `std::ostringstream` | Any                           |
| `fixed`           | ETL, without heap, exception or RTTI   | `ACT_LOG_MESSAGE_LENGTH`, 160 |

With `fixed`, a longer message is cut and ends with `...`. The project provides ETL as the CMake
package `etl`.

Both write texts, integers, `char`, `bool` and floats. Only `std` writes the types that have an
`operator<<(std::ostream &)`, and takes the manipulators such as `std::hex`.

### Formats with `fixed`

ETL writes some formats wrongly, or without end. These do not build:

| Format                 | Refused                                       |
| ---------------------- | --------------------------------------------- |
| `{:{}}`, `{:.{}}`      | A width or a precision taken from an argument |
| `{:012}`, for any type | A width padded with zeros above 10            |

These build, with another result than `std::format`:

| Format                                | With `fixed`                                      |
| ------------------------------------- | ------------------------------------------------- |
| `{:06}` of a negative number           | One zero too many                                 |
| `{:#010x}`                            | Padded with spaces                                |
| `{:7}` of a `bool`                    | Aligned to the right                              |
| `{:<<5}`, filled with `<`, `>` or `^` | Not padded, and `5}` is written after the value   |
| Floats                                | Other decimals, `{:.2f}` ignored, `-inf` is `inf` |

When the project defines `DEBUG` or `ETL_DEBUG`, ETL checks the format again with `assert()`, which
stops the program on these:

- `{:<<5}`, as above
- `{:c}` of a `bool`, `{:s}` of a `char`
- A sign, `#` or `0` for a value written as a character: `{:05}` of a `char`, `{:+c}` of an integer
- A precision for a `char` written as a number: `{:.3d}`

On a microcontroller, the `assert()` of newlib also links `printf` and the heap, unless the project
gives its own `__assert_func()`.
