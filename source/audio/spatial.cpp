#include "t6club/audio/spatial.hpp"

#include <cmath>

namespace T6::audio {

float Spatial::process(const float* mono, std::size_t n, const Placement& where, float sample_rate, float* stereo) {
    const float p = std::clamp(where.x / kPanReach, -1.0f, 1.0f);
    const float side = std::abs(p);
    const float level = where.level / (1.0f + kDistanceRolloff * where.distance);
    const Pan pan = equal_power(p);
    const Pan target{pan.left * level, pan.right * level};
    if (fresh_) gain_ = target;
    fresh_ = false;

    const float cutoff = kNearCutoff / (1.0f + kCutoffRolloff * where.distance);
    const float near_a = lowpass_coefficient(cutoff, sample_rate);
    const float far_a = lowpass_coefficient(cutoff * (1.0f - kHeadShadow * side), sample_rate);
    const float delay = kMaxDelay * side * sample_rate;
    const auto whole = static_cast<std::size_t>(delay);
    const float frac = delay - static_cast<float>(whole);

    const float step_l = (target.left - gain_.left) / static_cast<float>(n);
    const float step_r = (target.right - gain_.right) / static_cast<float>(n);
    const bool right_near = p > 0.0f;
    float peak = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        const float s = near_lp_.tick(mono[i], near_a);
        line_[head_] = s;
        const float a = line_[(head_ - whole) % kLine];
        const float b = line_[(head_ - whole - 1) % kLine];
        const float far = far_lp_.tick(a + (b - a) * frac, far_a);
        head_ = (head_ + 1) % kLine;
        gain_.left += step_l;
        gain_.right += step_r;
        stereo[2 * i] += gain_.left * (right_near ? far : s);
        stereo[2 * i + 1] += gain_.right * (right_near ? s : far);
        peak = std::max(peak, std::abs(s));
    }
    gain_ = target;
    return peak * std::max(target.left, target.right);
}

}
