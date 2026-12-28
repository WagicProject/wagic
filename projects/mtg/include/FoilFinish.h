#ifndef WAGIC_FOIL_FINISH_H
#define WAGIC_FOIL_FINISH_H
#include "CardPose.h"
#include "WResourceManager.h"

namespace FoilFinish
{
inline void face(const CardPose& pose, JTexture* texture, float x, float y,
                      float w, float h, PIXEL_TYPE color, bool shadow, bool flat)
{
    // Use identical geometry for the stock, print and light. The outer
    // 3.6% at each end follows a quarter circle of radius 5.1% of width.
    static const float rows[] = {0,.00274f,.01054f,.02222f,.036f,.19f,.345f,
                                 .5f,.655f,.81f,.964f,.97778f,.98946f,.99726f,1};
    static const float inset[] = {.051f,.03148f,.01494f,.00388f,0};
    for (int j=0; j<14; )
    {
        const int next = (flat || shadow) && j==4 ? 10 : j+1;
        const float v=rows[j], b=rows[next];
        const float top=inset[std::min(4,std::min(j,14-j))];
        const float bottom=inset[std::min(4,std::min(next,14-next))];
        const int cols = flat || shadow ? 1 : 4;
        for (int i=0; i<cols; ++i)
        {
            const float u=float(i)/cols, a=float(i+1)/cols;
            // Sample the middle width of each narrow curved strip.
            const float crop=(top+bottom)*.5f;
            JQuad patch(texture,x+w*(crop+u*(1-2*crop)),y+h*v,w*(a-u)*(1-2*crop),h*(b-v));
            VertexColor corners[4];
            for (int k=0;k<4;++k)
            {
                const float d=k<2 ? top : bottom;
                const float s=k==1 || k==2 ? a : u;
                CardPose::Point p=pose.at(d+s*(1-2*d),k<2 ? v : b);
                corners[3-k].x=p.x+(shadow ? 3 : 0);
                corners[3-k].y=p.y+(shadow ? 4 : 0);
                corners[3-k].z=0;
                corners[3-k].color=color;
            }
            JRenderer::GetInstance()->RenderQuad(&patch,corners);
        }
        j=next;
    }
}

// A soft band of light on the varnish. It crosses the card as the card turns, against the movement of the rainbow,
// and fades before it reaches the edge.
inline void gleam(const CardPose& pose,JTexture* atlas,float along,bool flat,int alpha)
{
    const float far=fabsf(along);
    if (far>=1) return;
    const float strength=far<.4f ? 1.f : (1-far)/.6f;
    JRenderer * r=JRenderer::GetInstance();
    r->SetTexBlend(BLEND_SRC_ALPHA,BLEND_ONE);
    face(pose,atlas,32-31*along,147-18*along,64,90,SCREEN_COLOR((int)(alpha*strength),255,255,255),false,flat);
    r->SetTexBlend(BLEND_SRC_ALPHA,BLEND_ONE_MINUS_SRC_ALPHA);
}

// A plain card up close: light from the upper left. The side that turns away gets a little darker, and a soft
// reflection glides over the print. Held straight it is only a hint.
inline void sheen(const CardPose& pose,const InspectTilt& t,bool flat)
{
    JQuadPtr glare=WResourceManager::Instance()->RetrieveTempQuad("card_glare.png");
    if (!glare) return;
    const float turn=std::min(1.f,sqrtf(t.x*t.x+t.y*t.y));
    JRenderer * r=JRenderer::GetInstance();
    r->SetTexBlend(BLEND_SRC_ALPHA,BLEND_ONE);
    face(pose,glare->mTex,32-31*t.x,19-18*t.y,64,90,SCREEN_COLOR(24+(int)(80*turn),255,255,255),false,flat);
    r->SetTexBlend(BLEND_SRC_ALPHA,BLEND_ONE_MINUS_SRC_ALPHA);
}

inline void inspect(JQuad* card,float x,float y,float width,float height,
                    const InspectTilt& t,bool foil,bool glare=false)
{
    const CardPose pose(x,y,width,height,t);
    const bool flat=fabsf(t.x)+fabsf(t.y)<.004f;
    float u,v,w,h;
    card->GetTextureRect(&u,&v,&w,&h);
    u+=w*.009f; v+=h*.0065f;
    w*=.982f; h*=.987f;
    face(pose,card->mTex,u,v,w,h,SCREEN_COLOR(150,0,0,0),true,flat);
    glare=glare && !foil;
    const int lit=glare ? 255-(int)(52*std::max(0.f,std::min(1.f,.7f*t.x+.7f*t.y))) : 255;
    face(pose,card->mTex,u,v,w,h,SCREEN_COLOR(255,lit,lit,lit),false,flat);
    if (glare) sheen(pose,t,flat);
    if (!foil) return;
    JQuadPtr film=WResourceManager::Instance()->RetrieveTempQuad("foil_prism.png");
    if (!film) return;
    // The smooth Prism map needs only a small texture.
    face(pose,film->mTex,32-31*t.x,19-18*t.y,64,90,SCREEN_COLOR(255,255,255,255),false,flat);
    gleam(pose,film->mTex,-.35f+1.2f*t.x+.5f*t.y,flat,255);
}
}
#endif
