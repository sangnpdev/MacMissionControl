#include "animation/gesture.h"

#include <algorithm>

#include "animation/animation.h"

namespace mc::anim {

namespace {
constexpr double kWindow = 0.1;  // seconds of history used for the velocity estimate
constexpr double kMinSpan = 0.005; // s; messages that waited in the queue arrive together and say nothing about speed
constexpr double kMaxVelocity = 12.0; // progress per second; a fast swipe has about 8, more comes from messages bunched together
constexpr double kPullBack = 0.15;    // travel that keeps a closing overview open; less than one mouse-wheel notch
}

void GestureTracker::begin(double t, double rawProgress) {
    samples_.clear();
    start_ = rawProgress;
    update(t, rawProgress);
}

void GestureTracker::update(double t, double rawProgress) {
    raw_ = rawProgress;
    samples_.push_back({t, rawProgress});
    while (samples_.size() > 2 && samples_.front().t < t - kWindow) samples_.pop_front();
}

double GestureTracker::progress() const { return rubberBand(raw_, 0.0, 1.0, range_); }

double GestureTracker::velocity() const {
    const std::size_t n = samples_.size();
    if (n < 2 || samples_.back().t - samples_.front().t < kMinSpan) return 0.0;
    double mt = 0, mp = 0;
    for (auto& s : samples_) { mt += s.t; mp += s.p; }
    mt /= double(n);
    mp /= double(n);
    double num = 0, den = 0;
    for (auto& s : samples_) {
        num += (s.t - mt) * (s.p - mp);
        den += (s.t - mt) * (s.t - mt);
    }
    return den > 1e-12 ? std::clamp(num / den, -kMaxVelocity, kMaxVelocity) : 0.0;
}

GestureTracker::Release GestureTracker::release(double projection, std::optional<double> heading) const {
    const double v = velocity();
    const double projected = raw_ + v * projection;
    double target = projected >= 0.5 ? 1.0 : 0.0;
    if (heading && *heading < 0.5) target = projected - start_ >= 0.5 ? 1.0 : 0.0;  // the same effort as from rest
    else if (heading) target = projected - start_ > -kPullBack ? 1.0 : 0.0;
    return {progress(), target, v};
}

}  // namespace mc::anim
