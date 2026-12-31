#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "../tof_test/wheelie_tracker.h"

int main() {
  // Boundary and duplicate suppression.
  {
    WheelieTracker ride;
    auto event = ride.observe(600, 0);
    assert(event.changed && event.state == RideState::Ground);
    assert(!event.finishedWheelie);
    assert(!ride.observe(599, 100).changed);
    event = ride.observe(601, 200);
    assert(event.changed && event.state == RideState::Wheelie);
    assert(!ride.observe(800, 300).changed);
  }
  // A 500 ms obstruction is ignored without resetting the wheelie timer.
  {
    WheelieTracker ride;
    ride.observe(800, 1000);
    for (uint32_t t = 1100; t <= 1500; t += 100) {
      assert(!ride.observe(300, t).changed);
    }
    auto event = ride.observe(800, 1600);
    assert(!event.changed && event.state == RideState::Wheelie);
    for (uint32_t t = 1700; t <= 2200; t += 100) {
      assert(!ride.observe(300, t).changed);
    }
    event = ride.observe(300, 2201);
    assert(event.changed && event.state == RideState::Ground);
    assert(event.finishedWheelie && event.durationMs == 701);
    assert(!ride.observe(300, 2300).finishedWheelie);
  }
  // Sustained ground deducts exactly 500 ms; each ride has its own timer.
  {
    WheelieTracker ride;
    ride.observe(800, 0);
    for (uint32_t t = 100; t < 2000; t += 100) ride.observe(800, t);
    for (uint32_t t = 2000; t <= 2500; t += 100) {
      assert(!ride.observe(300, t).changed);
    }
    auto event = ride.observe(300, 2600);
    assert(event.finishedWheelie && event.durationMs == 2100);
    assert(ride.observe(800, 2700).changed);
    for (uint32_t t = 2800; t <= 3300; t += 100) {
      assert(!ride.observe(300, t).changed);
    }
    event = ride.observe(300, 3400);
    assert(event.finishedWheelie && event.durationMs == 200);
  }
  // Invalid data, sensor resets, and gaps cannot confirm a landing.
  {
    WheelieTracker ride;
    assert(!ride.observe(65535, 0, false).changed);
    ride.observe(800, 100);
    for (uint32_t t = 200; t <= 600; t += 100) ride.observe(300, t);
    auto event = ride.observe(65535, 700, false);
    assert(!event.changed && event.state == RideState::Wheelie);
    assert(!ride.observe(300, 800).changed);
    for (uint32_t t = 900; t <= 1200; t += 100) ride.observe(300, t);
    ride.invalidate();
    assert(!ride.observe(300, 1300).changed);
    assert(!ride.observe(300, 2000).changed);
    for (uint32_t t = 2100; t <= 2500; t += 100) {
      assert(!ride.observe(300, t).changed);
    }
    assert(ride.observe(300, 2600).finishedWheelie);
  }
  // millis() rollover preserves the filter window and measured duration.
  {
    WheelieTracker ride;
    const uint32_t start = UINT32_MAX - 300;
    ride.observe(800, start);
    ride.observe(300, uint32_t(start + 100));
    for (uint32_t elapsed = 200; elapsed <= 600; elapsed += 100) {
      assert(!ride.observe(300, uint32_t(start + elapsed)).changed);
    }
    const auto event = ride.observe(300, uint32_t(start + 601));
    assert(event.finishedWheelie && event.durationMs == 101);
  }
  puts("Wheelie tracker: threshold, noise filter, timing, invalid data, gaps, and rollover passed.");
}
