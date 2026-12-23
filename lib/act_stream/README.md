<!-- SPDX-FileCopyrightText: 2026 Dorian Benech <dorian.benech@allcircuits.com> -->

<!-- SPDX-License-Identifier: LicenseRef-ALLCircuits-ACT-1.1 -->

# act_stream

Event and state streams: a component emits, others subscribe, and it does not know them.

## Description

The same headers and the same guarantees on Linux and under FreeRTOS. Nothing is allocated, and
there is no limit to configure.

## Contents

- **Stream:** An event, for example a button that is pressed. Each `emit()` calls the subscribers
- **StateStream:** A value that changes. The same, and `value()` gives the last value at any time
- **AbsStream, AbsStateStream:** What the owner shows to others: they subscribe but cannot emit
- **StreamSubscription:** A subscription. Destroying it, or `cancel()`, ends it. It can be moved

## Dependencies

- act_foundation
- act_os

## Usage

```cmake
target_link_libraries(your_target PRIVATE act_stream)
```

```cpp
#include "act_stream/abs_state_stream.hpp"
#include "act_stream/state_stream.hpp"
#include "act_stream/stream_subscription.hpp"

class Sensor
{
  public:
    act::stream::AbsStateStream<float> &temperature()
    {
        return m_temperature;
    }

    void onMeasure(float celsius)
    {
        m_temperature.emit(celsius);
    }

  private:
    act::stream::StateStream<float> m_temperature{20.0F};
};

class Display
{
  public:
    explicit Display(Sensor &sensor)
        : m_subscription(
              sensor.temperature().subscribe([this](const float &celsius) { show(celsius); }))
    {
        show(sensor.temperature().value());
    }

  private:
    void show(float celsius);

    act::stream::StreamSubscription<float> m_subscription;
};
```

A new subscriber is not given the current value: it reads `value()`, as above. If the sensor emits in
another thread at that moment, `show()` can run in both threads at once.

A callback can cancel `m_subscription` itself, with one limit: if another thread emits before
`m_subscription` is assigned, it is still empty, so `cancel()` does nothing and the callback stays
subscribed.

Declare the subscription last in a class: it is then destroyed first, and its callback no longer runs
when the other members are destroyed.

## Delivery

- The subscribers are called one after the other, in the order they subscribed, in the thread that
  emits.
- Two threads that emit at the same time are served one after the other.
- After `cancel()`, the callback never runs again. From another thread, `cancel()` waits for the end
  of the delivery in progress, all subscribers included. From the callback itself, it returns at
  once. Destroying a subscription does the same, and so does replacing it by a move assignment.
- One exception: when a callback emits again, the inner delivery can cancel the subscription of that
  callback, which then finishes its call.
- A subscription can be moved: its callback goes on, at the same place in the order, through the new
  subscription. From another thread, the move also waits for the end of the delivery in progress.
- A subscriber added during a delivery is not called by it.
- A callback may subscribe, cancel, destroy its own subscription, or emit again on the same stream.
- `value()` never waits for a callback.
- On Linux, a callback that throws leaves the stream usable. The exception reaches the caller of
  `emit()`, and the subscribers left are not called.

When a callback emits again on the same stream, everyone gets the new value first. Then:

| Class         | Those that the first delivery had not called yet                            |
| ------------- | --------------------------------------------------------------------------- |
| `Stream`      | Get the old value, after the new one                                        |
| `StateStream` | Get the new value only, so everyone ends on the last one, that of `value()` |

A stream destroyed before its subscriptions leaves them empty. Destroying it from one of its own
callbacks is an assertion of the port, `ACT_OS_ASSERT`.

## Callbacks

A callback holds one pointer at most: this is what avoids the allocation. It is a function, or a
lambda that captures `this`, one pointer, one reference or a small number. It is neither `mutable` nor
a `std::function`.

Anything else does not compile: "a stream callback holds one pointer at most". Keep what the callback
needs in members, and capture `this`:

```cpp
// Does not compile: two pointers
m_subscription = stream.subscribe([this, &screen](const int &value) { screen.print(value); });

// Compiles: m_screen is a member
m_subscription = stream.subscribe([this](const int &value) { m_screen.print(value); });
```

A pointer has 8 bytes on a 64-bit Linux and 4 on a Cortex-M: a lambda that captures a `double` or
two `int` only compiles on the first.

What the callback points at must outlive the subscription.

## Order of the locks

A delivery holds the lock of the stream while it calls the subscribers. `emit()`, `subscribe()` and
`cancel()` take this lock; `value()` does not.

So two streams can block each other for ever:

| Thread 1                                       | Thread 2                                       |
| ---------------------------------------------- | ---------------------------------------------- |
| Emits on A, and holds the lock of A            | Emits on B, and holds the lock of B            |
| A callback of A emits on B: waits for thread 2 | A callback of B emits on A: waits for thread 1 |

It is the same with a mutex that a callback takes, if another thread holds it while it emits or
cancels.

To avoid it, always take them in the same order, or do not emit in a callback. A callback that only
posts a message to another thread is always safe.

[`act_ao`](../act_ao/README.md) does it: the callback posts to an active object, which handles the
value in its own thread.

```cpp
// m_object is an act::ao::AbsActiveObject<float> &
m_subscription = sensor.temperature().subscribe([this](const float &celsius) {
    if (!m_object.postEvent(celsius))
    {
        // Refused: the next value replaces it
    }
});
```

Cancel the subscription before `stop()`.

## On a microcontroller

- `act_os` needs a port, and `FreeRTOSConfig.h` or the `sdkconfig` of ESP-IDF some options: see
  its README, [for FreeRTOS](../act_os/README.md#freertos) and
  [for ESP-IDF](../act_os/README.md#esp-idf).
- A stream is not used in an interrupt. `value()` is not called in a critical section either, nor is
  anything else of a stream.
- A stream can be used before the scheduler starts.
- The callbacks run on the stack of the task that emits.
- A mistake of the caller is a `configASSERT`, even with `NDEBUG`. Nothing of the C library is
  pulled for it, its heap neither.

RAM on a Cortex-M4, with the FreeRTOS configuration of [`tests/embedded/`](../../tests/embedded/):

| Class                                  | Bytes |
| -------------------------------------- | ----- |
| `Stream<T>`                            | 92    |
| `StateStream<T>`, for a `T` of 4 bytes | 172   |
| `StateStream<T>`, for a `T` of 8 bytes | 176   |
| `StreamSubscription<T>`                | 16    |

## What it does not do

- Keep values in a queue: a value is delivered during `emit()`, never later.
- Deliver in another thread than the one that emits.
- Give the current value to a new subscriber.
- Emit, subscribe or read from an interrupt.

## License

LicenseRef-ALLCircuits-ACT-1.1
