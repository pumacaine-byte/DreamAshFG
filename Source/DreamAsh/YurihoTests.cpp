#include "DreamAshGameMode.h"
#include "DreamAshFighter.h"
#include "DreamAshProjectile.h"
#include "YurihoCels.h"
#include "MirrorSlice.h"
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshYurihoTest,"DreamAsh.Combat.Yuriho",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshYurihoTest::RunTest(const FString& Parameters)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,TEXT("YurihoLab"));
    if(!TestNotNull(TEXT("Game world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* GM=World->SpawnActor<ADreamAshGameMode>();
    auto* A=World->SpawnActor<ADreamAshFighter>();
    auto* B=World->SpawnActor<ADreamAshFighter>();
    GM->FighterP1=A; GM->FighterP2=B;
    GM->bTrainingMode=true; GM->bTestP1Override=true;
    A->InitFighter(0,EDreamAshCharacterId::Yuriho,{-89,0},1,GM);
    B->InitFighter(1,EDreamAshCharacterId::Carmilla,{36,0},-1,GM);

    for(int Sign:{1,-1})
    {
        auto Reset=[&](double Left=-89.,double Right=36.)
        {
            for(ADreamAshProjectile* P:GM->ActiveProjectiles) if(IsValid(P))P->Destroy();
            GM->ActiveProjectiles.Reset();
            GM->SuperFlashFramesRemaining=GM->HitstopFramesRemaining=GM->RoundTransitionFrames=0;
            GM->P2Mode=EP2ControlMode::CPUFighter; GM->TrainingResetDelay=-1;
            A->ResetForNewRound({Left*Sign,0},Sign);
            B->ResetForNewRound({Right*Sign,0},-Sign);
            A->SuperMeter=6000;
        };
        auto Tick=[&](int Btn=0,int X=0,int Z=0)
        {
            GM->TestP1Buttons=Btn; GM->TestP1DirX=X*Sign; GM->TestP1DirZ=Z;
            GM->StepDeterministicFrame(nullptr);
        };
        auto Run=[&](int N){while(N-->0)Tick();};
        auto Cel=[&]()
        {
            const auto P=YurihoCels::Pose(*A,GM);
            return FString::Printf(TEXT("%s_%02d"),P.Sheet,P.Cell);
        };
        Reset();
        TSet<FString> Loop;
        for(int I=0;I<120;++I){Loop.Add(Cel());Tick();}
        TestEqual(TEXT("Twelve held drawings per breath"),Loop.Num(),12);
        TestEqual(TEXT("Idle wraps on the beat"),Cel(),FString(TEXT("idle_00")));

        // Run the same spacing inputs facing either way. Test the actual
        // sprites selected after collision, including reversal and braking.
        for(int D:{1,-1})
        {
            Reset(-190.,210.);
            const int N=D>0?YurihoWalk::Forward:YurihoWalk::Back;
            const double Speed=D>0?A->Spec.WalkForwardSpeed:A->Spec.WalkBackwardSpeed;
            TSet<FString> Steps;
            for(int I=0;I<7+N;++I)
            {
                const double X=A->PosXZ.X;
                Tick(0,D);
                TestTrue(TEXT("No change in walk speed"),FMath::Abs(A->PosXZ.X-X-Sign*D*Speed/60.)<.01);
                if(I<7)TestEqual(TEXT("Seamless entry"),A->QuietStep.Opening,I+1);
                else Steps.Add(Cel());
            }
            TestEqual(TEXT("All gait cels in a complete cycle"),Steps.Num(),8);
            const double Phase=A->QuietStep.Phase;
            Tick(0,-D);
            const double Change=A->QuietStep.Phase-Phase;
            TestTrue(TEXT("Reverse on the planted leg"),A->QuietStep.Opening==0 && FMath::Min(FMath::Abs(Change),1.-FMath::Abs(Change))<.041);
            const double Stopped=A->PosXZ.X;
            for(int I=0;I<10;++I){Tick(); TestTrue(TEXT("Gather on release"),(Cel()=="walk_08" || Cel()=="walk_09" || Cel()=="walk_10"));}
            Tick();
            TestTrue(TEXT("Back in guard without drift"),A->PosXZ.X==Stopped && Cel().StartsWith(TEXT("idle")));
            Reset();
            Tick(0,D); Tick();
            TestTrue(TEXT("Tap does not leave a pending step"),Cel().StartsWith(TEXT("idle")));
            Reset(-150.,140.);
            for(int I=0;I<12;++I)Tick(0,D);
            Tick();
            Tick(BTN_Light);
            TestTrue(TEXT("Can strike while settling"),A->CurrentMoveId=="5L" && !A->QuietStep.Direction);
        }
        YurihoWalk::Track Wall;
        for(int I=0;I<30;++I)Wall.Advance(I,Sign*1020.,Sign,1,false);
        TestTrue(TEXT("No treadmill at a locked position"),Wall.Direction==0);

        struct FKick{FName Key; int X,Z,Button,Minimum; const TCHAR* Contact;};
        const FKick Kicks[]={{"5M",0,0,BTN_Medium,16,TEXT("m5_05")},
            {"6M",1,0,BTN_Medium,20,TEXT("cork_03")},
            {"3H",1,-1,BTN_Heavy,20,TEXT("h3_05")}};
        for(const auto& K:Kicks)
        {
            const auto& M=A->Spec.Moves.FindChecked(K.Key);
            const FString Label=FString::Printf(TEXT("Yuriho %s facing %d"),*K.Key.ToString(),Sign);
            Reset(-210.,210.);
            Tick(K.Button,K.X,K.Z);
            TSet<FString> Art;
            for(int I=0;I<M.StartupFrames+M.ActiveFrames+M.RecoveryFrames;++I)
            {
                Art.Add(Cel());
                if(I==M.StartupFrames)TestEqual(Label+TEXT(" contact cel"),Cel(),FString(K.Contact));
                Tick();
            }
            TestTrue(Label+TEXT(" distinct drawings on miss"),Art.Num()>=K.Minimum);
            TestEqual(Label+TEXT(" misses outside range"),B->CurrentHP,B->Spec.MaxHP);
            Reset();
            Tick(K.Button,K.X,K.Z);
            Run(M.StartupFrames-1);
            TestEqual(Label+TEXT(" no early hit"),B->CurrentHP,B->Spec.MaxHP);
            Tick();
            TestEqual(Label+TEXT(" hit on schedule"),B->Spec.MaxHP-B->CurrentHP,M.Damage);
            for(int I=0;I<M.HitstopFrames;++I)
            {
                TestEqual(Label+TEXT(" hold through contact"),Cel(),FString(K.Contact));
                Tick();
            }
            if(K.Key=="3H")
            {
                Tick();
                TestTrue(TEXT("Sweep has a grounded exit"),Cel().StartsWith(TEXT("h3_")));
                Tick(BTN_Light);
                TestTrue(TEXT("Sweep exit yields to the next input"),A->CurrentMoveId=="5L" && Cel().StartsWith(TEXT("l5_")));
            }
        }
        Reset(-223.,75.);
        Run(4); Tick(BTN_Special2,1); Run(10);
        const double Short=(A->ShadowPos.X-A->PosXZ.X)*Sign;
        TestTrue(TEXT("Tap sets a short mark"),A->ShadowLive && Short>0 && Short<200);
        for(int I=0;I<40;++I)Tick(BTN_Special2,1);
        TestTrue(TEXT("Hold keeps original mark until release"),A->ShadowLive &&
            FMath::Abs((A->ShadowPos.X-A->PosXZ.X)*Sign-Short)<.1 && A->ShadowCharge==36);
        Tick();
        const FVector2D Mark=A->ShadowPos;
        TestTrue(TEXT("Charged release replaces the mark"),A->ShadowLive && (Mark.X-A->PosXZ.X)*Sign>500.);
        Run(10);
        const int Heat=A->SuperMeter;
        Tick(BTN_Special2);
        TestTrue(TEXT("Instant free return consumes mark"),A->PosXZ.Equals(Mark,.1) && !A->ShadowLive && A->SuperMeter==Heat);
        Reset(-156.,156.);
        Tick(BTN_Special1,0,-1); Run(15);
        TestTrue(TEXT("Retreat rises backward and sends three kunai"),A->PosXZ.Y>30. && A->PosXZ.X*Sign< -200. && GM->ActiveProjectiles.Num()==3);
        for(int X:{0,1})
        {
            Reset(-156.,156.);
            Tick(BTN_Special1,X);
            for(int I=0;I<120 && B->CurrentHP==B->Spec.MaxHP;++I) Tick();
            TestEqual(TEXT("Single projectile damage"),B->Spec.MaxHP-B->CurrentHP,X?1020:145);
            TestTrue(TEXT("Only Fuma stuns"),B->FumaStunned==(X==1));
        }
        const int Super=BTN_Special1|BTN_Special2;
        for(int Scenario=0;Scenario<5;++Scenario)
        {
            Reset(Scenario==1?855.:-130.,Scenario==1?1010.:Scenario==3?100.:55.);
            if(Scenario==2){B->PosXZ.Y=115; B->State=EFighterState::Airborne; B->VelXZ.Y=120;}
            if(Scenario==4){B->ComboCounter=3; B->StunRemaining=12; B->State=EFighterState::StandHitstun;}
            const FString Label=FString::Printf(TEXT("Mirror Slice %d facing %d"),Scenario,Sign);
            const int Before=B->ComboCounter;
            int Count=0,Prev=B->CurrentHP;
            for(int I=0;I<90 && Count<12;++I)
            {
                Tick(I?0:Super);
                if(B->CurrentHP==Prev)continue;
                TestTrue(Label+TEXT(" individual hit"),B->CurrentHP<Prev);
                Prev=B->CurrentHP;
                TestEqual(Label+TEXT(" combo counter"),B->ComboCounter,Before+(++Count));
                TestEqual(Label+TEXT(" scheduled beat"),A->MirrorAge(),MirrorSlice::Beat[Count-1]);
                TestTrue(Label+TEXT(" knockdown only on final hit"),B->bForcedDown==(Count==12));
            }
            TestEqual(Label+TEXT(" exact hits"),Count,12);
            int Expected=0;
            for(int Cut=0;Cut<12;++Cut)
                Expected+=FMath::RoundToInt(MirrorSlice::Damage(Scenario==4?1634:2150,Cut)*(100.-7.*Cut)/100.);
            TestEqual(Label+TEXT(" individual cuts incur repeat scaling"),B->Spec.MaxHP-B->CurrentHP,Expected);
            TestTrue(Label+TEXT(" finisher launches"),B->State==EFighterState::AirHitstun && B->VelXZ.Y>0);
            Run(36);
            TestEqual(Label+TEXT(" no extra damage"),B->CurrentHP,Prev);
        }
        Reset();
        GM->P2Mode=EP2ControlMode::DummyStandGuard;
        int Blocks=0,HP=B->CurrentHP;
        for(int I=0;I<95;++I)
        {
            Tick(I?0:Super);
            if(HP!=B->CurrentHP)++Blocks;
            HP=B->CurrentHP;
        }
        TestEqual(TEXT("All cuts connect on guard"),Blocks,12);
        TestTrue(TEXT("Guard plays full flurry without a combo"),A->MirrorCuts==12 && A->MirrorHits==0 && B->ComboCounter==0);
        TestEqual(TEXT("Total chip across the flurry"),B->Spec.MaxHP-B->CurrentHP,40);

        Reset(-300.,300.);
        Tick(Super);
        int LastTick=-1;
        for(int I=0;I<85;++I){LastTick=FMath::Max(LastTick,A->MirrorAge()); Tick();}
        TestEqual(TEXT("Whiff finishes on the last authored tick"),LastTick,47);
        TestTrue(TEXT("Full flurry in empty space"),A->MirrorCuts==12 && !A->MirrorHits && B->CurrentHP==B->Spec.MaxHP);

        Reset(-300.,300.);
        Tick(Super); Run(34);
        const int Missed=A->MirrorCuts;
        TestTrue(TEXT("Opening cuts missed"),Missed>=3 && Missed<11 && !A->MirrorHits);
        B->PosXZ.X=A->PosXZ.X+Sign*122.;
        Run(32);
        TestTrue(TEXT("Late entry takes only the remaining cuts"),A->MirrorCuts==12 && A->MirrorHits==12-Missed &&
            B->CurrentHP<B->Spec.MaxHP && B->Spec.MaxHP-B->CurrentHP<2150 && B->bForcedDown);

        for(bool InRange:{false,true})
        {
            if(InRange)Reset(); else Reset(-300.,300.);
            Tick(Super); Run(InRange?35:28);
            const int Started=A->MirrorCuts,Hits=A->MirrorHits,Prev=B->CurrentHP;
            TestTrue(TEXT("Interrupt window during flurry"),Started>0 && Started<12 && (Hits>0)==InRange && !A->IsFullyInvulnerableNow());
            const auto Jab=B->Spec.Moves.FindChecked("5L");
            const auto Center=A->GetWorldBodyHurtbox().CenterOffset;
            TestTrue(TEXT("Incoming strike interrupts Mirror Slice"),A->CheckAndResolveIncomingHitbox(B,Jab,Center,{18,18},false));
            TestTrue(TEXT("Damage cancels attack immediately"),A->CurrentHP<A->Spec.MaxHP && A->MirrorAge()<0);
            for(int I=0;I<A->Specials.count;++I)
                TestTrue(TEXT("No lingering mirror cuts"),A->Specials.marks[I].key.style!=AshShow::Art::Mirror);
            // The training dummy heals 42 ticks after the combo drops.
            int LastHP=Prev;
            for(int I=0;I<80;++I)
            {
                Tick();
                TestTrue(TEXT("No more damage after interruption"),B->CurrentHP>=LastHP);
                LastHP=B->CurrentHP;
            }
            TestTrue(TEXT("Flurry stays canceled"),A->MirrorCuts==Started && A->MirrorHits==Hits);
        }

        Reset(-300.,300.);
        B->StepFighterFrame(0,0,BTN_Special1,A);
        Run(9);
        TestTrue(TEXT("Sanguine Arrow in flight"),GM->ActiveProjectiles.Num()==1);
        Tick(Super);
        for(int I=0;I<72 && A->CurrentHP==A->Spec.MaxHP;++I)Tick();
        const int Interrupted=A->MirrorCuts;
        TestTrue(TEXT("Arrow interrupts the active flurry"),A->CurrentHP<A->Spec.MaxHP && A->MirrorAge()<0 &&
            Interrupted>0 && Interrupted<12);
        Run(60);
        TestEqual(TEXT("No cuts after projectile hit"),A->MirrorCuts,Interrupted);
    }
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
