#pragma once
#include "AshTailoring.h"

namespace Atelier
{
constexpr float Circle=6.28318530718f;
struct Force
{
    int role=0,face=1,frame=0;
    float advance=0,lift=0;
    bool land=false,cast=false,struck=false,eclipse=false;
};
struct Link
{
    Waltz::Spring bend,sweep;
    Waltz::Joint joint;
};
// Resolve what happens between two held drawings with articulated sockets.
// Measurements are local to the original 960 px canvas. Never integrate
// screen-space offsets back into the next drawing.
struct Gesture
{
    Waltz::Joint turn;
    Point pivot,hand;

    // A limited Hermite tangent at each inside key, at rest at the ends.
    static float Path(const float* knots,const float* value,float t)
    {
        if(t<=knots[0])return value[0];
        if(t>=knots[3])return value[3];
        const int i=t<knots[1]?0:t<knots[2]?1:2;
        const float span=knots[i+1]-knots[i];
        const float u=(t-knots[i])/span;
        auto tangent=[&](int k)
        {
            if(k==0 || k==3)return 0.f;
            const float a=(value[k]-value[k-1])/(knots[k]-knots[k-1]);
            const float b=(value[k+1]-value[k])/(knots[k+1]-knots[k]);
            return a*b<=0?0.f:2*a*b/(a+b);
        };
        return value[i]+(value[i+1]-value[i])*Fade(u)
            +span*u*(1-u)*((1-u)*tangent(i)-u*tangent(i+1));
    }

    void Set(const Binding& b,int tick)
    {
        if(b.monk)
        {
            constexpr float clock[]={2,8.5f,14.5f,22};
            constexpr float angle[]={-.15f,.083f,.228f,.558f};
            constexpr float hookX[]={20,20,18,22},hookY[]={402,408,417,430};
            const int k=b.cel>3?7-b.cel:b.cel;
            const int time=tick%48;
            const float d=Path(clock,angle,time>23?47.f-time:float(time))-angle[k];
            turn.Set(.14f*d,.18f*d,.71f*d);
            pivot={hookX[k],hookY[k],0};
        }
        if(b.piston)
        {
            // Snap into the stop at release. The cylinder unloads a beat
            // later, then the fist folds back toward the guard.
            const float t=float(tick);
            if(b.cel==4)
            {
                pivot={90,268,0};
                const float u=t<10?Fade((t-1)/4.f):1-Fade((t-19)/5.f);
                turn.Set(0,.043f*u,.277f*u);
            }
            else
            {
                constexpr float beat[]={6,10,12,16};
                constexpr float angle[]={-.291f,.018f,-.116f,-.031f};
                const float fire=Path(beat,angle,t)-.26f*Fade((t-16)/3);
                turn.Set(0,.25f*fire,fire);
                pivot={111,268,0};
            }
        }
        if(b.temple)
        {
            constexpr float up[]={24,34,42,52};
            constexpr float down[]={0,10,19,30};
            constexpr float chin[]={0,-.067f,-.107f,-.207f};
            constexpr float fingers[]={0,-24,-54,-64};
            constexpr float palm[]={0,-13,3,10};
            const int phase=tick%108;
            auto delta=[&](const float* value)
            {
                const float p=phase<60?Path(up,value,float(phase)):Path(down,value,90.f-phase);
                return p-value[b.cel];
            };
            const float d=delta(chin);
            turn.Set(.08f*d,-.11f*d,.91f*d);
            pivot={-11,339,0};
            hand={.53f*delta(palm),.69f*delta(fingers),delta(fingers)*-.23f};
        }
    }
    Point Offset(const Weight& w,float x,float y)const
    {
        const Point local=Point{x,y,0}-pivot;
        const Point position=turn.Rotate(local)-local;
        return position*w.turn+hand*w.hand;
    }
};
struct Motion
{
    int tick=0,facing=1;
    float vx=0,vy=0,breath=0,side=0;
    Link links[5][3];
    void Next(const Force& u)
    {
        const bool ash=u.role==0;
        if(facing!=u.face)
        {
            facing=u.face;
            vx=-vx;
            for(auto& row:links)for(auto& bone:row)
            {
                bone.bend.v*=-.4f;bone.sweep.v*=-.42f;
            }
        }
        const float wind=Limit(u.advance/850.f,1.25f),up=Limit(u.lift/1020.f,1.4f);
        const float ax=Limit((u.advance-vx)/800.f,1),az=Limit((u.lift-vy)/900.f,1);
        vx=u.advance;vy=u.lift;
        const float shove=1.26f*ax+(u.cast?.63f:0)-(u.struck?.97f:0);
        const float bounce=1.08f*az-(u.land?.85f:0);
        const float time=Circle*tick/360;
        const float cycle=time*(u.role==4?2:3);
        breath=std::sin(cycle-.32f)+.16f*std::sin(2*cycle);
        side=std::sin(cycle-.94f);
        for(int n=0;n<5;++n)
        {
            const bool pendant=n==Pendant;
            const float phase=time*3-n*.71f;
            const float air=.64f*std::sin(phase)+.38f*std::sin(5*time+.76f*n)+.19f*std::cos(time*9-1.5f*n);
            const float breeze=ash?.067f:u.role==4?.068f:n==Sash?.092f:.049f;
            const float rate=pendant?13.f:n==Sash?20.f:n==Hair?17.8f:14.7f;
            const float flip=n==Split?-.68f:1.f;
            const float billow=ash && u.eclipse?.064f+.04f*std::cos(2*phase):0;
            const float swing=pendant?.036f*air+.124f*wind:
                flip*(breeze*air+.11f*wind-.086f*up+billow);
            const float curl=.062f*std::cos(phase+.84f)+.13f*wind+.015f*breath;
            const float load=flip*(shove-.76f*bounce);
            links[n][0].bend.v+=load*(pendant?.85f:1.45f);
            links[n][1].bend.v+=load*.53f;
            links[n][0].sweep.v+=bounce*1.1f;
            for(int step=0;step<4;step++)
                for(int i=0;i<3;i++)
                {
                    Link& q=links[n][i];
                    const float target=i?links[n][i-1].bend.q:swing;
                    const float depth=i?links[n][i-1].sweep.q:curl;
                    const float w=rate*(1-.135f*i);
                    q.bend.Follow(w,pendant?.51f:.645f,target);
                    q.sweep.Follow(w*1.07f,.68f,depth);
                }
            for(int i=0;i<3;i++)
            {
                auto& q=links[n][i];
                const float gain=pendant?(i==0?1.f:0.f):i==0?.63f:i==1?.67f:.84f;
                const float turn=gain*Soft(q.bend.q,pendant?.156f:.169f);
                const float swingOut=gain*Soft(q.sweep.q,.21f);
                q.joint.Set(.66f*swingOut,-swingOut,turn);
            }
        }
        tick=(tick+1)%360;
    }

    Point Carriage(const Binding& b,const Force& u) const
    {
        if(b.piston)return {b.cel==5?-21.f:-1.f,0,0};
        if(!b.breath)return {};
        if(b.monk)
        {
            // Resolve the drop across the original holds instead of letting
            // the upper body fall all fifteen pixels on one change of drawing.
            constexpr float headY[]={0,4,19,35,35,19,4,0},headX[]={0,2,4,12,12,4,2,0};
            const float t=float(u.frame%48);
            const float low=Fade((t<24?t-2.5f:44.5f-t)/18);
            return {low*12-headX[b.cel],low*35-headY[b.cel]-.88f*breath,1.26f*breath};
        }
        if(u.role==4)return {1.95f*side,-3.35f*breath,2.15f*breath};
        return {1.45f*side,-2.43f*breath,1.68f*breath};
    }
    Point Skin(const Binding& b,const Weight& w,float x,float y,const Point& body) const
    {
        Point out=body*w.chest;
        if(w.chain<0)return out;
        const Rail& r=b.tracks[w.chain];
        const float depth=Limit(w.along,1.f);
        const float ridge=(r.kind==Pendant?4:19)*std::sin(depth*3.14159f)*(1-w.cross*w.cross/(r.width*r.width));
        const Point rest{x-r.x,y-r.y,ridge};
        const Point shaft{r.tx-r.x,r.ty-r.y,0};
        Point q=rest;
        const auto& bones=links[int(r.kind)];
        for(int i=2;i>=0;--i)
        {
            const float s=i*.33f;
            const float influence=i?Fade((w.along-s+.06f)*4.3f):1.f;
            if(influence<=0)continue;
            const Point local=q-shaft*s;
            q=q+(bones[i].joint.Rotate(local)-local)*influence;
        }
        const float k=945.f/(945.f-q.z)-945.f/(945.f-rest.z);
        const Point offset=q-rest+Point{q.x*k,q.y*k,0};
        return out+offset*(w.amount*r.gain*b.strength);
    }
};

struct Surface
{
    Weight weights[Count];
    Waltz::Envelope bounds[Count];
    float dx=1,dy=1;
    int width=0,height=0;
    Binding binding;
    void Bind(const Binding& b,int w,int h)
    {
        binding=b;width=w;height=h;dx=float(w)/Columns;dy=float(h)/Rows;
        for(int j=0;j<=Rows;j++)for(int i=0;i<=Columns;i++)
            weights[i+j*(Columns+1)]=Fit(b,i*dx-w*.5f,j*dy);
    }
    template<class Writer> void Project(const Motion& m,const Force& f,Writer write)
    {
        const auto body=m.Carriage(binding,f);
        Gesture gesture;
        gesture.Set(binding,f.frame);
        constexpr int pitch=Columns+1;
        // Preserve the sign of both screen axes. The bounds taper motion
        // against protected fingers, faces and ground contacts.
        // The raised fist moves away from the visor across transparent
        // pixels. Give that seam room so the knuckles stay rigid.
        const float sx=dx*.32f,sy=dy*.32f;
        for(int j=0;j<=Rows;j++)
        {
            auto* line=bounds+j*pitch;
            const bool bearing=binding.piston && binding.cel==4 && j*dy<=230;
            auto margin=[&](int col)
            {
                const float x=col*dx-width*.5f;
                return bearing && x>=50 && x<60?dx*4.f:sx;
            };
            for(int i=0;i<=Columns;i++)
            {
                const int index=i+j*pitch;
                const float x=i*dx-width*.5f,y=j*dy;
                const Weight& w=weights[index];
                auto q=m.Skin(binding,w,x,y,body);
                if(w.turn>0 || w.hand>0)q=q+gesture.Offset(w,x,y);
                line[i]={q.x,q.y,q.x,q.y,q.z};
                if(i)line[i].Extend(line[i-1],margin(i-1));
            }
            for(int i=Columns-1;i>=0;--i)line[i].Extend(line[i+1],margin(i));
        }
        for(int i=pitch;i<Count;i++)bounds[i].Extend(bounds[i-pitch],sy);
        for(int i=Count-pitch-1;i>=0;i--)bounds[i].Extend(bounds[i+pitch],sy);
        for(int j=0;j<=Rows;j++)for(int i=0;i<=Columns;i++)
        {
            const int index=i+j*pitch;
            const float x=i*dx,y=j*dy;
            write(index,x,y,bounds[index].At(x,y));
        }
    }
};
}

