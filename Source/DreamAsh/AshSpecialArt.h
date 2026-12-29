#pragma once
#include "AshSignals.h"
#include "ViardicCut.h"
#include "AshAlt.h"
#include "AshImpactArt.h"

namespace AshShow
{
    using namespace AshImpact;
    inline constexpr Color Ruby{1,.013f,.065f,1},Garnet{.18f,.001f,.033f,1},Blush{1,.42f,.52f,1};
    inline constexpr Color Jade{.035f,1,.75f,1},Steel{.026f,.116f,.18f,1},Copper{1,.25f,.018f,1};
    inline constexpr Color Orchid{.73f,.066f,1,1},Iris{.21f,.017f,.68f,1},Lilac{.88f,.56f,1,1};
    inline constexpr Color Honey{1,.66f,.14f,1},Sky{.17f,.75f,1,1},Ivory{1,.965f,.66f,1};
    inline Color Signature(Art a)
    {
        return a<=Art::Rat?Ruby:a<=Art::Wave?Amber:a==Art::Plate?Jade:a<=Art::Plunge?Orchid:Honey;
    }
    // Local fingertip height in the extended release drawing, measured from
    // the registration line at the current 110 percent art scale.
    inline P CastHand(Art type)
    {
        if(type==Art::Blood)return {98.5f,-195.2f};
        if(type==Art::Seed)return {112.f,-201.f};
        return {};
    }
    inline P Bezier(P a,P b,P c,float u) {return a*Sq(1-u)+b*(2*u*(1-u))+c*Sq(u);}
    template<class Sink> struct Artist : Painter<Sink>
    {
        using Base=Painter<Sink>;
        using Base::Edge; using Base::Tri; using Base::Quad; using Base::Glow; using Base::Blade;
        using Base::Orbit; using Base::ArcFlash; using Base::Flare; using Base::Gem; using Base::Sample;
        using Base::f;
        const Cue& cue;
        Artist(Sink& write,const Burst& stamp,const Cue& c):Base{write,stamp},cue(c){}
        void Ribbon(P a,P bend,P end,float width,Color deep,Color lip,float head=1,float tail=0,int n=15)
        {
            if(width<.14f || head-tail<.003f) return;
            P oldA{},oldB{}; Color old{};
            for(int i=0;i<=n;++i)
            {
                const float s=float(i)/n,t=tail+(head-tail)*s;
                const P p=Bezier(a,bend,end,t);
                const P tangent=(bend-a)*(1-t)+(end-bend)*t;
                const P d=tangent.Perp()*(width*(1.8f*s*(1-s))/std::sqrt(.01f+tangent.x*tangent.x+tangent.y*tangent.y));
                const Color mid=Mix(deep,lip,s*.71f);
                if(i)
                {
                    Quad(oldA,p-d,p+d,oldB,old,mid,deep,deep);
                    Edge(oldA,p-d,.37f+1.4f*s,.45f+1.6f*s,lip.Fade(s),lip);
                }
                oldA=p-d;oldB=p+d;old=mid;
            }
        }
        void Disc(P p,float r,Color inside,Color edge,int n=12)
        {
            P last=p+P{r,0};
            for(int i=1;i<=n;i++)
            {
                const P b=p+Axis(Turn*i/n)*r;
                Tri(p,last,b,inside,edge,edge);last=b;
            }
        }
        void Seal(P p,float rx,float ry,float rot,Color ink,Color tip,int teeth=8,float tilt=0)
        {
            const P x=Axis(tilt),y=x.Perp();
            const auto point=[&](float a){return x*(rx*std::cos(a))+y*(ry*std::sin(a));};
            Orbit(p,rx,ry,rot,Turn,2.55f,ink,tilt,30);
            Orbit(p,rx,ry,rot+3.14159f,Turn,1.75f,tip,tilt,30);
            for(int i=0;i<teeth;i++)
            {
                const float u=rot+Turn*i/teeth;
                const P d=point(u),q=p+d;
                const float h=i%2?1.075f:1.185f;
                Tri(p+point(u-.069f)*.96f,p+d*h,p+point(u+.069f)*.96f,ink,tip,ink);
                Edge(p+point(u+.06f)*.85f,p+point(u+Turn/teeth-.06f)*.85f,.77f,1.54f,ink,tip);
                if(!(i%2)) Edge(q,p+d*(h+.06f),1.5f,0,tip,tip);
            }
        }
        void Comets(P p,int count,float size,float age,Color color,Color bright,float alpha=1,float stretch=1)
        {
            if(alpha<=0)return;
            for(int i=0;i<count;i++)
            {
                const float t=std::fmod(age*.032f+Sample(300+i),1.f);
                const float a=t*(1-t)*4*alpha;
                const P ray=Axis(Sample(615+i)*Turn+age*.014f);
                const P d{ray.x,ray.y*stretch};
                const P q=p+d*(size*(.34f+.82f*t));
                Edge(q-d*(size*(.06f+.18f*Sample(102+i))),q,.12f,1.85f*a,color.Fade(0),color.Fade(a));
                Gem(q,(1.4f+Sample(712+i)*2.7f)*a,1.57f+age*.056f,bright.Fade(a),color.Fade(a));
            }
        }
        void Flight(P p,float r,float cycle,Color body,Color rim)
        {
            const float sweep=std::sin(cycle),lift=std::cos(cycle-.83f);
            for(int side:{-1,1})
            {
                P wrist=p+P{side*r*.54f,r*(-.22f-.45f*sweep)};
                P tip=wrist+P{side*r*(.42f+.15f*lift),r*(-.08f-.44f*lift)};
                const P rib=p+P{side*r*.52f,r*(.41f-.35f*sweep)};
                Tri(p,wrist,rib,body,body,rim);
                Tri(wrist,tip,wrist*.58f+rib*.42f,rim,body,body);
                Edge(p,wrist,r*.13f,r*.064f,rim,body);
                Edge(wrist,tip,r*.072f,0,rim,rim);
            }
            Gem(p,r*.34f,1.56f,body,rim);
        }
        void Portal()
        {
            const Art a=Art(cue.variant);
            const Color tone=Signature(a),lip=Mix(tone,Pearl,.72f);
            const float t=Sat(f/16),fade=1-Ease(t),w=Out((f+1)/12);
            const bool pet=a==Art::Cat || a==Art::Rat || a==Art::Bat;
            const bool flat=pet || a==Art::Briar || a==Art::Dusk || a==Art::Pyre;
            const float r=pet?55:a==Art::Plate?84:47;
            const float tilt=a==Art::Dive?.62f:a==Art::Ascent?-.785f:a==Art::Plunge?.81f:0;
            const P p{0,a==Art::Cat?28.f:a==Art::Rat?16.f:a==Art::Pyre?56.f:0.f};
            if((a==Art::Blood || a==Art::Seed) && cue.dy<-18 && f<8)
            {
                // Both hands are considerably higher than the projectile.
                // Run the energy down to the existing gate, then pull the
                // tail clear of the hand before the next drawing.
                const P hand{cue.dx,cue.dy};
                const float q=f/8;
                const float spread=a==Art::Blood?21.f:29.f;
                const float shine=1-Ease(q);
                const Color core=cue.empowered?Gold:lip;
                for(int j:{-1,1})
                {
                    const P from=hand+P{a==Art::Seed && j<0?-27.f:0.f,0};
                    const P mid=from*.51f+P{j*spread*(.72f+.71f*q),-9};
                    const P to{8.f*j,-1};
                    const float pos=Ease((f+1)/5);
                    const P spark=Bezier(from,mid,to,pos);
                    Ribbon(from,mid,to,shine*(j>0?8:4),tone.Fade(.39f*shine),core.Fade(.94f*shine),1,Ease(q),10);
                    Glow(from,14*shine,11*shine,tone.Fade(.56f*shine),0,12);
                    Gem(spark,4.5f*shine,1.42f,Pearl.Fade(shine),core.Fade(shine));
                }
                Flare(hand,13*shine,-.2f,core,shine*.71f);
            }
            Seal(p,(flat?1:.35f)*r*w,(flat?.22f:1)*r*w,f*.11f,tone.Fade(fade),lip.Fade(fade),a==Art::Plate?6:8,tilt);
            Comets(p,11,r,f,tone,lip,fade,flat?.47f:1.4f);
            Glow(p,flat?r:29,flat?20:r,tone.Fade(.53f*fade),tilt);
            if(a==Art::Plunge || a==Art::Briar || a==Art::Dusk || a==Art::Lance)
                for(int j=0;j<3;j++) Gem(p+Axis(j*2.094f+f*.076f)*r*w,7*fade,f*.13f,Iris.Fade(fade),Lilac.Fade(fade));
        }

        // Ashveil: black enamel, garnet glass and veins of living red.
        void Vampire()
        {
            const bool release=cue.style==Art::Scatter,opening=cue.style==Art::Ascend;
            if(opening || release)
            {
                const float t=Sat(f/(opening?42:23)),a=1-Ease((t-.28f)/.72f),unfurl=Out((f+1)/(opening?23:15));
                const float span=opening?236:144;
                const P c{0,-129};
                Seal({0,-4},span*unfurl,span*.152f*unfurl,-f*.057f,Ruby.Fade(a),Gold.Fade(a),12);
                for(int s:{-1,1})
                {
                    const P root{s*24.f,-3};
                    Ribbon(root,{s*span*.99f,-51},{s*span*.46f,-338},22*a,Garnet.Fade(.41f*a),Ruby.Fade(a),unfurl,Ease(t)*.96f);
                    Ribbon(root,{s*span*.83f,-131},{s*span*.86f,-287},11*a,Ruby.Fade(.31f*a),Blush.Fade(a),unfurl,Ease(t)*.96f);
                    for(int j=0;j<6;++j)
                    {
                        const float u=Sat((t-.13f*Sample(j+53))*1.23f);
                        const P p=Bezier(c,{s*span*(.77f+.14f*j),-148+93*Sample(j+8)},
                            {s*span*(.21f+.22f*j),-289-156*Sample(j+99)},Out(u*.67f));
                        const float alpha=a*Ease(u*8);
                        Flight(p,(10+13*Sample(j+34))*(1-.49f*u),j*1.51f+f*.51f,Obsidian().Fade(alpha),Ruby.Fade(alpha));
                    }
                }
                if(opening)
                {
                    const float q=1-Ease(f/13);
                    Glow(c,238,236,Ruby.Fade(q*.23f));
                    for(int j=0;j<9;++j)
                    {
                        const float x=(j-4)*49.f*unfurl;
                        const P tip{x,-328+std::abs(x)*.58f};
                        Blade({x,-3},tip,q*17,Garnet.Fade(.1f*q),Ruby.Fade(.58f*q));
                        Edge({x,-6},tip,3*q,0,Gold.Fade(q),Ruby.Fade(.04f*q));
                    }
                    Flare({0,-16},87,0,Blush,q);
                }
                Comets(c,28,span,f,Ruby,Blush,a);
                return;
            }
            const float power=cue.alpha*Ease((f+1)/8.f);
            const float crownOpacity=power;
            const float beat=.5f+.5f*std::cos(f*Turn/49);
            // Keep the base clear of the new silhouette when the torso rises
            // faster than the free spring. A short catch-up replaces a fade.
            const float crown=cue.dy<-cue.variant-7.f?cue.dy:-cue.variant-7.f;
            // Five set rubies. Outer stones fade first, one per elapsed second.
            const int order[5]={1,3,5,4,2};
            for(int i=-2;i<=2;++i)
            {
                const float h=(i==0?18:std::abs(i)==1?12:9)+3*beat;
                const P p{cue.dx+i*11.f,crown+2.7f*std::sin(f*.125f+i*.26f)+1.5f*std::abs(i)};
                const P d{i*1.55f,-h};
                Blade(p,p+d,6.7f*crownOpacity,Garnet.Fade(crownOpacity),Gold.Fade(crownOpacity),.39f);
                Edge(p,p+d,1.6f,0,Blush.Fade(crownOpacity),Ruby.Fade(crownOpacity));
                const float lit=Ease((order[i+2]*60-f)/9.f);
                const float glint=Ease((std::cos(f*Turn/60)-.52f)/.48f);
                Gem(p+d,(2.7f+1.5f*lit)*crownOpacity,1.57f,Mix(Garnet,Pearl,lit).Fade(crownOpacity),Ruby.Fade(crownOpacity));
                Glow(p+d,10,9,Ruby.Fade(.54f*crownOpacity*lit),0,8);
                if(lit>0 && glint>0)Flare(p+d,7,0,Gold,lit*glint*crownOpacity);
                if(i<2)Edge(p,p+P{11,0},1.5f,1.5f,Gold.Fade(crownOpacity),Ruby.Fade(crownOpacity));
            }
            Glow({cue.dx,crown-5},34,23,Ruby.Fade(.23f*crownOpacity));
            for(int j=0;j<14;++j)
            {
                const float t=std::fmod(f*.018f+Sample(49+j),1.f),s=j%2?1.f:-1.f;
                const P p{s*(48+39*Sample(j)+14*std::sin(6*t+j)),(crown+7)*t};
                const float a=4*t*(1-t)*power;
                Gem(p,(3+3*beat)*a,j+t*5,Blush.Fade(a),Ruby.Fade(a));
                Edge(p,p+P{4*s,21},2*a,0,Ruby.Fade(a),Garnet.Fade(0));
            }
            for(int s:{-1,1})
                Orbit({0,-5},74+7*beat,11,s*1.571f+f*.048f,2.7f,2.4f,Ruby.Fade(.81f*power));
        }
        static Color Obsidian(){return {.016f,.002f,.025f,1};}
        void BloodArt()
        {
            const Art a=cue.style;
            const Color hem=cue.empowered?Gold:Blush;
            if(a==Art::Seal)
            {
                Seal({},73,78,-f*.025f,Ruby,hem,12);
                Orbit({},84,88,f*.077f,4.1f,2.4f,Blush);
                Comets({},9,81,f,Ruby,hem,.75f);
            }
            else if(a==Art::Dive || a==Art::Blood)
            {
                const P d=Axis(a==Art::Dive?.62f:0),n=d.Perp();
                const float length=48+Out(f/6)*(cue.empowered?130:77);
                for(int s:{-1,1})
                {
                    Ribbon(d*(-length)+n*(s*25.f),d*(-41)+n*(-s*(18+6*std::sin(f*.59f))),d*37,16,Garnet.Fade(.5f),Ruby);
                    const P root=d*(-14)+n*(s*8.f);
                    Blade(root,d*(-52)+n*(s*34.f),11,Garnet,hem);
                    Edge(root,d*41,3,.1f,Ruby,hem);
                }
                Blade(d*(-length*.61f),d*45,28,Garnet,Ruby,.63f);
                Blade(d*(-42),d*44,9,Ruby,hem,.54f);
                Glow({},55,28,Ruby.Fade(.64f));
                Flare(d*22,22,f*.09f,hem,.8f);
                if(cue.empowered)Seal({},16,35,f*.18f,Ruby,Gold,6,a==Art::Dive?.62f:0);
            }
            else
            {
                const bool bat=a==Art::Bat,rat=a==Art::Rat;
                auto trace=[&](float delay)
                {
                    const float step=f>0?f-1:0;
                    if(rat) return P{115*(std::sin((step-delay)*.105f)-std::sin(step*.105f)),10*(std::cos(step*.105f)-std::cos((step-delay)*.105f))};
                    return P{-delay*(bat?13.5f:13.16f),bat?76*(std::sin(step*.147f)-std::sin((step-delay)*.147f)):0.f};
                };
                const float span=rat?16:9;
                for(int j=0;j<12;j++)
                {
                    const float u=j/12.f,v=(j+1)/12.f;
                    const P p=trace(u*span),q=trace(v*span);
                    if(f<u*span)break;
                    Edge(p,q,11*(1-u),11*(1-v),Garnet.Fade(.76f*(1-u)),Ruby.Fade(.47f*(1-v)));
                    Edge(p,q,2*(1-u),2*(1-v),hem.Fade(1-u),Ruby.Fade(.2f*(1-v)));
                    if(j%3==2) Gem(q+P{0,-6-8*std::sin(f*.17f+j)},2.7f,1.57f,Ruby,hem);
                }
                if(bat)
                {
                    for(int s:{-1,1})Flight({-54-9*std::cos(f*.27f),s*22.f},13,f*.61f+s,Garnet,Ruby);
                }
                else if(rat)
                {
                    Orbit({-115*std::sin((f-1)*.105f),10*std::cos((f-1)*.105f)+11},115,11,f*.096f,5.7f,3.5f,Ruby.Fade(.58f));
                }
                else
                {
                    for(int j=0;j<3;++j) Blade({-94.f+j*5,27.f-j*7},{-9,21.f-j*5},3.1f,Blush.Fade(.04f),Ruby);
                    Glow({0,25},45,9,Ruby.Fade(.47f));
                }
                if(cue.empowered)Comets({},8,54,f,Ruby,Gold,.82f);
            }
        }

        void Transit()
        {
            const bool feed=cue.style==Art::Feed,thread=cue.style==Art::Veil;
            const float t=Sat(f/(feed?23:thread?18:17)),a=1-Ease((t-.58f)/.42f);
            const Color h=thread?Orchid:Ruby,hi=thread?Lilac:cue.empowered?Gold:Blush;
            const P start{0,feed?0.f:thread?-53.f:-103.f},target=start+P{cue.dx,cue.dy};
            for(int j=0;j<(feed?3:5);++j)
            {
                const float q=Sat(t*1.38f-.082f*j);
                const float dir=Sample(j+25)*2-1;
                const P bend=(start+target)*.5f+P{dir*53,(feed?-68:thread?-91:-21)+dir*103};
                const P p=Bezier(start,bend,target,q);
                const float radius=feed?4:7;
                Ribbon(start,bend,target,(feed?4:9)*a,h.Fade(.18f*a),hi.Fade(.88f*a),q,Sat(q-.51f),10);
                Gem(p,radius,1.57f,hi.Fade(a),h.Fade(a));
                if(!feed && !thread)Flight(p,14+j,f*.62f+j,Obsidian().Fade(a),h.Fade(a));
                Glow(p,20,18,h.Fade(.43f*a));
            }
            if(feed)Flare(target,32,0,hi,4*t*t*a);
        }

        // Reiju: rising incense, prayer beads, concentric suns and brush flames.
        void Flame(P p,float angle,float length,float width,float opacity,int n=6)
        {
            const P d=Axis(angle),v=d.Perp();
            for(int j=0;j<n;j++)
            {
                const float u=2.f*j/(n-1)-1;
                const float wobble=std::sin(f*.42f+j*2.7f);
                const P a=p+v*(u*width*.59f),b=a+d*(length*.45f)+v*(wobble*width*.45f);
                const P c=a+d*(length*(1-.41f*std::abs(u)+.15f*wobble))+v*(.37f*width*std::sin(f*.33f+j));
                Ribbon(a,b,c,width*.87f,Scarlet.Fade(.63f*opacity),Amber.Fade(.91f*opacity),1,0,8);
                Blade(a,a+(c-a)*.68f,width*.4f,Amber.Fade(.54f*opacity),Gold.Fade(.84f*opacity));
            }
            Glow(p,width*1.84f,width*1.5f,Orange.Fade(opacity*.62f));
        }
        void SunArt()
        {
            const Art a=cue.style;
            if(a==Art::Seed || a==Art::Ascent)
            {
                const float ang=a==Art::Ascent?-.7854f:0.f;
                const P d=Axis(ang);
                Flame(d*(-10),ang+3.14159f,36+Sat(f/52)*75,23,.9f,4);
                Seal({},42,40,f*.12f,Orange,Gold,10);
                Disc({},29,Gold,Orange,19);Disc({},19,Pearl,Gold);
                for(int j=0;j<6;j++)
                {
                    const P ray=Axis(f*.16f+Turn*j/6);
                    Ribbon(ray*24,ray*51+ray.Perp()*17,ray*32+ray.Perp()*39,6,Orange.Fade(.46f),Gold,1,0,6);
                }
                Glow({},51,51,Amber.Fade(.57f));
            }
            if(a==Art::Meridian || a==Art::Rush)
            {
                const bool laser=a==Art::Meridian;
                const float trail=laser?63+Sat(f/5)*198:236;
                const float width=laser?23:52;
                for(int j=0;j<9;++j)
                {
                    const float h=width*std::sin(j*2.69f+f*.37f);
                    Blade({-trail*Sample(j),h},{37+16*Sample(j+8),h*.46f},2+j%4,Orange.Fade(.05f),Gold);
                }
                Blade({-trail,0},{laser?86.f:52.f,0},width*1.55f,Scarlet.Fade(.34f),Amber,.81f);
                Edge({-trail,0},{laser?82.f:32.f,0},1,10,Orange.Fade(.06f),Pearl);
                Glow({-58,0},160,width*1.25f,Amber.Fade(.51f));
                Orbit({-43,0},14,width*1.63f,f*.44f,5.7f,3.5f,Gold,.19f);
                if(!laser)Orbit({-126,0},25,81,-f*.22f,5.8f,5.6f,Amber,.23f);
            }
            if(a==Art::Wave)
            {
                Flame({-4,23},-2.13f,93,34,.93f);
                Ribbon({-131,38},{51,62},{64,-49},27,Scarlet,Gold);
                Blade({-135,42},{82,42},9,Orange.Fade(.14f),Gold);
                Comets({-18,-1},10,79,f,Amber,Gold,.76f,.68f);
            }
            if(a==Art::Focus || a==Art::Prayer)
            {
                const bool prayer=a==Art::Prayer;
                const float t=Sat(f/(prayer?27:20)),alpha=1-Ease((t-.54f)/.46f);
                const P p{prayer?45.f:12.f,-136};
                const float r=prayer?27+31*std::sin(t*3.14f):34+67*Out(t);
                Seal(p,r*(prayer?.84f:.41f),r,f*.091f,Orange.Fade(alpha),Gold.Fade(alpha),10);
                for(int i=0;i<10;i++)
                {
                    const P d=Axis(f*.1f+Turn*i/10);
                    const P v=p+P{d.x*r*(prayer?.84f:.41f),d.y*r};
                    const bool lit=i<cue.variant;
                    Disc(v,lit?5.8f:3,Gold.Fade(alpha),lit?Orange.Fade(alpha):Abyss.Fade(alpha),8);
                    if(lit)Glow(v,12,12,Gold.Fade(alpha*.58f),0,8);
                }
                Flare(p,41,0,Gold,alpha*Ease(t*3));
            }
            if(a==Art::Comet)
            {
                Flame({0,-21},-1.57f,112,38,.89f);
                for(int i=0;i<4;++i)
                    Blade({i*24.f-36,-212},{i*19.f-28,-17},4,Amber.Fade(.02f),Gold);
                Flare({0,-16},43,0,Orange,.92f);
            }
            if(a==Art::Phoenix)
            {
                const P palm{74,-203};
                const float value=1-Ease((f-11)/10);
                Flame(palm,1.88f,146,32,value);
                Ribbon({-38,-29},{149,-44},{57,-271},34*value,Orange.Fade(.25f*value),Gold.Fade(value));
                Flare(palm,43,.3f,Amber,value);
            }
        }
        void Nova()
        {
            const bool super=cue.style==Art::Suns;
            const float t=Sat(f/(super?41:25)),a=1-Ease((t-.38f)/.62f),r=Out((f+1)/11);
            const P p=super?P{166,-134}:P{0,-106};
            const float size=super?150:210;
            for(int i=0;i<10;i++)
            {
                const float angle=Turn*i/10+.38f*t;
                const P d=Axis(angle);
                const float collapse=super?Ease((t-.16f)/.48f):0.f;
                const P orb=p+P{d.x,d.y*.74f}*(size*(.52f+.49f*r-.87f*collapse));
                const float radius=super?15+7*std::sin(3*t):7;
                Blade(orb+d*48,p,9,Orange.Fade(0),Amber.Fade(.55f*a));
                Glow(orb,radius*2.6f,radius*2.6f,Orange.Fade(.68f*a));
                Disc(orb,radius,Gold.Fade(a),Orange.Fade(a));
                Disc(orb,radius*.61f,Pearl.Fade(a),Gold.Fade(a));
                if(super)
                {
                    const P drop=orb+P{44,-300};
                    Blade(drop,orb,14*a,Scarlet.Fade(.03f),Amber.Fade(.86f*a),.84f);
                    Edge(drop,orb,.03f,2.3f,Gold.Fade(0),Gold.Fade(a));
                }
            }
            Seal(p,size*r,size*r*.74f,t*.38f,Orange.Fade(a),Gold.Fade(a),10);
            Orbit(p,size*(r+.18f),size*r*.86f,-t*2,5.97f,6,Gold.Fade(a),.16f,36);
            Comets(p,25,size*1.2f,f,Amber,Gold,a,.84f);
            if(super)
            {
                Flame(p+P{0,112},-1.47f,287,67,.69f*a,8);
                Glow(p,144,113,Orange.Fade(.48f*a));
            }
            Flare(p,133,.07f,Gold,a*(super?.68f:1));
        }

        // Mule: piston clamps, rotating segmented armour and coolant arcs.
        void Gear(P p,float rx,float ry,float u,int count,Color body,Color trim)
        {
            for(int i=0;i<count;i++)
            {
                const float a=Turn*i/count+u;
                auto at=[&](float d,float radius)
                {
                    const P v=Axis(a+d*Turn/count);
                    return p+P{rx*v.x,ry*v.y}*radius;
                };
                const P l=at(.12f,.85f),r=at(.88f,.85f),b=at(.86f,1),c=at(.14f,1);
                Quad(l,r,b,c,body,body,trim,body);
                Edge(b,c,1.8f,1.8f,trim,trim);
                Edge(at(.23f,1.04f),at(.77f,1.04f),1,1,trim,body);
            }
        }

        void Machine()
        {
            const Art a=cue.style;
            if(a==Art::Jet)
            {
                const float power=Ease((f+1)/4.f),phase=f*.67f+2*cue.variant;
                const float angle=cue.dx+(cue.variant?.06f:-.06f);
                const P d=Axis(angle);
                const float reach=(91+11*std::sin(phase)+f*4)*power;
                Flame({},angle,reach,19*power,power,4);
                Blade(d*(-2),d*(reach*.72f),19*power,Jade.Fade(power),Ice.Fade(power),.26f);
                Edge({},d*reach,6*power,.1f,Pearl.Fade(power),Jade.Fade(0));
                Orbit({},15*power,5*power,phase,Turn,2,Ice.Fade(power),angle+1.5708f,14);
                Glow({},26,23,Jade.Fade(.52f*power));
                return;
            }
            if(a==Art::Plate || a==Art::Field)
            {
                const bool flying=a==Art::Plate;
                const float t=std::sin(f*.12f);
                for(int s:{-1,1})
                {
                    const P shoulder{8,58.f*s},tip{-23,111.f*s};
                    Blade({1,8.f*s},tip,17,Steel,Jade,.58f);
                    Edge(shoulder,tip,3,1,Ice,Pearl);
                    Edge(shoulder,{-11,71.f*s},4,1,Jade,Ice);
                    if(flying)
                    {
                        Blade({-144,s*83.f},shoulder,8,Blue.Fade(.04f),Ice);
                        ArcFlash({-96,s*66.f},shoulder,21,2,Jade,55+s);
                    }
                }
                for(int row=-4;row<=4;row++)
                {
                    const float z=row*23.5f;
                    const float power=Sq(.5f+.5f*std::cos(f*.18f-row*.83f));
                    const P p{12-.0025f*z*z,z};
                    for(int i=0;i<6;i++)
                    {
                        auto node=[&](int j){const P d=Axis(j*Turn/6);return p+P{10*d.x,13*d.y};};
                        Edge(node(i),node(i+1),1.5f,1.22f,Jade.Fade(.32f+power*.6f),Ice.Fade(.39f+power*.55f));
                    }
                    Gem(p,3+power*3,1.57f,Steel,Jade.Fade(.6f+power*.4f));
                }
                Glow({8,t*88},29,37,Jade.Fade(.46f));
                return;
            }
            if(a==Art::Grip || a==Art::Suplex || a==Art::Driver)
            {
                const bool clamp=a!=Art::Grip;
                const float r=clamp?36:48-19*Out(f/12);
                Gear({},r,r,f*(clamp?.113f:-.065f),6,Steel.Fade(.7f),Jade);
                for(int s:{-1,1})
                {
                    const P p{(r+5)*s,0};
                    Blade(p+P{s*28.f,-6},p,9,Steel,Jade);
                    Edge(p+P{0,-11},p+P{0,11},2,2,Ice,Pearl);
                    if(clamp && f<6)ArcFlash(p,{s*6.f,0},17,1.7f,Jade,s+63);
                }
                if(a==Art::Suplex)
                {
                    Orbit({cue.dx,cue.dy},136,137,2.61f+f*.122f,1.92f,12,Ice.Fade(.48f),.3f);
                    Orbit({cue.dx,cue.dy},147,149,2.62f+f*.122f,1.56f,3,Jade,.3f);
                }
                if(a==Art::Driver && f>=7)
                {
                    for(int i=0;i<5;i++)
                    {
                        const P p{(i-2)*37.f,51};
                        Blade(p+P{-57,-224},p,5*Ease((f-6)/5),Blue.Fade(0),Ice.Fade(Ease((f-6)/5)));
                    }
                }
                if(a==Art::Grip && cue.variant==1)
                    for(int j=0;j<6;j++)Blade({-172.f-j*6,-36.f+16*j},{-21,-21.f+j*9},5,Jade.Fade(0),Ice);
            }
            if(a==Art::Crater || a==Art::Core)
            {
                const bool core=a==Art::Core;
                const float t=Sat(f/(core?41:23)),alpha=1-Ease((t-.4f)/.6f),r=Out((f+1)/(core?15:10));
                const P p{0,core?-120.f:-5.f};
                const float radius=(core?305:cue.variant?190:157)*r;
                Gear(p,radius,radius*(core?.71f:.16f),t,16,Steel.Fade(.63f*alpha),Jade.Fade(alpha));
                for(int j=0;j<16;j++)
                {
                    const P d=Axis(core?Turn*j/16:-(j+.5f)*Turn/32);
                    const P ray{d.x,d.y*(core?.74f:.58f)};
                    const P q=p+ray*radius;
                    Blade(p+ray*radius*.18f,q+ray*58,17*alpha,Copper.Fade(.05f),Gold.Fade(alpha),.69f);
                    if(j%2==0) ArcFlash(q,p+ray*(radius*.45f),41,3.4f*alpha,Jade.Fade(alpha),220+11*j);
                    const P scrap=ray.Perp()*8*alpha;
                    Tri(q-scrap,q+scrap,q+ray*28,Steel.Fade(alpha),Copper.Fade(alpha),Gold.Fade(alpha));
                }
                if(core)
                {
                    Gear(p,123,123,-f*.083f,12,Copper.Fade(.72f*alpha),Gold.Fade(alpha));
                    Orbit(p,335*r,89*r,f*.08f,5.8f,8,Jade.Fade(alpha),-.13f,38);
                    Glow(p,271,144,Orange.Fade(.57f*alpha));
                    for(int j=-2;j<=2;j++)
                    {
                        const P valve{j*63.f,-5};
                        Flame(valve,-1.57f+.16f*j,267-41*std::abs(j),29,alpha*.82f,4);
                    }
                }
                Flare(p,core?165:91,.03f,Ice,alpha);
            }
        }

        // Ludora: faceted violet spears and silver marionette thread.
        void Witch()
        {
            const Art a=cue.style;
            if(a>=Art::Dusk && a<=Art::Plunge)
            {
                const P d=Axis(a==Art::Dusk?1.5708f:a==Art::Briar?-1.5708f:a==Art::Plunge?.826f:0);
                const P n=d.Perp(),point=d*98,root=d*(-85);
                for(int s:{-1,1})
                {
                    const P h=d*35+n*(s*15.f),v=d*(-19)+n*(s*6.f);
                    Quad(root,v,h,point,Abyss,Iris,Orchid,Lilac);
                    Edge(point,h,.3f,2,Pearl,Lilac);
                    Edge(h,v,1.5f,.7f,Orchid,Iris);
                    Blade(h,d*4+n*(s*27.f),6,Iris,Lilac);
                    Ribbon(d*(-158)+n*(s*26.f),d*(-53)+n*(-s*(38+8*std::sin(f*.31f))),d*39,9,Iris.Fade(.11f),Lilac);
                }
                Blade(root,point,7,Orchid,Pearl,.71f);
                Gem(d*33,10,1.57f,Orchid,Pearl);
                Glow(d*32,35,29,Orchid.Fade(.41f));
                return;
            }
            if(a==Art::Thread)
            {
                const float t=Sat(f/27),opacity=1-Ease((t-.48f)/.52f);
                const P puppet{cue.dx,cue.dy};
                const P spool{0,-106};
                const P bend={puppet.x*.5f,-173-std::abs(puppet.x)*.23f};
                Ribbon(spool,bend,puppet,3.7f*opacity,Iris.Fade(.14f),Lilac.Fade(.81f*opacity));
                const P knot=Bezier(spool,bend,puppet,Out(t));
                Gem(knot,6*opacity,1.57f,Pearl,Orchid);
                Seal(puppet,39,9,f*.065f,Iris.Fade(opacity),Lilac.Fade(opacity),6);
                return;
            }
            const bool axe=a==Art::Axe;
            const float t=Sat(f/(axe?28:23)),alpha=1-Ease((t-.31f)/.69f);
            const float h=Out((f+1)/9),back=Ease((t-.27f)/.73f);
            const P q{axe?94.f:81.f,axe?-103.f:-32.f};
            Seal(q,axe?113:131,axe?126:28,-t*1.41f,Iris.Fade(alpha),Lilac.Fade(alpha),12);
            for(int s:{-1,1})
            {
                const P start=axe?P{-69.f+s*13,-172}:P{-22,-12+s*18.f};
                const P bend=axe?P{146,-391+s*39.f}:P{72,5-s*65.f};
                const P end=axe?P{149.f+s*17,-2}:P{211,-31+s*21.f};
                Ribbon(start,bend,end,42*alpha,Iris.Fade(.47f),Orchid.Fade(alpha),h,back);
                Ribbon(start+P{0,-7},bend,end,9*alpha,Orchid.Fade(.31f),Pearl.Fade(alpha),h,back);
            }
            for(int j=0;j<7;j++)
            {
                const P lock{q.x+(j-3)*32.f,-16-27*std::cos(f*.066f+j)};
                Edge(lock+P{18,-338},lock,.3f,1.7f,Lilac.Fade(0),Lilac.Fade(alpha*.85f));
                Gem(lock,9*alpha,1.57f,Iris.Fade(alpha),Lilac.Fade(alpha));
                if(axe)Blade(lock,lock+P{3,-124},12*alpha,Iris.Fade(.11f),Orchid.Fade(alpha));
            }
            Comets(q,22,137,f,Orchid,Lilac,alpha,axe?1.f:.4f);
            Flare(q,72,axe?1.23f:.07f,Lilac,alpha);
        }

        // David: stained glass, paired gold-edged beams and linked chains.
        void Cross(P p,float r,float angle,float a)
        {
            const P d=Axis(angle),n=d.Perp();
            auto bar=[&](P b,P c)
            {
                Edge(b,c,r*.27f,r*.27f,Honey.Fade(a),Honey.Fade(a));
                Edge(b,c,r*.15f,r*.15f,Ivory.Fade(a),Pearl.Fade(a));
                Gem(c,r*.19f,angle,Amber.Fade(a),Pearl.Fade(a));
            };
            bar(p-d*r,p+d*r);
            bar(p-d*(r*.19f)-n*(r*.72f),p-d*(r*.19f)+n*(r*.72f));
            Glow(p,r*1.31f,r*1.31f,Honey.Fade(.31f*a));
        }
        void Chain(P a,P b,float t,float alpha)
        {
            const P d=b-a;
            const float angle=std::atan2(d.y,d.x);
            for(int j=0;j<13;j++)
            {
                const float u=(j+.5f)/13;
                const float opacity=Ease((t-u)*12+.5f)*alpha;
                if(opacity<.001f)continue;
                const P p=a+d*u;
                const float h=j%2?2.1f:5;
                Orbit(p,8,h,.02f,Turn,3.6f,Amber.Fade(opacity),angle,9);
                Orbit(p,8,h,3.11f,Turn,2.7f,Ivory.Fade(opacity),angle,9);
            }
        }
        void Faith()
        {
            const Art a=cue.style;
            if(a==Art::Cross || a==Art::Sanctuary)
            {
                const bool sweep=a==Art::Sanctuary;
                const bool diagonal=(a==Art::Cross && cue.variant==1);
                for(int j=1;j<=10;++j)
                {
                    const float tick=f-1;
                    auto sample=[&](float lag)
                    {
                        return sweep?P{140*(std::cos((tick-lag)*.105f)-std::cos(tick*.105f)),
                            92*(std::sin(tick*.105f)-std::sin((tick-lag)*.105f))}:
                            diagonal?P{-lag*11,-lag*11}:P{-lag*14,0};
                    };
                    if(f<j)break;
                    const float v=1-j*.089f;
                    Edge(sample(j),sample(j-1),1+6*v,2+6*v,Sky.Fade(.08f*v),Gold.Fade(.74f*v));
                    if(j%3==1)Gem(sample(j),6*v,1.57f,Sky.Fade(v),Ivory.Fade(v));
                }
                Seal({},48,48,-f*.037f,Sky.Fade(.78f),Gold,8);
                Cross({},42,1.57f+f*(sweep?.036f:.121f),1);
                return;
            }
            if(a==Art::Pyre)
            {
                const float pulse=1-Ease(std::fmod(f,30.f)/18);
                const P p{0,58};
                Seal(p,73,15,f*.03f,Gold,Honey,8);
                for(int j=-2;j<=2;++j)
                {
                    const P low=p+P{j*25.f,0};
                    const float l=94-19*std::abs(j)+pulse*55+17*std::cos(j+f*.32f);
                    Ribbon(low,low+P{21*std::cos(j+f*.28f),-.55f*l},low+P{0,-l},31,Honey.Fade(.39f),Ivory,1,0,8);
                    Edge(low,low+P{0,-l},5,.2f,Gold,Ivory.Fade(.06f));
                }
                Glow({},64,77,Honey.Fade(.39f+.23f*pulse));
                Cross({0,-28-14*pulse},18,1.57f,.65f+.25f*pulse);
                return;
            }
            if(a==Art::Bound)
            {
                const float opacity=.66f+.24f*std::cos(f*.14f);
                Chain({-63,55},{66,-60},1,opacity);
                Chain({67,55},{-66,-60},1,opacity);
                Cross({},19,1.57f,opacity);
                return;
            }
            if(a==Art::Penance)
            {
                // Taekwondo golden axe-kick dive arc + sacred heel flare
                const bool diving = cue.dx > 0.5f;
                const float alpha = diving ? .95f : Sat((f + 2) / 10.f);
                if (!diving)
                {
                    // Flip-up windup golden halo around David's raised heel
                    const P heel{24,-196};
                    Seal(heel,38,14,f*.12f,Sky.Fade(.75f*alpha),Gold.Fade(alpha),8);
                    Flare(heel,34,0,Gold,alpha);
                }
                else
                {
                    // Blazing diagonal downward Taekwondo axe-kick streak + holy cross sparks
                    Ribbon({-78,-214},{16,-142},{78,-36},30*alpha,Sky.Fade(.26f*alpha),Gold.Fade(alpha),1,0,9);
                    Blade({-86,-222},{82,-32},5.5f,Ivory.Fade(.92f*alpha),Gold.Fade(alpha));
                    for(int i=0;i<3;++i)
                    {
                        const float u=i*.34f;
                        Gem({-54+u*120,-188+u*140},7*alpha,1.57f,Sky.Fade(alpha),Ivory.Fade(alpha));
                    }
                    Cross({72,-44},24,1.57f+f*.18f,alpha);
                    Flare({72,-44},42,0,Gold,.92f*alpha);
                }
                return;
            }
            const bool heal=a==Art::Heal;
            const float t=Sat(f/(heal?30:41)),A=1-Ease((t-.57f)/.43f),h=Out((f+1)/12);
            const P p{heal?0.f:241.f,-4};
            const float w=heal?70:230;
            Seal(p,w*h,w*h*.17f,f*.043f,Honey.Fade(A),Ivory.Fade(A),12);
            for(int i=-2;i<=2;i++)
            {
                const P foot=p+P{w*.41f*i,0},top=foot+P{19,-496};
                const float size=heal?8:19;
                Quad(foot-P{size,0},foot+P{size,0},top+P{size*2,0},top-P{size*2,0},Honey.Fade(.28f*A),Ivory.Fade(.17f*A),
                     Ivory.Fade(0),Gold.Fade(.045f*A));
                Edge(foot,top,3,.1f,Gold.Fade(A),Ivory.Fade(0));
                Gem(foot+P{0,-std::fmod(23.f*i+79+f*6,242.f)},7,1.57f,Gold.Fade(A),Pearl.Fade(A));
                if(!heal)
                    Chain(foot,foot+P{-105*i*.31f,-137-18*std::cos(i*3.f)},h,A);
            }
            if(heal)
            {
                const P halo{0,-250+13*std::cos(t*5)};
                Seal(halo,59,11,-f*.06f,Sky.Fade(A),Gold.Fade(A),8);
                for(int s:{-1,1})for(int i=0;i<5;i++)
                {
                    const P from{float(s*31),-103.f+i*6};
                    Ribbon(from,{s*(89.f+i*8),-106.f-i*4},{s*(101.f-i*8),-231.f+i*26},
                        12*A,Sky.Fade(.13f*A),Ivory.Fade(A),h,0,9);
                }
                Cross(halo+P{0,-28},22,1.57f,A);
            }
            else
            {
                const P head=p+P{0,-165};
                Seal(head,107,107,t*.43f,Sky.Fade(A),Amber.Fade(A),12);
                Cross(head,94,1.57f,A);
                for(int j=0;j<12;++j)
                {
                    const P d=Axis(j*Turn/12);
                    Blade(head+d*107,head+d*169,17*A,Sky.Fade(.06f*A),Ivory.Fade(A));
                }
                Flare(head,95,0,Gold,.61f*A);
            }
            Glow(p+P{0,-99},w*1.2f,175,Honey.Fade(.22f*A));
        }
        // A restrained intake follows the cast until the actual shot takes over.
        // Duskfall is spawned above the view, so its sign stays on the ground.
        void DrawIn()
        {
            const Art a=Art(cue.variant);
            const bool rain=a==Art::Dusk, family=a>=Art::Cat && a<=Art::Rat;
            const bool low=family || a==Art::Briar || a==Art::Pyre;
            const Color tint=Signature(a),lip=cue.empowered?Gold:Mix(tint,Pearl,.77f);
            const float t=Sat(cue.dx),open=Ease(t),alpha=.25f+.75f*open;
            if(rain)
            {
                const float r=28+19*Out(t);
                Seal({},r,r*.27f,-f*.06f,Orchid.Fade(alpha),Lilac.Fade(alpha),6);
                for(int i=-1;i<=1;i++)
                {
                    const P v{i*24.f,-13+5*std::sin(f*.33f+i)};
                    Edge(v,v+P{0,-301},1.2f,0,Lilac.Fade(.71f*alpha),Iris.Fade(0));
                    Blade(v+P{0,-33},v,9*alpha,Iris.Fade(.23f*alpha),Lilac.Fade(alpha));
                }
                return;
            }
            const float r=14+32*(1-open);
            const P center=low?P{0,7}:P{};
            const int count=family?3:6;
            for(int i=0;i<count;i++)
            {
                const P d=Axis(Turn*i/count+f*.116f);
                const P q=center+P{d.x*r,d.y*r*(low?.46f:1.f)};
                if(family) Flight(q,7*alpha,f*.5f+i,Obsidian().Fade(alpha),tint.Fade(alpha));
                else if(a<=Art::Rat)Gem(q,5*alpha,f*.13f,tint.Fade(alpha),lip.Fade(alpha));
                else if(a<=Art::Wave)Disc(q,3*alpha,lip.Fade(alpha),tint.Fade(alpha),6);
                else if(a<=Art::Plunge)Blade(q+d*11,q-d*6,7*alpha,Iris.Fade(alpha),Lilac.Fade(alpha));
                else Cross(q,5*alpha,1.57f,alpha);
                Edge(q+d*12,q,.2f,2,tint.Fade(0),lip.Fade(.83f*alpha));
            }
            Glow(center,24,21,tint.Fade(.44f*alpha));
            Flare(center,18*open,0,lip,alpha);
        }
        // Small fragments leave the contact. When a move is blocked their
        // cone points back toward the attacker, away from the cyan guard ink.
        void Splinters()
        {
            const bool block=cue.style==Art::Deflect;
            const int who=cue.variant,count=block?7:11;
            const float age=Sat(f/(block?15:21)),k=1-Ease((age-.28f)/.72f);
            const float amp=(block?.68f:1.f)*(cue.empowered?1.25f:1.f);
            for(int j=0;j<count;j++)
            {
                const float t=Sat((age-.085f*Sample(j+35))*1.12f);
                const float a=Ease(t*8)*k;
                if(a<.01f)continue;
                const float arc=block?2.14f:3.93f;
                const float angle=(j/(count-1.f)-.5f)*arc-.28f+.29f*(Sample(j+20)-.5f);
                const P d=Axis(angle);
                const float dist=amp*(70+95*Sample(j));
                const float grav=(who==0 || who==4)?-42.f:45.f;
                const P q=d*(15+dist*Out(t))+P{0,grav*t*t};
                const float r=amp*(5+7*Sample(j+12))*a;
                if(who==0)
                {
                    if(j%3==0) Flight(q,r,f*.61f+j,Obsidian().Fade(a),Ruby.Fade(a));
                    else Blade(q-d*r*2,q+d*r,r,Garnet.Fade(a),cue.empowered?Gold.Fade(a):Blush.Fade(a));
                }
                else if(who==1)
                {
                    Ribbon(q-d*r*4,q+d.Perp()*(r*std::sin(f*.68f+j)),q+d*r*.75f,r,Scarlet.Fade(.31f*a),Gold.Fade(a),1,0,6);
                    Disc(q,r*.33f,Pearl.Fade(a),Amber.Fade(a),6);
                }
                else if(who==2)
                {
                    const P v=Axis(j+f*.39f)*(r*.49f),u=v.Perp();
                    Quad(q-v-u,q+v-u,q+v+u,q-v+u,Steel.Fade(a),Copper.Fade(a),Steel.Fade(a),Jade.Fade(a));
                    Edge(q-v-u,q-v+u,1,1,Jade.Fade(a),Pearl.Fade(a));
                    Edge(q-d*r*3,q,.1f,2,Copper.Fade(0),Gold.Fade(a));
                }
                else if(who==3)
                {
                    Gem(q,r*1.32f,f*.24f+j,Iris.Fade(a),Lilac.Fade(a));
                    Edge(q-d*(r*4),q,.25f,1.3f,Iris.Fade(0),Orchid.Fade(a));
                }
                else if(who==5)
                {
                    const P v=Axis(angle+.14f*std::sin(j+f*.31f));
                    const Color glint=j%4==1 && !block?Ruby:Ice;
                    Blade(q-v*r*2.8f,q+v*r*.85f,r*.57f,Steel.Fade(a),glint.Fade(a));
                    Edge(q-v*r*4,q+v*r,.1f,1.5f,glint.Fade(0),Pearl.Fade(a));
                    if(j%4==0)Cross(q,r*.8f,angle,a);
                }
                else
                {
                    const P v=Axis(angle-.64f+.33f*std::cos(j+f*.17f));
                    Blade(q-v*r*1.6f,q+v*r,r,Sky.Fade(.46f*a),Ivory.Fade(a));
                    Edge(q-v*r*2,q+v*r,.8f,0,Honey.Fade(a),Ivory.Fade(a));
                    if(j%3==1)Cross(q,r*.62f,1.57f,a);
                }
            }
        }
        void Curtain()
        {
            // A different moving crest behind each hand-painted cut-in.
            const int who=cue.variant;
            const float reveal=Out((f+1)/12),a=.78f*cue.alpha;
            const float r=221+64*reveal;
            const Color accent=(who==0?Ruby:who==1?Orange:who==2?Jade:who==3?Orchid:who==5?Sky:Honey).Fade(a);
            const Color foil=(who==0?Blush:who==1?Gold:who==2?Ice:who==3?Lilac:who==5?Ice:Ivory).Fade(a);
            if(who==2) Gear({},r,r,f*.04f,24,Steel,accent);
            else Seal({},r,r,-.03f*f,accent,foil,who==1?10:12);
            for(int j=0;j<12;++j)
            {
                const float u=Turn*j/12+f*.018f;
                const P d=Axis(u),q=d*(r+41);
                if(who==0)Flight(q,29+23*Sample(j),f*.46f+j,Obsidian(),accent);
                else if(who==1)Disc(q,19,Gold,Orange);
                else if(who==2)Blade(q,d*(r+104),32,Steel,accent);
                else if(who==3)Gem(q,47,u,accent,foil);
                else if(who==5)Blade(q-d*54,q+d*46,23,Steel,Ice);
                else Cross(q,25,u,a);
                Blade(d*(r-41),d*(r+379),15*reveal,accent.Fade(.48f),foil.Fade(.67f));
            }
            Comets({},32,457,f,accent,foil,a);
        }
        // The eye is fixed to the drawn visor. Only the travelling hot spot
        // and the shutters on the shoulder move. No scale or head bob.
        void Sentinel()
        {
            const float u=std::fmod(f,210.f);
            const float scan=Ease((u-38)/28)*(1-Ease((u-124)/32));
            const P n=Axis(.33f);
            const P pupil=n*(-4.3f+scan*8.8f);
            const float spark=Sq(std::sin(scan*3.141593f));
            const Color tone=cue.empowered?Ice:Amber;
            Glow({},12.2f,5,tone.Fade(.32f),.31f);
            Edge(n*(-6.2f),n*5.3f,.82f,1.5f,tone.Fade(.15f),tone.Fade(.81f),true);
            Glow(pupil,5,3,Gold.Fade(.48f+.39f*spark));
            Flare(pupil,3.1f+4.1f*spark,-.1f,Pearl,.25f+.47f*spark);
            if(!cue.variant)return;
            const float open=Ease((u-108)/8)*(1-Ease((u-138)/9));
            for(int i=0;i<3;++i)
            {
                const P at{-54+4.4f*i,21.7f+.9f*i};
                Edge(at,at+P{-2.8f,3.3f},1.15f,1.35f,Copper.Fade(.31f+.5f*open),Gold.Fade(.58f*open),true);
            }
            if(u<106 || u>195)return;
            for(int i=0;i<7;++i)
            {
                const float p=Sat((u-108-i*3)/61);
                const float alpha=Ease(p*7)*(1-Ease((p-.2f)/.8f));
                if(alpha<.002f)continue;
                const P root{-53,23};
                const P q=root+P{-63-32*Sample(i+1),-7+13*Sample(i+7)};
                const P h=root+P{-50-17*Sample(i+11),-78-27*Sample(i+29)};
                const P center=Bezier(root,q,h,p);
                const P wake=Bezier(root,q,h,Sat(p-.23f));
                const P bend=(center+wake)*.5f+P{-9*std::sin(7*p+i),-5};
                Ribbon(wake,bend,center,(7+19*p)*alpha,Steel.Fade(.04f*alpha),Ice.Fade(.21f*alpha),1,0,8);
                Glow(center,8+15*p,5+19*p,Ice.Fade(alpha*.078f),p*.51f,10);
            }
        }

        void Marionette()
        {
            const int slot=cue.variant;
            const Color thread=slot==0?Color{1,.24f,.52f,1}:slot==1?Lilac:Orchid;
            if(cue.style==Art::Talon)
            {
                // Three alternating cuts. Follow the full-size claw, taper
                // to the outside of the hit area and clear the next swing.
                const P aim=cue.empowered?P{.65f,-.76f}:Axis(slot==0?-.49f:slot==1?.65f:-.09f);
                const P side=aim.Perp();
                const float t=Sat(f/8),sweep=Out((f+1)/5),tail=Ease((f-2)/6),a=1-Ease((t-.42f)/.58f);
                const float size=cue.dx*.91f;
                for(int j=-1;j<=1;++j)
                {
                    const P c=side*(j*14.f);
                    const P n=c-aim*size+side*25;
                    const P d=c+aim*(size*(j==0?1:.87f))+side*10;
                    const P control=c-side*52;
                    Ribbon(n,control,d,(j?8.f:15.f)*a,Obsidian().Fade(.72f*a),Orchid.Fade(a),sweep,tail,12);
                    const P cut=Bezier(n,control,d,sweep);
                    Edge(Bezier(n,control,d,Sat(sweep-.12f)),cut,1.9f,.12f,Lilac.Fade(.78f*a),Pearl.Fade(a),true);
                    Gem(cut,3.8f*a,-.9f,Orchid.Fade(a),Lilac.Fade(a));
                }
                return;
            }
            if(cue.style==Art::Echo)
            {
                // Keep the one-tick pulse visible as a fading afterimage.
                const float q=Sat(f/7),a=1-Ease(q);
                const float r=cue.dx*(.28f+.72f*Out(q));
                const Color rose{1,.18f,.52f,1};
                for(int j=0;j<2;++j)
                    Orbit({},r,r*(j?.51f:.73f),f*.14f+j*3.14f,3.6f,1.8f*a,rose.Fade(a),-.18f,16);
                for(int j=0;j<6;j++)
                {
                    const P d=Axis(j*Turn/6+.15f*q);
                    const P p{d.x*r,d.y*r*.69f};
                    Gem(p,(j%2?3.1f:5.3f)*a,1.6f,Lilac.Fade(a),rose.Fade(a));
                }
                Glow({},r,r*.68f,rose.Fade(.22f*a),0,16);
                return;
            }
            if(cue.style==Art::String)
            {
                // The bow in the line follows distance between wrist and
                // shadow. A travelling knot makes the command legible.
                const P b{cue.dx,cue.dy};
                const float dip=24+std::abs(b.x)*.115f+6*std::sin(f*.078f+slot);
                const P mid=b*.5f+P{4.f*(slot-1),dip};
                P last{};
                for(int i=1;i<=18;i++)
                {
                    const float t=i/18.f;
                    const P q=Bezier({},mid,b,t);
                    const float a=.51f-.24f*std::sin(t*3.141593f);
                    Edge(last,q,1.18f,1.06f,thread.Fade(a),Lilac.Fade(a),true);
                    last=q;
                }
                const float beat=.5f+.5f*std::sin(.104f*f+slot*1.21f);
                const float cut=3.5f+.6f*beat;
                for(int j:{-1,1})
                {
                    const P side=b+P{j*cut,0};
                    Edge(b+P{0,-cut*1.62f},side,.72f,1.06f,thread,Lilac,true);
                    Edge(side,b+P{0,cut*1.62f},1.06f,.72f,Lilac,thread,true);
                }
                Gem(b,2.35f,1.57f,Pearl,thread);
                Glow(b,10,10,thread.Fade(.17f+.24f*beat));
                const float t=std::fmod(f*.028f+slot*.32f,1.f);
                const P dot=Bezier({},mid,b,t);
                Gem(dot,3.3f,1.57f,Pearl,thread);
                Glow(dot,9,8,thread.Fade(.51f));
                Glow({},10,9,thread.Fade(.5f));
                return;
            }
            const float w=slot==0?27.f:slot==1?42.f:97.f;
            const float strength=cue.empowered?1.f:.46f;
            const Color dark=Obsidian();
            // Pools of ink lift into curved, thin tongues. A moving edge
            // catches the light just before each tip turns into a mote.
            Glow({0,-3},w*1.14f,8,Iris.Fade(.13f*strength),0,14);
            for(int i=0;i<(slot==2?7:4);i++)
            {
                const int seed=i+31*slot;
                const float t=std::fmod(f*(.009f+.004f*Sample(seed))+Sample(17+seed),1.f);
                const float a=Ease(t*6)*(1-Ease((t-.33f)/.67f))*strength;
                if(a<.012f)continue;
                const float x=(Sample(51+seed)*2-1)*w;
                const float h=8+(28+9*slot+17*Sample(314+seed))*t;
                const float dir=i%2?1.f:-1.f;
                const float lift=Ease((t-.34f)/.66f);
                const P root{x-9*lift,-2-h*.67f*lift};
                const P bend{x+14*dir*(1-.7f*lift)-7*t,-h*(.34f+.57f*lift)};
                const P tip{x-13*t+dir*6*std::sin(t*5+seed),-h};
                const P knot=Bezier(root,bend,tip,.63f);
                const float size=(4+4*Sample(78+seed))*a;
                Ribbon(root,bend,tip,size,dark.Fade(.68f*a),Iris.Fade(.32f*a),1,0,6);
                Edge(knot,tip,.88f*a,0,thread.Fade(.53f*a),Lilac.Fade(.06f*a),true);
                Gem(tip+P{0,-2},2.7f*a,1.68f,Lilac.Fade(a*.88f),thread.Fade(a));
            }
        }

        // Screen-local fingertip and toe trajectories in world units.
        // Stagger a pair of fine silver filaments around the violet edge.
        void Lace()
        {
            struct Stroke { P from,bend,to; float width; };
            static constexpr Stroke paths[]={
                {{26,-164},{57,-186},{85,-184},7},
                {{23,-79},{69,-58},{122,-68},7},
                {{36,-85},{111,-92},{143,-171},13},
                {{16,-61},{58,-6},{141,-15},14},
                {{38,-257},{127,-261},{132,-174},23},
                {{12,-129},{93,-201},{168,-181},19},
                {{58,-76},{104,-174},{99,-254},19},
                {{69,-103},{162,-166},{103,-236},23},
                {{25,-143},{63,-167},{97,-165},7},
                {{26,-83},{94,-158},{146,-141},14},
                {{-12,-202},{128,-189},{122,-88},22},
                {{-17,-144},{-107,-119},{-130,-44},21}};
            const auto& s=paths[cue.variant];
            const float age=f-3,head=Ease((f+1)/4.f),tail=Ease((age+.2f)/7.7f);
            const float power=(1-Ease((age-1)/6.5f))*Ease((f+1)/3.f);
            const P tip=Bezier(s.from,s.bend,s.to,head);
            const float r=s.width*power;
            Ribbon(s.from,s.bend,s.to,r,Iris.Fade(.56f*power),Lilac.Fade(.88f*power),head,tail);
            for(int j:{-1,1})
            {
                const P offset=Axis(j*1.21f+age*.12f)*(s.width*.79f);
                Ribbon(s.from+offset*.18f,s.bend+offset,s.to,1.45f*power,
                    Orchid.Fade(.15f*power),Pearl.Fade(.69f*power),head,tail);
            }
            Glow(tip,r*1.3f,r,Orchid.Fade(.33f*power));
            Flare(tip,r*.91f,1.39f+age*.11f,Lilac,power);
            for(int j=0;j<5;++j)
            {
                const float t=Sample(81+j);
                const P at=Bezier(s.from,s.bend,s.to,head*(.26f+.74f*t));
                const P flick=Axis(Sample(53+j)*Turn)*(s.width*(.15f+.76f*t)+age*1.9f);
                Gem(at+flick,(1.9f+2*t)*power,1.45f+f*.12f,Pearl.Fade(power),Lilac.Fade(.68f*power));
            }
        }
        // The ring and hooked edges match the large star in the Fuma wind-up.
        // Coordinates are local to the projectile. The knives turn with their true velocity.
        void NightSteel()
        {
            const Color ink{.009f,.016f,.033f,1};
            const Color edge{.65f,.92f,1,1};
            if(cue.style==Art::Shuriken)
            {
                Glow({},68,68,Sky.Fade(.21f));
                Orbit({},46,46,f*.16f,Turn,1.25f,Ice.Fade(.4f),0,48);
                for(int i=0;i<4;i++)
                {
                    const float a=.47f*f+Turn*.25f*i;
                    const P x=Axis(a),y=x.Perp();
                    const P root=x*7-y*6, heel=x*19-y*11, ridge=x*34-y*6, tip=x*52+y*12;
                    const P notch=x*30+y*6,tail=x*16+y*13;
                    Orbit({},51,51,a-.66f,.8f,2.4f,Ice.Fade(.53f),0,11);
                    Quad(root,heel,ridge,notch,ink,Steel,edge,Steel);
                    Tri(notch,ridge,tip,Steel,edge,Pearl);
                    Quad(root,notch,tail,y*8,Steel,ink,Steel,ink);
                    Edge(heel,ridge,2,3,Steel,Ice);
                    Edge(ridge,tip,3,.7f,Ice,Pearl);
                    Edge(heel,tail,1.2f,.6f,Honey,Ruby);
                    Gem(heel,2.8f,a,Gold,Amber);
                }
                Disc({},12,ink,Steel,24);
                Orbit({},10,10,0,Turn,2,Ruby,0,24);
                Orbit({},7,7,0,Turn,1.1f,Honey,0,24);
                Flare(Axis(f*.47f)*41,11,.2f,Ice,.77f);
                return;
            }
            if(cue.style==Art::Knife)
            {
                const P x=Axis(std::atan2(cue.dy,cue.dx)),y=x.Perp();
                const P point=x*31,grip=x*(-11),ring=x*(-26),left=x*(-3)-y*7,right=x*(-3)+y*7;
                Glow({},37,9,Ice.Fade(.26f),std::atan2(x.y,x.x));
                Edge(x*(-78),point,.3f,1.6f,Sky.Fade(0),Ice.Fade(.62f));
                Edge(ring,grip,4.3f,4.3f,Steel,ink);
                for(int i=0;i<4;++i)
                {
                    const P b=grip-x*(i*3.f);
                    Edge(b+y*2,b-y*2-x*2,.7f,.7f,Honey,Scarlet);
                }
                Orbit(ring,4,4,0,Turn,1.4f,edge);
                Ribbon(ring,ring-x*12+y*(11*std::sin(f*.85f)),ring-x*31-y*4,6,Ruby,Garnet);
                Tri(point,left,grip,Pearl,edge,Steel);
                Tri(point,grip,right,edge,ink,Steel);
                Edge(left,point,1.6f,.45f,Ice,Pearl);
                Edge(right,point,1,.3f,Sky,Ice);
                Flare(point,6,.25f,Ice,.87f);
                return;
            }
            if(cue.style==Art::Daze)
            {
                Orbit({},35,7,.1f*f,Turn,1.15f,Amber.Fade(.6f));
                for(int i=0;i<3;++i)
                {
                    const P u=Axis(f*.17f+i*Turn/3);
                    const P p={u.x*35,u.y*7};
                    Gem(p,7,f*.21f,Gold,Orange);
                    Flare(p,10,f*.11f,Gold,.81f);
                }
                return;
            }
            if(cue.style==Art::Mist)
            {
                const P to{cue.dx,cue.dy};
                const float t=Sat(f/15),a=1-Ease(t);
                const Color accent=cue.variant?Ice:Sky;
                Ribbon({0,-94},{to.x*.45f,to.y*.47f-177},to+P{0,-88},21*a,Steel.Fade(a*.3f),accent.Fade(a*.86f),Out(t*4+.25f),Ease(t));
                for(const P at:{P{},to})
                {
                    Orbit(at,32+66*Out(t),6+10*Out(t),f*.08f,Turn,2.8f*a,accent.Fade(a*.61f),0,30);
                    for(int i=0;i<12;++i)
                    {
                        const P p=at+P{(Sample(23+i)-.5f)*(54+92*t),-Sample(i)*152-46*t};
                        const P v=Axis(i*.6f+f*.14f);
                        const float size=(4+Sample(38+i)*10)*a;
                        Tri(p+v*size,p-v.Perp()*(size*.61f),p-v*size,ink.Fade(a),Steel.Fade(a),accent.Fade(a));
                    }
                    Edge(at,at+P{0,-203},2*a,.4f,accent.Fade(a),Pearl.Fade(a*.1f),true);
                }
                return;
            }
            // Fast leading edge followed by a tapered, colder wake.
            const int path=cue.variant;
            const bool finalCut=path==9;
            const float u=Sat(f/(finalCut?15.f:9.f)), power=1-Ease(u);
            const float head=Out((u+.06f)*2.25f),tail=Ease(Sat((u-.18f)*1.22f));
            const bool kick=path<4 || path==7;
            const Color shine=kick?Ruby:Ice;
            P p{-38,-134},q{78,-91},r{145,-149};
            switch(path)
            {
            case 1:p={-72,-42};q={102,22};r={154,-31};break;
            case 2:p={12,-246};q={146,-235};r={118,-89};break;
            case 3:p={-68,-84};q={68,-158};r={142,-72};break;
            case 4:p={37,-109};q={115,-154};r={160,-132};break;
            case 5:p={-11,-39};q={159,-132};r={90,-258};break;
            case 6:p={-69,-79};q={127,-85};r={113,-225};break;
            case 7:p={-96,-28};q={3,8};r={165,-20};break;
            case 8:p={-5,-184};q={145,-173};r={127,-29};break;
            case 9:p={-238,-49};q={43,-149};r={279,-128};break;
            default:break;
            }
            if(kick)
            {
                // Two narrow, broken cloth-coloured arcs stay behind the leg.
                Ribbon(p,q,r,8*power,Garnet.Fade(.31f*power),Ruby.Fade(.82f*power),head,tail);
                const P drift{0,path==7?-6.f:7.f};
                Ribbon(p+drift,q+drift,r,2*power,Scarlet.Fade(.2f*power),Ivory.Fade(.86f*power),head,tail);
                return;
            }
            Ribbon(p,q,r,(finalCut?52:16)*power,Steel.Fade(.3f*power),shine.Fade(power),head,tail);
            const P lift{0,-7};
            Ribbon(p+lift,q+lift,r,4*power,Ice.Fade(.15f*power),Pearl.Fade(power),head,tail);
            if(finalCut)
            {
                Ribbon({-186,-203},{87,-145},{258,-21},21*power,Garnet.Fade(power),Ruby.Fade(power),head,tail);
                Ribbon({-98,-12},{92,-78},{218,-248},17*power,Blue.Fade(power),Ice.Fade(power),head,tail);
            }
            Flare(Bezier(p,q,r,head),power*(finalCut?54:15),.57f,shine,power);
        }
        // Each cut is anchored to its actual impact. The short tracers cross
        // the target in pairs, with a different incidence angle on each pass.
        void MirrorCut()
        {
            constexpr float Angles[]={-.12f,.77f,-.77f,1.20f,-1.20f,.38f,-.38f,1.53f,-.98f,.98f,-.05f};
            const int index=cue.variant;
            const bool last=index==11;
            const float life=Sat(f/(last?23.f:8.f)),fade=1-Ease(life);
            const auto glass=[&](P p,float angle,float size,Color tint,float alpha)
            {
                const P a=Axis(angle)*size,b=a.Perp()*.32f;
                const P tip=p+a,foot=p-a*.65f,edge=p+b,inner=p-b*.7f;
                Tri(tip,edge,foot,Pearl.Fade(alpha),tint.Fade(alpha*.67f),Blue.Fade(alpha*.28f));
                Tri(tip,foot,inner,Ice.Fade(alpha),Abyss.Fade(alpha*.65f),tint.Fade(alpha));
                Edge(foot,inner,.12f,1.38f,Pearl.Fade(alpha),Pearl.Fade(alpha),true);
            };
            auto stroke=[&](float angle,Color tint,int sign,float extent,float w,float alpha)
            {
                const P along=Axis(angle)*float(sign),across=along.Perp();
                const float head=Out((f+1.f)/(last?4.f:2.4f)),tail=Ease((life-.12f)*1.2f);
                const P origin=across*(last?0.f:float(index%3-1)*14);
                const P a=origin-along*(extent*(1.f-tail*1.91f));
                const P b=origin+along*(extent*(.16f+.84f*head));
                const P c=a*.45f+b*.55f+across*(last?4.f:8.f);
                Glow(origin,extent*.81f,w*(last?1.8f:3.1f),tint.Fade((last?.245f:.39f)*alpha),angle);
                Blade(a,b,w*1.98f*alpha,tint.Fade(.28f*alpha),tint.Fade(.84f*alpha),.52f);
                Blade(a,b,w*.52f*alpha,Ice.Fade(alpha),Pearl.Fade(alpha),.47f);
                Edge(a,b,.45f,1.85f,Pearl.Fade(.55f*alpha),Pearl.Fade(alpha),true);
                Blade(a+across*w,c+across*w,1.6f*alpha,tint.Fade(.1f),Pearl.Fade(alpha));
                Flare(b,alpha*(last?37:13),angle,tint,alpha);
            };
            if(!last)
            {
                const float angle=Angles[index];
                const bool other=(index&1)!=0;
                const Color tint=other?Ruby:Ice;
                stroke(angle,tint,other?-1:1,index?143.f:201.f,index?8.f:14.f,fade);
                for(int j=0;j<5;++j)
                {
                    const int seed=241+index*13+j;
                    const float spin=Turn*Sample(seed);
                    const P p=Axis(spin)*(12+Out(life)*(29+Sample(seed+414)*62));
                    glass(p,angle+f*.23f+spin,(3+7*Sample(seed+35))*fade,tint,fade);
                }
                // Four slivers close inward ahead of the execution stroke.
                if(index==10 && f<=5)
                {
                    const float t=Sat(f/5);
                    for(int j=0;j<4;++j)
                    {
                        const P d=Axis(.7854f+j*Turn*.25f);
                        Edge(d*150,d*(136-116*Ease(t)),.05f,2,Blue.Fade(0),Ice.Fade(t),true);
                        glass(d*(135-114*Ease(t)),.7854f+j*Turn*.25f,18,Ice,1-t*.25f);
                    }
                }
                return;
            }
            const float crack=1-Ease(f/15.f);
            stroke(-.48f,Ice,1,318,20,crack);
            stroke(.48f,Ruby,-1,287,15,crack);
            Glow({},64*crack,35*crack,Ice.Fade(.34f*crack));
            Flare({},42*crack,.02f,Pearl,crack);
            // Splintered panes have a lit bevel and a darker reverse face.
            for(int i=0;i<34;++i)
            {
                const float angle=Turn*(i+.38f*Sample(671+i))/34;
                const P u=Axis(angle);
                const float span=67+Sample(722+i)*144;
                const float spread=.22f+.78f*Out(life);
                const P p={u.x*span*1.28f*spread,u.y*span*.82f*spread+52*life*life};
                const Color tint=i%5==0?Blush:i%3==0?Sky:Ice;
                glass(p,angle+(i%2?1:-1)*f*.146f,(7+22*Sample(401+i))*(1-life*.63f),tint,fade);
                if(i%2)continue;
                P a=u*22,b=u*60+u.Perp()*float(i%3-1)*16,c=u*(96+36*Sample(i));
                Edge(a,b,1.9f,1.1f,Ice.Fade(crack),Pearl.Fade(crack),true);
                Edge(b,c,1.2f,.05f,Pearl.Fade(crack),Blue.Fade(crack),true);
            }
        }
        void CrimsonHeel()
        {
            const float k=f<2 ? 1.f : f<8 ? .55f : 1.f-.28f*(f-8);
            for(float s:{-1.f,1.f})
            {
                P end{s*48.f-18.f,-95.f};
                P mid{end.x*.48f,-38.f};
                Ribbon(end,mid,{},13*k,Garnet.Fade(0),Ruby.Fade(.82f*k));
                Edge(end,{},.15f,2.6f*k,Ruby.Fade(0),Ivory.Fade(.94f*k));
                Edge(end+P{s*8.f,4},P{s*4.f,-3},.3f,1.15f*k,Ruby.Fade(0),Ruby.Fade(.9f*k));
            }
            Flare({},f>=8?65*k:29*k,.45f,Ivory,k);
        }
        void Rapier()
        {
            const float k=1-Sat(f/10);
            if(cue.variant==1)
            {
                // The seal opens at the catch, then splits into tapering sparks.
                const float radius=33+46*(1-k*k);
                Seal({},radius,radius,.7854f+.05f*f,Honey.Fade(.85f*k),Ruby.Fade(.72f*k),8);
                for(int i=0;i<8;++i)
                {
                    const P v=Axis(.785398f*i-.32f);
                    Edge(v*(radius*.42f),v*(radius*(i%2?1.18f:1.66f)),3*k,.25f,Ivory.Fade(k),Honey.Fade(0));
                }
                Flare({},63*k+.5f,-.32f,Ivory,k);
                return;
            }
            if(cue.variant==2)
            {
                const P v{cue.dx,cue.dy},n=v.Perp()*.004f;
                for(int j=-3;j<=3;++j)
                {
                    const P p=n*(27.f*j);
                    Edge(p-v*(1+.42f*Sample(j+15)),p,.3f,2.6f,Ruby.Fade(0),j%2?Ivory.Fade(k):Ruby.Fade(k));
                }
                return;
            }
            if(cue.variant==6)
            {
                const P last{cue.dx,cue.dy};
                const P bend=last*.5f+last.Perp()*.056f;
                Ribbon(last,bend,{},9*k,Garnet.Fade(0),Ruby.Fade(.57f*k));
                Edge(last,{},.22f,1.58f,Ivory.Fade(0),Pearl.Fade(.92f*k));
                return;
            }
            if(cue.variant==7)
            {
                // Fixed ink. A fine wine-red tail opens into a bright cut and
                // a sharp exit. Only the opacity changes after the impression.
                const P end{cue.dx,cue.dy};
                const P bend=end*.5f+P{74.f,-24.f};
                const float fade=1-Ease((f-2)/7);
                P last{},inside{},thread{};
                for(int i=0;i<=42;++i)
                {
                    const float u=i/42.f, bulge=std::sin(3.14159f*u);
                    const float width=bulge*(.18f+1.37f*u);
                    const P rim=Bezier({},bend,end,u);
                    const P tangent=(bend*(1-u)+(end-bend)*u);
                    const P normal=tangent.Perp()*((end.y<0?1.f:-1.f)/
                        std::sqrt(1.f+tangent.x*tangent.x+tangent.y*tangent.y));
                    const P inner=rim-normal*(39*width);
                    const P lip=rim+normal*(6*bulge);
                    if(i)
                    {
                        const float strength=fade*(.12f+.88f*u);
                        Quad(last,rim,inner,inside,Ruby.Fade(strength),Ruby.Fade(strength),
                            Garnet.Fade(0),Garnet.Fade(0));
                        Edge(last,rim,4*width,.22f+4*width,Mix(Ruby,Honey,u).Fade(fade*bulge),
                            Ivory.Fade(strength));
                        Edge(thread,lip,.84f*bulge,bulge,Pearl.Fade(strength),Honey.Fade(strength));
                    }
                    last=rim; inside=inner; thread=lip;
                }
                const P finish=end-bend;
                Blade(end-finish*.45f,end+finish*.08f,4.6f,Amber.Fade(0),Ivory.Fade(fade),.64f);
                return;
            }
            if(cue.variant==8)
            {
                // The thrust leaves a short, fixed hairline at full extension.
                const float fade=1-Ease((f-1)/6);
                const P end{cue.dx,cue.dy};
                Blade(end*(-.85f),end,8.f,Ruby.Fade(0),Ruby.Fade(.68f*fade),.78f);
                Edge(end*(-.65f),end,.15f,1.75f,Honey.Fade(0),Pearl.Fade(fade));
                Glow(end,10,2,Ivory.Fade(.56f*fade));
                return;
            }
            if(cue.variant==5)
            {
                // A tapering double crescent left behind by the live sword tip.
                const float beat=f-2, alpha=1-Sat((beat-7)/5);
                const P center{cue.dx,cue.dy};
                const float a=float(ViardicCut::Angle(beat>7?7:beat));
                const float travel=Sat((beat+3)/5)*1.58f*alpha;
                P last{},inside{},thread{};
                for(int i=0;i<=32;++i)
                {
                    const float u=i/32.f, r=std::sin(3.14159f*u);
                    const P v=Axis(a-travel*(1-u));
                    const P tip=center+v*ViardicCut::BladeLength;
                    const P inner=tip-v*(57*r*alpha);
                    const P glint=tip+v*(12*r);
                    if(i)
                    {
                        Quad(last,tip,inner,inside,Ruby.Fade(alpha*.85f*u),Ruby.Fade(alpha*.85f*u),
                            Garnet.Fade(0),Garnet.Fade(0));
                        Edge(last,tip,3*r,.4f+3*r,Ruby.Fade(alpha),Honey.Fade(alpha));
                        Edge(thread,glint,r,r,Ivory.Fade(alpha*r),Pearl.Fade(alpha*r));
                    }
                    last=tip; inside=inner; thread=glint;
                }
                Flare(last,27*alpha,a,Ivory,alpha);
                return;
            }
            const bool royal=cue.variant==3, counter=cue.variant==4;
            const float length=cue.dx;
            const P p{34,cue.dy},q{length,cue.dy};
            if(counter)
            {
                Seal(q,41,41,.2f,Honey.Fade(.74f),Ivory.Fade(.69f),8);
                return;
            }
            if(royal)
            {
                const P center{length*.61f,cue.dy};
                Seal(center,135*k,135*k,.07f*f,Honey.Fade(k*.75f),Ivory.Fade(k),8);
                for(float s:{-1.f,1.f})
                {
                    P v{length*.51f,s*(105.f)};
                    Blade(center-v,center+v,15*k,Garnet.Fade(0),Ruby.Fade(k));
                    Edge(center-v,center+v,.8f,3*k,Ivory.Fade(0),Ivory.Fade(k));
                }
                Flare(center,101*k,.12f,Ivory,k);
            }
            if(royal)
            {
                Blade(p,q,29*k,Ruby.Fade(0),Honey.Fade(k*.75f));
                Edge(p,q,1.4f*k,.3f,Ivory.Fade(0),Pearl.Fade(k));
            }
            Flare(q,(royal?55:17)*k,-.14f,Ivory,k);
        }

        #include "AltDistortionArt.inl"

        void Render()
        {
            const Art a=cue.style;
            if(a==Art::CrimsonHeel)CrimsonHeel();
            else if(a==Art::Rapier)Rapier();
            else if(a==Art::StormRide)StormRide();
            else if(a==Art::Alt || a==Art::AltBreak || a==Art::AltCharge || a==Art::AltRelease)Alternate();
            else if(a==Art::Mirror)MirrorCut();
            else if(a>=Art::Knife)NightSteel();
            else if(a==Art::Lace)Lace();
            else if(a==Art::Visor)Sentinel();
            else if(a==Art::String || a==Art::Wisp || a==Art::Talon || a==Art::Echo)Marionette();
            else if(a==Art::DrawIn)DrawIn();
            else if(a==Art::Deflect || a==Art::Shatter)Splinters();
            else if(a==Art::Curtain)Curtain();
            else if(a==Art::Portal)Portal();
            else if(a==Art::Ascend || a==Art::Vampire || a==Art::Scatter)Vampire();
            else if(a==Art::Blink || a==Art::Feed || a==Art::Veil)Transit();
            else if(a>=Art::Blood && a<=Art::Rat) BloodArt();
            else if(a==Art::Suns || a==Art::Burst)Nova();
            else if((a>=Art::Seed && a<=Art::Wave) || (a>=Art::Focus && a<=Art::Phoenix)) SunArt();
            else if(a==Art::Jet || a==Art::Plate || (a>=Art::Field && a<=Art::Core)) Machine();
            else if((a>=Art::Dusk && a<=Art::Plunge) || (a>=Art::Thread && a<=Art::Axe)) Witch();
            else if((a>=Art::Cross && a<=Art::Pyre) || (a>=Art::Heal && a<=Art::Penance)) Faith();
        }
    };
    template<class Sink> void Draw(const Cue& c,Sink& emit)
    {
        Burst stamp;
        stamp.age=c.age;
        stamp.seed=(unsigned(c.style)+61u)*0x9e3779b9u;
        Artist<Sink> artist(emit,stamp,c);
        artist.Render();
    }
}

