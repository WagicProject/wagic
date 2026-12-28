#ifndef WAGIC_INSPECT_TILT_H
#define WAGIC_INSPECT_TILT_H

// A PSP stick often rests a few counts off centre. Ignore that noise,
// then ease towards the requested pose without consuming navigation keys.
struct InspectTilt
{
    float x, y;
    InspectTilt() : x(0), y(0) {}
    static float axis(int sample)
    {
        if (sample < 108) return (sample - 108) / 108.f;
        if (sample > 147) return (sample - 147) / 108.f;
        return 0;
    }
    void update(float dt, int horizontal, int vertical)
    {
        if (dt <= 0) return;
        const float step = dt / (dt + .065f);
        x += (axis(horizontal) - x) * step;
        y += (axis(vertical) - y) * step;
    }
};
#endif
