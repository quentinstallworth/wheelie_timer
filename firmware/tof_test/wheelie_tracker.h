#pragma once

#include <stdint.h>

enum class RideState { Unknown, Ground, Wheelie };

struct RideUpdate {
  RideState state;
  bool changed;
  bool finishedWheelie;
  uint32_t durationMs;
};

class WheelieTracker {
 public:
  static constexpr uint16_t THRESHOLD_MM = 600;
  static constexpr uint32_t GROUND_FILTER_MS = 500;
  // Missing samples cannot establish continuously close ground. Sampling is
  // nominally every 100 ms; allow some jitter before restarting confirmation.
  static constexpr uint32_t MAX_SAMPLE_GAP_MS = 250;

  void invalidate() {
    closePending_ = false;
    haveLastSample_ = false;
  }

  RideUpdate observe(uint16_t distanceMm, uint32_t now, bool valid = true) {
    RideUpdate result{state_, false, false, 0};
    if (!valid) {
      invalidate();
      return result;
    }
    if (haveLastSample_ && uint32_t(now - lastSample_) > MAX_SAMPLE_GAP_MS) {
      closePending_ = false;
    }
    haveLastSample_ = true;
    lastSample_ = now;

    const RideState previous = state_;
    if (distanceMm > THRESHOLD_MM) {
      closePending_ = false;
      if (state_ != RideState::Wheelie) {
        state_ = RideState::Wheelie;
        wheelieStart_ = now;
      }
    } else if (state_ == RideState::Wheelie) {
      if (!closePending_) {
        closePending_ = true;
        closeStart_ = now;
      } else if (uint32_t(now - closeStart_) > GROUND_FILTER_MS) {
        state_ = RideState::Ground;
        closePending_ = false;
        result.finishedWheelie = true;
        const uint32_t elapsed = uint32_t(now - wheelieStart_);
        result.durationMs = elapsed > GROUND_FILTER_MS
                                ? elapsed - GROUND_FILTER_MS : 0;
      }
    } else {
      state_ = RideState::Ground;
    }
    result.state = state_;
    result.changed = state_ != previous;
    return result;
  }

 private:
  RideState state_ = RideState::Unknown;
  bool closePending_ = false;
  bool haveLastSample_ = false;
  uint32_t wheelieStart_ = 0;
  uint32_t closeStart_ = 0;
  uint32_t lastSample_ = 0;
};
