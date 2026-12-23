#ifndef SHAKE_DETECTOR_H
#define SHAKE_DETECTOR_H

#include <cstdint>

// Host-testable shake detector. Feed accelerometer samples in g.
class ShakeDetector {
public:
    explicit ShakeDetector(float jerk_threshold_g = 1.6f, int consecutive_needed = 2,
                           int64_t cooldown_ms = 2500);

    // Returns true once when a shake is accepted.
    bool Update(float ax_g, float ay_g, float az_g, int64_t now_ms);
    void Reset();

private:
    float jerk_threshold_g_;
    int consecutive_needed_;
    int64_t cooldown_ms_;
    bool has_prev_ = false;
    float prev_ax_ = 0;
    float prev_ay_ = 0;
    float prev_az_ = 0;
    int consecutive_ = 0;
    int64_t last_fire_ms_ = -1;
};

#endif  // SHAKE_DETECTOR_H
