#include "shake_detector.h"

#include <cmath>

ShakeDetector::ShakeDetector(float jerk_threshold_g, int consecutive_needed, int64_t cooldown_ms)
    : jerk_threshold_g_(jerk_threshold_g),
      consecutive_needed_(consecutive_needed),
      cooldown_ms_(cooldown_ms) {}

bool ShakeDetector::Update(float ax_g, float ay_g, float az_g, int64_t now_ms) {
    if (!has_prev_) {
        prev_ax_ = ax_g;
        prev_ay_ = ay_g;
        prev_az_ = az_g;
        has_prev_ = true;
        return false;
    }

    float jerk =
        std::fabs(ax_g - prev_ax_) + std::fabs(ay_g - prev_ay_) + std::fabs(az_g - prev_az_);
    prev_ax_ = ax_g;
    prev_ay_ = ay_g;
    prev_az_ = az_g;

    if (jerk >= jerk_threshold_g_) {
        consecutive_++;
    } else {
        consecutive_ = 0;
        return false;
    }

    if (consecutive_ < consecutive_needed_) {
        return false;
    }
    consecutive_ = 0;

    if (last_fire_ms_ >= 0 && (now_ms - last_fire_ms_) < cooldown_ms_) {
        return false;
    }
    last_fire_ms_ = now_ms;
    return true;
}

void ShakeDetector::Reset() {
    has_prev_ = false;
    consecutive_ = 0;
    last_fire_ms_ = -1;
}
