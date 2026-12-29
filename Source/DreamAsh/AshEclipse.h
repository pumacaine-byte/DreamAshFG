#pragma once
#include "AshImpactArt.h"

// The black sun, crown and membrane live on a translucent plane behind
// the combatants. Local origin is the shoulder socket, y points down.
// Arm, wrist, fingers and trailing membrane have distinct depth and phase.
namespace AshEclipse
{
    using namespace AshImpact;
    constexpr Color Obsidian{.009f,.003f,.022f,1}, Mulberry{.077f,.003f,.05f,1};
    constexpr Color Wine{.38f,.002f,.055f,1}, Vein{1,.018f,.056f,1}, Rose{1,.31f,.31f,1};
    struct Bone
    {
        float x,y,z;
        Bone operator+(Bone q) const {return {x+q.x,y+q.y,z+q.z};}
        Bone operator*(float s) const {return {x*s,y*s,z*s};}
    };
    inline Bone Hinge(Bone v,float yaw,float elevation)
    {
        const float h=v.x*std::cos(elevation)-v.y*std::sin(elevation);
        return {h*std::cos(yaw)+v.z*std::sin(yaw),v.x*std::sin(elevation)+v.y*std::cos(elevation),
            v.z*std::cos(yaw)-h*std::sin(yaw)};
    }
    template<class Sink> void Wings(float age,float remaining,float rush,float crouch,float cast,Sink& emit)
    {
        const float fade=Ease(remaining/17);
        const float bloom=1-Ease((age-8)/27),open=Out((age+3)/13)*fade;
        const float phase=age*Turn/49;
        const float beat=.5f+.5f*std::cos(phase);
        const float reach=(.69f+.34f*bloom+.09f*cast+.043f*beat)*(1-.18f*crouch);
        const float opacity=fade*Ease((age+1)/8)*(.86f+.13f*bloom);
        auto tri=[&](P a,P b,P c,Color ca,Color cb,Color cc)
        {emit(a,b,c,ca.Fade(opacity),cb.Fade(opacity),cc.Fade(opacity));};
        auto line=[&](P a,P b,float w,float u,Color ca,Color cb)
        {
            const P d=b-a;
            const P n=d.Perp()*(.5f/std::sqrt(.001f+d.x*d.x+d.y*d.y));
            tri(a-n*w,b-n*u,b+n*u,ca,cb,cb);
            tri(a-n*w,b+n*u,a+n*w,ca,cb,ca);
        };
        const P disc{0,-24-14*bloom};
        const float radius=(82+58*bloom+3*beat)*(.54f+.46f*open);
        for(int i=0;i<64;++i)
        {
            const float a=Turn*i/64+age*.005f;
            const P u=Axis(a),v=Axis(a+Turn/64);
            const P b=disc+u*radius,c=disc+v*radius;
            const P outside=disc+u*radius*1.27f,next=disc+v*radius*1.27f;
            // A nearly black umbra keeps her white hair legible on the brighter stages.
            tri(disc,b,c,Mulberry.Fade(.68f),Obsidian.Fade(.97f),Obsidian.Fade(.97f));
            const float hot=Sq(.5f+.5f*std::cos(a+age*.048f));
            const float nextHot=Sq(.5f+.5f*std::cos(a+Turn/64+age*.048f));
            const P lune=disc+u*(radius-3-8*hot);
            const P after=disc+v*(radius-3-8*nextHot);
            tri(lune,b,c,Wine.Fade(0),Rose.Fade(hot),Rose.Fade(nextHot));
            tri(lune,c,after,Wine.Fade(0),Rose.Fade(nextHot),Wine.Fade(0));
            const P falloff=disc+u*(radius*1.58f+21),nextFall=disc+v*(radius*1.58f+21);
            tri(b,c,nextFall,Obsidian.Fade(.54f),Obsidian.Fade(.54f),Obsidian.Fade(0));
            tri(b,nextFall,falloff,Obsidian.Fade(.54f),Obsidian.Fade(0),Obsidian.Fade(0));
            tri(b,c,next,Vein.Fade(.62f),Vein.Fade(.62f),Wine.Fade(0));
            tri(b,next,outside,Vein.Fade(.62f),Wine.Fade(0),Wine.Fade(0));
            line(b,c,4,4,Vein,Vein);
            line(b,c,1.3f,1.3f,Rose,Rose);
            if(i%4!=3)line(disc+u*(radius+9),disc+v*(radius+9),1,1,Rose,Vein);
            if(i%2==0)
            {
                const float spike=(i%8==0?35.f:12.f)+8*beat;
                tri(b-u.Perp()*3,b+u*spike,b+u.Perp()*3,Wine,Rose,Vein);
            }
        }
        for(int s:{-1,1})
        {
            // Raised arms unfold in front of the joints' previous depth.
            const float twist=(1-open)*1.2f+.21f+.18f*std::sin(phase)+rush*s*.17f;
            const float dip=.32f*(1-open)+.109f*std::sin(phase-.54f)+.085f*crouch;
            const Bone start{17,1,0};
            const Bone elbow=start+Hinge({36,-15,5},twist*.62f,dip);
            const Bone wrist=elbow+Hinge({53,-75,-4},twist,dip-.04f*cast);
            auto project=[&](Bone p)
            {
                const float perspective=740/(740-p.z);
                return P{p.x*s*perspective*reach-11*rush,p.y*perspective*reach};
            };
            auto segment=[&](P a,P b,float width)
            {
                line(a,b,width,width*.49f,Obsidian,Obsidian);
                line(a,b,width*.53f,width*.15f,Mulberry,Wine);
                const P d=b-a;
                const P edge=d.Perp()*(s*-.33f*width/std::sqrt(.001f+d.x*d.x+d.y*d.y));
                line(a+edge,b+edge*.51f,1.6f,.49f,Rose,Vein);
            };
            const P A=project(start),B=project(elbow),C=project(wrist);
            const Bone fingers[]={{160,18,-24},{133,98,-2},{88,148,14},{30,179,25},{-28,193,38}};
            P tips[6];
            for(int j=0;j<5;++j)
            {
                const float flick=std::sin(phase-.85f-.23f*j);
                tips[j]=project(wrist+Hinge(fingers[j],twist*.77f+.12f*flick+.053f*j,
                    dip*.63f+.091f*flick+.16f*(1-open)));
            }
            tips[5]=project({18,67,2});
            for(int j=0;j<5;++j)
            {
                const P a=tips[j],b=tips[j+1];
                const P root=j==4?B:C;
                const P mid=(a+b)*.5f;
                const P bow=(root-mid)*(.29f+.043f*std::sin(phase-1.07f-j*.29f));
                auto panel=[&](float u){return a*(1-u)+b*u+bow*(4*u*(1-u));};
                for(int n=0;n<10;++n)
                {
                    const float u=n*.1f,v=(n+1)*.1f;
                    const P l=panel(u),r=panel(v);
                    const P il=root*.47f+l*.53f,ir=root*.47f+r*.53f;
                    const float glint=.15f+.29f*beat+.21f*cast;
                    const Color hot=Mix(Wine,Vein,glint);
                    auto color=[&](float t){return Mix(Mulberry,hot,4*t*(1-t));};
                    tri(root,il,ir,Obsidian,color(u),color(v));
                    tri(il,l,r,color(u),Wine,Mulberry);
                    tri(il,r,ir,color(u),Wine,color(v));
                    line(l,r,3.4f,3.4f,Obsidian,Obsidian);
                    line(l,r,1.2f,1.2f,Vein,Rose);
                    if(n>1 && n<8)
                        line(root*.19f+l*.81f,root*.19f+r*.81f,.8f,.8f,Rose.Fade(.64f),Vein.Fade(.6f));
                }
                segment(root,a,9-1.f*j);
                const P end=a+(a-root)*.077f;
                line(a,end,4,0,Vein,Pearl);
                const P join=root*.21f+a*.79f;
                tri(join+P{-3,0},join+P{0,-7},join+P{3,0},Vein,Gold,Rose);
                tri(join+P{-3,0},join+P{0,8},join+P{3,0},Vein,Gold,Rose);
            }
            tri(A,B,tips[5],Obsidian,Wine,Obsidian);
            tri(B,C,tips[4],Obsidian,Mulberry,Wine);
            segment(A,B,13);segment(B,C,14);segment(C,tips[0],11);
            // Backward hook and short secondary talon on the wing's wrist.
            const P claw=C+P{23.f*s,-35}*reach;
            const P spur=C+P{-9.f*s,-21}*reach;
            tri(C+P{-6.f*s,5},C+P{14.f*s,2},claw,Obsidian,Wine,Gold);
            line(C+P{-6.f*s,5},claw,2,0,Vein,Pearl);
            line(C,spur,8,.1f,Wine,Gold);
            for(int j=0;j<3;++j)
            {
                const P anchor=C*.59f+tips[0]*.41f+(tips[0]-C)*(.13f*j);
                line(anchor,anchor+P{15.f*s,-14.f+2*j}*reach,6.f-j,.2f,Obsidian,Vein);
            }
            const P inset=C+P{0,5};
            for(int j=0;j<8;++j)
            {
                const P u=Axis(j*Turn/8),v=Axis((j+1)*Turn/8);
                tri(inset,inset+u*8,inset+v*8,Rose,Vein,Wine);
                line(inset+u*8,inset+v*8,1,1,Amber,Gold);
            }
        }
    }
}

