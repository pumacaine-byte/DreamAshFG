#pragma once

// Shared simulation and drawing clock. Frame zero is the release tick.
namespace AshAlt
{
    inline constexpr int VolleyGap=7;
    // One strip of six discharges, rooted to the floor at cast time.
    // The tail lets the final arc cool without adding another active frame.
    namespace Storm
    {
        inline constexpr int Count=6, First=94, Stride=126, Gap=5, Tail=15;
        // Clean chain with the normal 8% proration: 250+230+210+190+170+490.
        inline constexpr int LinkDamage=250, FinishDamage=817, LinkStop=1;
        inline constexpr int Radius=72;
        constexpr int Strike(int index) { return (index+1)*Gap; }
        constexpr int Center(int index) { return First+index*Stride; }
    }
    struct Clock
    {
        int tell, life, period, tail=0;
        constexpr bool Live(int tick) const
        {
            return tick>=tell && tick<life-tail && (tick-tell)%period==0;
        }
    };
    constexpr Clock Get(int fighter)
    {
        switch(fighter)
        {
        case 0:return {Storm::Strike(0),Storm::Strike(Storm::Count-1)+1+Storm::Tail,Storm::Gap,Storm::Tail};
        case 1:return {0,105,1};
        case 2:return {0,110,1};
        case 3:return {10,85,1};
        case 4:return {0,105,1};
        case 6:return {14,22,1};
        default:return {12,12+2*VolleyGap+1,VolleyGap};
        }
    }
}
