#pragma once
#include <stddef.h>
#include "RackTypes.h"
#include <cmath>
namespace anks::performance {
// Stereo balance: centre leaves both original channels unchanged. No allocation.
class StereoGain {
public:
    void prepare(double rate, double db = 0, double pan = 0) {
        step = 1 - std::exp(-1 / (rate * .005));
        cachedDb = cachedPan = 1e30;
        target(db, pan);
        left = goalLeft;
        right = goalRight;
    }
    void target(double db, double pan, bool audible = true) {
        db = audible ? db : -1000;
        pan = std::clamp(pan, -1., 1.);
        if (db == cachedDb && pan == cachedPan)
            return;
        cachedDb = db;
        cachedPan = pan;
        const double gain = db <= -60 ? 0 : std::pow(10., db / 20);
        goalLeft = gain * (pan > 0 ? 1 - pan : 1);
        goalRight = gain * (pan < 0 ? 1 + pan : 1);
    }
    Stereo next(Stereo x) {
        left += step * (goalLeft - left);
        right += step * (goalRight - right);
        return {x.left * left, x.right * right};
    }
private:
    double step = .004, left = 1, right = 1, goalLeft = 1, goalRight = 1;
    double cachedDb = 1e30, cachedPan = 1e30;
};
}
