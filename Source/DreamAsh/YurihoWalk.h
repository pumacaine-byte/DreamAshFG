#pragma once
#include "CoreMinimal.h"

// Presentation only. Phase zero is the instant the legs pass with the
// strapped foot supporting. Both banks share that phase, with opposite time.
namespace YurihoWalk
{
    inline constexpr int Forward=26, Back=34, Enter=7, Exit=10, Stops=13;
    struct Track
    {
        int LastTick=-1, Face=1, Direction=0, Opening=0, Closing=0;
        double Previous=0, Phase=0;
        void Advance(int Tick, double X, int Facing, int Dir, bool Neutral)
        {
            if(Tick==LastTick)return;
            const bool Reset=LastTick<0 || Tick<LastTick || Face!=Facing;
            const double Distance=(X-Previous)*Facing;
            LastTick=Tick; Face=Facing; Previous=X;
            if(Reset || (!Neutral && !Dir))
            {
                Direction=Opening=Closing=0;
                Phase=0;
            }
            // A held input against the wall may not advance the feet. Bring
            // both boots home after a stop, including a stop at the pushbox.
            if(!Dir || (!Reset && Distance*Dir<=.001))
            {
                if(!Direction)return;
                if(Opening>0 && Opening<=4)
                {
                    if(--Opening==0) Direction=0;
                    return;
                }
                Opening=0;
                if(++Closing>Exit) Direction=Closing=0;
                return;
            }
            const int Period=Dir>0?Forward:Back;
            const double Travel=Period*(Dir>0?535.:425.)/60.;
            if(!Direction || Closing>=4)
            {
                Opening=1;
                Phase=double(Dir)/Period;
            }
            else
            {
                if(Direction!=Dir || Opening==Enter) Opening=0;
                else if(Opening)++Opening;
                // Reverse in place. Wall pushes and teleports cannot skip a
                // step, and a brief release keeps the current support foot.
                Phase+=Dir*FMath::Clamp(Distance*Dir/Travel,0.,1./Period);
            }
            Closing=0;
            Direction=Dir;
            if(Phase<0)Phase+=1.;
            if(Phase>=1)Phase-=1.;
        }
        int StopIndex() const {return FMath::RoundToInt(Phase*Stops)%Stops;}
        int Frame() const
        {
            return Direction>0 ? FMath::RoundToInt(Phase*Forward)%Forward :
                FMath::RoundToInt((1.-Phase)*Back)%Back;
        }
    };
}
