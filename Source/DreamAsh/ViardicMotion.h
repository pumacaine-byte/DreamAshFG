#pragma once
#include "CoreMinimal.h"

// Visual track only. Collision, movement and the input buffer never wait for a pose.
namespace ViardicMotion
{
    struct Track
    {
        int Tick=-1, Face=1, Lift=0, Close=0, Support=0, Reply=0, Brake=0;
        bool Moving=false, WasDashing=false;
        void Advance(int T,int Facing,bool Walk,bool Idle,bool Dash,int Impact,float Phase)
        {
            if(T==Tick)return;
            if(T<Tick || Face!=Facing)*this=Track{};
            Tick=T;
            Face=Facing;
            if(Impact>=3 && Impact<=5)Reply=Impact==3?12:8;
            else if(!Idle)Reply=0;
            else if(Reply>0)--Reply;
            if(WasDashing && Idle)Brake=8;
            else if(!Idle)Brake=0;
            else if(Brake>0)--Brake;
            WasDashing=Dash;

            if(Walk)
            {
                if(!Moving)Lift=Close>0?FMath::Clamp(12-Close,1,5):1;
                else if(Lift<5)++Lift;
                Moving=true;
                Close=0;
                Support=FMath::RoundToInt(Phase*2.f)%8;
                return;
            }
            if(!Idle)Close=0;
            else if(Moving)Close=Lift<5?13-Lift:1;
            else if(Close>0 && ++Close>12)Close=0;
            Lift=0;
            Moving=false;
        }
    };
}
