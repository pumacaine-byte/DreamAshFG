#pragma once
#include "DreamAshGameMode.h"
#include "DreamAshFighter.h"

// Hand-timed exposures in simulation ticks. Negative ticks anticipate the
// first active tick. Hitstop retains the drawing and its registration.
namespace YurihoCels
{
    struct Key { const TCHAR* Sheet; int32 Cell; };
    template<size_t N>
    inline Key At(const Key (&Track)[N],int32 Tick)
    {
        return Track[FMath::Clamp(Tick,0,int32(N)-1)];
    }
    inline Key Attack(FName Move,int32 Delta)
    {
        if(Move=="5L")
        {
            static constexpr Key Frames[]={
                {TEXT("l5"),0},{TEXT("l5"),0},{TEXT("l5"),1},{TEXT("l5"),1},
                {TEXT("l5"),2},{TEXT("l5"),2},{TEXT("l5"),2},{TEXT("l5"),2},
                {TEXT("l5"),1},{TEXT("l5"),3},{TEXT("fold"),2},{TEXT("fold"),3}};
            return At(Frames,Delta+4);
        }
        if(Move=="6L")
        {
            static constexpr Key Frames[]={
                {TEXT("l6"),0},{TEXT("l6"),0},{TEXT("l6"),1},{TEXT("l6"),1},
                {TEXT("l6"),2},{TEXT("l6"),2},{TEXT("l6"),2},{TEXT("l6"),2},
                {TEXT("l6"),3},{TEXT("l6"),3},{TEXT("fold"),2},{TEXT("fold"),3}};
            return At(Frames,Delta+4);
        }
        if(Move=="2L")
        {
            static constexpr Key Frames[]={
                {TEXT("l2"),0},{TEXT("l2"),0},{TEXT("l2"),1},{TEXT("l2"),1},
                {TEXT("l2"),2},{TEXT("l2"),2},{TEXT("l2"),2},{TEXT("l2"),2},
                {TEXT("l2"),1},{TEXT("l2"),3},{TEXT("crouch"),1},{TEXT("crouch"),0}};
            return At(Frames,Delta+4);
        }
        if(Move=="jL")
        {
            static constexpr Key Frames[]={
                {TEXT("lj"),0},{TEXT("lj"),0},{TEXT("lj"),1},{TEXT("lj"),1},
                {TEXT("lj"),2},{TEXT("lj"),2},{TEXT("lj"),2},{TEXT("lj"),2},
                {TEXT("lj"),1},{TEXT("lj"),3},{TEXT("jump"),4},{TEXT("jump"),4}};
            return At(Frames,Delta+4);
        }
        if(Move=="5M")
        {
            static constexpr Key Frames[]={
                {TEXT("m5"),0},{TEXT("m5"),0},{TEXT("m5"),1},{TEXT("m5"),2},{TEXT("m5"),12},{TEXT("m5"),3},{TEXT("m5"),13},
                {TEXT("m5"),5},{TEXT("m5"),5},{TEXT("m5"),6},{TEXT("m5"),14},
                {TEXT("m5"),8},{TEXT("m5"),15},{TEXT("m5"),9},{TEXT("m5"),10},{TEXT("m5"),10},{TEXT("m5"),11},{TEXT("fold"),2},{TEXT("fold"),3}};
            return At(Frames,Delta+7);
        }
        if(Move=="2M")
        {
            static constexpr Key Frames[]={
                {TEXT("m2"),0},{TEXT("m2"),0},{TEXT("m2"),4},{TEXT("m2"),4},{TEXT("m2"),1},{TEXT("m2"),1},{TEXT("m2"),5},
                {TEXT("m2"),2},{TEXT("m2"),2},{TEXT("m2"),6},{TEXT("m2"),6},
                {TEXT("m2"),7},{TEXT("m2"),7},{TEXT("m2"),3},{TEXT("m2"),3},{TEXT("crouch"),3},{TEXT("crouch"),2},{TEXT("crouch"),1},{TEXT("crouch"),0}};
            return At(Frames,Delta+7);
        }
        if(Move=="6M")
        {
            // 25-frame acrobatic feint-step & handspring corkscrew into Clock Hand overhead (Delta == 0 -> cork_03!)
            static constexpr Key Frames[]={
                {TEXT("pivot"),0},{TEXT("pivot"),1},{TEXT("crouch"),1},{TEXT("dash"),0},{TEXT("dash"),1},
                {TEXT("run"),0},{TEXT("jump"),0},{TEXT("jump"),1},{TEXT("roll"),0},
                {TEXT("m6"),0},{TEXT("m6"),1},{TEXT("dash"),2},{TEXT("cork"),0},{TEXT("m6"),2},{TEXT("cork"),1},
                {TEXT("m6"),3},{TEXT("m6"),12},{TEXT("cork"),2},{TEXT("m6"),4},{TEXT("m6"),13},{TEXT("m6"),5},
                {TEXT("m6"),8},{TEXT("m6"),14},{TEXT("m6"),6},{TEXT("m6"),7},
                {TEXT("cork"),3},{TEXT("m6"),15},
                {TEXT("m6"),15},{TEXT("m6"),9},{TEXT("m6"),10},{TEXT("m6"),10},{TEXT("m6"),10},{TEXT("stop"),1},
                {TEXT("m6"),11},{TEXT("m6"),11},{TEXT("stop"),2},{TEXT("stop"),2},{TEXT("fold"),0},{TEXT("fold"),0},
                {TEXT("fold"),1},{TEXT("fold"),1},{TEXT("fold"),2},{TEXT("fold"),3}};
            return At(Frames,Delta+25);
        }
        if(Move=="jM")
        {
            static constexpr Key Frames[]={
                {TEXT("mj"),0},{TEXT("mj"),0},{TEXT("mj"),0},{TEXT("mj"),4},{TEXT("mj"),1},{TEXT("mj"),7},{TEXT("mj"),5},
                {TEXT("mj"),2},{TEXT("mj"),2},{TEXT("mj"),2},{TEXT("mj"),6},{TEXT("mj"),6},
                {TEXT("mj"),3},{TEXT("mj"),3},{TEXT("jump"),4},{TEXT("jump"),4},{TEXT("jump"),4},{TEXT("tuck"),3},{TEXT("tuck"),3},{TEXT("tuck"),3}};
            return At(Frames,Delta+7);
        }
        if(Move=="5H")
        {
            static constexpr Key Frames[]={
                {TEXT("h5"),0},{TEXT("h5"),0},{TEXT("h5"),1},{TEXT("h5"),1},{TEXT("h5"),2},{TEXT("h5"),2},{TEXT("h5"),3},{TEXT("h5"),4},
                {TEXT("h5"),5},{TEXT("h5"),5},{TEXT("h5"),5},
                {TEXT("h5"),6},{TEXT("h5"),6},{TEXT("stow"),0},{TEXT("stow"),1},{TEXT("stow"),2},{TEXT("stow"),2},{TEXT("stow"),3},{TEXT("h5"),7},{TEXT("h5"),7},{TEXT("fold"),1},{TEXT("fold"),2},{TEXT("fold"),3}};
            return At(Frames,Delta+8);
        }
        if(Move=="6H")
        {
            static constexpr Key Frames[]={
                {TEXT("h5"),0},{TEXT("h5"),1},{TEXT("h6"),0},{TEXT("h6"),0},{TEXT("h6"),1},{TEXT("h6"),1},{TEXT("h6"),2},{TEXT("h6"),2},
                {TEXT("h6"),3},{TEXT("h6"),3},{TEXT("h6"),4},{TEXT("h6"),4},{TEXT("h6"),4},
                {TEXT("h6"),5},{TEXT("h6"),5},{TEXT("h6"),6},{TEXT("h6"),6},{TEXT("stow"),0},{TEXT("stow"),1},{TEXT("stow"),2},{TEXT("h6"),7},{TEXT("h6"),7},{TEXT("fold"),1},{TEXT("fold"),2},{TEXT("fold"),3}};
            return At(Frames,Delta+8);
        }
        if(Move=="2H")
        {
            static constexpr Key Frames[]={
                {TEXT("h2"),0},{TEXT("h2"),0},{TEXT("h2"),1},{TEXT("h2"),1},{TEXT("h2"),1},{TEXT("h2"),2},{TEXT("h2"),2},{TEXT("h2"),3},
                {TEXT("h2"),5},{TEXT("h2"),5},{TEXT("h2"),5},{TEXT("h2"),6},{TEXT("h2"),6},
                {TEXT("h2"),6},{TEXT("h6"),4},{TEXT("h6"),4},{TEXT("stow"),0},{TEXT("stow"),1},{TEXT("stow"),2},{TEXT("stow"),3},{TEXT("fold"),0},{TEXT("fold"),1},{TEXT("fold"),1},{TEXT("fold"),2},{TEXT("fold"),3}};
            return At(Frames,Delta+8);
        }
        if(Move=="3H")
        {
            static constexpr Key Frames[]={
                {TEXT("crouch"),1},{TEXT("h3"),0},{TEXT("h3"),0},{TEXT("h3"),1},{TEXT("h3"),1},{TEXT("h3"),2},{TEXT("h3"),3},{TEXT("h3"),4},
                {TEXT("h3"),5},{TEXT("h3"),5},{TEXT("h3"),8},{TEXT("h3"),9},
                {TEXT("h3"),6},{TEXT("h3"),6},{TEXT("h3"),10},{TEXT("h3"),11},{TEXT("h3"),7},{TEXT("crouch"),3},{TEXT("crouch"),2},{TEXT("crouch"),0},{TEXT("fold"),0},{TEXT("fold"),1},{TEXT("fold"),2},{TEXT("fold"),3}};
            return At(Frames,Delta+8);
        }
        if(Move=="jH")
        {
            static constexpr Key Frames[]={
                {TEXT("hj"),0},{TEXT("hj"),0},{TEXT("hj"),4},{TEXT("hj"),4},{TEXT("hj"),1},{TEXT("hj"),1},{TEXT("hj"),5},{TEXT("hj"),6},
                {TEXT("hj"),2},{TEXT("hj"),2},{TEXT("hj"),2},{TEXT("hj"),3},{TEXT("hj"),3},
                {TEXT("hj"),3},{TEXT("hj"),7},{TEXT("hj"),7},{TEXT("aircast"),0},{TEXT("aircast"),0},{TEXT("jump"),4},{TEXT("jump"),4},{TEXT("jump"),4},{TEXT("tuck"),3},{TEXT("tuck"),3},{TEXT("tuck"),3},{TEXT("tuck"),3}};
            return At(Frames,Delta+8);
        }
        if(Move=="5S1")
        {
            static constexpr Key Frames[]={
                {TEXT("kunai"),0},{TEXT("turn"),1},{TEXT("kunai"),1},{TEXT("kunai"),1},{TEXT("release"),0},{TEXT("release"),1},
                {TEXT("release"),1},{TEXT("release"),3},{TEXT("kunai"),3},{TEXT("fold"),0},{TEXT("fold"),1},{TEXT("fold"),2},
                {TEXT("fold"),3}};
            return At(Frames,Delta+5);
        }
        if(Move=="6S1")
        {
            static constexpr Key Frames[]={
                {TEXT("pivot"),0},{TEXT("pivot"),0},{TEXT("h5"),1},{TEXT("fuma"),0},{TEXT("fuma"),0},{TEXT("fuma"),4},
                {TEXT("fuma"),4},{TEXT("fuma"),5},{TEXT("fuma"),5},{TEXT("fuma"),1},{TEXT("fuma"),1},{TEXT("fuma"),6},
                {TEXT("fuma"),6},{TEXT("fuma"),7},{TEXT("fuma"),2},{TEXT("release"),1},{TEXT("release"),1},{TEXT("release"),1},
                {TEXT("release"),3},{TEXT("release"),3},{TEXT("release"),3},{TEXT("stop"),0},{TEXT("stop"),0},{TEXT("stop"),1},
                {TEXT("stop"),1},{TEXT("stop"),1},{TEXT("stop"),2},{TEXT("stop"),2},{TEXT("stop"),2},{TEXT("fold"),0},
                {TEXT("fold"),1},{TEXT("fold"),1},{TEXT("fold"),2},{TEXT("fold"),2},{TEXT("fold"),3},{TEXT("fold"),3}};
            return At(Frames,Delta+15);
        }
        if(Move=="2S1")
        {
            static constexpr Key Frames[]={
                {TEXT("rain"),0},{TEXT("rain"),0},{TEXT("jump"),1},{TEXT("pocket"),0},{TEXT("pocket"),0},{TEXT("pocket"),1},
                {TEXT("pocket"),1},{TEXT("aircast"),1},{TEXT("aircast"),1},{TEXT("rain"),1},{TEXT("rain"),1},{TEXT("rain"),1},
                {TEXT("rain"),2},{TEXT("rain"),2},{TEXT("rain"),2},{TEXT("pocket"),2},{TEXT("pocket"),2},{TEXT("rain"),3},
                {TEXT("rain"),3},{TEXT("rain"),3},{TEXT("aircast"),0},{TEXT("aircast"),0},{TEXT("jump"),4},{TEXT("jump"),4},
                {TEXT("jump"),4},{TEXT("jump"),4}};
            return At(Frames,Delta+12);
        }
        if(Move=="jS1")
        {
            static constexpr Key Frames[]={
                {TEXT("aircast"),0},{TEXT("aircast"),0},{TEXT("aircast"),1},{TEXT("aircast"),1},{TEXT("rain"),1},{TEXT("rain"),1},
                {TEXT("aircast"),2},{TEXT("aircast"),2},{TEXT("aircast"),2},{TEXT("pocket"),2},{TEXT("pocket"),2},{TEXT("aircast"),3},
                {TEXT("aircast"),3},{TEXT("jump"),4},{TEXT("jump"),4},{TEXT("jump"),4},{TEXT("jump"),4}};
            return At(Frames,Delta+6);
        }
        if(Move=="Super")
        {
            static constexpr Key Frames[]={
                {TEXT("super"),5},{TEXT("super"),5},{TEXT("super"),5},{TEXT("h6"),3},{TEXT("h6"),4},{TEXT("h6"),4},
                {TEXT("h6"),5},{TEXT("h6"),5},{TEXT("super"),6},{TEXT("super"),6},{TEXT("hj"),1},{TEXT("hj"),5},
                {TEXT("hj"),6},{TEXT("hj"),2},{TEXT("hj"),2},{TEXT("super"),7},{TEXT("super"),7},{TEXT("super"),8},
                {TEXT("super"),8},{TEXT("h6"),0},{TEXT("h6"),1},{TEXT("h6"),1},{TEXT("h6"),2},{TEXT("h6"),3},
                {TEXT("h6"),4},{TEXT("h6"),5},{TEXT("super"),6},{TEXT("super"),3},{TEXT("super"),5},{TEXT("super"),5},
                {TEXT("super"),5},{TEXT("super"),5},{TEXT("super"),9},{TEXT("super"),9},{TEXT("h5"),6},{TEXT("stow"),0},
                {TEXT("stow"),1},{TEXT("stow"),1},{TEXT("stow"),2},{TEXT("stow"),3},{TEXT("super"),10},{TEXT("super"),10},
                {TEXT("super"),11},{TEXT("super"),11},{TEXT("fold"),1},{TEXT("fold"),2},{TEXT("fold"),2},{TEXT("fold"),3}};
            return At(Frames,Delta+0);
        }
        return {TEXT("fold"),3};
    }
    inline Key Step(const YurihoWalk::Track& Walk, Key Idle)
    {
        if(!Walk.Direction)return Idle;
        // The original eight alternating poses are distance-driven in either
        // direction. Finish with the planted boot, then return to guard.
        if(Walk.Closing)
            return {TEXT("walk"),Walk.Closing<4?8:Walk.Closing<7?9:10};
        if(Walk.Opening && Walk.Opening<=3)return {TEXT("walk"),Walk.Direction>0?11:10};
        return {TEXT("walk"),FMath::RoundToInt(Walk.Phase*8.)%8};
    }
    inline Key Pose(const ADreamAshFighter& F,const ADreamAshGameMode* Game)
    {
        using St=EFighterState;
        const int T=F.StateFrame;
        const int Beat=F.AnimationTick();
        const auto Idle=Key{TEXT("idle"),(Beat/10%12)*10};
        if(F.ImpactPose==2)return {TEXT("h3"),5};
        if(F.ShadowCharge)return {TEXT("seal"),F.ShadowCharge<4?0:1};
        switch(F.State)
        {
        case St::Idle:
            if(Game && Game->GetRoundTransitionFrames()>0)
            {
                const auto* Rival=F.PlayerIndex==0?Game->FighterP2.Get():Game->FighterP1.Get();
                if(Rival && F.CurrentHP*Rival->Spec.MaxHP>Rival->CurrentHP*F.Spec.MaxHP)
                    return {TEXT("win"),T<6?0:T<14?1:T<26?2:3};
            }
            // 3C ends immediately on a clean hit. Animate its exit only while
            // neutral, so the very next input can replace it on this tick.
            if(Beat>=F.SweepFollowTick && Beat-F.SweepFollowTick<15)
            {
                static constexpr Key Recover[]={
                    {TEXT("h3"),5},{TEXT("h3"),8},{TEXT("h3"),9},{TEXT("h3"),6},
                    {TEXT("h3"),10},{TEXT("h3"),10},{TEXT("h3"),11},{TEXT("h3"),7},
                    {TEXT("crouch"),3},{TEXT("crouch"),2},{TEXT("crouch"),1},
                    {TEXT("crouch"),0},{TEXT("fold"),0},{TEXT("fold"),1},{TEXT("fold"),2}};
                return At(Recover,Beat-F.SweepFollowTick);
            }
            if(F.VisualLandFrames>0)
            {
                static constexpr Key Land[]={{TEXT("jump"),6},{TEXT("jump"),6},{TEXT("crouch"),2},{TEXT("crouch"),1},{TEXT("jump"),7},{TEXT("fold"),1},{TEXT("fold"),2}};
                return At(Land,7-F.VisualLandFrames);
            }
            if(F.Posture.rise>=0 && F.Posture.rise<4)
                return F.Posture.rise<3?Key{TEXT("crouch"),2-F.Posture.rise}:Key{TEXT("fold"),1};
            return Step(F.QuietStep,Idle);
        case St::WalkForward: case St::WalkBackward:
            return Step(F.QuietStep,Idle);
        case St::Crouch: return {TEXT("crouch"),FMath::Min(3,F.Posture.depth-1)};
        case St::JumpStartup: return {TEXT("jump"),T==0?0:1};
        case St::Airborne:
        {
            // Follow the launch parabola. Dropping from a special, air tech or dash
            // must pick up the descent instead of entering a second somersault.
            if(FMath::Abs(F.VelXZ.Y+T*F.Spec.GravityPerFrame-F.Spec.JumpVelocityZ)<12.)
            {
                if(T<3)return {TEXT("jump"),2};
                if(T<6)return {TEXT("jump"),3};
                if(T<10)return {TEXT("soar"),0};
                if(T<14)return {TEXT("jump"),4};
                if(T<17)return {TEXT("roll"),0};
                if(T<19)return {TEXT("soar"),1};
                if(T<21)return {TEXT("roll"),1};
                if(T<23)return {TEXT("soar"),2};
                if(T<25)return {TEXT("roll"),2};
                if(T<27)return {TEXT("soar"),3};
                if(T<30)return {TEXT("tuck"),0};
                if(T<34)return {TEXT("roll"),3};
                if(T<38)return {TEXT("jump"),4};
                if(T<43)return {TEXT("tuck"),3};
                if(T<48)return {TEXT("pocket"),3};
                return {TEXT("jump"),5};
            }
            if(F.VelXZ.Y>760)return {TEXT("jump"),2};
            if(F.VelXZ.Y>575)return {TEXT("jump"),3};
            if(F.VelXZ.Y>375)return {TEXT("soar"),0};
            if(F.VelXZ.Y>185)return {TEXT("jump"),4};
            if(F.VelXZ.Y> -300)return {TEXT("jump"),4};
            if(F.VelXZ.Y> -480)return {TEXT("tuck"),3};
            if(F.VelXZ.Y> -625)return {TEXT("pocket"),3};
            return {TEXT("jump"),5};
        }
        case St::DashForward:
        {
            static constexpr Key Sprint[]={{TEXT("dash"),0},{TEXT("dash"),1},{TEXT("dash"),2},{TEXT("dash"),3},
                {TEXT("run"),0},{TEXT("run"),1},{TEXT("run"),2},{TEXT("run"),3},
                {TEXT("stop"),0},{TEXT("stop"),1},{TEXT("stop"),2},{TEXT("stop"),3}};
            return At(Sprint,T);
        }
        case St::AirDash:
            if(!F.bAirDashBackward)
                return T<3?Key{TEXT("soar"),0}:T<8?Key{TEXT("soar"),1}:Key{TEXT("tuck"),3};
            [[fallthrough]];
        case St::Backdash:
        {
            static constexpr Key Retreat[]={{TEXT("jump"),0},{TEXT("jump"),1},{TEXT("tuck"),0},{TEXT("tuck"),1},
                {TEXT("soar"),3},{TEXT("tuck"),2},{TEXT("soar"),2},{TEXT("soar"),1},{TEXT("tuck"),3},
                {TEXT("jump"),6},{TEXT("jump"),7},{TEXT("fold"),1},{TEXT("fold"),2}};
            return At(Retreat,T);
        }
        case St::StandBlockstun: return {TEXT("guard"),T<5?1:0};
        case St::CrouchBlockstun: return {TEXT("guard"),2};
        case St::AirBlockstun: return {TEXT("guard"),3};
        case St::StandHitstun: return {TEXT("hit"),T<6?0:1};
        case St::CrouchHitstun: return {TEXT("hit"),2};
        case St::AirHitstun: return F.VelXZ.Y>220?Key{TEXT("hit"),3}:Key{TEXT("toss"),F.VelXZ.Y> -240?0:1};
        case St::KO: case St::Knockdown:
            if(F.PosXZ.Y>1 || (F.bSweepFall && T<F.SweepFallTicks))return {TEXT("toss"),T<5?0:1};
            if(T<14)return {TEXT("toss"),T<11?2:3};
            return {TEXT("down"),0};
        case St::Wakeup:
            if(T<6)return {TEXT("down"),1+T/2};
            return T==6?Key{TEXT("jump"),7}:Key{TEXT("fold"),2};
        case St::Attack:
        {
            const auto& M=F.ActiveMove;
            if(M.Pattern=="ShadowPlace")return T<4?Key{TEXT("seal"),1}:T<6?Key{TEXT("seal"),0}:Key{TEXT("fold"),2};
            if(M.Pattern=="ShadowReturn")return T<2?Key{TEXT("seal"),2}:T<4?Key{TEXT("seal"),3}:Key{TEXT("jump"),7};
            if(M.Pattern=="MirrorSlice" && Game && Game->SuperFlashFramesRemaining>0)
            {
                const int Time=24-Game->SuperFlashFramesRemaining;
                return {TEXT("super"),Time<5?0:Time<10?1:Time<16?2:Time<20?3:4};
            }
            return Attack(F.CurrentMoveId,T-M.StartupFrames);
        }
        default:return Idle;
        }
    }
    inline void Select(const ADreamAshFighter& F,const ADreamAshGameMode* Game,FString& Bank,int32& Frame)
    {
        const auto P=Pose(F,Game);
        Bank=P.Sheet;
        Frame=FMath::Max(0,P.Cell);
    }
}

