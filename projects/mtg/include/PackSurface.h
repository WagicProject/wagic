#ifndef WAGIC_PACK_SURFACE_H
#define WAGIC_PACK_SURFACE_H
#include "InspectTilt.h"
#include <cmath>

// A shallow, pillow-shaped wrapper. The cards hold the face nearly flat
// and the two heat seals pinch it back to the centre plane.
struct PackSurface
{
    struct Point { float x, y, shade, spec; };
    float w, h, sx, cx, sy, cy, lens, amount;
    PackSurface(float width, float height, const InspectTilt& tilt, float weight) :
        w(width), h(height), lens(580), amount(weight)
    {
        const float yaw = tilt.x * .52f * amount, pitch = tilt.y * .34f * amount;
        sx = sinf(yaw); cx = cosf(yaw);
        sy = sinf(pitch); cy = cosf(pitch);
    }

    Point at(float u, float v) const
    {
        const float a = 2*u-1, b = 2*v-1;
        const float edge = a*a*a*a, seam = b*b*b*b;
        const float z = .06f * w * amount * (1-edge) * (1-seam);
        const float x = .5f*w*a, y = .5f*h*b;
        const float depth = z*cx - x*sx;
        const float scale = lens / (lens - depth*cy - y*sy);
        Point p;
        p.x = (x*cx + z*sx) * scale;
        p.y = (y*cy - depth*sy) * scale;
        // A long softbox reflected across the rounded shoulder of the pack.
        const float d = 2.8f*(a + .29f + 1.65f*sx + .23f*b + .42f*sy);
        const float q = 1 / (1 + d*d);
        p.shade = 1 - amount*(.055f + .19f*edge + .04f*seam + .105f*a*sx + .11f*b*sy);
        p.spec = amount*(.49f*q*q + .18f*edge*(1-seam) + .09f*seam*q);
        return p;
    }
};
#endif
