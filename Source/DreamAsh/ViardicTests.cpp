#include "DreamAshGameMode.h"
#include "DreamAshFighter.h"
#include "DreamAshSpriteCache.h"
#include "DreamAshProjectile.h"
#include "AshDialogue.h"
#include "ViardicCels.h"
#include "ViardicCut.h"
#include "AshStage3D.h"
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FViardicTest,"DreamAsh.Combat.Viardic",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FViardicTest::RunTest(const FString& Parameters)
{
    using Id=EDreamAshCharacterId;
    using St=EFighterState;
    using H=EAttackHeight;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,TEXT("ViardicLab"));
    if(!TestNotNull(TEXT("test world"),World))return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* GM=World->SpawnActor<ADreamAshGameMode>();
    auto* A=World->SpawnActor<ADreamAshFighter>();
    auto* B=World->SpawnActor<ADreamAshFighter>();
    GM->FighterP1=A; GM->FighterP2=B;
    A->InitFighter(0,Id::Viardic,{-54,0},1,GM);
    B->InitFighter(1,Id::Carmilla,{54,0},-1,GM);
    TestEqual(TEXT("selectable"),ADreamAshGameMode::CharIdFromIndex(6),Id::Viardic);
    TestTrue(TEXT("larger standing profile"),A->Spec.StandingHurtboxHalf.Y>B->Spec.StandingHurtboxHalf.Y);
    TestEqual(TEXT("idle cel count"),UDreamAshSpriteCache::Get(A)->GetAnimFrameCount(A->Spec.FolderKey,TEXT("idle")),12);
    struct Bank {const TCHAR* Key; int Count;};
    for(const auto& Row:{Bank{TEXT("advance"),4}, {TEXT("passage"),4}, {TEXT("rush"),4}, {TEXT("foil"),4}, {TEXT("cut"),8},
        {TEXT("cleave"),4}, {TEXT("deflect"),4}, {TEXT("razor"),4}, {TEXT("vault"),4}, {TEXT("poise"),4},
        {TEXT("guard"),4}, {TEXT("hurt"),4}, {TEXT("held"),8}, {TEXT("arc"),4}, {TEXT("finale"),4},
        {TEXT("motion"),4}, {TEXT("point"),4}, {TEXT("air"),4}, {TEXT("low"),4}})
        TestEqual(Row.Key,UDreamAshSpriteCache::Get(A)->GetAnimFrameCount(A->Spec.FolderKey,Row.Key),Row.Count);
    for(int I=0;I<DreamAshRosterSize;++I)for(int Side:{0,1})
    {
        const Id X=Side?Id(I):Id::Viardic,Y=Side?Id::Viardic:Id(I);
        for(int V=0;V<4;++V)for(int Turn:{0,1})
            TestTrue(TEXT("paired intro"),FCString::Strlen(AshDialogue::IntroChatLine(X,Y,V,Turn))>0);
        TestTrue(TEXT("finish"),FCString::Strlen(AshDialogue::MatchWinLine(X,Y,1))>0);
    }
    for(int Face:{1,-1})
    {
        auto Reset=[&](){
            A->ResetForNewRound({-54.*Face,0},Face);
            B->ResetForNewRound({54.*Face,0},-Face);
            A->SuperMeter=10000;
            GM->SuperFlashFramesRemaining=0;
        };
        for(bool Low:{false,true})for(int Hold:{1,9,17,40,52})
        {
            Reset();
            const int Window=FMath::Clamp(Hold,10,40);
            const int Sound=A->AudioVariantCounter;
            for(int T=0;T<Window+12;++T)
            {
                A->StepFighterFrame(0,Low?-1:0,T<Hold?BTN_Special1:0,B);
                TestTrue(TEXT("hold plus twelve recovery ticks"),A->State==St::Attack && A->StateFrame==T);
                TestEqual(TEXT("guard time"),T<A->ActiveMove.ActiveFrames,T<Window);
                const auto Drawing=ViardicCels::Select(*A,GM);
                TestEqual(TEXT("instant guard only while live"),FString(Drawing.Sheet)=="deflect" && Drawing.Index==(Low?2:0),T<Window);
                TestTrue(TEXT("whiff is silent and unlit"),A->AudioVariantCounter==Sound && A->Specials.count==0);
            }
            A->StepFighterFrame(0,0,0,B);
            TestTrue(TEXT("no automatic rearm"),A->State!=St::Attack);
            TestEqual(TEXT("base spec unchanged"),A->Spec.Moves.FindChecked("5S1").ActiveFrames,10);
        }
        for(int Last:{39,40})
        {
            Reset();
            for(int T=0;T<=Last;++T)A->StepFighterFrame(0,0,BTN_Special1,B);
            A->CheckAndResolveIncomingHitbox(B,B->Spec.Moves.FindChecked("5M"),A->PosXZ+FVector2D(0,90),{20,20},false);
            TestEqual(TEXT("catch on frame 40, punish on 41"),A->CurrentHP==A->Spec.MaxHP,Last==39);
            if(Last==39)TestTrue(TEXT("seal only on contact"),A->Specials.count>0 && A->Specials.marks[0].key.style==AshShow::Art::Rapier);
        }
        TestTrue(TEXT("raised launches"),A->Spec.Moves.FindChecked("6H").HitPushback.Y==655 && A->Spec.Moves.FindChecked("2H").HitPushback.Y==885);
        for(bool Low:{false,true})for(auto Height:{H::Mid,H::Low,H::Overhead,H::Air,H::AntiAirGround,H::Throw})
        {
            Reset();
            A->StepFighterFrame(0,Low?-1:0,BTN_Special1,B);
            auto Strike=B->Spec.Moves.FindChecked("5M");
            Strike.Height=Height;
            const bool Should=Height==H::Mid || Height==H::AntiAirGround || (Low?Height==H::Low:Height==H::Overhead || Height==H::Air);
            TestTrue(TEXT("contact"),A->CheckAndResolveIncomingHitbox(B,Strike,A->PosXZ+FVector2D(0,88),{20,20},false));
            TestEqual(TEXT("parry table"),A->ImpactPose==3,Should);
            TestEqual(TEXT("no chip on success"),A->CurrentHP==A->Spec.MaxHP,Should);
            if(Should)
            {
                TestTrue(TEXT("one immediate riposte"),B->ComboCounter==1 && B->CurrentHP<B->Spec.MaxHP);
                TestTrue(TEXT("zero recovery"),A->State==(Low?St::Crouch:St::Idle) && A->CurrentMoveId.IsNone());
                A->StepFighterFrame(0,0,BTN_Light,B);
                TestTrue(TEXT("immediate followup"),A->CurrentMoveId=="5L");
            }
        }
        Reset();
        A->StepFighterFrame(0,0,BTN_Special1,B);
        B->StepFighterFrame(0,0,BTN_Medium,A);
        for(int T=0;T<B->ActiveMove.StartupFrames;++T)B->StepFighterFrame(0,0,0,A);
        B->StepOffenseFrame(A);
        TestTrue(TEXT("melee parry interrupts the strike and denies cancels"),!B->bMoveHasConnected && B->State==St::AirHitstun);
        TestTrue(TEXT("no attack or recovery during shared hitstop"),A->State==St::Idle && A->CurrentMoveId.IsNone());
        for(bool Near:{false,true})for(bool Low:{false,true})
        {
            Reset();
            B->PosXZ.X=A->PosXZ.X+Face*(Near?110.:650.);
            A->StepFighterFrame(0,Low?-1:0,BTN_Special1,B);
            auto* Shot=World->SpawnActor<ADreamAshProjectile>();
            const auto& Spell=B->Spec.Moves.FindChecked(Low?"2S2":"5S1");
            Shot->InitProjectile(B,Spell,-Face,A->PosXZ+FVector2D(12*Face,Low?35:110));
            Shot->StepFrame(A);
            TestTrue(TEXT("remove shot including repeating low"),Shot->IsExpired());
            TestTrue(TEXT("no chip or recovery"),A->CurrentHP==A->Spec.MaxHP && A->CurrentMoveId.IsNone());
            TestEqual(TEXT("only a nearby caster can be hit"),B->CurrentHP<B->Spec.MaxHP,Near);
            B->PosXZ.X=A->PosXZ.X+Face*102.;
            A->StepFighterFrame(Face,0,0,B);
            TestTrue(TEXT("can move immediately"),A->State==St::WalkForward);
            A->StepFighterFrame(0,0,0,B);
            A->StepFighterFrame(Face,0,0,B);
            TestTrue(TEXT("can double-tap to dash"),A->State==St::DashForward);
            for(int T=0;T<10;++T){A->StepFighterFrame(0,0,0,B);A->StepOffenseFrame(B);}
            TestEqual(TEXT("no lingering return hit"),B->ComboCounter,Near?1:0);
        }
        Reset();
        A->StepFighterFrame(0,0,BTN_Special1,B);
        B->PosXZ.X=Face*400.;
        TestTrue(TEXT("long melee deflected"),A->CheckAndResolveIncomingHitbox(B,B->Spec.Moves.FindChecked("5M"),A->PosXZ+FVector2D(0,91),{22,22},false));
        TestTrue(TEXT("no damage beyond reach"),B->CurrentHP==B->Spec.MaxHP && A->State==St::Idle);
        Reset();
        A->StepFighterFrame(0,0,BTN_Special1,B);
        for(int T=1;T<22;++T)A->StepFighterFrame(0,0,0,B);
        TestTrue(TEXT("miss has 12 recovery frames"),A->State==St::Attack && A->StateFrame==21);
        A->StepFighterFrame(0,0,0,B);
        TestTrue(TEXT("miss releases on schedule"),A->State==St::Idle);
        Reset();
        A->StepFighterFrame(0,0,BTN_Special1,B);
        for(int T=0;T<10;++T)A->StepFighterFrame(0,0,0,B);
        TestTrue(TEXT("late strike punishes recovery"),A->CheckAndResolveIncomingHitbox(B,B->Spec.Moves.FindChecked("5M"),A->PosXZ+FVector2D(0,91),{22,22},false) && A->CurrentHP<A->Spec.MaxHP);
        for(int X:{-1,0,1})for(int Z:{-1,0,1})
        {
            Reset();
            if(Z<0){A->PosXZ.Y=492;A->State=St::Airborne;}
            const auto Start=A->PosXZ;
            for(int T=0;T<6;++T)
            {
                A->StepFighterFrame(T?0:X,T?0:Z,BTN_Special2,B);
                A->StepOffenseFrame(B);
                FBox2DFrame Hit;
                TestTrue(TEXT("six immune pass-through frames"),A->IsPassing() && A->IsFullyInvulnerableNow());
                TestFalse(TEXT("no strike"),A->GetActiveWorldHitbox(Hit));
                TestFalse(TEXT("immune to projectile"),A->CheckAndResolveIncomingHitbox(B,B->Spec.Moves.FindChecked("5M"),A->PosXZ+FVector2D(0,90),{22,22},true));
            }
            const FVector2D Expected=FVector2D(X||Z?X:Face,Z).GetSafeNormal()*312.;
            TestTrue(TEXT("world direction and travel"),(A->PosXZ-Start-Expected).Size()<.1);
            TestTrue(TEXT("one spend no damage"),A->SuperMeter==9000 && B->CurrentHP==B->Spec.MaxHP);
            A->StepFighterFrame(0,0,BTN_Special2,B);
            TestFalse(TEXT("vulnerable recovery"),A->IsFullyInvulnerableNow());
        }
        Reset(); A->SuperMeter=999;
        A->StepFighterFrame(0,0,BTN_Special2,B);
        TestTrue(TEXT("meter gate"),A->SuperMeter==999 && !A->IsPassing());
        Reset();
        A->StepFighterFrame(Face,0,BTN_Special2,B);
        for(int T=0;T<6;++T)A->StepFighterFrame(0,0,0,B);
        TestTrue(TEXT("Vanish changes sides and faces opponent"),(A->PosXZ.X-B->PosXZ.X)*Face>0 && A->FacingSign==-Face);
        for(int Dir:{1,-1})
        {
            Reset();
            B->PosXZ.X=Face*570.; // Isolate held movement from an opponent side switch.
            A->StepFighterFrame(Dir*Face,0,0,B);
            A->StepFighterFrame(0,0,0,B);
            A->StepFighterFrame(Dir*Face,0,0,B);
            TestTrue(TEXT("ordinary dash"),A->State==(Dir==1?St::DashForward:St::Backdash));
            for(int T=0;T<20;++T)A->StepFighterFrame(Dir*Face,0,0,B);
            TestTrue(TEXT("held direction returns to walk"),A->State==(Dir==1?St::WalkForward:St::WalkBackward));
        }
        // Hit and miss from either side. The point follows the same polar path
        // as the canvas trail, even when the victim is directly below the pivot.
        for(bool Far:{false,true})
        {
            Reset();
            A->State=St::Airborne; A->PosXZ={0.,219.}; A->VelXZ={0.,-126.};
            B->PosXZ={Face*(Far?463.:2.),0.};
            A->StepFighterFrame(0,-1,BTN_Heavy,B);
            TestEqual(TEXT("air down Heavy"),A->CurrentMoveId,FName("j2H"));
            int Count=0, Contacts=0;
            double Previous=1.e9;
            bool Below=false;
            for(int Step=0;Step<ViardicCut::Windup+ViardicCut::Active+1;++Step)
            {
                FBox2DFrame Box;
                const int Beat=Step-ViardicCut::Windup;
                const bool Cutting=A->GetActiveWorldHitbox(Box);
                TestEqual(TEXT("sweep window"),Cutting,Beat>=0 && Beat<ViardicCut::Active);
                A->RefreshVisualSprite();
                if(Cutting)
                {
                    ++Count;
                    const double Local=(Box.CenterOffset.X-A->PosXZ.X)*Face;
                    TestTrue(TEXT("edge crosses under the body"),Local<Previous);
                    Previous=Local;
                    Below|=Box.CenterOffset.Y-Box.HalfExtents.Y<A->PosXZ.Y-72;
                    TestEqual(TEXT("registered cut sprite"),A->LastShownAnim,FString("cut"));
                    TestEqual(TEXT("active cel index"),A->LastShownFrameIdx,Beat);
                    const auto K=ViardicPlates::Get(A->LastShownAnim,A->LastShownFrameIdx);
                    TestTrue(TEXT("sword and hit arc agree"),FMath::Abs(K.Degrees-ViardicCut::Degrees(Beat))<.001);
                    const auto Edge=ViardicCels::Steel({TEXT("cut"),Beat});
                    TestTrue(TEXT("constant sword length"),FMath::Abs((Edge.Tip-Edge.Hand).Size()-206.66)<.1);
                }
                const int HP=B->CurrentHP;
                A->StepOffenseFrame(B);
                if(HP!=B->CurrentHP)++Contacts;
                A->StepFighterFrame(0,0,0,B);
            }
            TestTrue(TEXT("all eight frames and below-foot reach"),Below && Count==ViardicCut::Active);
            TestEqual(TEXT("single contact or clean whiff"),Contacts,Far?0:1);
            if(!Far)
            {
                TestTrue(TEXT("heavy downward spike"),B->bForcedDown && B->VelXZ.Y<0 && B->Spec.MaxHP-B->CurrentHP>=1000);
                B->StepFighterFrame(0,0,0,A);
                TestTrue(TEXT("spike reaches the floor"),B->State==St::Knockdown);
            }
        }
        Reset();
        A->State=St::Airborne; A->PosXZ.Y=125; A->VelXZ.Y=80;
        auto AirTick=[&](int Z,int Mask)
        {
            A->StepFighterFrame(0,Z,Mask,B);
            B->StepFighterFrame(0,0,0,A);
            A->StepOffenseFrame(B);
        };
        AirTick(0,BTN_Heavy);
        for(int T=0;T<10;++T)AirTick(0,0);
        TestTrue(TEXT("j.H lands on approach"),A->CurrentMoveId=="jH" && B->ComboCounter==1);
        AirTick(-1,BTN_Heavy);
        TestTrue(TEXT("cancel to down heavy"),A->CurrentMoveId=="j2H");
        for(int T=0;T<22 && B->ComboCounter==1;++T)AirTick(0,0);
        TestTrue(TEXT("both hits combo before recovery"),B->ComboCounter==2 && B->bForcedDown);
        struct Input{int X,Z,Button; const char* Key;};
        for(auto In:{Input{0,0,1,"5L"},{1,0,1,"6L"},{0,-1,1,"2L"},{0,0,2,"5M"},{1,0,2,"6M"},{0,-1,2,"2M"},
            {0,0,4,"5H"},{1,0,4,"6H"},{0,-1,4,"2H"},{1,-1,4,"3H"},{0,0,1,"jL"},{0,0,2,"jM"},{0,0,4,"jH"},{0,-1,4,"j2H"}})
        {
            Reset();
            if(In.Key[0]=='j'){A->State=St::Airborne;A->PosXZ.Y=90;A->VelXZ.Y=130;}
            A->StepFighterFrame(In.X*Face,In.Z,In.Button,B);
            TestEqual(TEXT("normal input"),A->CurrentMoveId,FName(In.Key));
            for(int T=0;T<A->ActiveMove.StartupFrames;++T)A->StepFighterFrame(0,0,0,B);
            FBox2DFrame Hit;
            TestTrue(TEXT("has contact frame"),A->GetActiveWorldHitbox(Hit));
            A->RefreshVisualSprite();
            TestNotNull(TEXT("has contact sprite"),A->LastShownTex.Get());
            for(int D=0;D<A->ActiveMove.ActiveFrames;++D)
            {
                A->StateFrame=A->ActiveMove.StartupFrames+D;
                auto Drawing=ViardicCels::Select(*A,GM);
                ADreamAshFighter::FStrikeList Parts;
                TestTrue(TEXT("strike sections"),A->GetActiveWorldHitbox(Hit,&Parts) && Parts.Num()>0);
                if(A->CurrentMoveId=="6L" || A->CurrentMoveId=="jL")continue;
                const auto K=ViardicPlates::Get(Drawing.Sheet,Drawing.Index);
                const double R=FMath::DegreesToRadians(K.Degrees);
                for(int I=0;I<=20;++I)
                {
                    const FVector2D P=A->PosXZ+FVector2D((K.X*.44+I*10.333*std::cos(R))*Face,K.Y*.44-I*10.333*std::sin(R));
                    TestTrue(TEXT("visible steel fully covered"),Parts.ContainsByPredicate([&](const FBox2DFrame& Part)
                    {
                        const auto Delta=Part.CenterOffset-P;
                        return FMath::Abs(Delta.X)<=Part.HalfExtents.X && FMath::Abs(Delta.Y)<=Part.HalfExtents.Y;
                    }));
                }
            }
        }
    }
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
