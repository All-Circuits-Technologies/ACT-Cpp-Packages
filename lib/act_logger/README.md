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
| ----------------- | -------------------------------------- | ----------------------------- |
| `std`, by default | `std::format` and `std::ostringstream` | Any                           |
| `fixed`           | ETL, without heap, exception or RTTI   | `ACT_LOG_MESSAGE_LENGTH`, 160 |

With `fixed`, a longer message is cut and ends with `...`. The project provides ETL as the CMake
package `etl`.

Both write texts, integers, `char`, `bool` and floats. Only `std` writes the types that have an
`operator<<(std::ostream &)`, and takes the manipulators such as `std::hex`.

### Formats that differ with `fixed`

The formatter of ETL does not give the result of `std::format` for these:

| Format                                               | With `fixed`                                      |
| ---------------------------------------------------- | ------------------------------------------------- |
| `{:06}` of a negative number                         | One zero too many                                 |
| `{:#010x}`                                           | Padded with spaces                                |
| `{:012}`, past 10 digits, or 20 for a 64-bit integer | **A wrong number**                                |
| `{:7}` of a `bool`                                   | Aligned to the right                              |
| Floats                                               | Other decimals, `{:.2f}` ignored, `-inf` is `inf` |
| `{:{}}` with a negative width                        | **Never ends**                                    |
