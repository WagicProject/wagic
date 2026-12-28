#ifndef WAGIC_INSPECT_TILT_H
#define WAGIC_INSPECT_TILT_H

// A PSP stick often rests a few counts off centre: that is no movement
struct InspectTilt
{
    static float axis(int sample)
    {
        if (sample < 108) return (sample - 108) / 108.f;
        if (sample > 147) return (sample - 147) / 108.f;
        return 0;
    }
};
#endif
