#pragma once
#include "AshImpacts.h"
#include <cmath>
#include <initializer_list>

// One pen for both the UE canvas and the portable art reel. Colours are linear.
// Curves are evaluated in world units, then projected at the current camera size.
// Translucent ink and additive light have independent batches.
namespace AshImpact
{
    constexpr float Turn=6.28318530718f;
    inline float Sat(float t) {return t<0?0:(t>1?1:t);}
    inline float Ease(float t) {t=Sat(t); return t*t*(3-2*t);}
    inline float Out(float t) {t=1-Sat(t);return 1-t*t*t;}
    inline float Sq(float v) {return v*v;}
    inline Color Mix(Color a,Color b,float u)
    {
        return {a.r+(b.r-a.r)*u,a.g+(b.g-a.g)*u,a.b+(b.b-a.b)*u,a.a+(b.a-a.a)*u};
    }
    struct P
    {
        float x=0,y=0;
        P operator+(P p) const {return {x+p.x,y+p.y};}
        P operator-(P p) const {return {x-p.x,y-p.y};}
        P operator*(float w) const {return {x*w,y*w};}
        P Perp() const {return {-y,x};}
    };
    inline P Axis(float a) {return {std::cos(a),std::sin(a)};}
    inline constexpr Color Pearl{1,1,.998f,1}, Amber{1,.57f,.082f,1}, Gold{1,.89f,.44f,1};
    inline constexpr Color Ice{.24f,.97f,1,1}, Blue{.018f,.27f,1,1}, Abyss{.008f,.014f,.087f,1};
    inline constexpr Color Scarlet{1,.036f,.011f,1}, Orange{1,.22f,.007f,1};

    template<class Sink> struct Painter
    {
        Sink& batch;
        const Burst& e;
        const float f=float(e.age);
        const float k=e.power;
        float Sample(unsigned int i) const
        {
            // Index a fixed stream, never roll noise anew when drawing a frame.
            unsigned int n=e.seed+i*747796405u;
            n=((n>>((n>>28u)+4u))^n)*277803737u;
            return float(((n>>22u)^n)&65535u)/65535;
        }
        void Tri(P a,P b,P c,Color x,Color y,Color z,bool add=false)
        {
            if(x.a+y.a+z.a>.003f) batch(a,b,c,x,y,z,add);
        }
        void Quad(P a,P b,P c,P d,Color ca,Color cb,Color cc,Color cd,bool add=false)
        {
            Tri(a,b,c,ca,cb,cc,add);
            Tri(c,d,a,cc,cd,ca,add);
        }
        void Glow(P center,float rx,float ry,Color tint,float angle=0,int steps=16)
        {
            if(tint.a<=.002f || rx<.1f || ry<.1f) return;
            const P dx=Axis(angle)*rx,dy=Axis(angle).Perp()*ry;
            P prev=center+dx;
            for(int j=1;j<=steps;++j)
            {
                P v=Axis(Turn*j/steps),p=center+dx*v.x+dy*v.y;
                Tri(center,prev,p,tint,tint.Fade(0),tint.Fade(0),true);
                prev=p;
            }
        }
        void Edge(P a,P b,float wa,float wb,Color ca,Color cb,bool glow=false)
        {
            const P d=b-a;
            const float length=std::sqrt(d.x*d.x+d.y*d.y);
            if(length<.001f) return;
            const P n=d.Perp()*(.5f/length);
            Quad(a-n*wa,b-n*wb,b+n*wb,a+n*wa,ca,cb,cb,ca,glow);
        }
        // A brush stroke with a short chisel, hot ridge and tapered end.
        void Blade(P a,P b,float w,Color base,Color hot,float bias=.24f)
        {
            const P d=b-a;
            const float len=std::sqrt(d.x*d.x+d.y*d.y);
            if(len<.001f || w<.01f) return;
            const P n=d.Perp()*(w*.5f/len),m=a+d*bias;
            Tri(a,m-n,b,base,hot,base);
            Tri(a,b,m+n,hot,base,base);
        }
        void Gem(P p,float r,float angle,Color fill,Color edge)
        {
            const P d=Axis(angle)*r,n=d.Perp()*.4f;
            Tri(p-d,p+n,p+d,edge,fill,edge);
            Tri(p-d,p+d,p-n,edge,edge,edge);
        }
        void Flare(P p,float r,float angle,Color tint,float opacity)
        {
            if(opacity<=.001f) return;
            const P axis=Axis(angle);
            Glow(p,r*1.8f,r*.32f,tint.Fade(.53f*opacity),angle);
            for(int j=0;j<4;++j)
            {
                const P d=(j%2?axis.Perp():axis)*(j<2?1.f:-1.f);
                const P side=d.Perp()*(.125f*r),tip=p+d*(j%2?r*.69f:r);
                const Color white=Pearl.Fade(opacity);
                Tri(p-side,tip,p+side,white,tint.Fade(.15f*opacity),white);
            }
        }
        void Orbit(P p,float rx,float ry,float start,float sweep,float width,Color tone,float rotation=0,int steps=16)
        {
            const P ax=Axis(rotation),ay=ax.Perp();
            P a{},b{};
            Color old{};
            for(int i=0;i<=steps;++i)
            {
                const float t=float(i)/steps;
                const P d=Axis(start+t*sweep);
                const P q=p+ax*(rx*d.x)+ay*(ry*d.y);
                const float amount=4*t*(1-t);
                const P r=(ax*d.x+ay*d.y)*(.5f*width*amount);
                const auto c=tone.Fade(amount);
                if(i) Quad(a,q-r,q+r,b,old,c,c,old);
                a=q-r;b=q+r;old=c;
            }
        }
        void ArcFlash(P from,P to,float spread,float width,Color color,unsigned int seed)
        {
            P a=from;
            const P line=to-from;
            for(int i=1;i<=7;i++)
            {
                const float t=i/7.f;
                const float noise=4*t*(1-t)*spread;
                const P b=from+line*t+P{Sample(i+seed)-.5f,Sample(i+seed+71)-.5f}*noise;
                Edge(a,b,width*3*(1.1f-t),width*2*(1-t),color.Fade(.39f),color.Fade(.17f),true);
                Edge(a,b,width*(1.24f-t),width*(1-t),Pearl.Fade(color.a),color);
                if(i==3 || i==5)
                    Edge(a,a+P{noise*(Sample(seed+i+8)-.52f),line.y*.14f},width*.54f,0,color,Pearl.Fade(0));
                a=b;
            }
        }
        void Shards(Color hue,Color knee,int count,bool reflected)
        {
            for(int i=0;i<count;++i)
            {
                const unsigned int id=100+11*i;
                const float age=f-Sample(id)*3;
                const float life=10+13*Sample(id+1);
                if(age<0 || age>=life) continue;
                const float t=age/life;
                const float fade=1-Ease((t-.27f)/.73f);
                float a=reflected?((i%2?1:-1)*(.32f+1.36f*Sample(id+2))):Turn*Sample(id+2);
                if(e.type==Kind::Slam) a=-.12f-Sample(id+2)*2.9f;
                if(e.type==Kind::Wall) a=1.84f+2.61f*Sample(id+2);
                const P d=Axis(a);
                const float travel=(52+118*Sample(id+3))*k;
                const float gravity=(14+47*Sample(id+4))*t*t;
                const P head=d*((.09f+t*(1.76f-.85f*t))*travel)+P{0,gravity};
                const float w=(.85f+Sample(id+6)*2.55f)*k*(1-.49f*t);
                const Color accent=i%3?hue:knee;
                const P tail=head-d*(travel*(.24f-.22f*t))+P{0,-gravity*.25f};
                if(i%3)
                {
                    Edge(tail,head,0,w,accent.Fade(.18f*fade),accent.Fade(fade));
                    Edge(tail+(head-tail)*.55f,head,.1f,w*.56f,Pearl.Fade(.2f*fade),Pearl.Fade(fade));
                    if(i%4==0) Glow(head,6*k,6*k,hue.Fade(.52f*fade),0,8);
                }
                else
                {
                    const P l=Axis(a+age*(Sample(id+7)-.5f)*.64f)*w*2.7f;
                    const P n=l.Perp()*.46f;
                    Tri(head-l,head+n,head+l*.86f,accent.Fade(.2f*fade),accent.Fade(fade),Pearl.Fade(fade));
                    Tri(head-l,head+l*.86f,head-n*.58f,knee.Fade(.68f*fade),accent.Fade(fade),knee.Fade(.2f*fade));
                }
            }
        }

        void Lattice(Color rim,Color core,float alpha)
        {
            // The mechanical plate throws off a short-lived honeycomb imprint.
            for(int h=-2;h<=2;++h)
            for(int j=-1;j<=1;++j)
            {
                const float a=alpha*(1-.23f*std::abs(h)-.24f*std::abs(j));
                if(a<=.01f) continue;
                const float r=(12+4*Out(f/9))*k;
                const P p{1.04f*j*r-3.f,std::sqrt(3.f)*r*(h+std::abs(j)*.5f)};
                P prev=p+P{r*.63f,0};
                for(int side=1;side<=6;++side)
                {
                    const P u=Axis(Turn*side/6);
                    const P next=p+P{u.x*.63f,u.y}*r;
                    Tri(p,prev,next,core.Fade(.04f*a),rim.Fade(.29f*a),rim.Fade(.15f*a));
                    Edge(prev,next,.86f,.86f,rim.Fade(a),Ice.Fade(.61f*a));
                    prev=next;
                }
            }
        }
        // A second, much thinner edge is carried by the recoiling defender.
        // Its opacity follows remaining blockstun and vanishes on the last tick.
        void GuardWake(float stun)
        {
            const float opacity=Ease((f-6)/6)*Ease(stun/7.f);
            if(opacity<=.001f) return;
            const bool low=e.type==Kind::LowGuard;
            const bool air=e.type==Kind::AirGuard;
            const Color hue=air?Color{.41f,.18f,1,1}:Blue;
            const Color rim=air?Color{.69f,.82f,1,1}:Ice;
            const float height=(low?57:air?78:88)*(.72f+.28f*opacity);
            const float bend=low?20:31;
            const float phase=std::fmod(f-6,21.f)/21.f;
            const float tilt=low?.085f:air?-.09f:.025f;
            auto at=[&](float t,float v){return P{v-bend*t*t+tilt*height*t,height*t};};
            for(int j=0;j<30;++j)
            {
                const float u=j/15.f-1,v=(j+1)/15.f-1;
                const float a=opacity*(1-u*u),b=opacity*(1-v*v);
                Quad(at(u,-18*a),at(v,-18*b),at(v,0),at(u,0),hue.Fade(0),hue.Fade(0),hue.Fade(.32f*b),hue.Fade(.32f*a));
                Quad(at(u,0),at(v,0),at(v,2*b),at(u,2*a),rim.Fade(.8f*a),rim.Fade(.8f*b),Pearl.Fade(b),Pearl.Fade(a));
                Quad(at(u,2*a),at(v,2*b),at(v,11),at(u,11),hue.Fade(.47f*a),hue.Fade(.47f*b),hue.Fade(0),hue.Fade(0),true);
                if(j%6<4)
                    Edge(at(u,6),at(v,6),a,b,rim.Fade(.55f*a),rim.Fade(.55f*b));
            }
            for(int side:{1,-1})
            {
                const float t=side*(.25f+.6f*phase);
                const float fade=opacity*4*phase*(1-phase);
                Gem(at(t,6),3.7f,1.57f+t*.45f,Gold.Fade(fade),Pearl.Fade(fade));
                Glow(at(t,6),10,10,rim.Fade(.36f*fade),0,10);
            }
        }
        void Guard()
        {
            const bool low=e.type==Kind::LowGuard,air=e.type==Kind::AirGuard;
            const bool plate=e.type==Kind::Barrier,armor=e.type==Kind::Armor;
            const Color rim=armor?Gold:plate?Color{.12f,1,.69f,1}:air?Color{.55f,.72f,1,1}:Ice;
            const Color base=armor?Orange:plate?Color{.016f,.66f,.59f,1}:air?Color{.26f,.079f,.98f,1}:Blue;
            const Color edge=armor?Scarlet:plate?Blue:Color{.072f,.018f,.58f,1};
            const float press=1-Out(f/6.5f),rise=Out((f+1)/6);
            const float clear=1-Ease((f-5)/10),exit=Ease((f-7)/10);
            const float flash=1-Ease(f/7);
            const float thickness=1.f+.27f*press-.45f*exit;
            const float lean=air?-.11f:low?.067f:0;
            const float height=(low?70:plate?102:air?89:104)*(.94f+.06f*k)*(.78f+.22f*rise+.13f*exit);
            const float bend=(low?26:plate?18:41)*(.85f+.15f*k);
            const float off=e.offset;
            const float offset=Sat(.5f+.5f*off/height)*2-1;
            const float recoil=-5.3f*std::sin(Sat(f/6.5f)*3.141593f)+exit*9;
            auto point=[&](float u,float width)
            {
                const float y=height*u-off;
                return P{width+recoil+bend*(offset*offset-u*u)+y*lean,y};
            };
            if(clear>.001f)
            {
                const float span=(.77f+.23f*rise);
                const float skip=.72f*exit;
                const float depth=plate?26:32;
                Glow({-5,0},53,78,base.Fade(.27f*clear));
                if(plate || armor) Lattice(rim,base,clear*.93f);
                for(int side:{-1,1})
                {
                    // Film, inner shadow, indigo rim, white edge and bloom
                    // all follow the same two arcs. Their lengths peel apart.
                    constexpr int slices=17;
                    for(int i=0;i<slices;++i)
                    {
                        const float a=side*(skip+(span-skip)*i/slices);
                        const float b=side*(skip+(span-skip)*(i+1)/slices);
                        const float na=1-Sq(a/span),nb=1-Sq(b/span);
                        const float ca=na*thickness,cb=nb*thickness;
                        const P nearA=point(a,0),nearB=point(b,0);
                        const P farA=point(a,-depth*ca),farB=point(b,-depth*cb);
                        const float aa=clear*na,ab=clear*nb;
                        const auto glass=Mix(base,edge,.23f);
                        Quad(farA,farB,nearB,nearA,edge.Fade(.018f*aa),edge.Fade(.018f*ab),
                             glass.Fade(.72f*ab),glass.Fade(.72f*aa));
                        if(i%4==0)
                            Tri(farA,nearB,nearA,rim.Fade(0),rim.Fade(.12f*ab),rim.Fade(.023f*aa));
                        auto coat=[&](float l,float r,Color c,Color d,bool add=false)
                        {
                            Quad(point(a,l*ca),point(b,l*cb),point(b,r*cb),point(a,r*ca),
                                c.Fade(aa),c.Fade(ab),d.Fade(ab),d.Fade(aa),add);
                        };
                        coat(-13,-5,Abyss.Fade(.32f),edge.Fade(.74f));
                        coat(-6,-1.6f,base.Fade(.85f),rim);
                        coat(-1.6f,2,Pearl,rim);
                        coat(2,5,rim,base.Fade(.66f));
                        coat(5,21,base.Fade(.52f),base.Fade(0),true);
                        coat(-24,0,base.Fade(0),base.Fade(.39f),true);
                        if(i<14 && (i%5!=3)) coat(-17,-15.6f,rim.Fade(.72f),Pearl.Fade(.87f));
                        if(i<13 && i>1) coat(9,10.7f,rim.Fade(.84f),rim.Fade(.66f));
                    }
                    // Split tips sweep around the strike, with gold index marks.
                    for(int j=0;j<3;++j)
                    {
                        const float t=side*(.36f+.185f*j+exit*.16f);
                        const P p=point(t,6);
                        const P d=Axis(.5f*t-lean);
                        Edge(p-d*3,p+d*(j==1?12.f:7.f),1.8f,.6f,Pearl.Fade(clear),Amber.Fade(clear));
                        if(j==1)
                        {
                            Gem(p+d*10,5*k,1.57f+t*.65f,Amber.Fade(clear),Gold.Fade(clear));
                            Glow(p+d*10,8,8,Amber.Fade(.49f*clear),0,8);
                        }
                    }
                    const float trace=(.13f+.84f*Out(f/12))*side;
                    Flare(point(trace,1),13*k,side*.68f,rim,.82f*clear);
                    if(f<8)
                        ArcFlash({},point(.73f*side,-2),17*k,2.5f*thickness,rim.Fade(clear*(1-f/10)),side>0?171:51);
                }
                // Offset lens and a fast expanding parry ripple in perspective.
                const float wave=Out((f+1)/14);
                Orbit({11*wave,0},9+32*wave,16+70*wave,-1.66f,3.24f,3.1f*thickness,rim.Fade(clear*.84f),lean);
                Orbit({10*wave,0},15+35*wave,17+74*wave,-1.51f,3,1.4f,Pearl.Fade(clear*.64f),lean);
            }
            if(f<9)
            {
                // Lightning runs back up the incoming trajectory.
                const float turn=(Sample(5)-.5f)*.43f;
                for(int j=0;j<9;++j)
                {
                    const P d=Axis((j-4)*.333f+turn+.15f*Sample(j+5));
                    const float r=k*(29+73*Sample(22+j))*(1+.56f*rise);
                    const P origin=d*(r*Ease(f/10)*.75f);
                    const P under=d.Perp()*(2.5f*flash);
                    Blade(origin+under,d*r*1.02f+under,(5+8*Sample(57+j))*flash,Abyss.Fade(.14f*flash),edge.Fade(.67f*flash));
                    Blade(origin,d*r,(3+7*Sample(57+j))*flash,base.Fade(.55f*flash),rim.Fade(flash));
                    Blade(origin,d*r*.82f,(2+4*Sample(57+j))*flash,rim.Fade(flash),Pearl.Fade(flash));
                }
                if(e.projectile)
                {
                    ArcFlash({},P{94*k,-29},29,3,rim.Fade(flash),308);
                    ArcFlash({},P{85*k,36},23,2,base.Fade(flash),74);
                }
                Glow({8,0},76*k,58*k,base.Fade(flash*.56f));
                Flare({},k*(43+29*flash),turn,rim,.81f*flash);
                Flare({},k*35,turn+.79f,Pearl,.82f*flash);
                Glow({},19*k,16*k,Pearl.Fade(.76f*flash));
            }
            Shards(rim,base,plate?23:17,true);
        }

        void Dust(float radius,float opacity,bool slam,bool dash=false)
        {
            const float t=Sat(f/(slam?26.f:dash?14.f:18.f));
            const float fade=opacity*(1-Ease((t-.12f)/.88f));
            if(fade<.002f) return;
            const float spread=radius*(.24f+.76f*Out(t));
            const Color smoke=Mix(Color{.43f,.35f,.33f,1},e.ink,.14f);
            const Color light=Mix(smoke,Pearl,.68f);
            for(int side:{-1,1})
            {
                if(dash && side==-1) continue;
                const float extent=spread*side;
                Blade({extent*t*.5f,0},{extent*1.28f,-1},4*fade,smoke.Fade(.28f*fade),light.Fade(.75f*fade));
                for(int j=0;j<7;++j)
                {
                    const int id=63+13*j+side;
                    const float h=(slam?58:dash?27:19)*(.65f+.5f*Sample(id))*(1-t*.6f);
                    const float a=(.46f+.54f*Sample(id+1))*fade;
                    const float x=extent*(.21f+j*.112f);
                    const float y=-(3+h*(t*.65f+.16f*Sample(id+2)));
                    const P p{x,y},d{side*(15+28*Sample(id+5)),-h*(.3f+Sample(id+3))};
                    const P mid=p+d*.64f+P{0,-h*.1f},foot=p+P{extent*.18f,3};
                    Quad(p,mid,p+d,foot,smoke.Fade(.15f*a),light.Fade(.69f*a),light.Fade(.04f*a),smoke.Fade(.24f*a));
                    Blade(p,p+d*1.18f,3.6f*a,smoke.Fade(.25f*a),light.Fade(a),.54f);
                    Gem(p+d*(.71f+.65f*t),(.9f+2*Sample(id+4))*fade,t*5,smoke.Fade(a),light.Fade(a));
                }
            }
            if(!dash)
            {
                Orbit({},spread,spread*.105f,.1f,2.85f,3,light.Fade(fade*.73f));
                Orbit({},spread*.84f,spread*.083f,3.3f,2.9f,2,smoke.Fade(fade*.65f));
            }
        }
        void Strike()
        {
            const bool finish=e.type==Kind::Finish,slam=e.type==Kind::Slam;
            const bool wall=e.type==Kind::Wall,counter=e.type==Kind::Counter;
            if(slam) Dust(172*k,.94f,true);
            const float a=f/(finish?1.48f:1.f);
            const float spark=1-Ease(a/7.8f),fire=1-Ease((a-2)/10);
            const float rise=Out((a+1)/9);
            const float skew=(Sample(81)-.5f)*.66f;
            const Color deep=Mix(Scarlet,e.ink,counter?.46f:.27f);
            const Color core=counter?Color{1,.15f,.37f,1}:Orange;
            const Color hot=counter?Color{1,.69f,.51f,1}:Gold;
            const Color ink=Mix(Abyss,e.ink,.12f);
            if(a<15)
            {
                const float r=(27+71*Out(a/14))*k;
                for(int j=0;j<5;++j)
                {
                    const float u=Turn*j/5+skew+.18f*rise;
                    Orbit({},r,r*.84f,u,.95f,4*k,core.Fade(.86f*fire),skew,10);
                    Orbit({},r*1.05f,r*.89f,u+.25f,.75f,1.6f*k,hot.Fade(fire),skew,9);
                }
                if(counter || finish || k>1.13f)
                {
                    const float rr=r*1.44f;
                    Orbit({},rr,rr*.66f,1.5f,2.95f,6*k,deep.Fade(fire),skew-.41f,19);
                    Orbit({},rr+7,rr*.66f+6,1.61f,2.9f,1.6f*k,Pearl.Fade(fire),skew-.41f,19);
                }
                Glow({},100*k,69*k,core.Fade(.59f*fire),skew);
                const int n=finish?17:slam?13:11;
                for(int i=0;i<n;++i)
                {
                    const int id=380+9*i;
                    const float u=(i+.18f+.58f*Sample(id))/n;
                    const float angle=slam?-.08f-u*2.98f:wall?1.66f+u*2.98f:u*Turn+skew;
                    const P dir=Axis(angle),side=dir.Perp();
                    const float l=(40+Sample(id+1)*68)*(i%3==0?1.24f:.92f)*k;
                    const float w=(9+Sample(id+2)*14)*k*(.21f+.79f*fire);
                    const float split=Ease(a/13)*.95f;
                    const P from=dir*(l*split),tip=dir*(l*(.72f+.4f*rise));
                    const float opacity=fire*(.52f+.48f*Sample(id+3));
                    Blade(from-side*3,tip*1.06f-side*4,w*1.45f,ink.Fade(.45f*opacity),deep.Fade(.85f*opacity));
                    Blade(from,tip,w,deep.Fade(opacity),core.Fade(opacity));
                    Blade(from,tip*.92f,w*.54f,Amber.Fade(.82f*opacity),hot.Fade(opacity));
                    if(i%2==0) Edge(from+side*w*.65f,tip+side*6,2.1f*k,0,hot.Fade(opacity),core.Fade(opacity));
                }
                const float slash=slam?-1.49f:wall?.14f:skew+(counter?-.95f:.65f);
                const float r2=(finish?196:counter?161:113)*k;
                const P tangent=Axis(slash);
                const P from=tangent*(-r2*(slam?.19f:.88f));
                const P to=tangent*(r2*(.79f+.27f*rise));
                Blade(from,to,23*k*fire,deep.Fade(fire*.84f),Amber.Fade(fire),.48f);
                Blade(from*.83f,to,11*k*fire,hot.Fade(.7f*fire),Pearl.Fade(fire),.46f);
                Glow({},138*k,8*k,core.Fade(.84f*fire),slash);
                Flare({},64*k,slash+.18f,hot,.87f*spark);
                Flare({},42*k,slash+1.06f,Pearl,.78f*spark);
                Glow({},20*k,19*k,Pearl.Fade(.77f*spark));
                if(counter || finish)
                {
                    for(int i=0;i<3;++i)
                        ArcFlash({},Axis(i*2.09f+skew)*r*1.4f,48,3.3f,core.Fade(fire),665+i*71);
                }
            }
            Shards(hot,deep,finish?34:slam?29:counter?24:17,false);
        }
        void Slipstream(bool cancel)
        {
            const float t=Sat(f/(cancel?16.f:12.f));
            if(t>=1)return;
            const float fade=1-Ease(t),s=Out(t);
            const Color rim=cancel?Gold:Mix(e.ink,Pearl,.72f);
            const Color main=cancel?Amber:Mix(e.ink,Ice,.32f);
            const P center{4.f+19*s,0};
            const float ry=27+49*s,rx=ry*.31f;
            for(int side:{-1,1})
            {
                const float a=side*1.27f+s*.66f;
                Orbit(center,rx,ry,a,2.1f,6*fade,main.Fade(.71f*fade),-.23f);
                Orbit(center,rx+3,ry+3,a+.12f,2.3f,2.4f,rim.Fade(fade),-.23f);
                if(cancel)
                {
                    const P tip=center+P{side*19.f,side*ry*.78f};
                    Flare(tip,22*fade,.08f,rim,fade);
                    Blade(tip-P{30,0},tip+P{80,4},2.1f,rim.Fade(0),rim.Fade(fade));
                }
            }
            for(int i=0;i<11;++i)
            {
                const float h=(i%2?1:-1)*(17+57*Sample(131+i));
                const P head{(17+93*Sample(11+i))*s,h*(.76f+.31f*s)};
                const P d{(50+72*Sample(60+i))*(1-.6f*t),h*.08f};
                Blade(head-d,head,d.x*.029f,main.Fade(.08f*fade),rim.Fade(.72f*fade),.69f);
            }
        }
        void Restore()
        {
            const Color leaf{.045f,1,.56f,1};
            const float t=f/24,fade=1-Ease(t);
            Orbit({0,78},68,12,t*3,5.98f,3.4f,leaf.Fade(fade));
            Glow({},74,116,leaf.Fade(.17f*fade));
            for(int i=0;i<11;++i)
            {
                const float q=Sat(t*1.35f-Sample(i+36)*.4f);
                const P p{(Sample(i)-.5f)*118,70-q*(131+47*Sample(i+19))};
                const float alpha=4*q*(1-q);
                Gem(p,5*alpha,1.57f,leaf.Fade(alpha),Pearl.Fade(alpha));
                Edge(p,p+P{0,37*alpha},1.55f,0,leaf.Fade(.53f*alpha),leaf.Fade(0));
            }
        }

        void Paint()
        {
            switch(e.type)
            {
                case Kind::Guard: case Kind::LowGuard: case Kind::AirGuard:
                case Kind::Barrier: case Kind::Armor:
                    Guard(); break;
                case Kind::Landing: Dust(86*k,.8f,false); break;
                case Kind::Dash: Dust(114*k,.78f,false,true); break;
                case Kind::AirStep: Slipstream(false); break;
                case Kind::Cancel: Slipstream(true); break;
                case Kind::Restore: Restore(); break;
                case Kind::Grip:
                {
                    const float t=f/13.f,a=1-Ease(t);
                    for(int i=0;i<4;++i)
                    {
                        const float angle=i*Turn*.25f-.62f+1.22f*Out(t);
                        const float r=(51-32*Out((f+1)/6)+14*t)*k;
                        Orbit({},r,r,angle,1.27f,6*k,Amber.Fade(a),0,10);
                        Gem(Axis(angle)*r,7*k,angle,Orange.Fade(a),Gold.Fade(a));
                    }
                    Flare({},34*k,-.12f,Amber,a);
                    break;
                }
                default: Strike(); break;
            }
        }
    };
    template<class Sink> inline void Paint(const Burst& e,Sink& sink,float wakeStun=0)
    {
        Painter<Sink> art{sink,e};
        if(wakeStun>0) art.GuardWake(wakeStun);
        else art.Paint();
    }
}

