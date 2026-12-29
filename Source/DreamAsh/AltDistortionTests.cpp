#include "DreamAshGameMode.h"
#include "AshAlt.h"
#include "DreamAshFighter.h"
#include "DreamAshProjectile.h"
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshAltTest,"DreamAsh.Combat.AltDistortion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshAltTest::RunTest(const FString& Parameters)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,TEXT("AlternateLab"));
    if(!TestNotNull(TEXT("Game world"),World))return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* GM=World->SpawnActor<ADreamAshGameMode>();
    auto* A=World->SpawnActor<ADreamAshFighter>();
    auto* B=World->SpawnActor<ADreamAshFighter>();
    GM->FighterP1=A; GM->FighterP2=B;
    GM->Settings.ResetAllDefaults();
    GM->Settings.TrainingMeterMode=0;
    GM->bTrainingMode=true;
    GM->Devices.Reset();
    for(int Slot:{1,2})
    {
        auto& Pad=GM->Devices.AddDefaulted_GetRef();
        Pad.Slot=Slot; Pad.Kind=EDreamAshDeviceKind::Gamepad;
        Pad.PadIndex=100+Slot; Pad.bSimulated=true;
        int X,Z; uint16 Buttons;
        Pad.Held=DBtn_TriggerL;
        GM->ReadSlotInput(Slot,nullptr,X,Z,Buttons);
        TestTrue(TEXT("LT reads independently"),Buttons==BTN_AltSuper);
        Pad.Held=DBtn_TriggerR;
        GM->ReadSlotInput(Slot,nullptr,X,Z,Buttons);
        TestTrue(TEXT("RT retains the original chord"),Buttons==(BTN_Special1|BTN_Special2));
        Pad.Held=0;
    }
    using Id=EDreamAshCharacterId;
    for(int Who=0;Who<DreamAshRosterSize;++Who)
    for(int Sign:{1,-1})
    {
        A->InitFighter(0,Id(Who),{-158,0},Sign,GM);
        B->InitFighter(1,Who==0?Id::Yuriho:Id::Carmilla,{158,0},-Sign,GM);
        const FString Label=A->Spec.DisplayName+FString::Printf(TEXT(" facing %d "),Sign);
        const auto& Move=A->Spec.Moves.FindChecked("AltSuper");
        const auto& Main=A->Spec.Moves.FindChecked("Super");
        auto Reset=[&]()
        {
            for(auto& P:GM->ActiveProjectiles)if(IsValid(P))P->Destroy();
            GM->ActiveProjectiles.Reset();
            GM->SuperFlashFramesRemaining=GM->HitstopFramesRemaining=GM->RoundTransitionFrames=0;
            GM->P2Mode=EP2ControlMode::CPUFighter; GM->TrainingResetDelay=-1;
            GM->Devices[0].Held=0;
            const double HalfGap=Who==int(Id::Carmilla)?72.:158.;
            A->ResetForNewRound({-HalfGap*Sign,0},Sign);
            B->ResetForNewRound({HalfGap*Sign,0},-Sign);
            A->SuperMeter=10000;
        };
        auto Tick=[&](uint32 Held=DBtn_TriggerL)
        {
            GM->Devices[0].Held=Held;
            GM->StepDeterministicFrame(nullptr);
        };
        // Native jump, falling through the ground during startup, air dash,
        // then an airborne normal on contact. All use the same LT input.
        auto Jump=[&]()
        {
            Reset();
            Tick(DBtn_Up);
            for(int i=0;i<11;i++)Tick(0);
            TestTrue(Label+TEXT("jump airborne"),A->State==EFighterState::Airborne && A->PosXZ.Y>60);
        };
        Jump();
        Tick(DBtn_TriggerR);
        TestTrue(Label+TEXT("no R2 distortion in air"),A->CurrentMoveId!="Super" &&
            A->CurrentMoveId!="AltSuper" && GM->SuperFlashFramesRemaining==0);
        Jump();
        A->SuperMeter=4999;
        Tick();
        TestTrue(Label+TEXT("air heat gate"),A->State==EFighterState::Airborne && A->SuperMeter==4999);
        Jump();
        A->State=EFighterState::AirDash; A->VelXZ={800.*Sign,0};
        Tick();
        TestTrue(Label+TEXT("air dash to LT"),A->CurrentMoveId=="AltSuper" && A->ActiveMove.bAirMove);
        Jump();
        A->State=EFighterState::Attack; A->ActiveMove=A->Spec.Moves.FindChecked("jM");
        A->CurrentMoveId="jM"; A->bMoveHasConnected=true; A->StateFrame=9;
        Tick();
        TestTrue(Label+TEXT("air normal cancel"),A->CurrentMoveId=="AltSuper" && A->ActiveMove.bAirMove);
        for(int Late:{0,1})
        {
            Jump();
            if(Late){A->PosXZ.Y=9; A->VelXZ.Y=-615;}
            A->SuperMeter=5000;
            Tick();
            const FString Air=Label+(Late?TEXT("landing "):TEXT("aerial "));
            TestTrue(Air+TEXT("starts"),A->CurrentMoveId=="AltSuper" && A->SuperMeter==0 &&
                GM->SuperFlashFramesRemaining>0);
            // From nine units up the heavy dive reaches the floor on the input
            // tick itself. All other casts brake and land on subsequent ticks.
            if(Late && Who==int(Id::Mule))
                TestTrue(Air+TEXT("first-tick touchdown"),!A->ActiveMove.bAirMove && A->PosXZ.Y==0);
            else TestTrue(Air+TEXT("airborne startup"),A->ActiveMove.bAirMove && A->PosXZ.Y>0);
            int Releases=0,PeakDamage=0,PeakHits=0;
            for(int i=0;i<120;i++)
            {
                Tick();
                if(Late && i==28)
                    TestTrue(Air+TEXT("landing keeps startup"),A->PosXZ.Y==0 && A->CurrentMoveId=="AltSuper");
                for(auto& Shot:GM->Shots())
                    if(Shot->GetMove().MoveId=="AltSuper" && Shot->Age==1)
                    {
                        ++Releases;
                        if((Who!=1 && Who!=4) || Late)TestTrue(Air+TEXT("ground anchor"),
                            FMath::Abs(Shot->GetPosXZ().Y-Move.Hitbox.CenterOffset.Y)<.01);
                        else TestTrue(Air+TEXT("air release"),Shot->GetPosXZ().Y>Move.Hitbox.CenterOffset.Y+20.);
                    }
                PeakDamage=FMath::Max(PeakDamage,B->Spec.MaxHP-B->CurrentHP);
                PeakHits=FMath::Max(PeakHits,B->ComboCounter);
            }
            AddInfo(FString::Printf(TEXT("%s releases=%d damage=%d hits=%d"),*Air,Releases,PeakDamage,PeakHits));
            TestEqual(Air+TEXT("one release"),Releases,1);
            TestTrue(Air+TEXT("one spend and clean landing"),A->SuperMeter==0 && A->PosXZ.Y==0 &&
                A->State==EFighterState::Idle && !Move.bAirMove);
            TestEqual(Air+TEXT("hit count"),PeakHits,Who==0?6:Who==5?3:1);
            TestEqual(Air+TEXT("damage"),PeakDamage,Who==5?1224:Who==0?1236:Move.Damage);
        }
        Reset();
        A->SuperMeter=4999;
        Tick();
        TestTrue(Label+TEXT("rejects insufficient meter"),A->CurrentMoveId.IsNone() && A->SuperMeter==4999);
        Reset();
        Tick(DBtn_TriggerR);
        TestTrue(Label+TEXT("R2 still casts"),A->CurrentMoveId=="Super" && GM->SuperFlashFramesRemaining>0);
        TestEqual(Label+TEXT("R2 cost after contact"),A->SuperMeter,5000+(A->bMoveHasConnected?Main.MeterGainOnHit:0));
        Reset();
        Tick();
        TestTrue(Label+TEXT("L2 starts"),A->CurrentMoveId=="AltSuper" && A->SuperMeter==5000 && GM->SuperFlashFramesRemaining>0);
        int Loss=0,Hits=0;
        for(int i=0;i<114;i++)
        {
            Tick();
            Loss=FMath::Max(Loss,B->Spec.MaxHP-B->CurrentHP);
            Hits=FMath::Max(Hits,B->ComboCounter);
        }
        AddInfo(FString::Printf(TEXT("%s%s | damage %d hits %d | heat %d"),*Label,*Move.DisplayName,Loss,Hits,A->SuperMeter));
        TestTrue(Label+TEXT("one spend per hold"),A->SuperMeter==5000);
        if(Who==int(Id::Carmilla))
        {
            using namespace AshAlt::Storm;
            TestTrue(Label+TEXT("Eclipse remains an install"),Main.Pattern=="Eclipse" && Main.Damage==0);
            TestTrue(Label+TEXT("Bloodstorm damage"),Loss==1236 && !Move.bUtility);
            // Enter at each column, then repeat the full chain at a wall,
            // over a short lane and on a jumping defender.
            constexpr int Expected[]={1236,1195,1136,1054,949,817};
            for(int Scenario=0;Scenario<Count+3;++Scenario)
            {
                Reset();
                const bool Corner=Scenario==Count,Short=Scenario==Count+1,AirTarget=Scenario==Count+2;
                const int Target=Scenario<Count?Scenario:0;
                const FString Mark=Label+FString::Printf(TEXT("case %d "),Scenario+1);
                const double Origin=Sign*(Corner?926.:Short?630.:-Center(Target)*.5);
                const double StrideHere=Corner?0.:Short?(1020.-630.-94.)/5.:126.;
                A->PosXZ.X=Origin;
                B->PosXZ.X=Origin+Sign*Center(Target);
                int Last=-1,Strikes=0,Damage=0,Contact=-1,Chain=0,Launches=0;
                bool Raised=false,Down=false;
                for(int i=0;i<133;++i)
                {
                    Tick(i?0:DBtn_TriggerL);
                    for(const auto& Shot:GM->Shots())
                    {
                        const int Frame=Shot->Age-1;
                        if(AirTarget && Frame==0 && !Raised)
                        {
                            B->State=EFighterState::Airborne;
                            B->PosXZ.Y=124;
                            B->VelXZ=FVector2D::ZeroVector;
                            Raised=true;
                        }
                        if(Frame==Last || !AshAlt::Get(Who).Live(Frame))continue;
                        Last=Frame;
                        const double MarkX=Origin+Sign*(94+StrideHere*Strikes);
                        TestEqual(Mark+TEXT("strike cadence"),Frame,(Strikes+1)*5);
                        TestTrue(Mark+TEXT("position"),FMath::Abs(Shot->GetPosXZ().X-MarkX)<.01);
                        if(Strikes>=Target)
                        {
                            if(Contact<0) Contact=Frame;
                            ++Chain;
                            TestEqual(Mark+TEXT("unbroken combo"),B->ComboCounter,Chain);
                            TestTrue(Mark+TEXT("each hit deals damage"),B->Spec.MaxHP-B->CurrentHP>Damage);
                            if(Strikes>Target)
                                TestTrue(Mark+TEXT("meets next bolt"),FMath::Abs(B->PosXZ.X-MarkX)<.1);
                            if(Strikes<Count-1)
                            {
                                TestTrue(Mark+TEXT("carry without launch"),B->StormCarryTicks==Gap &&
                                    B->VelXZ.Y==0 && (AirTarget?B->PosXZ.Y>90:B->PosXZ.Y==0));
                            }
                            else if(B->State==EFighterState::AirHitstun && B->VelXZ.Y>600 &&
                                B->StormCarryTicks==0 && B->bForcedDown) ++Launches;
                        }
                        else TestTrue(Mark+TEXT("no early contact"),B->CurrentHP==B->Spec.MaxHP);
                        ++Strikes;
                    }
                    Damage=FMath::Max(Damage,B->Spec.MaxHP-B->CurrentHP);
                    Down|=B->State==EFighterState::Knockdown;
                }
                AddInfo(FString::Printf(TEXT("%s start=%d hit=%d total=%d hits=%d damage=%d launches=%d"),*Mark,
                    Center(Target),Contact,Strikes,Chain,Damage,Launches));
                TestEqual(Mark+TEXT("correct onset"),Contact,Strike(Target));
                TestEqual(Mark+TEXT("all six discharges"),Strikes,6);
                TestEqual(Mark+TEXT("remaining hits"),Chain,Count-Target);
                TestEqual(Mark+TEXT("scaled damage"),Damage,Expected[Target]);
                TestEqual(Mark+TEXT("finisher launch"),Launches,1);
                TestTrue(Mark+TEXT("knockdown and expiry"),Down && GM->Shots().IsEmpty());
            }
            Reset(); Tick();
            for(int i=0;i<54 && GM->Shots().IsEmpty();i++)Tick(0);
            // Cross behind Carmilla during the tell. Turning to face the new
            // position must never pull the storm back across the caster.
            B->PosXZ.X=A->PosXZ.X-220*Sign;
            for(int i=0;i<90;i++)Tick(0);
            TestTrue(Label+TEXT("no tracking behind"),B->CurrentHP==B->Spec.MaxHP && GM->Shots().IsEmpty());
        }
        else if(Who==int(Id::David))
            TestTrue(Label+TEXT("Divine And Ballin travels like Horizon Break"),Move.Pattern=="HorizonBreak" && Move.ProjectileSpeed.X==825 && Loss==1920);
        else TestTrue(Label+TEXT("lower damage than R2"),Loss>0 && Loss<Main.Damage);
        TestEqual(Label+TEXT("hit count"),Hits,Who==0?6:Who==5?3:1);
        Reset();
        GM->P2Mode=EP2ControlMode::DummyCrouchGuard;
        for(int i=0;i<99;i++)
        {
            Tick();
            if(Who==0)TestTrue(Label+TEXT("guard stops carry"),B->ComboCounter==0 && B->StormCarryTicks==0 && B->PosXZ.Y==0);
        }
        TestEqual(Label+TEXT("correct guard chip"),B->Spec.MaxHP-B->CurrentHP,Move.ChipDamage*(Who==5?3:1));
        if(Who>=3 && Who!=int(Id::David))
        {
            Reset(); Tick();
            for(int i=0;i<54 && GM->Shots().IsEmpty();i++)Tick(0);
            TestTrue(Label+TEXT("safe during warning"),B->CurrentHP==B->Spec.MaxHP && GM->Shots().Num()==1);
            B->PosXZ.X+=450*Sign;
            for(int i=0;i<95;i++)Tick(0);
            TestTrue(Label+TEXT("can leave the area"),B->CurrentHP==B->Spec.MaxHP && GM->Shots().IsEmpty());
        }
    }
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
