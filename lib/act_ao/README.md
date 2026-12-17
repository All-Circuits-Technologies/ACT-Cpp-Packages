<!-- SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com> -->

<!-- SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1 -->

# act_ao

Active objects: an object with its own thread, which handles the messages that the others post.

## Description

The messages are handled one at a time, so what the handler owns needs no lock. The same headers and
the same guarantees on Linux and under FreeRTOS.

## Contents

- **ActiveObject:** The object, with its thread and its queue
- **AbsActiveObject:** What those who post see of it
- **AbsActiveObjectHandler:** What it calls: `onStart()` once, then `handle()` for each message
- **ManualActiveObject:** For the tests of a component: the same without a thread

## Dependencies

- act_foundation
- act_os

## Usage

```cmake
target_link_libraries(your_target PRIVATE act_ao)
```

### On Linux

```cpp
#include "act_ao/active_object.hpp"

#include <string>

class Journal
{
  public:
    Journal()
    {
        m_object.start([this](const std::string &line) { write(line); }, {.name = "journal"});
    }

    void add(const std::string &line)
    {
        // Without a capacity, only refused after stop()
        (void)m_object.postEvent(line);
    }

  private:
    void write(const std::string &line);

    act::ao::ActiveObject<std::string> m_object;
};
```

Declare the object last in a class: it is then destroyed first, and its handler no longer runs when
the other members are destroyed.

### Under FreeRTOS

A capacity, a priority and a stack are needed. Without one of them, it does not build.

```cpp
#include "act_ao/abs_active_object_handler.hpp"
#include "act_ao/active_object.hpp"
#include "act_os/thread.hpp"

struct Order
{
    std::int32_t position;
};

class Motor final : public act::ao::AbsActiveObjectHandler<Order>
{
  public:
    void onStart() override;                // In the task of the object, before any message
    void handle(const Order &msg) override; // In the same task
};

static Motor motor;
static act::ao::ActiveObject<Order, 10> orders;
static act::os::ThreadStack<1024> stack; // In bytes

orders.start(motor, {.name = "motor", .priority = 3, .stack = stack});

// In a task, or in an interrupt
if (!orders.postEvent({.position = 100}))
{
    // Refused
}
```

A callback and a handler do the same. The callback holds one pointer at most, as one of
[`PointerCallback`](../act_foundation/README.md), and has no `onStart()`.

## Rules

- The messages are handled in the order they were accepted, in the thread of the object.
- `onStart()` comes before every message, even one posted before `start()`.
- `postEvent()` never waits for the handler. It is accepted before `start()`, during `stop()`, and
  from the handler itself. It is refused when the queue is full, and after `stop()` until the next
  `start()`.
- `stop()` waits until every accepted message is handled and the thread has ended. `start()` can then
  be called again, with another handler.
- `stop()` on an object that does not run does nothing, and the messages keep waiting.
- The destructor calls `stop()`. The messages of an object that was never started are lost.
- The handler, or what the callback points at, lives until `stop()` returns.
- `start()`, `stop()` and the destructor are called by one thread at a time.
- Each `postEvent()` has returned before the object is destroyed, see [Stopping](#stopping).
- An object is not used by the constructor of a global of another file: it may not be built yet. The
  classes of `act_os` can be.
- On Linux, `start()` throws a `std::system_error` if the OS refuses the thread. The object then does
  not run, and keeps what is posted for the next `start()`.
- On Linux, a handler that throws ends the program, as in any `std::thread`.

## Choosing a capacity

`ActiveObject<TMsg>` has no limit, and allocates each message. It only exists where the OS can
allocate. `ActiveObject<TMsg, 10>` holds 10 messages in the object, and allocates nothing.

The message being handled keeps its place until `handle()` returns. So count the messages that can
arrive while the longest one is handled, and add one.

On Linux, prefer a capacity too when the sources can be faster than the handler: without one, the
memory grows.

## When a post is refused

`postEvent()` returns false, and the compiler warns if this is ignored. What to do depends on the
message:

| Message                             | What to do                                                 |
| ----------------------------------- | ---------------------------------------------------------- |
| A measure, the next one replaces it | Nothing: `refusedCount()` tells how many were lost         |
| An order that must not be lost      | Return the error to the caller, or try again later         |
| One that should never be refused    | Report a fault: the queue is too small or the handler slow |

`refusedCount()` counts the refusals since the construction, those after `stop()` included.

A message posted by move and refused may have been moved from: do not post it again.

## Stopping

`stop()` handles what is posted while it waits. If a source never stops posting, it may never return.
So stop the sources first:

1. Cancel the subscriptions and the timers, and disable the interrupts that post.
2. Stop the objects that post to this one.
3. Call `stop()`.

A handler that posts to its own object without end also keeps `stop()` from returning.

`stop()` is not called from the handler: it would wait for itself. Nor is it by two threads at once.

After `stop()`, the object can be started again at once, even if others still post. To destroy it,
make sure first that each `postEvent()` has returned, for example by joining the threads that post.
A message that was handled does not prove it: the post still has to wake the object once its
message is in the queue. So this is wrong:

```cpp
// Another thread posts a request, whose handler notifies `answered`
answered.wait();
object.reset(); // The other thread may still be in postEvent()
```

## Testing a component

A component that only has an `AbsActiveObject<TMsg> &` can be tested without a thread, with
`ManualActiveObject`. The test decides when each message is handled:

```cpp
#include "act_ao/manual_active_object.hpp"

act::ao::ManualActiveObject<Order> orders(2); // The capacity
Motor motor;
orders.start(motor);
Panel panel(orders); // The component: it posts an order when a button is pressed

panel.press();
EXPECT_EQ(orders.pending(), 1);

orders.runOne(); // Calls onStart() after a start, then handles one message
EXPECT_EQ(orders.pending(), 0);
```

`runUntilIdle()` handles everything, what the handler posts included. To test what the component does
with a refusal, fill the queue. It allocates, so it is for the tests that run on a PC.

## On a microcontroller

- `act_os` needs a port, and `FreeRTOSConfig.h` some options: see
  [its README](../act_os/README.md#freertos).
- A message holds no memory nor other resource, or it does not build. Keep the data elsewhere, and
  post a number, a pointer or a fixed array.
- A message enters the queue with the interrupts masked, so it is short. For a long one, post its
  place in an array.
- If it is not trivially copyable, it is copied before, then moved with the interrupts masked: its
  move does not call the kernel.
- `postEvent()` and `refusedCount()` can be called before the scheduler starts, and in an interrupt
  if its priority allows calls to the kernel. An accepted post in an interrupt asks for a switch to
  the object, if it is more urgent.
- A post is not made while a `CriticalSection` is held.
- `start()` can be called before the scheduler starts, but the kernel then leaves the interrupts
  masked until it does: it comes last in `main`.
- `stop()` is not called before the scheduler starts, if the object is started.
- The object is static, or lives as long as its task: its memory holds the task and the messages.

RAM on a Cortex-M4, with the FreeRTOS configuration of [`tests/embedded/`](../../tests/embedded/),
without the stack:

| Object                 | Bytes |
| ---------------------- | ----- |
| 10 messages of 4 bytes | 216   |
| 10 messages of 8 bytes | 256   |

That is 176 bytes and the messages. 120 of them are those of `act::os::Thread`.

## Mistakes of the caller

| Mistake                                               | On Linux     | Under FreeRTOS              |
| ----------------------------------------------------- | ------------ | --------------------------- |
| `start()` on an object that runs                      | `assert()`   | `configASSERT`              |
| `stop()` from its handler                             | `assert()`   | `configASSERT`              |
| `stop()` from two threads at once                     | `assert()`   | `configASSERT`              |
| `start()` in an interrupt                             | -            | `configASSERT`              |
| `stop()` before the scheduler starts, after `start()` | -            | `configASSERT`              |
| Posting in an interrupt too urgent to call the kernel | -            | `configASSERT` on Cortex-M4 |
| Posting while a `CriticalSection` is held             | Not detected | Not detected                |
| Destroying it before each post has returned           | Not detected | Not detected                |

Without these assertions, in a build with `NDEBUG` for example, the first three can block for ever or
corrupt the memory.

## What it does not do

- Give a priority to a message, or remove one that waits.
- Wait for a place when the queue is full.
- Give an answer to the one who posts: post one back to its own object.
- Post after a delay.
- Stop without handling what is left.

## License

LicenseRef-ALLCircuits-ACT-1.1
