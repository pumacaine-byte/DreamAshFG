#include "DreamAshGameMode.h"
#include "DreamAshFighter.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrickAttackTest,"DreamAsh.Combat.TrickAttack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTrickAttackTest::RunTest(const FString& Parameters)
{
    using Id=EDreamAshCharacterId;
    using St=EFighterState;
    using H=EAttackHeight;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,TEXT("TrickAttackLab"));
    if(!TestNotNull(TEXT("world"),World))return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* GM=World->SpawnActor<ADreamAshGameMode>();
    auto* A=World->SpawnActor<ADreamAshFighter>();
    auto* B=World->SpawnActor<ADreamAshFighter>();
    GM->FighterP1=A;GM->FighterP2=B;
    B->InitFighter(1,Id::Carmilla,{60,0},-1,GM);
    for(int I=0;I<DreamAshRosterSize;++I)
    {
        A->InitFighter(0,Id(I),{-60,0},1,GM);
        // 1. Verify every 6B (6M) overhead across the roster (and puppet bank) is exact 25 frames with multi-pose windup!
        const FDreamAshMoveDef& Move6M = A->Spec.Moves.FindChecked("6M");
        TestEqual(FString::Printf(TEXT("%s 6B overhead is 25 frames"), *A->Spec.FolderKey), Move6M.StartupFrames, 25);
        if (Id(I) == Id::Ludora)
        {
            A->ResetForNewRound({-60,0}, 1);
            B->ResetForNewRound({+260,0}, -1);
            TSet<int32> SilkFrames;
            for (int32 f = 0; f < 60; ++f)
            {
                A->RefreshVisualSprite();
                TestEqual(TEXT("Ludora idle uses 60-FPS bouncy silk bank"), A->LastShownAnim, FString(TEXT("silk")));
                SilkFrames.Add(A->LastShownFrameIdx);
                A->StepFighterFrame(0, 0, 0, B);
            }
            TestEqual(TEXT("Ludora idle plays all 60 distinct frames per 1-second cycle (60 FPS)"), SilkFrames.Num(), 60);
        }
        if (Id(I) == Id::David)
        {
            A->ResetForNewRound({-60,0}, 1);
            B->ResetForNewRound({+260,0}, -1);
            for (int32 f = 0; f < 96; ++f)
            {
                A->RefreshVisualSprite();
                TestTrue(TEXT("Priest David idle holds 60-FPS Atelier Vespers idle_00 with rock-solid boot scale"),
                    A->LastShownAnim == TEXT("idle") && A->LastShownFrameIdx == 0);
                A->StepFighterFrame(0, 0, 0, B);
            }
        }
        {
            A->ResetForNewRound({-60,0}, 1);
            B->ResetForNewRound({+260,0}, -1);
            A->StepFighterFrame(1, 0, BTN_Medium, B);
            TestEqual(TEXT("Started 6M"), A->CurrentMoveId, FName("6M"));
            TSet<FString> WindupPoses;
            for (int32 f = 0; f < 25; ++f)
            {
                FBox2DFrame CheckBox;
                TestFalse(FString::Printf(TEXT("%s 6M no hitbox before frame 25 (f=%d)"), *A->Spec.FolderKey, f), A->GetActiveWorldHitbox(CheckBox));
                A->RefreshVisualSprite();
                WindupPoses.Add(FString::Printf(TEXT("%s_%d"), *A->LastShownAnim, A->LastShownFrameIdx));
                A->StepFighterFrame(0, 0, 0, B);
            }
            FBox2DFrame ActiveBox;
            TestTrue(FString::Printf(TEXT("%s 6M active on exact frame 25"), *A->Spec.FolderKey), A->GetActiveWorldHitbox(ActiveBox));
            TestTrue(FString::Printf(TEXT("%s 6M 25f startup uses >= 5 distinct poses (got %d)"), *A->Spec.FolderKey, WindupPoses.Num()), WindupPoses.Num() >= 5);
        }

        for(int Face:{-1,1})
        {
            auto Reset=[&](double Gap=120.)
            {
                A->ResetForNewRound({-.5*Face*Gap,0},Face);
                B->ResetForNewRound({.5*Face*Gap,0},-Face);
                A->SuperMeter=0;
                GM->SuperFlashFramesRemaining=0;
            };
            // Standing, walking, and all three crouching directions. On the
            // final windup tick choose the true guard, the bait, or no guard.
            // Both High & Low Trick Attacks must switch at frame 14 and strike on exact frame 25!
            for(int Line:{5,6,1,2,3})for(int Guard:{0,1,2})
            {
                Reset();
                const int X=((Line-1)%3-1)*Face,Z=Line<4?-1:0;
                const bool High=Line<4;
                const FName Fake=High?"3H":"6M",Real=High?"6M":"3H";
                const auto& First=A->Spec.Moves.FindChecked(Fake);
                const auto& Second=A->Spec.Moves.FindChecked(Real);
                const int Switch=ADreamAshFighter::TrickSwitchFrame;
                const int Strike=ADreamAshFighter::TrickStartupFrames;
                TestEqual(TEXT("Trick Attack total startup is 25 frames"), Strike, 25);
                const FString Title=FString::Printf(TEXT("%s face %d input %d guard %d"),*A->Spec.FolderKey,Face,Line,Guard);
                A->StepFighterFrame(X,Z,0,B);
                int Hits=0;
                for(int T=0;T<Strike+Second.ActiveFrames;++T)
                {
                    // Reverse posture after pressing and hold the button. The
                    // route must stay latched even through a standing transition.
                    A->StepFighterFrame(T==0?X:0,T==0?Z:High?0:-1,BTN_TrickAttack,B);
                    const bool Defend=Guard && T>=Strike;
                    const bool LowGuard=Guard==1?!High:High;
                    B->StepFighterFrame(Defend?Face:0,Defend && LowGuard?-1:0,0,A);
                    FBox2DFrame Box;
                    if(T<Strike)TestFalse(Title+TEXT(" no early active frame"),A->GetActiveWorldHitbox(Box));
                    if(T==0 || T==Switch)
                    {
                        TestTrue(Title+TEXT(" correct phase"),A->CurrentMoveId==(T?Real:Fake) &&
                            A->ActiveMove.bTrickFeint==!T && A->ActiveMove.bTrickFinish==!!T);
                        A->RefreshVisualSprite();
                        TestNotNull(Title+TEXT(" drawing"),A->LastShownTex.Get());
                    }
                    const int HP=B->CurrentHP;
                    A->StepOffenseFrame(B);
                    Hits+=B->CurrentHP<HP;
                    if(T<Strike)TestTrue(Title+TEXT(" no fake contact"),!A->bMoveHasConnected && B->CurrentHP==B->Spec.MaxHP);
                    if(A->bMoveHasConnected)break;
                }
                TestTrue(Title+TEXT(" only real line connects"),A->bMoveHasConnected &&
                    A->ActiveMove.Height==(High?H::Overhead:H::Low));
                if(Guard==1)
                    TestTrue(Title+TEXT(" block"),A->bMoveWasBlocked && !B->bForcedDown && Hits==0);
                else
                    TestTrue(Title+TEXT(" one hard knockdown"),!A->bMoveWasBlocked &&
                        Hits==1 && B->bForcedDown && B->State==St::Knockdown);
                TestTrue(Title+TEXT(" normal unchanged"),!Second.bTrickFinish && !First.bTrickFeint &&
                    !A->Spec.Moves.FindChecked("6M").bHardKnockdown);
            }
            Reset(720);
            for(int T=0;T<80;++T)
            {
                A->StepFighterFrame(0,0,BTN_TrickAttack,B);
                A->StepOffenseFrame(B);
            }
            TestTrue(TEXT("holding does not repeat on miss"),A->State==St::Idle && B->CurrentHP==B->Spec.MaxHP);
            Reset();
            A->State=St::Airborne; A->PosXZ.Y=80;
            A->StepFighterFrame(Face,0,BTN_TrickAttack,B);
            TestTrue(TEXT("no button air dash or air trick"),A->State==St::Airborne);
            Reset();
            A->StepFighterFrame(-Face,0,BTN_TrickAttack,B);
            TestTrue(TEXT("back keeps guard"),A->State==St::WalkBackward);
            Reset();
            A->StepFighterFrame(0,0,BTN_TrickAttack,B);
            A->CheckAndResolveIncomingHitbox(B,B->Spec.Moves.FindChecked("5M"),A->PosXZ+FVector2D(0,74),{25,25},false);
            for(int T=0;T<50;++T)
            {
                A->StepFighterFrame(0,0,0,B);
                A->StepOffenseFrame(B);
            }
            TestTrue(TEXT("interrupt cancels second stage"),A->CurrentHP<A->Spec.MaxHP && B->CurrentHP==B->Spec.MaxHP);

            // Normal attacks (on hit and on block) chain into both Stand Trick Attack (-> Low) and Crouch Trick Attack (-> Overhead) at 25f!
            for (bool bBlockedNormal : { false, true })
            for (bool bCrouchTrick : { false, true })
            {
                Reset(96.);
                A->StepFighterFrame(0, 0, BTN_Medium, B); // 5M normal
                TestEqual(TEXT("started 5M normal"), A->CurrentMoveId, FName("5M"));
                while (!A->bMoveHasConnected && A->State == St::Attack)
                {
                    A->StepFighterFrame(0, 0, 0, B);
                    B->StepFighterFrame(bBlockedNormal ? Face : 0, 0, 0, A);
                    A->StepOffenseFrame(B);
                }
                TestTrue(TEXT("5M normal connected"), A->bMoveHasConnected);

                // Chain cancel 5M -> Trick Attack (L1) on the next tick!
                A->StepFighterFrame(0, bCrouchTrick ? -1 : 0, BTN_TrickAttack, B);
                B->StepFighterFrame(0, 0, 0, A);
                const FName ExpectedFeint = bCrouchTrick ? FName("3H") : FName("6M");
                const FName ExpectedReal  = bCrouchTrick ? FName("6M") : FName("3H");
                TestTrue(FString::Printf(TEXT("%s 5M chained into Trick Attack feint"), *A->Spec.FolderKey),
                    A->State == St::Attack && A->ActiveMove.bTrickFeint && A->CurrentMoveId == ExpectedFeint);

                for (int32 T = 1; T <= ADreamAshFighter::TrickStartupFrames; ++T)
                {
                    A->StepFighterFrame(0, 0, 0, B);
                    B->StepFighterFrame(0, 0, 0, A);
                    FBox2DFrame Box;
                    if (T < ADreamAshFighter::TrickStartupFrames)
                    {
                        TestFalse(TEXT("chained Trick Attack no active hitbox before frame 25"), A->GetActiveWorldHitbox(Box));
                    }
                    else
                    {
                        TestTrue(TEXT("chained Trick Attack active on exact frame 25"),
                            A->ActiveMove.bTrickFinish && A->CurrentMoveId == ExpectedReal && A->GetActiveWorldHitbox(Box));
                    }
                    A->StepOffenseFrame(B);
                }
                TestTrue(TEXT("chained Trick Attack connected into hard knockdown"),
                    A->bMoveHasConnected && B->bForcedDown && B->State == St::Knockdown);
            }
        }
    }
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
