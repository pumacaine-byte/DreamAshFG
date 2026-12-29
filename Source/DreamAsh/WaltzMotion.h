#pragma once
#include "WaltzKeys.h"
#include <cmath>

// Drawing coordinates are x right, y down, z towards the viewer. All time
// belongs to a fighter. There is no world clock, random noise or render delta.
namespace Waltz
{
constexpr float Tau = 6.28318530718f;
inline float Limit(float a,float r) { return a<-r ? -r : a>r ? r : a; }
inline float Soft(float a,float r) { return r*std::tanh(a/r); }
inline float Fade(float a) { return a<=0 ? 0 : a>=1 ? 1 : a*a*(3-2*a); }

struct Point
{
    float x=0,y=0,z=0;
    Point operator+(Point p) const {return {x+p.x,y+p.y,z+p.z};}
    Point operator-(Point p) const {return {x-p.x,y-p.y,z-p.z};}
    Point operator*(float t) const {return {x*t,y*t,z*t};}
};

// Joint rotation in depth, then around the line of sight. Cache the rotated
// axes once per 60 Hz update. Cel vertices never accumulate displacements.
struct Joint
{
    Point i{1,0,0}, j{0,1,0}, k{0,0,1};
    void Set(float pitch,float yaw,float roll)
    {
        const float a=std::cos(pitch),b=std::sin(pitch),c=std::cos(yaw),d=std::sin(yaw);
        const float e=std::cos(roll),f=std::sin(roll);
        i={c*e,c*f,-d};
        j={b*d*e-a*f,b*d*f+a*e,b*c};
        k={a*d*e+b*f,a*d*f-b*e,a*c};
    }
    Point Rotate(Point p) const {return i*p.x+j*p.y+k*p.z;}
};

struct Spring
{
    float q=0,v=0;
    void Step(float w,float damping,float force)
    {
        constexpr float dt=1.f/240;
        v+=(force-w*w*q-(2*damping*w)*v)*dt;
        q+=dt*v;
    }
    void Follow(float w,float damping,float target) { Step(w,damping,w*w*target); }
};
struct Volume
{
    Spring lateral,lift,depth;
    Joint tilt;
    Point offset;
};
struct Fabric
{
    Spring root,end;
    Joint base,tip;
    void Step(float rate,float damping,float target)
    {
        root.Follow(rate,damping,target);
        end.Follow(rate*.77f,damping+.05f,root.q+.17f*target);
    }
    void Prepare(float amount,float side,float arc)
    {
        const float a=Soft(root.q,amount),b=Soft(end.q-.44f*root.q,amount*1.23f);
        base.Set(arc*a,-side*a*.74f,a);
        tip.Set(arc*b*1.35f,-side*b,b);
    }
};
struct Input
{
    int pose=-1,frame=0,gait=0,face=1;
    float speed=0,rise=0;
    float gaitPhase=-1,gaitAdvance=0;
    // An impulse is in sprite space. Use the same sign for an upward
    // takeoff and the brake on a downward fall.
    float impulseX=0,impulseY=0;
    bool asleep=false,conduct=false,air=false;
};
struct Motion
{
    Volume body[2];
    Fabric cloth[4];
    Spring chain;
    Joint pendant;
    Point carriage;
    int clockTick=0,face=1;
    float oldSpeed=0,oldRise=0,energy=1;

    void Advance(const Input& u)
    {
        const bool walking=u.gait && u.pose>=0;
        const float dir=float(u.gait);
        // Use the same foot phase as the exposed pose, even through reversals.
        // The offline reference walk can also supply its original 20-tick clock.
        const float t=walking?float(u.gait>0?u.frame%20:19-u.frame%20):0;
        const float beat=walking && u.gaitPhase>=0 ? u.gaitPhase*Tau*.25f : (t-2.f)*Tau/20;
        carriage={};
        if(walking)
        {
            const Key& key=Keys[u.pose];
            carriage.x=505.f+6.1f*std::cos(beat)-1.6f*std::sin(beat)-key.CX;
            carriage.y=282.5f+2.35f*std::sin(beat)+.6f*std::cos(beat)
                +3.45f*std::cos(2*beat+.36f)-key.CY;
        }
        if(face!=u.face)
        {
            for(Volume& part:body){part.lateral.q*=-1;part.lateral.v*=-1;}
            for(Fabric& strip:cloth)
            {
                strip.root.q*=-1;strip.root.v*=-1;
                strip.end.q*=-1;strip.end.v*=-1;
            }
            chain.q*=-1;chain.v*=-1;
            oldSpeed*=-1;
            face=u.face;
        }
        const float wind=Limit(u.speed/800,1.3f);
        const float lift=Limit(u.rise/950,1.25f);
        const float kickX=Limit((oldSpeed-u.speed)*.148f+u.impulseX,182);
        const float kickY=Limit((u.rise-oldRise)*.149f+u.impulseY,213);
        oldSpeed=u.speed;oldRise=u.rise;
        for(auto& part:body)
        {
            part.lateral.v+=kickX;
            part.lift.v+=kickY;
            part.depth.v+=kickY*.18f-kickX*.3f;
        }
        chain.v-=kickX*.029f;
        cloth[0].root.v+=kickY*-.017f-kickX*.005f;
        cloth[1].root.v-=kickX*.012f+kickY*.006f;
        cloth[2].root.v-=kickX*.013f-kickY*.005f;
        cloth[3].root.v-=kickX*.007f+kickY*.004f;
        energy+=((u.asleep?0.f:1.f)-energy)*(u.asleep?.18f:.37f);

        for(int step=0;step<4;++step)
        {
            const float sub=(step-3)*.25f;
            const float travel=u.gaitPhase>=0?u.gaitAdvance*.25f:dir/20;
            const float a=beat+sub*travel*Tau;
            const float sway=walking?std::cos(a):0;
            const float along=walking?std::sin(a):0;
            const float drop=walking?std::cos(2*a+.36f):0;
            const float time=(float(clockTick)+sub)*Tau/180;
            const float breath=std::sin(time);
            const float reach=u.conduct?std::sin(2*time+.55f):0;
            // Inertial loads relative to the rib support, with the two sides
            // coupled by the centre seam. Keep the response underdamped.
            const float sideForce=1760*sway-434*along+275*reach-254*wind;
            const float downForce=4560*drop+705*along+337*breath+228*reach;
            const float dx=body[1].lateral.q-body[0].lateral.q;
            const float dy=body[1].lift.q-body[0].lift.q;
            for(int i=0;i<2;++i)
            {
                const float side=i?1.f:-1.f;
                Volume& m=body[i];
                m.lateral.Step(14.4f+.31f*side,.57f,sideForce-side*58*dx);
                m.lift.Step(14.6f+.46f*side,.41f,downForce-side*(203*sway+41*dy));
                m.depth.Step(16.3f+.26f*side,.53f,427*along+192*breath+side*194*sway);
            }
            const float breeze=std::sin(3*time-.8f);
            const float stream=u.air?std::sin(5*time)*.024f:0;
            cloth[0].Step(17.2f,.55f,.086f*wind-.105f*lift+.114f*drop+.136f*along+.049f*breeze+.046f*reach+stream);
            cloth[1].Step(14.1f,.56f,.108f*wind-.04f*lift+.146f*along+.061f*sway+.039f*breath-.081f*reach+stream);
            cloth[2].Step(15.6f,.53f,.087f*wind+.05f*lift-.12f*along+.066f*sway-.035f*breath+.095f*reach-stream);
            cloth[3].Step(10.1f,.57f,.081f*wind-.061f*lift+.126f*sway-.076f*along+.024f*breath+.015f*breeze+stream);
            chain.Follow(20.2f,.48f,.232f*along+.056f*drop+.084f*wind+.063f*reach+.034f*breath);
        }
        clockTick=(clockTick+1)%180;
        for(auto& m:body)
        {
            const float x=energy*Soft(m.lateral.q,6.8f);
            const float y=energy*Soft(m.lift.q,8.7f);
            const float z=energy*Soft(m.depth.q,4.5f);
            m.offset={x*.81f,y*.82f,z};
            m.tilt.Set(-y*.012f,x*.0125f,-x*.005f);
        }
        cloth[0].Prepare(.116f,-1,.61f);
        cloth[1].Prepare(.094f,-1,.94f);
        cloth[2].Prepare(.09f,1,-.89f);
        cloth[3].Prepare(.068f,-1,1.15f);
        pendant.Set(0,.08f*chain.q,Soft(chain.q,.287f));
    }

    Point Skin(const Key& key,const unsigned char* w,float x,float y) const
    {
        constexpr float unit=1.f/255;
        Point result{x,y,0};
        if(w[7]) result=result+carriage*(w[7]*unit);
        if(w[0])
        {
            const float dx=x-key.CX,dy=y-key.CY;
            const float u=dx*key.Cos-dy*key.Sin,v=dx*key.Sin+dy*key.Cos;
            const float z=key.RY*.56f*w[2]*unit;
            Point d{};
            for(int i=0;i<2;++i)
            {
                const float side=i?1.f:-1.f;
                const Point local{u-side*.425f*key.RX,v+key.RY*.48f,z};
                const Volume& mass=body[i];
                const Point rot=mass.tilt.Rotate(local)-local;
                const Point delta{rot.x*key.Cos+rot.y*key.Sin,rot.y*key.Cos-rot.x*key.Sin,rot.z};
                d=d+(mass.offset+delta)*(i?w[1]*unit:1-w[1]*unit);
            }
            d.z+=z;
            result=result+d*(w[0]*unit);
        }
        if(w[3] && w[4])
        {
            const int n=w[3]-1;
            const Chain& bone=key.Bones[n];
            const Fabric& material=cloth[n];
            const float s=w[5]*unit;
            const float bow=(n==2?8.f:-10.f)*4*s*(1-s);
            const Point rest{x-bone.X,y-bone.Y,bow};
            const Point hinge{.49f*(bone.TX-bone.X),.49f*(bone.TY-bone.Y),n==2?8.f:-10.f};
            const Point tip=rest-hinge;
            const Point joint=rest+(material.tip.Rotate(tip)-tip)*Fade((s-.36f)*3.2f);
            Point d=material.base.Rotate(joint)-rest;
            d.z+=bow;
            result=result+d*(w[4]*unit*energy);
        }
        if(w[6])
        {
            const Point p{x-key.PinX,y-key.PinY,2};
            result=result+(pendant.Rotate(p)-p)*(w[6]*unit*energy);
        }
        return result;
    }
};

// A close sleeve, wrist or hair tip can place two differently weighted
// vertices less than four pixels apart. Bound both screen derivatives on the
// actual projected surface, without sliding any fixed hand, face or foot.
// A lower and upper envelope propagate sensitivity along each grid axis.
// Projecting zero onto the resulting interval preserves zero displacement
// exactly. Each derivative stays below .46, so each triangle retains its
// winding even at full deflection. Depth is independent of the projection.
struct Envelope
{
    float lowX,lowY,highX,highY,z;
    void Extend(const Envelope& other,float margin)
    {
        if(other.lowX+margin<lowX) lowX=other.lowX+margin;
        if(other.lowY+margin<lowY) lowY=other.lowY+margin;
        if(other.highX-margin>highX) highX=other.highX-margin;
        if(other.highY-margin>highY) highY=other.highY-margin;
    }
    Point At(float x,float y) const
    {
        return {x+(lowX>0?lowX:highX<0?highX:0), y+(lowY>0?lowY:highY<0?highY:0),z};
    }
};

// UVs stay attached to the ink. The same registration is used for the full
// canvas and every cropped mesh, including sprites held upside down by Mule.
template<class Emit>
inline void Project(const Motion& rig,int pose,const unsigned char* weights,Envelope* grid,Emit emit)
{
    const Key& key=Keys[pose];
    const unsigned char* current=weights+pose*VertexCount*Stride;
    constexpr int pitch=NX+1;
    const float dx=float(key.Width)/NX,dy=float(key.Height)/NY;
    const float sx=dx*.46f,sy=dy*.46f;
    for(int row=0;row<=NY;++row)
    {
        const float y=key.Y+row*dy;
        Envelope* line=grid+row*pitch;
        for(int col=0;col<=NX;++col)
        {
            const float x=key.X+col*dx;
            const auto* w=current+(col+row*pitch)*Stride;
            const Point p=rig.Skin(key,w,x,y);
            line[col]={p.x-x,p.y-y,p.x-x,p.y-y,p.z};
            if(col>0) line[col].Extend(line[col-1],sx);
        }
        for(int col=NX-1;col>=0;--col) line[col].Extend(line[col+1],sx);
    }
    for(int i=pitch;i<VertexCount;++i) grid[i].Extend(grid[i-pitch],sy);
    for(int i=VertexCount-pitch-1;i>=0;--i) grid[i].Extend(grid[i+pitch],sy);
    for(int row=0;row<=NY;++row)
        for(int col=0;col<=NX;++col)
        {
            const float x=key.X+col*dx,y=key.Y+row*dy;
            const int index=col+row*pitch;
            emit(index,x,y,grid[index].At(x,y));
        }
}
}
