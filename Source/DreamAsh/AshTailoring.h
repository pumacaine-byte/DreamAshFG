#pragma once
#include "WaltzMotion.h"
#include <cstring>

// Pixel-space registration. X is relative to the centre of the drawing,
// Y from the top. Authored bones have a width as well as a centreline.
// Start and end tangents follow the drawing, not the direction of travel.
namespace Atelier
{
using Waltz::Point;
using Waltz::Fade;
using Waltz::Soft;
using Waltz::Limit;
constexpr int Columns=96,Rows=112,Count=(Columns+1)*(Rows+1);
enum Part { Hair, Mantle, Split, Sash, Pendant };
struct Rail
{
    Part kind=Hair;
    float x=0,y=0,tx=0,ty=0,width=0,gain=1;
    float gate=0,clip=1000;
};
struct Binding
{
    Rail tracks[4]{};
    int n=0;
    bool breath=false,monk=false,temple=false,piston=false;
    int cel=0;
    float strength=1;
    void Add(Part kind,float x,float y,float tx,float ty,float r,float gain=1,float gate=0,float clip=1000)
    {
        if(n<4)tracks[n++]={kind,x,y,tx,ty,r,gain,gate,clip};
    }
    bool Set(int role,const char* group,int k)
    {
        *this=Binding{};
        cel=k;
        auto is=[&](const char* s){return !std::strcmp(s,group);};
        if(role==0)
        {
            auto hair=[&](float x,float y,float a,float b,float r=91,float clip=1000,float gate=0)
            {Add(Hair,x,y,a,b,r,1,gate,clip);};
            auto tail=[&](float x,float y,float a,float b,float r,float gate)
            {Add(a<x?Mantle:Split,x,y,a,b,r,.9f,gate);};
            if(is("idle") || is("S1_triangle") || is("5L") || is("5M") || is("walk_fwd"))
            {
                const bool walk=is("walk_fwd");
                breath=temple=is("idle") && k>=0 && k<4;
                if(walk) hair(-73,305,-265,488,89,-118);
                else if(is("5L"))hair(-25,305,-165,466,78,-92);
                else if(is("5M"))hair(-57,298,-212,464,77,-110);
                else hair(-80,314,-241,481,100,-106);
                if(walk)tail(-66,522,-224,649,72,581);
                else
                {
                    tail(-54,530,-191,680,83,594);
                    if(!(is("5M") && k>0))tail(77,533,184,681,55,564);
                }
            }
            else if(is("Super"))
            {
                if(k==2)
                {
                    // Leave both hands free in the high spread.
                    hair(-64,336,-241,298,58,-139);
                    hair(58,339,252,303,58,1000);
                }
                if(k==3)hair(-50,312,-239,457,87,-127);
                tail(-46,515,-218,671,71,575);
                tail(58,528,204,682,61,572);
            }
            else if(is("jump"))
            {
                if(k==0 || k==4)hair(-11,487,-210,572,72,-79);
                if(k==1)hair(-27,329,-154,529,67,-96);
                if(k==2)hair(-43,432,-235,488,75,-110);
                if(k==3)hair(-9,351,-208,258,72,-94);
                if(k!=3)tail(-27,556,-141,682,57,606);
            }
            else if(is("crouch") || is("block_crouch"))
            {
                if(is("crouch") && k==1)hair(102,592,-119,711,72,-21);
                else hair(-37,577,-180,736,71,-96);
            }
            else if(is("block_stand") || is("block_air"))
                hair(-66,344,-182,512,69,-106);
            else if(is("dash_fwd") || is("air_dash"))
            {
                if(is("air_dash"))
                {
                    if(!k)hair(3,456,-212,441,52,-83);
                    else hair(86,326,-183,341,70,-13);
                }
                else if(!k)hair(142,488,-136,445,63,47);
                else hair(217,588,-143,537,71,45);
            }
            else if(is("dash_back") || is("air_dash_back"))
            {
                if(k)hair(-142,437,63,443,46);
                else if(is("air_dash_back"))hair(-86,346,-287,415,85,-179);
                else hair(-74,448,107,461,45);
            }
            else if(is("wing"))
            {
                if(k==0)hair(122,528,-93,551,43,1);
                if(k==1)hair(99,456,-129,484,75,0);
                if(k==2)hair(182,364,-129,343,68,63);
                if(k==3)hair(80,618,-156,641,70,-20);
            }
            else if(is("5H"))
            {
                if(!k)hair(-23,340,-185,479,55,-97,423);
                if(k==1 || k==2)hair(80,455,-166,451,88,-26);
                if(k==3)hair(166,464,249,529,43);
            }
        }
        if(role==1)
        {
            if(is("idle") || is("cast") || is("sun") || is("strike") || is("stride"))
            {
                breath=monk=is("idle") && k>=0 && k<8;
                const int beat=k<4?k:7-k;
                const bool release=(is("cast")&&k>3) || (is("sun")&&k>=3&&k<=6);
                const float trail=monk?float(beat):release?2.f:0.f;
                const float shift=is("sun") && k==3?65.f:0.f;
                Add(Sash,-68+shift,370+trail*10,-151-24*trail+shift,469-16*trail,37,1);
                if(release)Add(Sash,-66+shift,307,-208+shift,361,37,.82f);
                if(is("idle") || is("cast") || is("sun") || is("stride"))
                {
                    const float reach=monk && beat==3?-82.f:monk && beat==2?-58.f:0;
                    Add(Mantle,36+shift,404+trail*8,reach+shift,634-trail*9,59,.52f,451);
                }
                else if(is("strike") && k>3)strength=.35f;
            }
        }
        if(role==2 && is("skill") && (k==4 || k==5))
        {
            piston=true;
            return true;
        }
        if(role==4)
        {
            const bool simple=(is("idle") && !k) || (is("skill") && (!k || k==4)) || (is("base") && k==8);
            breath=is("idle") && k==0;
            if(simple)
            {
                Add(Mantle,-62,244,-225,655,111,.88f,288,-142);
                Add(Split,69,326,123,645,40,.52f,341);
                Add(Pendant,-15,343,-45,435,59,.93f);
                Add(Hair,-8,127,-96,174,38,.49f,0,-46);
            }
            else if(is("matins") || (is("skill")&&k==9) || (is("base") && k==3))
            {
                Add(Mantle,-42,408,-234,687,86,.51f,455,-100);
                Add(Pendant,0,539,-48,614,51,.45f);
            }
            else if(is("skill")||is("pace")||is("idle")||is("link")||
                    (is("hit")&&k<9) || (is("base") && k<=7))
            {
                const bool low=(is("base")&&k==4) || (is("skill")&&k==8);
                const bool fast=is("base") && k==7;
                const float dy=low?109.f:fast?84.f:0.f;
                Add(Mantle,-34,235+dy,-310,386+dy,126,.89f,0,-132);
                Add(Split,-61,369+dy,-275,563+dy,86,.75f,407+dy,-146);
                if(is("pace"))Add(Pendant,20,338,0,423,51,.74f);
                else if(is("skill")&&k<8)Add(Pendant,3,336,-30,426,50,.59f);
            }
        }
        return n!=0;
    }
};

struct Weight
{
    int chain=-1;
    float amount=0,along=0,cross=0,chest=0,turn=0,hand=0;
};
inline Weight Fit(const Binding& b,float x,float y)
{
    Weight out;
    if(b.piston)
    {
        // Two rigid plates meet inside the elbow bearing. Only blend in
        // the collar. No amount of recoil should reach the helmet or ribs.
        const float collar=b.cel==4?10+32*Fade((y-205)/65):45;
        out.turn=Fade((x-50)/collar)*Fade((365-y)/64)*Fade((y-18)/84);
        // In the open palm drawing the whole figure steps to the right.
        // Absorb the transfer above the knee and register the two boots.
        out.chest=Fade((y-305)/227);
        return out;
    }
    if(b.breath)out.chest=Fade((b.monk?665-y:595-y)/(b.monk?237.f:202.f));
    if(b.monk)
    {
        const int k=b.cel>3?7-b.cel:b.cel;
        // The orange sun travels on a hinged panel. Restrict its influence
        // to the centre fold and keep the rear knee and both wraps firm.
        constexpr float emblem[]={41,7,-11,-53};
        const float stem=Fade((y-403)/148);
        const float center=20+(emblem[k]-20)*stem;
        out.turn=Fade((y-399)/112)*Fade((691-y)/99)*
            Fade((96-std::abs(center-x))/58)*Fade((x+130)/70)*Fade((122-x)/62);
    }
    if(b.temple)
    {
        // The right screen edge of the cheek is a hard pin. As her hand
        // reaches the hair, taper across the sleeve below her wrist.
        out.hand=Fade((x-31)/34)*Fade((143-x)/52)*Fade((443-y)/94);
        out.turn=Fade((370-y)/43)*Fade((76-x)/42)*Fade((x+153)/68);
    }
    for(int i=0;i<b.n;i++)
    {
        const Rail& r=b.tracks[i];
        const float l=r.tx-r.x,h=r.ty-r.y,inv=1/std::sqrt(l*l+h*h);
        const float t=((x-r.x)*l+(y-r.y)*h)*inv*inv;
        const float cross=((y-r.y)*l-(x-r.x)*h)*inv;
        const float u=std::abs(cross)/r.width;
        if(t<.05f || t>1.68f || u>=1.34f)continue;
        const bool book=r.kind==Pendant;
        float a=Fade((t-.055f)/(book?.26f:.54f))*Fade((1.34f-u)/(book?.53f:.68f));
        a*=Fade((1.68f-t)/.42f);
        if(r.gate>0)a*=Fade((y-r.gate+19)/40);
        if(r.clip<999)a*=Fade((r.clip+36-x)/65);
        if(b.monk && r.kind==Mantle)a*=Fade((674-y)/75)*Fade((x+119)/54);
        if(y>696 && !b.monk && r.kind!=Hair)a*=Fade((748-y)/54);
        if(a>out.amount){out.chain=i;out.amount=a;out.along=t;out.cross=cross;}
    }
    return out;
}
}

