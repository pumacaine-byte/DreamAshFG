#pragma once
#include "DreamAshFighter.h"
#include "DreamAshGameMode.h"
#include "ViardicPlates.h"
#include "ViardicCut.h"

namespace ViardicCels
{
    struct Cel { const TCHAR* Sheet; int Index; };
    constexpr double Scale=AshFighterArt::Scale/2.5;
    constexpr int HoldBonus=30;
    // Each entry is a complete drawing. The same exposure drives the sprite,
    // hit test, training overlay and the flash on the tip.
    inline Cel Contact(FName Id,int D,bool Reverse=false)
    {
        if(Id=="5L")return {TEXT("slice"),FMath::Clamp(D,0,3)+(Reverse?4:0)};
        if(Id=="5M")return {TEXT("tempo"),5+FMath::Clamp(D,0,2)};
        if(Id=="5H")return D==0?Cel{TEXT("point"),3}:Cel{TEXT("foil"),2};
        if(Id=="6L")return {TEXT("arc"),3};
        if(Id=="6M")return D<3?Cel{TEXT("arc"),1}:Cel{TEXT("razor"),1};
        if(Id=="6H")return D==0?Cel{TEXT("foil"),3}:D<3?Cel{TEXT("arc"),2}:Cel{TEXT("razor"),3};
        if(Id=="2L")return {TEXT("low"),1};
        if(Id=="2M")return D==0?Cel{TEXT("razor"),1}:Cel{TEXT("razor"),2};
        if(Id=="3H")return D<2?Cel{TEXT("low"),2}:Cel{TEXT("razor"),2};
        if(Id=="2H")return D==0?Cel{TEXT("deflect"),2}:D<3?Cel{TEXT("low"),3}:Cel{TEXT("razor"),3};
        if(Id=="jL")return {TEXT("air"),0};
        if(Id=="jM")return {TEXT("air"),1};
        if(Id=="jH")return {TEXT("air"),D<3?2:3};
        if(Id=="j2H")return {TEXT("cut"),D};
        return {TEXT("finale"),2};
    }
    struct Edge { FVector2D Hand,Tip; };
    inline Edge Steel(Cel C)
    {
        const auto K=ViardicPlates::Get(C.Sheet,C.Index);
        const double A=FMath::DegreesToRadians(K.Degrees);
        const FVector2D H(K.X*Scale,K.Y*Scale);
        return {H,H+FVector2D(FMath::Cos(A),-FMath::Sin(A))*ViardicCut::BladeLength};
    }
    using Boxes=ADreamAshFighter::FStrikeList;
    // Local y is height above the feet. Trace the hilt to the point in
    // overlapping sections so empty corners of diagonal slashes cannot hit.
    inline void Strike(const ADreamAshFighter& F,Boxes& Out)
    {
        const auto Id=F.CurrentMoveId;
        auto Add=[&](FVector2D Center,double X,double Y)
        {
            auto& B=Out.AddDefaulted_GetRef();
            B.CenterOffset=F.PosXZ+FVector2D(Center.X*F.FacingSign,Center.Y);
            B.HalfExtents={X,Y};
        };
        if(Id=="6L"){Add({119,175},77,26);return;}
        if(Id=="jL"){Add({65,155},42,39);return;}
        const auto Sword=Steel(Contact(Id,F.StateFrame-F.ActiveMove.StartupFrames,F.bReverseSwipe));
        const bool Cut=Id=="j2H";
        const double Radius=Cut?23.:F.ActiveMove.Damage>=700?20.:16.;
        // Include the extended arm on a thrust so it works at point blank.
        if(!Cut && Sword.Hand.X>49.)
            Add({(30.+Sword.Hand.X)*.5,Sword.Hand.Y},(Sword.Hand.X-30.)*.5+8.,Radius+8.);
        for(int I=0;I<=11;++I)
            Add(FMath::Lerp(Sword.Hand,Sword.Tip,I/11.),Radius,Radius);
    }
    inline Cel Select(const ADreamAshFighter& F,const ADreamAshGameMode* Game)
    {
        using St=EFighterState;
        const int T=F.StateFrame;
        const auto& S=F.SwordMotion;
        const Cel Rest{TEXT("reverie"),(T%150)*2/5},Low{TEXT("guard"),0},Rise{TEXT("motion"),2},Fall{TEXT("motion"),3};
        const Cel Ready{TEXT("foil"),0},Settle{TEXT("poise"),2},Coil{TEXT("rush"),0},Salute{TEXT("finale"),0};
        const Cel Down{TEXT("hurt"),3},Toss{TEXT("hurt"),2},Wince{TEXT("hurt"),1};
        const Cel High{TEXT("deflect"),0},Kneel{TEXT("deflect"),2},Air{TEXT("guard"),3};
        if(F.ImpactPose==3)return {TEXT("deflect"),3};
        if(F.ImpactPose==4)return F.PosXZ.Y>.5?Air:Cel{TEXT("deflect"),1};
        if(F.ImpactPose==5)return {TEXT("guard"),2};
        switch(F.State)
        {
        case St::Idle:
            if(Game && Game->GetRoundTransitionFrames()>0)
            {
                const auto* Other=F.PlayerIndex==0?Game->FighterP2.Get():Game->FighterP1.Get();
                if(Other && Other->CurrentHP<F.CurrentHP)return T<14?Salute:T<26?Cel{TEXT("finale"),3}:Cel{TEXT("win"),0};
            }
            if(S.Reply>8)return {TEXT("deflect"),3};
            if(S.Reply>0)return S.Reply>4?Ready:Settle;
            if(S.Brake>0)return S.Brake>4?Cel{TEXT("rush"),3}:Settle;
            if(F.VisualLandFrames>4)return Coil;
            if(F.VisualLandFrames>0 || (F.Posture.rise>=0 && F.Posture.rise<5))return Settle;
            if(S.Close>0)return S.Close<=3?Cel{TEXT("passage"),3}:S.Close<=7?Ready:Cel{TEXT("poise"),3};
            return Rest;
        case St::Crouch:return T<3?Cel{TEXT("razor"),1}:Low;
        case St::WalkForward:case St::WalkBackward:
        {
            static constexpr Cel Steps[]={{TEXT("advance"),0},{TEXT("passage"),0},{TEXT("advance"),3},{TEXT("passage"),1},
                {TEXT("passage"),2},{TEXT("advance"),1},{TEXT("advance"),2},{TEXT("passage"),3}};
            if(S.Lift>0 && S.Lift<3)return High;
            return Steps[FMath::RoundToInt(F.Footwork.phase*2.f)%8];
        }
        case St::DashForward:return {TEXT("rush"),T<2?0:T<5?1:T<8?2:3};
        case St::Backdash:return T<2?Coil:T<9?Cel{TEXT("motion"),1}:Fall;
        case St::JumpStartup:return Coil;
        case St::Airborne:return F.VelXZ.Y>145?Rise:F.VelXZ.Y> -125?Cel{TEXT("motion"),1}:Fall;
        case St::AirDash:return F.bAirDashBackward?Cel{TEXT("motion"),1}:T<3?Rise:T<8?Cel{TEXT("motion"),0}:Fall;
        case St::StandBlockstun:return {TEXT("guard"),1};
        case St::CrouchBlockstun:return {TEXT("guard"),2};
        case St::AirBlockstun:return Air;
        case St::StandHitstun:return {TEXT("hurt"),0};
        case St::CrouchHitstun:return Wince;
        case St::AirHitstun:return Toss;
        case St::Knockdown:return F.bSweepFall && T<7?Toss:Down;
        case St::KO:return F.PosXZ.Y>.5?Toss:Down;
        case St::Wakeup:return T<4?Wince:T<8?Low:Settle;
        default:break;
        }
        const auto Id=F.CurrentMoveId;
        const auto& M=F.ActiveMove;
        const int D=T-M.StartupFrames,E=D-M.ActiveFrames,Left=M.RecoveryFrames-E;
        if(M.Pattern=="Vanish")
        {
            if(E>=0)return F.PosXZ.Y>.5?Fall:E<3?Cel{TEXT("rush"),3}:Settle;
            if(F.VelXZ.Y>100)return Rise;
            if(F.VelXZ.Y< -100)return Fall;
            return F.VelXZ.X*F.FacingSign<0?Cel{TEXT("motion"),1}:Cel{TEXT("rush"),T<2?1:2};
        }
        if(M.Pattern=="Parry")
        {
            if(E<0)return M.bAirMove?Air:Id=="2S1"?Kneel:High;
            if(M.bAirMove)return Fall;
            if(Id=="2S1")return E<5?Cel{TEXT("low"),0}:Low;
            return E<4?Ready:E<8?Cel{TEXT("razor"),0}:Settle;
        }
        if(Id=="AltSuper")
        {
            if(M.bAirMove)return D<-4?Rise:D<0?Air:D<11?Cel{TEXT("air"),1}:Fall;
            return D<-3?Salute:D<0?High:D<11?Cel{TEXT("deflect"),1}:D<17?Ready:Settle;
        }
        if(Id=="Super" && Game && Game->SuperFlashFramesRemaining>0)
            return Game->SuperFlashFramesRemaining>10?Salute:Cel{TEXT("finale"),1};
        if(D>=0 && E<0)return Contact(Id,D,F.bReverseSwipe);
        if(Id=="5L")
        {
            const int side=F.bReverseSwipe?6:0;
            if(D<0)return T==0?Ready:Cel{TEXT("flick"),side+T-1};
            return E<3?Cel{TEXT("flick"),side+3+E}:Settle;
        }
        if(Id=="5M")
        {
            static constexpr int Lift[]={0,0,1,2,3,3,4};
            if(D<0)return {TEXT("tempo"),Lift[FMath::Clamp(T,0,6)]};
            return E<4?Cel{TEXT("tempo"),8+E}:Settle;
        }
        if(Id=="Super")return E<6?Cel{TEXT("motion"),0}:E<12?Cel{TEXT("rush"),3}:E<21?Cel{TEXT("finale"),3}:E<32?Salute:Settle;
        if(Id=="j2H")
        {
            if(D<-1)return {TEXT("vault"),FMath::Min(3,T/2)};
            if(D<0)return {TEXT("cleave"),0};
            return E<3?Cel{TEXT("cleave"),3}:Fall;
        }
        if(M.bAirMove)
        {
            if(D<0)return Id=="jL"?Rise:Id=="jM"?Air:D<-5?Air:Cel{TEXT("cleave"),1};
            return Id=="jL"?(E<2?Air:Fall):E<2?Contact(Id,M.ActiveFrames-1):Fall;
        }
        if(Id=="2L" || Id=="2M" || Id=="2H" || Id=="3H")
        {
            if(D<0)return D<-4?Low:Id=="2H"?Cel{TEXT("guard"),2}:Cel{TEXT("low"),0};
            if(Id=="2L")return E<2?Cel{TEXT("low"),0}:Low;
            if(E<2)return Contact(Id,M.ActiveFrames-1);
            if(Id=="2H" && E<8)return Kneel;
            return Left>4?Cel{TEXT("razor"),1}:Low;
        }
        if(D<0)
        {
            if(Id=="6M")return D<-20?Settle:D<-15?Coil:D<-10?Ready:D<-6?High:D<-3?Cel{TEXT("cleave"),1}:Cel{TEXT("arc"),0};
            if(Id=="6L")return D<-3?Settle:Coil;
            if(Id=="6H")return D<-8?Ready:D<-4?Coil:Cel{TEXT("foil"),1};
            return D<-7?Ready:D<-3?Cel{TEXT("foil"),1}:Id=="5H"?Cel{TEXT("finale"),1}:Cel{TEXT("point"),0};
        }
        if(Id=="6L")return E<2?Coil:Settle;
        if(E<2)return Contact(Id,M.ActiveFrames-1);
        if(Left<=4)return Settle;
        if(Id=="6H" && E<8)return High;
        if(Id=="6M" && E<8)return Coil;
        if(Id=="5H" && E<9)return {TEXT("rush"),3};
        return Ready;
    }
}

