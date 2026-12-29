#pragma once
#include "DreamAshFighter.h"

// Exposure is independent of combat. These ranges are expressed in 60 Hz
// ticks. Positive contact offsets start at the actual release of the move.
namespace AshExposure
{
    using Id=EDreamAshCharacterId;
    inline void Select(const ADreamAshFighter& actor,int flash,FString& bank,int32& frame)
    {
        const auto who=actor.Spec.Id;
        const auto id=actor.CurrentMoveId;
        const auto& move=actor.ActiveMove;
        const int t=actor.StateFrame;
        const int q=t-move.StartupFrames;
        const int left=move.ActiveFrames+move.RecoveryFrames-q;
        auto show=[&](const TCHAR* group,int cel){bank=group;frame=cel;};
        const auto skill=[&](int cel){show(TEXT("skill"),cel);};
        // Use a bent-knee drawing between crouch and neutral. These are
        // interruptible exposures only. A new input owns the very next pose.
        if(actor.State==EFighterState::Crouch)
        {
            if(who==Id::Carmilla)
            {
                if(t<3)show(TEXT("jump"),0);
                else show(TEXT("crouch"),t<6?0:1);
            }
            if(who==Id::Ludora && t<3)show(TEXT("flight"),0);
            if(who==Id::Reiju && t<3)show(TEXT("rise"),0);
            if((who==Id::Mule || who==Id::David) && t<3)show(TEXT("base"),4);
            return;
        }
        if(actor.State==EFighterState::Idle)
        {
            const int up=actor.Posture.rise;
            if(up>=0 && (bank==TEXT("idle") || bank==TEXT("silk") || bank==TEXT("dance")))
            {
                if(who==Id::Carmilla && up<4)show(TEXT("jump"),4);
                if(who==Id::Reiju && up<4)show(TEXT("rise"),0);
                if(who==Id::Ludora && up<4)show(TEXT("flight"),0);
                if((who==Id::Mule || who==Id::David) && up<4)show(TEXT("base"),4);
            }
            return;
        }
        if(actor.State!=EFighterState::Attack)return;
        if(id=="Super")
        {
            // Let the shoulders wind up under the cut-in. The first frame
            // after the flash has the real opening attack pose.
            if(flash>0)
            {
                const int p=24-flash;
                if(who==Id::Mule)skill(p<6?4:p<16?9:10);
                if(who==Id::David)skill(p<7?4:p<13?5:p<19?10:6);
                if(who==Id::Ludora)
                {
                    if(p<8)show(TEXT("link"),4);
                    else skill(p<15?4:7);
                }
                return;
            }
            if(who==Id::Mule)skill(q<19?11:q<25?10:q<31?9:q<37?4:0);
            if(who==Id::David)skill(q<15?11:q<22?6:q<28?3:q<34?2:q<40?1:0);
            if(who==Id::Ludora)
            {
                // Low extension, chamber, axe and follow-through. Do not
                // kick the leg out a second time on the return to standing.
                if(t<35)skill(t<5?8:t<10?9:t<16?10:t<23?11:t<29?7:3);
                else if(t<46)show(TEXT("link"),t<40?5:4);
                else if(t<53)skill(0);
                // Final five ticks are the dance pickup.
            }
            return;
        }
        if(who==Id::Reiju)
        {
            if(move.Pattern=="Phoenix")
            {
                if(t<10)show(TEXT("ember"),t<4?0:3);
                else if(t<15)show(TEXT("rise"),2);
                else if(t<21)show(TEXT("motion"),5);
                else if(t<27)show(TEXT("air"),2);
                else show(TEXT("motion"),actor.VelXZ.Y<-300?6:5);
            }
            else if(move.Pattern=="Quake" && actor.bProjectileSpawnedThisMove)
            {
                if(t<7)show(TEXT("ember"),2);
                else if(t<16)show(TEXT("rise"),t<11?1:0);
                else show(TEXT("strike"),0);
            }
            else if(q>=0 && (id=="5S1" || id=="2S1"))
            {
                if(q<8)show(TEXT("cast"),id=="2S1"?6:5);
                else if(q<23)show(TEXT("sun"),q<13?4:q<18?5:6);
                else show(TEXT("cast"),0);
            }
            return;
        }
        if(who==Id::Mule)
        {
            if(move.Pattern=="Plate")skill(t<6?4:q<9?5:q<15?4:0);
            else if(move.Pattern=="Rocket" && actor.ThrowTick<0 && actor.bMoveHasConnected)
            {
                // Kneel and push off the ground after the boots shut down.
                if(q<move.ActiveFrames+6)show(TEXT("rocket"),3);
                else if(left>11)show(TEXT("catch"),3);
                else if(left>5)show(TEXT("base"),4);
                else show(TEXT("idle"),0);
            }
            else if((move.Pattern=="Suplex" || move.Pattern=="Skyhook") &&
                    actor.bMoveHasConnected && actor.ThrowTick<0 && actor.ReleaseTicks<6)
            {
                if(actor.ReleaseTicks>1)show(TEXT("base"),3);
                else if(q<move.ActiveFrames+18)show(TEXT("base"),4);
                else show(TEXT("idle"),0);
            }
            return;
        }
        if(who==Id::David)
        {
            if(move.Pattern=="Heal")skill(t<5?4:t<13?5:t<19?10:t<24?2:t<28?1:0);
            else if(move.Pattern=="Fire")skill(q<-5?4:q<0?8:q<7?9:q<12?8:q<17?3:q<21?2:1);
            else if(move.Pattern=="Cross")skill(q<-5?3:q<0?6:q<8?7:q<13?6:q<17?3:q<21?2:1);
            else if(move.Pattern=="Orbit")skill(q<-5?4:q<0?10:q<8?5:q<13?10:q<19?2:1);
            return;
        }
        if(who==Id::Ludora && left>5)
        {
            // One continuous wrist arc between pickup and delivery.
            if(move.Pattern=="Lance" && q>=0)
            {
                if(q<8)show(TEXT("link"),7);
                else show(TEXT("link"),q<12?6:q<16?5:4);
            }
            else if(move.Pattern=="Rain" && q>=0)
            {
                if(q<13)skill(q<8?5:4);
                else show(TEXT("link"),q<17?5:4);
            }
            else if(move.Pattern=="Thorn")
            {
                if(q<0)skill(q<-4?3:7);
                else if(q<13)skill(q<7?4:5);
                else if(q<17)skill(4);
                else show(TEXT("link"),4);
            }
            return;
        }
        if(who==Id::Carmilla)
        {
            // Finish an overhead with the heel down. Let a grounded blood
            // cast finish with the hand descending, rather than winding up again.
            if(id=="6M" && q>=0)show(TEXT("heel"),q<9?2:3);
            if(bank==TEXT("S1_triangle") && q>=0)frame=q<8?2:q<16?3:0;
            if(bank==TEXT("beckon") && q>=0)frame=q<7?2:q<14?3:0;
        }
    }
}

