#pragma once

// Index 0 is the opening hit. The final gap is the anticipation for the cross cut.
namespace MirrorSlice
{
    inline constexpr int Beat[] = {0,3,6,9,11,13,15,17,19,21,23,28};
    inline constexpr int Count = sizeof(Beat)/sizeof(Beat[0]);
    inline constexpr int Last = Beat[Count-1];
    inline constexpr int IndexAt(int Frame)
    {
        for(int I=0;I<Count;++I)if(Beat[I]==Frame)return I;
        return -1;
    }
    // Cumulative weights make the sum exact even after a counter hit or combo scaling.
    inline int Damage(int Budget, int Index)
    {
        auto Through=[&](int I)
        {
            if(I<0)return 0;
            if(I>=Count-1)return Budget;
            return (Budget*(200+130*I)+1075)/2150;
        };
        return Through(Index)-Through(Index-1);
    }
}
