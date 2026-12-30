#ifndef WAGIC_FOIL_FINISH_H
#define WAGIC_FOIL_FINISH_H
#include "CardPose.h"
#include "WResourceManager.h"

namespace FoilFinish
{
inline void face(const CardPose& pose, JTexture* texture, float x, float y,
                      float w, float h, PIXEL_TYPE color)
{
    // The outer
    // 3.6% at each end follows a quarter circle of radius 5.1% of width.
    static const float rows[] = {0,.00274f,.01054f,.02222f,.036f,.19f,.345f,
                                 .5f,.655f,.81f,.964f,.97778f,.98946f,.99726f,1};
    static const float inset[] = {.051f,.03148f,.01494f,.00388f,0};
    for (int j=0; j<14; )
    {
        const int next = j==4 ? 10 : j+1;
        const float v=rows[j], b=rows[next];
        const float top=inset[std::min(4,std::min(j,14-j))];
        const float bottom=inset[std::min(4,std::min(next,14-next))];
        // Sample the middle width of each narrow curved strip.
        const float crop=(top+bottom)*.5f;
        JQuad patch(texture,x+w*crop,y+h*v,w*(1-2*crop),h*(b-v));
        VertexColor corners[4];
        for (int k=0;k<4;++k)
        {
            const float d=k<2 ? top : bottom;
            CardPose::Point p=pose.at(k==1 || k==2 ? 1-d : d,k<2 ? v : b);
            corners[3-k].x=p.x;
            corners[3-k].y=p.y;
            corners[3-k].z=0;
            corners[3-k].color=color;
        }
        JRenderer::GetInstance()->RenderQuad(&patch,corners);
        j=next;
    }
}

// A soft band of light on the varnish. It crosses the card as the card turns, against the movement of the rainbow,
// and fades before it reaches the edge.
inline void gleam(const CardPose& pose,JTexture* atlas,float along,int alpha)
{
    const float far=fabsf(along);
    if (far>=1) return;
    const float strength=far<.4f ? 1.f : (1-far)/.6f;
    JRenderer * r=JRenderer::GetInstance();
    r->SetTexBlend(BLEND_SRC_ALPHA,BLEND_ONE);
    face(pose,atlas,32-31*along,147-18*along,64,90,SCREEN_COLOR((int)(alpha*strength),255,255,255));
    r->SetTexBlend(BLEND_SRC_ALPHA,BLEND_ONE_MINUS_SRC_ALPHA);
}

}
#endif
