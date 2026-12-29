#include "DreamAshFighter.h"
#include "DreamAshGameMode.h"
#include "DreamAshSpriteCache.h"
#include "ViardicCels.h"
#include "AshSpecialCanvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNormalTimingTest,"DreamAsh.Combat.NormalTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNormalTimingTest::RunTest(const FString& Parameters)
{
    using Id=EDreamAshCharacterId;
    using St=EFighterState;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,TEXT("NormalTimingLab"));
    if(!TestNotNull(TEXT("world"),World))return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* GM=World->SpawnActor<ADreamAshGameMode>();
    auto* A=World->SpawnActor<ADreamAshFighter>();
    auto* B=World->SpawnActor<ADreamAshFighter>();
    GM->FighterP1=A; GM->FighterP2=B;
    B->InitFighter(1,Id::Reiju,{48,0},-1,GM);
    auto Reset=[&](int Face=1)
    {
        A->ResetForNewRound({-48.*Face,0},Face);
        B->ResetForNewRound({48.*Face,0},-Face);
    };
    int Tested=0,Guards=0;
    for(int i=0;i<DreamAshRosterSize;++i)
    {
        A->InitFighter(0,Id(i),{-48,0},1,GM);
        for(const auto& Pair:A->Spec.ShadowMoves)
        {
            const auto& M=Pair.Value;
            const auto Key=Pair.Key.ToString();
            const bool Light=Key.EndsWith(TEXT("L")), Heavy=Key.EndsWith(TEXT("H"));
            const int First=Light?4:Heavy?8:Key=="6M"?25:7;
            const FString Label=TEXT("Shadow ")+Key;
            TestEqual(Label+TEXT(" windup"),M.StartupFrames,First);
            TestEqual(Label+TEXT(" recovery"),M.RecoveryFrames,Light?4:Heavy?12:Key=="6M"?16:8);
            for(int t=0;t<AshPuppet::EndOfStrike(M)+M.RecoveryFrames;++t)
            {
                const bool Contact=(t>=First && t<First+(Light?4:M.ActiveFrames)) ||
                    (Key=="5H" && ((t>=AshPuppet::TalonStart(1) && t<AshPuppet::TalonEnd(1)) ||
                                   (t>=AshPuppet::TalonStart(2) && t<AshPuppet::TalonEnd(2))));
                TestEqual(Label+TEXT(" on release"),AshPuppet::StrikeIndex(M,t)>=0,Contact);
            }
            ++Tested;
        }
        for(const auto& Pair:A->Spec.Moves)
        {
            const auto Key=Pair.Key.ToString();
            const auto& M=Pair.Value;
            if(Key=="jHH" || Key=="jHHH")
            {
                const bool Last=Key=="jHHH";
                TestTrue(Key+TEXT(" separate linked heavy timing"),M.bAirMove && M.StartupFrames==(Last?5:4) &&
                    M.ActiveFrames==6 && M.RecoveryFrames==(Last?14:12) && M.Height==EAttackHeight::Air);
                continue;
            }
            if(!Key.EndsWith(TEXT("L")) && !Key.EndsWith(TEXT("M")) && !Key.EndsWith(TEXT("H")))continue;
            const FString Label=A->Spec.FolderKey+TEXT(" ")+Key;
            const bool Light=Key.EndsWith(TEXT("L")), Heavy=Key.EndsWith(TEXT("H")), Overhead=Key=="6M";
            const int Windup=Light?4:Heavy?8:Overhead?25:7;
            const int Active=Light?4:M.ActiveFrames, Recovery=Light?4:Heavy?12:Overhead?M.RecoveryFrames:8;
            TestTrue(Label+TEXT(" startup, active, recovery"),M.bTimedNormal && M.StartupFrames==Windup &&
                    M.ActiveFrames==Active && M.RecoveryFrames==Recovery);
            Reset();
            A->State=St::Attack; A->CurrentMoveId=Pair.Key; A->ActiveMove=M;
            for(int t=0;t<=Windup+Active+Recovery;++t)
            {
                A->StateFrame=t;
                FBox2DFrame Box;
                TestEqual(Label+FString::Printf(TEXT(" hitbox on frame %d"),t+1),A->GetActiveWorldHitbox(Box),t>=Windup && t<Windup+Active);
            }
            ++Tested;
            if((!Heavy && !Overhead && !Light) || M.Height==EAttackHeight::Throw)continue;
            for(int Late=0;Late<Active;++Late)
            {
                Reset();
                B->StepFighterFrame(1,M.Height==EAttackHeight::Low?-1:0,0,A);
                A->State=St::Attack; A->CurrentMoveId=Pair.Key; A->ActiveMove=M;
                A->StateFrame=Windup+Late;
                // Force a landing on the next simulation tick for airborne moves.
                if(M.bAirMove){A->PosXZ.Y=1; A->VelXZ.Y=-300.;}
                B->CheckAndResolveIncomingHitbox(A,A->ActiveMove,B->GetWorldBodyHurtbox().CenterOffset,{12,12},false);
                TestTrue(Label+TEXT(" blocked"),A->bMoveWasBlocked);
                A->bMoveHasConnected=true;
                const int End=Active+Recovery-Late, First=End-(Light?1:9);
                // Both clocks are frozen during hitstop. Press on the earliest free
                // tick, then verify the new jab actually entered startup that tick.
                for(int t=1;t<=End;++t)
                {
                    B->StepFighterFrame(0,0,t==First?BTN_Light:0,A);
                    A->StepFighterFrame(0,0,t==End?BTN_Light:0,B);
                    if(t==First-1)TestTrue(Label+TEXT(" still guarding"),B->StunRemaining==1);
                    if(t==First)TestTrue(Label+TEXT(" actionable guard exit"),B->CurrentMoveId=="5L" && B->StateFrame==0);
                    if(t<End)TestTrue(Label+TEXT(" still committed"),A->State==St::Attack && A->CurrentMoveId==Pair.Key);
                    if(t==End)TestTrue(Label+TEXT(" first free input"),A->CurrentMoveId=="5L" && A->StateFrame==0);
                }
                ++Guards;
            }
        }
        // Play the whole exchange at close range, with the attacker holding
        // back on recovery. The defender's jab must beat the attempted guard.
        for(int Face:{-1,1})
        {
            Reset(Face);
            for(int t=0;t<=8;++t)
            {
                A->StepFighterFrame(0,0,BTN_Heavy,B);
                B->StepFighterFrame(Face,0,0,A);
                A->StepOffenseFrame(B);
            }
            const FString Label=A->Spec.FolderKey+TEXT(" close 5H");
            TestTrue(Label+TEXT(" blocked on frame 9"),A->bMoveWasBlocked && B->StunRemaining>0);
            const int Free=B->StunRemaining;
            for(int t=1;t<=Free+4;++t)
            {
                A->StepFighterFrame(-Face,0,0,B);
                B->StepFighterFrame(0,0,t==Free?BTN_Light:0,A);
                B->StepOffenseFrame(A);
            }
            TestTrue(Label+TEXT(" jab punishes before guard"),A->CurrentHP<A->Spec.MaxHP && B->bMoveHasConnected && !B->bMoveWasBlocked);
        }
        for(int Wake=0;Wake<2;++Wake)
        {
            Reset();
            A->State=St::Wakeup; A->StateFrame=A->RiseTicks-1;
            A->StepFighterFrame(Wake?0:-1,0,Wake?BTN_Light:0,B);
            B->StepFighterFrame(0,0,BTN_Light,A);
            B->StateFrame=4;
            B->StepOffenseFrame(A);
            TestTrue(A->Spec.FolderKey+TEXT(" meaty beats jab and loses to guard"),
                Wake?A->CurrentHP<A->Spec.MaxHP:A->CurrentHP==A->Spec.MaxHP && B->bMoveWasBlocked);
        }
    }
    AddInfo(FString::Printf(TEXT("Verified %d normals and %d individual block timings"),Tested,Guards));
    A->InitFighter(0,Id::Viardic,{-48,0},1,GM);
    Reset();
    A->State=St::Wakeup; A->StateFrame=A->RiseTicks-1;
    A->StepFighterFrame(0,0,BTN_Special1,B);
    B->StepFighterFrame(0,0,BTN_Light,A);
    B->StateFrame=4;
    B->StepOffenseFrame(A);
    TestTrue(TEXT("frame-one wake-up parry"),A->ImpactPose==3 && A->CurrentHP==A->Spec.MaxHP);
    for(int Face:{1,-1})
    {
        Reset(Face);
        TSet<int> Drawings;
        for(int t=0;t<150;++t)
        {
            A->StateFrame=t;
            auto Cel=ViardicCels::Select(*A,GM);
            if(FString(Cel.Sheet)=="reverie")Drawings.Add(Cel.Index);
        }
        TestEqual(TEXT("complete idle loop"),Drawings.Num(),60);
        for(int n=0;n<4;++n)for(int t=0;t<12;++t)
        {
            A->StepFighterFrame(0,0,t==0?BTN_Light:0,B);
            TestTrue(TEXT("twelve ticks per whiff"),A->CurrentMoveId=="5L" && A->StateFrame==t);
            if(t>=4 && t<8)
            {
                const auto Cel=ViardicCels::Select(*A,GM);
                TestTrue(TEXT("alternating cuts"),FString(Cel.Sheet)=="slice" && Cel.Index==4*(n%2)+t-4);
                const auto Edge=ViardicCels::Steel(Cel);
                ADreamAshFighter::FStrikeList Parts;
                FBox2DFrame Box;
                TestTrue(TEXT("registered point"),A->GetActiveWorldHitbox(Box,&Parts) && !Parts.IsEmpty() &&
                    Parts.Last().CenterOffset.Equals(A->PosXZ+FVector2D(Edge.Tip.X*Face,Edge.Tip.Y),.01));
            }
        }
        // Inspect the actual painter output on a whiff, then move and turn
        // the actor. A stationary mark can lose opacity but never translate.
        for(int Cut=0;Cut<3;++Cut)
        {
            Reset(Face);
            B->PosXZ.X=Face*700.;
            A->bNextSwipe=Cut==1;
            const int Start=Cut==2?7:4;
            for(int t=0;t<=Start;++t)
            {
                A->StepFighterFrame(0,0,t?0:Cut==2?BTN_Medium:BTN_Light,B);
                A->StepOffenseFrame(B);
                if(t<Start) TestEqual(TEXT("no trail during windup"),A->Specials.count,0);
            }
            TestEqual(TEXT("one trail on contact"),A->Specials.count,1);
            if(A->Specials.count!=1)continue;
            const auto Mark=A->Specials.marks[0];
            TestTrue(TEXT("stroke direction"),Mark.face==Face && (Cut==2?Mark.key.dx>0:Cut==1?Mark.key.dy<0:Mark.key.dy>0));
            auto Read=[&](TArray<FVector2D>& Triangles)
            {
                float Ink=0.f;
                auto Collect=[&](AshShow::Cue C,FVector2D Origin,int Side)
                {
                    if(C.style!=AshShow::Art::Rapier)return;
                    auto Add=[&](AshImpact::P P){Triangles.Add(Origin+FVector2D(Side*P.x,-P.y));};
                    auto Pen=[&](AshImpact::P P,AshImpact::P Q,AshImpact::P R,
                        AshImpact::Color X,AshImpact::Color Y,AshImpact::Color Z,bool)
                    {
                        Add(P); Add(Q); Add(R); Ink+=X.a+Y.a+Z.a;
                    };
                    AshShow::Draw(C,Pen);
                };
                AshShow::FighterArt(*A,*B,Collect);
                return Ink;
            };
            TArray<FVector2D> First,Later;
            const float Full=Read(First);
            A->PosXZ.X+=77; A->FacingSign=-Face; A->StateFrame+=3;
            for(int t=0;t<4;++t)A->Specials.Tick();
            const float Faint=Read(Later);
            TestTrue(TEXT("same world vertices as the blade moves"),!First.IsEmpty() && First==Later);
            TestTrue(TEXT("only opacity decays"),Faint>0.f && Faint<Full);
            for(int t=4;t<Mark.limit;++t)A->Specials.Tick();
            TestEqual(TEXT("no leftover mark"),A->Specials.count,0);
        }
    }
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
