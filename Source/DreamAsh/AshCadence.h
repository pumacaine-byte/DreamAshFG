#pragma once
#include <cmath>

// Presentation values only. Positive X is always toward the opponent.
namespace AshCadence
{
    inline float Unit(float t) { return t<=0 ? 0 : t>=1 ? 1 : t; }
    inline float Ease(float t) { t=Unit(t);return t*t*(3-2*t); }
    struct Stride
    {
        float travel;        // World units for two full steps.
        float shoulder[4];   // Horizontal registration per drawing, measured at 110%.
        float sway;
    };
    inline constexpr Stride Steps[]={
        {204, { 8,-7, 9,-8},2.4f},  // Ashveil
        {154, { 6,-5, 4,-5},1.8f},  // Reiju
        {108, { 7,-9,-4,-2},1.1f},  // Mule
        {125.f*1.20f/.70f, {0,0,0,0},0}, // Ludora covers more ground per step at 70% cadence.
        {156, {-3,-6,-6,-9},1.6f},  // David
        {184, {0,0,0,0},0}, // Yuriho
        {232, {0,0,0,0},0} // Viardic
    };
    struct Walk
    {
        int last=-1,face=1,rest=20,index=0,changed=-1;
        double previous=0;
        float phase=0,offset=0,advance=0;
        void Advance(int id,int tick,double position,int side,int dir,bool neutral)
        {
            if(tick==last)return;
            const Stride& gait=Steps[id];
            const bool start=last<0 || tick<last || side!=face || rest>=9;
            const double distance=(position-previous)*side;
            last=tick;face=side;previous=position;advance=0;
            if(!dir)
            {
                if(!neutral || start){rest=20;offset=0;}
                else{ ++rest;offset*=.60f; }
                return;
            }
            if(start)phase=id==6?1.f:id==5?(dir>0?1.f:3.f):(dir>0?-.38f:2.38f);
            else
            {
                // The first stride after changing direction retraces the same
                // step. Collision pushes and wall clamps cannot wind it forward.
                const float step=Unit(float(distance*dir)*16/gait.travel)*.25f;
                advance=step*dir;phase+=advance;
            }
            if(phase<0)phase+=4;
            if(phase>=4)phase-=4;
            rest=0;
            const int next=int(phase+.5f)%4;
            if(start || (index!=next && tick-changed>=3))
            {
                index=next;
                changed=tick;
            }
            offset=gait.shoulder[index]+gait.sway*std::sin(phase*3.14159265f-.6f);
        }
    };

    struct Posture
    {
        int last=-1,depth=0,rise=-1;
        void Advance(int tick,bool low,bool free)
        {
            if(last==tick)return;
            last=tick;
            if(low){ if(depth<8)++depth;rise=-1;return; }
            if(!free)rise=-1;
            else if(depth>=3)rise=0;
            else if(rise>=0 && ++rise>=10)rise=-1;
            depth=0;
        }
    };

    // Exact critically damped response to the crown socket. The drawing can
    // change in one tick, while the crown and the heavier wings trail it.
    struct Follow
    {
        float position=0,velocity=0;
        void To(float target,float rate)
        {
            const float x=position-target,h=velocity+rate*x;
            const float decay=std::exp(-rate);
            position=target+(x+h)*decay;
            velocity=(velocity-rate*h)*decay;
        }
    };
    struct Regalia
    {
        int last=-1;
        Follow height{241,0},lateral{},fold{};
        float head=226;
        void Pose(int age,float top,float x)
        {
            if(last==age)return;
            head=top;
            const float target=top+16;
            const float compress=Ease((225-top)/99);
            if(last<0 || age<last)
            {
                height={target,0};lateral={x,0};fold={compress,0};
            }
            else
            {
                height.To(target,target>height.position?1.56f:.71f);
                lateral.To(x,.68f);
                fold.To(compress,.72f);
            }
            last=age;
        }
    };

    // Cubic Hermite with bounded tangent slopes. Each knot retains its
    // authored position and timing, including the exact contact and release.
    inline double Slope(double a,double b,double left,double right)
    {
        if(a*b<=0)return 0;
        return 3*(left+right)/((2*right+left)/a+(right+2*left)/b);
    }
    template<class K> double Arc(const K* track,int end,int i,double u,double K::* axis)
    {
        const auto& a=track[i];
        const auto& b=track[i+1];
        const double span=b.T-a.T;
        const double rate=(b.*axis-a.*axis)/span;
        double arrive=rate,leave=rate;
        if(i>0)
        {
            const auto& prev=track[i-1];
            const double t=a.T-prev.T;
            arrive=Slope((a.*axis-prev.*axis)/t,rate,t,span);
        }
        if(i+1<end)
        {
            const auto& next=track[i+2];
            const double t=next.T-b.T;
            leave=Slope(rate,(next.*axis-b.*axis)/t,span,t);
        }
        return a.*axis+(b.*axis-a.*axis)*u*u*(3-2*u)+span*u*(1-u)*((1-u)*arrive-u*leave);
    }
}

