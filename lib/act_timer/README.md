<!-- SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com> -->

<!-- SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1 -->

# act_timer

Timers: a call once after a delay, or every period, in the thread of a manager.

## Description

A call never comes before its time, and a periodic timer does not drift. The same headers and the
same guarantees on Linux and under FreeRTOS. Nothing is allocated, and there is no limit to
configure: the timers are linked in a list held by their manager.

## Contents

- **Timer:** A timer, started once or periodic, whose callback receives the number of its start
- **TimerManager:** The manager whose thread calls the timers, on the time of `act::os::Clock`
- **AbsTimerManager:** What a component sees of its manager: its time, and its timers
- **ManualTimerManager:** For the tests of a component: the time only moves when the test says

## Dependencies

- act_foundation
- act_os

## Usage

```cmake
target_link_libraries(your_target PRIVATE act_timer)
```

### A call after a stop

`stop()` and a new start never wait for a call in progress: they may come from the callback
itself. So a call taken just before a stop can still come after it. The callback receives the
number of its start, and `isCurrent()` tells if that start is still the last one.

Check it where the stops and the starts are made, so that none of them comes between the check and
what the callback does:

- Under the lock of the component, which its `stop()` and its starts take too.
- Or in the handler of the active object of the component: the callback posts the number, and the
  handler, which also makes the stops and the starts, checks it.

```cpp
#include "act_os/mutex.hpp"
#include "act_timer/abs_timer_manager.hpp"
#include "act_timer/timer.hpp"

#include <chrono>
#include <mutex>

using namespace std::chrono_literals;

class Heater
{
  public:
    explicit Heater(act::timer::AbsTimerManager &timers)
        : m_timeout(timers, [this](act::timer::Timer::StartId start) { onTimeout(start); })
    {
    }

    void switchOn()
    {
        const std::lock_guard lock(m_mutex);
        m_isOn = true;
        m_timeout.startOnce(30s); // Started again at each call
    }

    void switchOff()
    {
        const std::lock_guard lock(m_mutex);
        m_isOn = false;
        m_timeout.stop();
    }

    bool isOn() const
    {
        const std::lock_guard lock(m_mutex);
        return m_isOn;
    }

  private:
    void onTimeout(act::timer::Timer::StartId start)
    {
        const std::lock_guard lock(m_mutex);
        if (!m_timeout.isCurrent(start))
        {
            return; // Stopped or started again since this call was taken
        }
        m_isOn = false;
    }

    mutable act::os::Mutex m_mutex;
    bool m_isOn = false;

    // Last: destroyed first, so that no call comes once the other members are destroyed
    act::timer::Timer m_timeout;
};
```

The callback holds one pointer at most, as one of
[`PointerCallback`](../act_foundation/README.md): capture `this`, and keep the rest in members.

### On Linux

```cpp
#include "act_timer/timer_manager.hpp"

act::timer::TimerManager timers;
Heater heater(timers);

timers.start({.name = "timers"});
heater.switchOn();
```

### Under FreeRTOS

The thread needs a priority and a stack. Without one of them, it does not build.

```cpp
#include "act_os/thread.hpp"
#include "act_timer/timer.hpp"
#include "act_timer/timer_manager.hpp"

#include "FreeRTOS.h"
#include "task.h"

#include <chrono>

using namespace std::chrono_literals;

static act::timer::TimerManager timers;
static act::os::ThreadStack<1024> stack; // In bytes
static act::timer::Timer blink(timers, [](act::timer::Timer::StartId) { ToggleLed(); });

int main()
{
    blink.startPeriodic(500ms, act::timer::Timer::First::NOW);
    timers.start({.name = "timers", .priority = 3, .stack = stack});
    vTaskStartScheduler(); // The first call comes once it runs
}
```

## Rules

- A call never comes before its time. It is late by `os::Clock::PRECISION` at most, plus what the
  scheduler adds: a tick under FreeRTOS and ESP-IDF. A delay shorter than a tick waits a tick.
- A delay or a period is 1 ms at least, and 100 years at most: to never call, do not start.
- A periodic deadline is the previous one plus the period, whatever the time of the call. A pass late
  by a period or more drops the deadlines missed, and starts again from its own time.
  `missedPeriods()` counts the deadlines dropped since the last start.
- `First::NOW` gives a first call at the next pass of the thread: never inside `startPeriodic()`, and
  not in the current pass when it is started from a callback.
- At the same deadline, the timers are called in the order of their starts.
- A pass reads the time once: a periodic timer is called once per pass.
- The callbacks run one at a time, in the thread of the manager. A slow one delays the others.
- A callback does not throw.
- `stop()` and a new start take effect at once, and never wait. A call already taken still comes,
  with the number of the old start, see [A call after a stop](#a-call-after-a-stop).
- The destructor of a timer waits for its call in progress in another thread. That call is the last
  one: a start that it makes does nothing. Once the destructor returns, nothing touches the timer.
- Never destroy a timer, nor stop or destroy its manager, while holding a lock that its callback
  takes: both block for ever.
- A timer is started, stopped and destroyed from any thread, its own callback included, but it is
  not destroyed by its own callback.
- `isCurrent()` and `missedPeriods()` are read from any thread, and under FreeRTOS in an interrupt.
- `TimerManager::stop()` keeps the timers. The deadlines passed while it is stopped are called at the
  next `start()`, once each. Timers are started before the manager, or while it is stopped.
- `TimerManager::start()`, `stop()` and its destructor are called by one thread at a time, never from
  a callback.
- The timers are destroyed before their manager.
- The time of the clock starts near the start of the program, not at a date.

## Testing a component

A component that reads the time from its manager, with `now()`, and not from the clock, can be
tested with `ManualTimerManager`: the time then only moves when the test says, and the calls come in
the thread of the test.

```cpp
#include "act_timer/manual_timer_manager.hpp"

act::timer::ManualTimerManager timers;
Heater heater(timers);

heater.switchOn();
timers.advance(29s);
EXPECT_TRUE(heater.isOn());

timers.advance(1s); // A pass at each deadline in the way, at its time
EXPECT_FALSE(heater.isOn());
```

`setNow()` moves the time without a pass, and `runDue()` makes one pass. Its time is exact: a call
comes at its deadline. A callback that starts a timer with `First::NOW` at each call would keep the
time from moving: after `MOST_PASSES` passes at the same time, `advance()` asserts.

Three hooks run an action once, where another thread could make a stop or a start, so that one
thread tests the races:

- `beforeNextCall()`: after the last check of a pass, right before a call. A stop there gives a call
  whose number is no longer current.
- `beforeNextStartOrStop()` and `afterNextStartOrStop()`: around the next start or stop.

## A second manager

A callback that takes long, such as one that writes a file, delays the calls of the other timers of
its manager. Give such timers a manager of their own, with a lower priority:

```cpp
act::timer::TimerManager fast; // Short callbacks, which must be on time
act::timer::TimerManager slow; // Long callbacks
```

## On a microcontroller

- `act_os` needs a port, and `FreeRTOSConfig.h` or the `sdkconfig` of ESP-IDF some options: see
  its README, [for FreeRTOS](../act_os/README.md#freertos) and
  [for ESP-IDF](../act_os/README.md#esp-idf). Under FreeRTOS, `configTICK_RATE_HZ` divides 1000000.
- A start or a stop is not made in an interrupt, nor while a `CriticalSection` is held: post to a
  task instead.
- Timers can be started, and the manager too, before the scheduler starts. The calls come once it
  runs.
- The manager is static, or lives as long as its timers: its memory holds the thread.

RAM on a Cortex-M4, with the FreeRTOS configuration of [`tests/embedded/`](../../tests/embedded/),
without the stack:

| Object         | Bytes |
| -------------- | ----- |
| `Timer`        | 56    |
| `TimerManager` | 336   |

124 bytes of the manager are those of `act::os::Thread`.

## Mistakes of the caller

| Mistake                                                 | On Linux     | Under FreeRTOS |
| ------------------------------------------------------- | ------------ | -------------- |
| A delay or a period under 1 ms, or over 100 years       | `assert()`   | `configASSERT` |
| A timer destroyed by its own callback                   | `assert()`   | `configASSERT` |
| A manager destroyed before one of its timers            | `assert()`   | `configASSERT` |
| `TimerManager::start()` on a manager that runs          | `assert()`   | `configASSERT` |
| `TimerManager::stop()` from a callback                  | `assert()`   | `configASSERT` |
| A start or a stop in an interrupt                       | -            | `configASSERT` |
| A start or a stop while a `CriticalSection` is held     | -            | `configASSERT` |
| Destroying a timer under a lock that its callback takes | Not detected | Not detected   |

The checks are those of the port of `act_os`, see `ACT_OS_ASSERT` in
[its README](../act_os/README.md): nothing of the C library is pulled under FreeRTOS. Without them,
in a Linux build with `NDEBUG` for example, a timer destroyed by its own callback blocks for ever,
and a manager destroyed before its timers leaves them on freed memory.

## What it does not do

- Call in an interrupt: the callbacks run in a thread.
- Wait in `stop()` for a call in progress: check `isCurrent()` instead.
- Follow a change of the date: the clock only moves forward, at its own pace.
- Make up for the deadlines missed by a periodic timer: it counts them.

## License

LicenseRef-ALLCircuits-ACT-1.1
