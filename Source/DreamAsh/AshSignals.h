#pragma once
// Coordinates are world XZ at capture. Moving sources are sampled separately.
// No effect changes facing, resources, move state or random-number streams.
namespace AshShow
{
    enum class Art : unsigned char
    {
        None, Blood, Seal, Dive, Cat, Bat, Rat, Seed, Ascent, Meridian, Wave,
        Plate, Dusk, Lance, Briar, Plunge, Cross, Sanctuary, Pyre,
        Portal, Blink, Feed, Ascend, Vampire, Scatter, Focus, Prayer, Rush, Burst,
        Comet, Phoenix, Suns, Field, Grip, Suplex, Driver, Crater, Core,
        Thread, Waltz, Axe, Veil, Heal, Judgment, Bound, Penance, Curtain, DrawIn, Deflect, Shatter, Jet, Visor, String, Wisp, Talon, Echo, Lace, Knife, Shuriken, Mist, NightCut, Daze, Mirror, Alt, AltBreak, AltCharge, AltRelease, StormRide, Rapier, CrimsonHeel
    };
    struct Cue
    {
        Art style=Art::None;
        int age=0;
        // Screen-local vector in facing coordinates, y positive down.
        float dx=0,dy=0;
        int variant=0;
        bool empowered=false;
        float alpha=1;
    };
    struct Signal
    {
        Cue key;
        float x,z;
        int face,limit;
    };
    struct Track
    {
        Signal marks[12]{};
        int count=0;
        int clock=0;
        void Tick()
        {
            clock=(clock+1)%14400;
            int write=0;
            for(int i=0;i<count;i++)
                if(++marks[i].key.age<marks[i].limit)marks[write++]=marks[i];
            count=write;
        }
        template<class Point> void Start(Art type,const Point& p,int side,int length,int variant=0,bool powered=false)
        {
            if(count==12)
            {
                for(int i=1;i<12;i++)marks[i-1]=marks[i];
                --count;
            }
            marks[count++]={{type,0,0,0,variant,powered,1},float(p.X),float(p.Y),side,length};
        }
        template<class Point> void Connect(Art type,const Point& p,const Point& target,int side,int length,int variant=0)
        {
            Start(type,p,side,length,variant);
            Cue& c=marks[count-1].key;
            c.dx=float((target.X-p.X)*side); c.dy=float(p.Y-target.Y);
        }
    };
}

