#ifndef WAGIC_CARD_POSE_H
#define WAGIC_CARD_POSE_H
#include "InspectTilt.h"
#include <cmath>

// Rotate a rigid sheet about its centre. Use the same camera for print
// and reflected light. Fit the projected height to the PSP viewport.
struct CardPose
{
    struct Point { float x, y; };
    float w,h,sx,cx,sy,cy,sr,cr,scale,ox,oy;
    CardPose(float x,float y,float width,float height,const InspectTilt& t)
        : w(width), h(height), sx(sinf(.69f*t.x)), cx(cosf(.69f*t.x)),
          sy(sinf(.53f*t.y)), cy(cosf(.53f*t.y)), sr(sinf(.085f*t.x)),
          cr(cosf(.085f*t.x)), scale(1), ox(0), oy(0)
    {
        float low=0,high=0;
        for (int i=0;i<4;++i)
        {
            const float py=at(i%2,i/2).y;
            if (py<low) low=py;
            if (py>high) high=py;
        }
        if (high-low>h) scale=h/(high-low);
        ox=x+13*t.x;
        oy=y-scale*(high+low)*.5f;
    }
    Point at(float u,float v) const
    {
        const float x=(u-.5f)*w,y=(v-.5f)*h;
        const float a=cx*x+sx*sy*y,b=cy*y,z=cx*sy*y-sx*x;
        const float k=scale*435/(435-z);
        Point p={ox+k*(cr*a-sr*b),oy+k*(sr*a+cr*b)};
        return p;
    }
};
#endif
