<!-- SPDX-FileCopyrightText: 2026 Théo Magne <theo.magne@allcircuits.com> -->

<!-- SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1 -->

# act_foundation

Foundational types and design patterns used across all ACT C++ modules.

## Description

This module provides core base classes, constants, and common design patterns that are used
throughout the ACT C++ package ecosystem. It has no dependencies on other ACT modules and serves as
the foundation layer.

## Contents

- **Base Classes:** NotCopiableNotMovable, AbsManager, AbsService, AbsWithLifeCycle
- **Constants:** Software-wide constants (def_soft.hpp)
- **Log levels:** LogsLevel
- **Patterns:** Singleton pattern, Finally (RAII guard)
- **PointerCallback:** A callback that holds one pointer at most, such as a lambda that captures
  `this`, without allocation
- **Text:** `act::string<N>`, a text of at most N characters without heap. It converts to
  `std::string_view`, cuts what does not fit and tells it with `isCut()`

## Dependencies

None - this is a foundational module.

## Usage

```cpp
#include "act_foundation/constants/def_soft.hpp"
#include "act_foundation/logger/logs_level.hpp"
#include "act_foundation/services/abs_manager.hpp"
#include "act_foundation/services/abs_service.hpp"
#include "act_foundation/services/abs_with_life_cycle.hpp"
#include "act_foundation/text/string.hpp"
#include "act_foundation/not_copiable_not_movable.hpp"
#include "act_foundation/pointer_callback.hpp"
```

## License

LicenseRef-ALLCircuits-ACT-1.1
