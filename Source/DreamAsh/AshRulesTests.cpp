#include "DreamAshGameMode.h"
#include "DreamAshFighter.h"
#include "DreamAshProjectile.h"
#include "AshArena.h"
#include "AshStage3D.h"
#include "AshMenuDiorama.h"
#include "AshAudio.h"
#include "ReijuCels.h"
#include "MirrorSlice.h"
#include "ViardicCut.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshLudoraTest,"DreamAsh.Combat.Ludora",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshLudoraTest::RunTest(const FString& Parameters)
{
	auto* World=UWorld::CreateWorld(EWorldType::Game,false,TEXT("AshLudoraLab"));
	if(!TestNotNull(TEXT("Game world"),World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* GM=World->SpawnActor<ADreamAshGameMode>();
	auto* A=World->SpawnActor<ADreamAshFighter>();
	auto* B=World->SpawnActor<ADreamAshFighter>();
	GM->FighterP1=A; GM->FighterP2=B; GM->bTrainingMode=true;
	GM->bTestP1Override=true;
	const auto Monk=EDreamAshCharacterId::Reiju;
	A->InitFighter(0,EDreamAshCharacterId::Ludora,{-55,0},1,GM);
	B->InitFighter(1,Monk,{55,0},-1,GM);
	auto Reset=[&](double Left=-55,double Right=55,int Sign=1)
	{
		for (ADreamAshProjectile* Shot:GM->ActiveProjectiles) if(IsValid(Shot)) Shot->Destroy();
		GM->ActiveProjectiles.Reset();
		GM->SuperFlashFramesRemaining=GM->HitstopFramesRemaining=GM->RoundTransitionFrames=0;
		GM->P2Mode=EP2ControlMode::CPUFighter;
		GM->TrainingResetDelay=-1;
		A->ResetForNewRound({Left,0},Sign);
		B->ResetForNewRound({Right,0},-Sign);
		A->SuperMeter=6000;
	};
	auto Tick=[&](int Btn=0,int X=0,int Y=0)
	{
		GM->TestP1Buttons=Btn; GM->TestP1DirX=X; GM->TestP1DirZ=Y;
		GM->StepDeterministicFrame(nullptr);
	};
	auto Run=[&](int Count){while(Count-->0) Tick();};
	Reset();
	TestEqual(TEXT("Ludora HP"),A->CurrentHP,15000);
	TestTrue(TEXT("Shadow health at round start"),A->Dolls[0].HP==100 && A->Dolls[1].HP==300 && A->Dolls[2].HP==500);
	struct FLanceCase { FName Key; int32 Startup; FVector2D Half,Speed; };
	const FLanceCase Lances[]={
		{"5S1",13,{33.75,117.5},{0,-1012.5}},{"6S1",14,{116.25,30},{900,0}},
		{"2S1",10,{36.25,120},{0,862.5}},{"jS1",9,{67.5,67.5},{712.5,-772.5}}};
	for(const auto& L:Lances)
	{
		const auto& M=A->Spec.Moves.FindChecked(L.Key);
		TestTrue(TEXT("Lance windup, collision and travel rate"),M.StartupFrames==L.Startup &&
			M.Hitbox.HalfExtents.Equals(L.Half) && M.ProjectileSpeed.Equals(L.Speed));
	}
	struct FStrike { FName Key; int32 Button,X,Y; bool Air=false; };
	const FStrike Strikes[]={
		{"5L",BTN_Light,0,0},{"2L",BTN_Light,0,-1},{"5M",BTN_Medium,0,0},{"2M",BTN_Medium,0,-1},
		{"6M",BTN_Medium,1,0},{"5H",BTN_Heavy,0,0},{"2H",BTN_Heavy,0,-1},{"6H",BTN_Heavy,1,0},
		{"jL",BTN_Light,0,0,true},{"jM",BTN_Medium,0,0,true},{"jH",BTN_Heavy,0,0,true},{"j2H",BTN_Heavy,0,-1,true}};
	for(int Sign:{1,-1})
	{
		for(const auto& S:Strikes)
		{
			const bool Behind=S.Key=="j2H";
			Reset(0,(Behind?-86:86)*Sign,Sign);
			for(auto& D:A->Dolls) D.HP=0;
			if(S.Air){A->State=EFighterState::Airborne; A->PosXZ.Y=70; A->VelXZ.Y=190;}
			Tick(S.Button,S.X*Sign,S.Y);
			const FString Label=FString::Printf(TEXT("Ludora %s facing %d"),*S.Key.ToString(),Sign);
			TestTrue(Label+TEXT(" on press"),A->CurrentMoveId==S.Key && !A->ActiveMove.bRemote && A->ActiveMove.AnimKey.StartsWith(TEXT("lace")));
			Run(A->Spec.Moves.FindChecked(S.Key).StartupFrames);
			TestTrue(Label+TEXT(" connects without puppets"),B->ComboCounter==1 && A->bMoveHasConnected);
		}
		Reset(0,86*Sign,Sign);
		A->State=EFighterState::Airborne; A->PosXZ.Y=90; A->VelXZ.Y=210;
		for(int I=0;I<17;++I) Tick(BTN_Heavy,0,-1);
		TestEqual(TEXT("Blindside misses in front"),B->CurrentHP,B->Spec.MaxHP);
	}
	Reset(-45,45);
	A->Dolls[0].Pos={-20,0};
	Tick(BTN_Light); Tick(0,0,-1);
	TestTrue(TEXT("Press and release order separate attacks"),A->CurrentMoveId=="5L" && A->Dolls[0].Command=="2L" &&
		A->Dolls[0].Serial!=A->ActiveMove.CastSerial);
	Run(20);
	TestEqual(TEXT("Both Ludora and her girl score a hit"),B->ComboCounter,2);

	// Real jump arc with a live blob. Hold until the kick lands so a puppet
	// cannot supply a false positive. Mirror the entire input trace.
	for(int Sign:{1,-1})
	{
		Reset(-154*Sign,154*Sign,Sign);
		Tick(0,Sign,1);
		Run(39);
		for(int I=0;I<=9;++I) Tick(BTN_Heavy,0,-1);
		TestTrue(TEXT("Blindside crosses and hits on descent"),A->CurrentMoveId=="j2H" && A->FacingSign==Sign &&
			(A->PosXZ.X-B->PosXZ.X)*Sign>65 && A->VelXZ.Y<0 && A->bMoveHasConnected && B->ComboCounter==1 && A->Dolls[2].Tick<0);
	}
	// The normal chain must still work after the corresponding shadow breaks.
	Reset(-45,45);
	for(auto& D:A->Dolls) D.HP=0;
	Tick(BTN_Light); Run(5);
	Tick(BTN_Medium);
	for(int I=0;I<21 && B->ComboCounter<2;++I) Tick();
	TestTrue(TEXT("Ludora 5A into 5B"),B->ComboCounter==2 && A->CurrentMoveId=="5M");
	Tick(BTN_Heavy);
	for(int I=0;I<28 && B->ComboCounter<3;++I) Tick();
	TestTrue(TEXT("Ludora 5B into 5C"),B->ComboCounter==3 && A->CurrentMoveId=="5H");
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshRulesTest,"DreamAsh.Combat.RosterIntegration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshRulesTest::RunTest(const FString& Parameters)
{
	auto* World=UWorld::CreateWorld(EWorldType::Game,false,TEXT("AshLab"));
	if(!TestNotNull(TEXT("Game world"),World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* GM=World->SpawnActor<ADreamAshGameMode>();
	auto* A=World->SpawnActor<ADreamAshFighter>();
	auto* B=World->SpawnActor<ADreamAshFighter>();
	GM->FighterP1=A; GM->FighterP2=B; GM->bTrainingMode=true;
	GM->bTestP1Override=true;
	const auto Monk=EDreamAshCharacterId::Reiju;
	A->InitFighter(0,Monk,{-55,0},1,GM);
	B->InitFighter(1,Monk,{55,0},-1,GM);
	auto Reset=[&](double Left=-55,double Right=55,int Sign=1)
	{
		for (ADreamAshProjectile* Shot:GM->ActiveProjectiles) if(IsValid(Shot)) Shot->Destroy();
		GM->ActiveProjectiles.Reset();
		GM->SuperFlashFramesRemaining=GM->HitstopFramesRemaining=GM->RoundTransitionFrames=0;
		GM->P2Mode=EP2ControlMode::CPUFighter;
		GM->TrainingResetDelay=-1;
		A->ResetForNewRound({Left,0},Sign);
		B->ResetForNewRound({Right,0},-Sign);
		A->SuperMeter=6000;
	};
	auto Tick=[&](int Btn=0,int X=0,int Y=0)
	{
		GM->TestP1Buttons=Btn; GM->TestP1DirX=X; GM->TestP1DirZ=Y;
		GM->StepDeterministicFrame(nullptr);
	};
	auto Run=[&](int Count){while(Count-->0) Tick();};
	auto Unfreeze=[&](){for(int I=0;I<80 && (GM->SuperFlashFramesRemaining || GM->HitstopFramesRemaining);++I) Tick();};

	const auto OriginalSpec=A->Spec;
	FString Data=TEXT("fighter,id,name,guard,startup,active,recovery,damage,chip,hitstun,blockstun,stop,meter,mask,centerX,centerZ,halfX,halfZ,firstContactAdvantage,projectile,invulnerable\n");
	for(auto Id:{Monk,EDreamAshCharacterId::Carmilla,EDreamAshCharacterId::Mule,EDreamAshCharacterId::Ludora,EDreamAshCharacterId::David,EDreamAshCharacterId::Yuriho,EDreamAshCharacterId::Viardic})
	{
		auto Spec=FDreamAshRoster::BuildCharacterSpec(Id);
		A->Spec=Spec;
		auto& Super=Spec.Moves.FindChecked("Super");
		if(Id==EDreamAshCharacterId::Carmilla)
			TestTrue(TEXT("Crimson Eclipse is an instant non-striking install"),Super.Pattern=="Eclipse" && Super.bUtility &&
				Super.StartupFrames==0 && Super.bFullStartupInvuln && Super.MeterCost==5000 && Super.Damage==0 && Super.ChipDamage==0 &&
				Super.Hitbox.HalfExtents.IsNearlyZero() && ADreamAshFighter::EclipseDuration==300);
		else if(Id==EDreamAshCharacterId::Yuriho)
			TestTrue(TEXT("Mirror Slice is interruptible for the whole flurry"), Super.Pattern=="MirrorSlice" &&
				Super.StartupFrames==0 && !Super.bFullStartupInvuln && !Super.bHasSuperArmor &&
				Super.MeterCost==5000 && !Super.CancelMask && Super.ActiveFrames==MirrorSlice::Last+1 && Super.RecoveryFrames==19);
		else
			TestTrue(TEXT("Instant and punishable distortion"),Super.StartupFrames==0 && Super.bFullStartupInvuln && !Super.CancelMask && Super.RecoveryFrames>Super.BlockstunFrames+12);
		TestTrue(TEXT("Forward medium overhead"),Spec.Moves.FindChecked("6M").Height==EAttackHeight::Overhead);
		for (const auto* Bank:{&Spec.Moves,&Spec.ShadowMoves})
		for (const auto& KV:*Bank)
		{
			const auto& M=KV.Value;
			const auto C=M.Hitbox.CenterOffset,H=M.Hitbox.HalfExtents;
			const bool Remote=M.bRemote || M.bSpawnsProjectile || M.bSpawnsLightningCat;
                // Blocking from the first cut refreshes guardstun through the final cut.
                const int LastGuard=M.Pattern=="MirrorSlice" ? MirrorSlice::Last : 0;
			Data+=FString::Printf(TEXT("%s,%s,%s,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%u,%.0f,%.0f,%.0f,%.0f,%s,%d,%d\n"),
				*Spec.FolderKey,*(M.bRemote?TEXT("shadow_")+KV.Key.ToString():KV.Key.ToString()),*M.DisplayName,*UEnum::GetValueAsString(M.Height),
				M.StartupFrames,M.ActiveFrames,M.RecoveryFrames,M.Damage,M.ChipDamage,M.HitstunFrames,M.BlockstunFrames,M.HitstopFrames,M.MeterCost,M.CancelMask,
				C.X,C.Y,H.X,H.Y,(Remote || M.bUtility || M.Height==EAttackHeight::Throw || M.bBurst)?TEXT(""):*FString::FromInt(LastGuard+M.BlockstunFrames-M.ActiveFrames-M.RecoveryFrames),Remote,M.bFullStartupInvuln);
			
			A->State=EFighterState::Attack;
			A->ActiveMove=M; A->CurrentMoveId=KV.Key;
			for (int Sign:{1,-1})
			{
				A->FacingSign=Sign;
				for (int T=0;T<=M.StartupFrames+M.ActiveFrames+M.RecoveryFrames;++T)
				{
					A->StateFrame=T;
					FBox2DFrame Box;
					const bool Active=T>=M.StartupFrames && T<M.StartupFrames+M.ActiveFrames &&
						(M.Pattern!="MirrorSlice" || MirrorSlice::IndexAt(T)>=0);
					const bool Melee=A->GetActiveWorldHitbox(Box);
					TestTrue(TEXT("Exact melee interval, no projectile duplicate"),Melee==(Active && !Remote && !M.bUtility));
					if(Melee && Id==EDreamAshCharacterId::Viardic && KV.Key!="Riposte")
					{
						A->FacingSign=-Sign;
						FBox2DFrame Flipped;
						ADreamAshFighter::FStrikeList Parts;
						const bool Other=A->GetActiveWorldHitbox(Flipped,&Parts);
						A->FacingSign=Sign;
						TestTrue(TEXT("Positive mirrored strike at each exposure"),Other && Parts.Num()>0 &&
							Box.HalfExtents.X>0 && Box.HalfExtents.Y>0 &&
							Box.HalfExtents.Equals(Flipped.HalfExtents,.001) &&
							FMath::Abs(Flipped.CenterOffset.X+Box.CenterOffset.X-2*A->PosXZ.X)<.001 &&
							FMath::Abs(Flipped.CenterOffset.Y-Box.CenterOffset.Y)<.001);
					}
					else if (Melee) TestTrue(TEXT("Positive mirrored box"),H.X>0 && H.Y>0 && Box.CenterOffset.X==A->PosXZ.X+C.X*Sign);
					if(Id==Monk) TestTrue(TEXT("Cel within registered bank"),ReijuCels::Attack(M,T)<int32(UE_ARRAY_COUNT(ReijuCels::Sheets))*8);
				}
			}
		}
	}
	A->Spec=OriginalSpec;
	FFileHelper::SaveStringToFile(Data,*(FPaths::ProjectSavedDir()/TEXT("FrameData.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	Reset();
	Tick(BTN_Light); Run(5);
	Tick(BTN_Medium); Unfreeze(); Tick();
	TestTrue(TEXT("Tap buffered in hitstop"),A->CurrentMoveId=="5M");
	Reset();
	const auto Head=B->GetWorldHeadHurtbox();
	B->StepFighterFrame(0,-1,0,A);
	TestTrue(TEXT("Crouch evades high probe"),B->GetWorldHeadHurtbox().CenterOffset.Y<Head.CenterOffset.Y-35);
	const auto Jab=A->Spec.Moves.FindChecked("5L");
	TestFalse(TEXT("High whiff"),B->CheckAndResolveIncomingHitbox(A,Jab,Head.CenterOffset,{1,1},false));
	Reset();
	Tick(BTN_Light); Run(3);
	TestEqual(TEXT("Four startup ticks"),B->StunRemaining,0);
	Tick();
	TestEqual(TEXT("First hit on frame five"),B->StunRemaining,Jab.HitstunFrames);
	Run(Jab.HitstopFrames);
	TestEqual(TEXT("Hitstop freezes stun"),B->StunRemaining,Jab.HitstunFrames);
	Run(Jab.HitstunFrames-1);
	TestEqual(TEXT("Last hitstun tick"),B->StunRemaining,1);
	Tick();
	TestTrue(TEXT("Can leave stun on schedule"),B->State==EFighterState::Idle);
	Reset();
	GM->P2Mode=EP2ControlMode::DummyStandGuard;
	Tick(BTN_Special1|BTN_Special2);
	TestTrue(TEXT("Super guards at tick zero"),A->bMoveWasBlocked && A->IsFullyInvulnerableNow());
	TestEqual(TEXT("Low chip"),B->Spec.MaxHP-B->CurrentHP,40);
	Unfreeze();
	const int Stun=B->StunRemaining;
	Run(Stun);
	TestTrue(TEXT("Blockstun ended before recovery"),B->State==EFighterState::Idle && A->State==EFighterState::Attack && !A->IsFullyInvulnerableNow());
	TestEqual(TEXT("Measured disadvantage"),A->ActiveMove.ActiveFrames+A->ActiveMove.RecoveryFrames-A->StateFrame,29);
	TestTrue(TEXT("Punish connects"),A->CheckAndResolveIncomingHitbox(B,Jab,{A->PosXZ.X,96},{30,30},false));
	Reset();
	B->State=EFighterState::Knockdown;
	for(int I=1;I<B->DownTicks+B->RiseTicks;++I)
	{
		B->StepFighterFrame(1,0,0,A);
		// Grounded hurtboxes permit low OTGs. Invulnerability belongs to the rise.
		if(I<B->DownTicks)
			TestTrue(TEXT("Prone until the rise"),B->IsProne() && !B->IsFullyInvulnerableNow());
		else TestTrue(TEXT("No unguardable wake frame"),B->State==EFighterState::Wakeup && B->IsFullyInvulnerableNow());
	}
	B->StepFighterFrame(1,0,0,A);
	TestFalse(TEXT("Neutral wake has no extra immunity"),B->IsFullyInvulnerableNow());
	B->CheckAndResolveIncomingHitbox(A,Jab,{55,100},{20,20},false);
	TestTrue(TEXT("Hold away on first wake tick"),B->State==EFighterState::StandBlockstun && B->CurrentHP==B->Spec.MaxHP);
	Reset();
	// Supply the 10 heat each charge and the spender cost, independent of training refill.
	for(int I=0;I<11;++I) {A->SuperMeter=2000; Tick(BTN_Special2); Run(31);}
	TestEqual(TEXT("Stack cap"),A->Beads,10);
	const double Start=A->PosXZ.X;
	Tick(BTN_Special2,1); Run(57);
	TestEqual(TEXT("Stacks consumed"),A->Beads,0);
	TestTrue(FString::Printf(TEXT("Passes through for exactly 480 units (actual %.3f)"),A->PosXZ.X-Start),FMath::Abs(A->PosXZ.X-Start-480)<.02 && A->PosXZ.X>B->PosXZ.X);
	TestEqual(TEXT("Charged hit"),B->Spec.MaxHP-B->CurrentHP,800+10*500);
	const int SavedMeterMode=GM->Settings.TrainingMeterMode;
	GM->Settings.TrainingMeterMode=0; // Training auto-refill also resets burst cooldown.
	for (int Guard=0;Guard<2;++Guard)
	{
		Reset(); A->State=EFighterState::StandHitstun; A->StunRemaining=24;
		if (Guard) GM->P2Mode=EP2ControlMode::DummyStandGuard;
		Tick(BTN_Special2,0,-1);
		TestEqual(TEXT("Burst cost"),A->Spec.MaxHP-A->CurrentHP,1000);
		TestEqual(TEXT("Burst vs guard"),B->Spec.MaxHP-B->CurrentHP,Guard?0:1000);
		TestEqual(TEXT("Eight seconds"),A->BurstCooldown,480);
		Unfreeze(); Run(22);
		TestTrue(TEXT("Burst knocks down"),A->State==EFighterState::Knockdown && (Guard || B->State==EFighterState::Knockdown));
		Run(50); Tick(BTN_Special2,0,-1); Run(5);
		TestEqual(TEXT("Burst cooldown prevents repeat"),A->Spec.MaxHP-A->CurrentHP,1000);
		Run(402); TestEqual(TEXT("Cooldown elapsed"),A->BurstCooldown,0);
	}
	GM->Settings.TrainingMeterMode=SavedMeterMode;
	Reset(460,840);
	Tick(BTN_Special1,1); Run(46);
	TestTrue(TEXT("Laser bounces at the wall"),B->VelXZ.X<0 && !B->bWallPending);
	for(int Sign:{1,-1})
	{
		Reset(Sign*1000.,Sign*1020.,Sign); GM->ResolvePushboxSeparation();
		TestTrue(TEXT("No corner overlap"),FMath::Abs(A->PosXZ.X-B->PosXZ.X)>=88);
		for(double AR:{1.33,1.778,2.4}) for(double X:{-1020.,-950.,0.,950.,1020.})
		{
			double L=Sign*1020.,R=X;
			AshArena::Confine(L,R,0,0);
			auto View=AshArena::Camera({-800,650,170},{L,0},{R,302},AR,.016,true);
			auto Close=AshArena::Camera({0,100,100},{0,0},{108,0},AR,.016,false);
			TestEqual(TEXT("No attack or altitude zoom"),View.Y,Close.Y);
			const double Radius=View.Y*FMath::Tan(FMath::DegreesToRadians(27.));
			TestTrue(TEXT("Two visible roots at both walls"),FMath::Max(FMath::Abs(View.X-R),FMath::Abs(View.X-L))+150<Radius);
			TestTrue(TEXT("Jump arc and floor visible"),View.Z+Radius/AR>579 && View.Z-Radius/AR<0);
		}
	}
	using Id=EDreamAshCharacterId;
	for(auto Target:{Monk,Id::Carmilla,Id::David,Id::Ludora,Id::Mule}) for(auto Route:{Monk,Id::Carmilla,Id::David}) for (const int Sign:{1,-1}) for (const bool Corner:{false,true})
	{
		A->SwitchCharacter(Route);
		B->SwitchCharacter(Target);
		Reset(Sign*(Corner?910.:-55.),Sign*(Corner?1020.:55.),Sign);
		A->SuperMeter=2500;
		auto Link=[&](int N,int Btn,int X=0,int Y=0)
		{
			Tick(Btn,X,Y);
			for(int I=0; I<48 && B->ComboCounter<N; ++I) Tick();
			Unfreeze();
			const FString Label=FString::Printf(TEXT("%s vs %s Hit %d [%s] spacing %.1f stun %d"),*A->Spec.FolderKey,*B->Spec.FolderKey,N,*A->CurrentMoveId.ToString(),FMath::Abs(B->PosXZ.X-A->PosXZ.X),B->StunRemaining);
			TestEqual(Label,B->ComboCounter,N);
			return B->ComboCounter==N;
		};
		if(!Link(1,BTN_Light) || !Link(2,BTN_Medium) || !Link(3,BTN_Heavy) || !Link(4,BTN_Heavy,Sign) || !Link(5,BTN_Special1)) continue;
		const int Meter=A->SuperMeter;
		Tick(0,Sign); Tick(); Tick(0,Sign);
		TestTrue(TEXT("Orb unlocks paid dash"),A->State==EFighterState::DashForward && A->SuperMeter==Meter-1000);
		Unfreeze(); Run(4);
		if(!Link(6,BTN_Medium) || !Link(7,BTN_Heavy,0,-1)) continue;
		TestTrue(TEXT("True seven-hit launcher"),!B->bComboEscapable && B->VelXZ.Y>800 && B->State==EFighterState::AirHitstun);
	}
	B->SwitchCharacter(Monk);
	for(auto Fighter:{Id::Reiju,Id::Mule,Id::Carmilla,Id::David})
	{
		A->SwitchCharacter(Fighter);
		Reset(); Tick(BTN_Medium);
		for(int I=0;I<16 && !B->ComboCounter;++I) Tick();
		Unfreeze(); Tick(BTN_Medium,0,-1);
		TestTrue(TEXT("5B to 2B gatling"),A->CurrentMoveId=="2M");
		for(int I=0;I<16 && B->ComboCounter<2;++I) Tick();
		TestEqual(TEXT("2B connects before hitstun ends"),B->ComboCounter,2);
		Reset(); Tick(BTN_Heavy,1);
		for(int I=0;I<22 && !B->ComboCounter;++I) Tick();
		TestTrue(TEXT("6H lifts on hit"),B->PosXZ.Y>0 && B->VelXZ.Y>=520 && B->State==EFighterState::AirHitstun);
		FBox2DFrame Contact;
		TestTrue(TEXT("Impact uses hitbox center"),A->GetActiveWorldHitbox(Contact) && Contact.CenterOffset.Equals(B->LastContact));
		Unfreeze(); Run(10);
		TestTrue(TEXT("Forward heavy clears the floor by one third of body height"),B->PosXZ.Y>=64);
		Reset(); Tick(BTN_Light);
		for(int I=0;I<10 && !B->ComboCounter;++I) Tick();
		const double OnHit=A->PosXZ.X;
		Unfreeze(); Run(5);
		TestTrue(TEXT("Attacker steps back on hit"),A->PosXZ.X<OnHit);
	}
	A->SwitchCharacter(Id::Carmilla);
	for(int Stage:{0,1,3}) for(bool Guard:{true,false})
	{
		Reset(); GM->HomeStage=Stage;
		if(Guard) GM->P2Mode=EP2ControlMode::DummyStandGuard;
		A->CurrentHP=7000;
		Tick(BTN_Special1); Run(16);
		TestEqual(TEXT("Drive heals only on hit"),A->CurrentHP,6900+(Guard?0:(Stage==1?300:600)));
	}
	for(int Sign:{1,-1}) for(int X:{-1,0,1}) for(int Z:{-1,0,1}) for(bool Bat:{false,true})
	{
		Reset(-285*Sign,285*Sign,Sign);
		A->State=EFighterState::Airborne; A->PosXZ.Y=160; A->VelXZ={Sign*156.,72.};
		A->CurrentHP=7000;
		Tick(Bat?BTN_Special2:BTN_Special1,X,Z);
		const FName Expected=Bat?"jS2":Z<0?"j2S1":"jS1";
		TestTrue(TEXT("Air cast keeps pressed direction and R1 priority"),A->CurrentMoveId==Expected && A->ActiveMove.bAirMove);
		Run(Bat?8:6);
		TestTrue(TEXT("No shot before startup"),GM->Shots().IsEmpty());
		Tick();
		TestTrue(TEXT("Carmilla releases exactly one shot"),GM->Shots().Num()==1);
		TestEqual(TEXT("Only aerial drives cost health"),A->CurrentHP,Bat?7000:6900);
		TestTrue(TEXT("No air teleport or momentum reset"),FMath::Abs(A->VelXZ.X-Sign*156.)<.01 && A->VelXZ.Y<0 && FMath::Abs(A->PosXZ.X+285*Sign)<32.);
		if(GM->Shots().Num()==1)
		{
			const auto* Shot=GM->Shots()[0].Get();
			const auto Before=Shot->GetPosXZ();
			Run(4);
			const auto Delta=Shot->GetPosXZ()-Before;
			TestTrue(TEXT("Mirrored forward flight"),Delta.X*Sign>50);
			TestTrue(TEXT("Bat rises, down drive descends, other drives stay level"),
				Bat?(Shot->GetMove().Pattern=="Bat" && Delta.Y>20):Z<0?Delta.Y<-40:FMath::IsNearlyZero(Delta.Y));
		}
	}
	Reset(-300,300);A->State=EFighterState::Airborne;A->PosXZ.Y=3;A->VelXZ.Y=-400;
	Tick(BTN_Special2,0,-1);Run(11);
	TestTrue(TEXT("Late R1 still releases a bat on landing"),GM->Shots().Num()==1 && GM->Shots()[0]->GetMove().Pattern=="Bat");
	Reset(-410,540);
	Tick(BTN_Special2,0,-1); Run(14);
	TestTrue(TEXT("Rat deployed"),GM->Shots().Num()==1);
	Run(239);
	TestTrue(TEXT("Rat despawns"),GM->Shots().Num()==0);
	Reset(-150,470);
	Tick(BTN_Special1,1); Run(13);
	TestTrue(TEXT("Seal stays behind"),GM->Shots().Num()==1 && A->PosXZ.X-GM->Shots()[0]->GetPosXZ().X>=310);
	Reset(); Tick(BTN_Special1,0,-1); Run(12);
	TestTrue(TEXT("Aerial teleport"),A->PosXZ.Y>100 && A->PosXZ.X<-150);
	A->SwitchCharacter(Id::David);
	Reset(); A->CurrentHP=5000; Tick(BTN_Special2);
	TestTrue(TEXT("Instant heal"),A->CurrentHP==5500 && A->IsFullyInvulnerableNow());
	Run(29); TestTrue(TEXT("Pillar frame 29"),A->IsFullyInvulnerableNow());
	Tick(); TestTrue(TEXT("Pillar ends frame 30"),!A->IsFullyInvulnerableNow() && A->State==EFighterState::Idle);
	Reset(); Tick(BTN_Special1); Run(12);
	TestEqual(TEXT("Fire tick"),B->Spec.MaxHP-B->CurrentHP,200);
	Reset(); Tick(BTN_Special1,0,-1); Run(20);
	TestTrue(TEXT("Orbit active"),A->Orbit>0);
	Reset(); Tick(BTN_Special1|BTN_Special2);
	TestEqual(TEXT("Holy chains lock"),B->StunRemaining,240);
	Reset(); B->PosXZ.Y=75; B->State=EFighterState::Airborne;
	Tick(BTN_Special1|BTN_Special2);
	TestEqual(TEXT("Holy chains cannot bind airborne enemy"),B->CurrentHP,B->Spec.MaxHP);
	A->SwitchCharacter(Id::Mule);
	Reset(); Tick(BTN_Special1); Tick(BTN_Special1,1); // A forward press on the first tick fires the plate.
	TestTrue(TEXT("Shield walks"),A->bShield && A->PosXZ.X>-55 && A->BlocksShot({0,90},{30,30}));
	TestTrue(TEXT("Shield allows melee"),A->CheckAndResolveIncomingHitbox(B,Jab,A->PosXZ+FVector2D(0,100),{45,45},false));
	Reset(); Tick(BTN_Heavy,0,-1); Run(19);
	TestEqual(TEXT("Skyhook whiffs grounded"),B->CurrentHP,B->Spec.MaxHP);
	for(bool Sky:{false,true}) for(int Sign:{-1,1}) for(double X:{-996.,-55.,905.})
	{
		Reset(Sign*X,Sign*(X+110),Sign);
		GM->P2Mode=EP2ControlMode::DummyStandGuard;
		if(Sky){ B->State=EFighterState::Airborne; B->PosXZ.Y=100; B->VelXZ.Y=300; }
		Tick(Sky?BTN_Heavy:BTN_Special2,0,Sky?-1:0);
		for(int T=0;T<20 && !B->bCaught;++T) Tick();
		TestTrue(TEXT("Throw begins on original side"),B->bCaught && Sign*(B->PosXZ.X-A->PosXZ.X)>0);
		Unfreeze();
		double Peak=0,Jump=0;
		for(int I=0;I<30 && B->bCaught;++I)
		{
			const auto Old=B->PosXZ;
			Tick();
			Peak=FMath::Max(Peak,B->PosXZ.Y);
			Jump=FMath::Max(Jump,(Old-B->PosXZ).Size());
			TestTrue(TEXT("Captured target inside wall"),FMath::Abs(B->PosXZ.X)<=1020.);
		}
		TestTrue(TEXT("Throw travels overhead, no teleport"),Peak>=145 && Jump<73);
		TestTrue(TEXT("Throw switches sides before bounce"),B->bBounce && Sign*(A->PosXZ.X-B->PosXZ.X)>0);
		Unfreeze(); Tick(0,-Sign); Tick(); Tick(0,-Sign);
		TestTrue(TEXT("Skyhook and suplex are dash cancellable"),A->State==EFighterState::DashForward && A->FacingSign==-Sign);
		Unfreeze();Run(5);
		TestTrue(TEXT("Body rebounds after impact"),B->VelXZ.Y>0 && !B->bBounce);
		Tick(BTN_Medium); Run(12);
		TestTrue(TEXT("Cancel to medium is a continuous combo"), B->ComboCounter==2 && !B->bComboEscapable);
	}
	Reset(); Tick(BTN_Special1,0,-1);
	TestTrue(TEXT("Crouch with barrier"),A->State==EFighterState::Crouch && A->bShield);
	Tick(BTN_Special1|BTN_Light);
	TestTrue(TEXT("Shield prevents attack"),A->State!=EFighterState::Attack);
	Tick(BTN_Special1,1,1);
	for(int I=0;I<10;++I) Tick(BTN_Special1,1);
	TestTrue(TEXT("Jump with barrier"),A->bShield && A->PosXZ.Y>0);
	Tick(BTN_Special1); Tick(BTN_Special1,1);
	TestTrue(TEXT("Mule cannot air dash"),A->State==EFighterState::Airborne && A->AirDashesRemaining==0);
	Reset(); for(int I=0;I<35;++I) Tick(BTN_Heavy,1);
	TestTrue(TEXT("Hold charge"),A->Charge>18 && B->CurrentHP==B->Spec.MaxHP);
	A->SwitchCharacter(Id::Ludora);
	Reset();
	A->Dolls[2].Pos={-80,0};
	Tick(BTN_Heavy,-1); Tick(0,1);
	for(int I=0;I<17 && !B->ComboCounter;++I) Tick();
	TestTrue(TEXT("Ludora 6H lifts via the blob"), A->Dolls[2].Command=="6H" && B->State==EFighterState::AirHitstun && B->VelXZ.Y>=520);
	Unfreeze(); Run(10);
	TestTrue(TEXT("Blob 6H clears floor"),B->PosXZ.Y>=64);
	Reset();
	TestTrue(TEXT("Staggered puppets"),A->Dolls[0].Pos!=A->Dolls[1].Pos && A->Dolls[1].Pos!=A->Dolls[2].Pos);
	Tick(BTN_Medium|BTN_Light); Tick(BTN_Light,1);
	TestTrue(TEXT("Independent overhead on release"),A->Dolls[1].Command=="6M" && A->Dolls[0].Tick==-1);
	Tick(BTN_Special2,0,-1);
	TestTrue(TEXT("Simultaneous low, recall and overhead"),A->Recall==18 && A->Dolls[1].Tick>0 && A->Dolls[0].Command=="2L");
	Reset(); auto Attack=Jab; Attack.Damage=300; Attack.CastSerial=11;
	A->DamageShadows(Attack,{0,50},{300,100});
	A->DamageShadows(Attack,{0,50},{300,100});
	TestEqual(TEXT("Puppet takes one hit per cast"),A->Dolls[2].HP,200);
	Attack.CastSerial++;
	A->DamageShadows(Attack,{0,50},{300,100});
	TestEqual(TEXT("Dead shadow"),A->Dolls[2].HP,0);
	Tick(BTN_Heavy); Tick();
	TestEqual(TEXT("Unusable dead shadow"),A->Dolls[2].Tick,-1);
	Tick(BTN_Special2);
	TestTrue(TEXT("Recall restores dead shadows"),A->Dolls[0].HP==100 && A->Dolls[1].HP==300 && A->Dolls[2].HP==500);
	Reset();
	A->Dolls[1].Pos={-30,0};
	Tick(BTN_Medium,-1); Tick(); Run(8); Unfreeze();
	Tick(BTN_Medium,-1); Tick(0,0,-1);
	TestTrue(TEXT("Puppet 5B to 2B on release"),A->Dolls[1].Command=="2M");
	Run(10);
	TestTrue(TEXT("Puppet low connects"),B->bForcedDown);
	Reset(); Tick(BTN_Medium|BTN_Heavy,1,1);
	TestTrue(TEXT("Held shadows jump"),A->Dolls[2].Pos.Y>0 && A->Dolls[1].Pos.Y>0);
	Reset(); Tick(BTN_Special1|BTN_Special2); Unfreeze(); Run(16);
	TestTrue(TEXT("Waltz overhead finish"),B->bForcedDown && A->ActiveMove.Height==EAttackHeight::Overhead);
	Reset(); Tick(BTN_Light,-1);
	FString Why;
	TestTrue(TEXT("One shadow allows movement and guard"),A->PosXZ.X<-55 && A->EvaluateGuard(Jab,Why) && !A->bConducting);
	Tick(BTN_Light|BTN_Special1);
	Tick(BTN_Light);Tick(BTN_Light);
	TestTrue(TEXT("Single puppet allows lance"), A->CurrentMoveId=="5S1");
	Reset(); for(int I=0;I<15;++I) Tick(BTN_Light|BTN_Medium|BTN_Special1,-1);
	TestTrue(TEXT("Two puppets lock guard, movement, lance"),A->bConducting && !A->EvaluateGuard(Jab,Why) && A->PosXZ.X==-55 && A->State==EFighterState::Idle);
	Tick(BTN_Light,-1);
	TestTrue(TEXT("Release second puppet restores guard on the same tick"),!A->bConducting && A->EvaluateGuard(Jab,Why));
	Reset(); A->PosXZ.Y=176; A->State=EFighterState::Airborne;
	Tick(BTN_Special1);Run(4);
	TestTrue(TEXT("Air drive high, diagonally down"),A->CurrentMoveId=="jS1" && A->ActiveMove.Height==EAttackHeight::Air && A->ActiveMove.ProjectileSpeed.Y<0);
	Reset(-73,73); Tick(BTN_Special1);
	for(int I=0;I<32 && !B->ComboCounter; ++I) Tick();
	TestTrue(TEXT("Falling lance overhead"),A->ActiveMove.Height==EAttackHeight::Overhead && B->ComboCounter==1);
	Unfreeze();Tick(BTN_Special1,0,-1);Run(4);
	TestTrue(TEXT("Thorn low and chained"), A->CurrentMoveId=="2S1" && A->ActiveMove.Height==EAttackHeight::Low);
	for(int I=0;I<18 && B->ComboCounter<2; ++I) Tick();
	Unfreeze(); Tick(BTN_Special1,1); Run(4);
	TestTrue(TEXT("Forward lance after thorn"),A->CurrentMoveId=="6S1");
	for(auto Fighter:{Monk,Id::Mule,Id::Carmilla,Id::David,Id::Ludora})
	{
		A->SwitchCharacter(Fighter);
		Reset(); Tick(BTN_Heavy,1,-1); Run(13);
		// A clean sweep returns the attacker to neutral on contact, holding impact pose 2.
		TestTrue(TEXT("Universal 3H scores immediate knockdown"),A->ActiveMove.MoveId=="3H" && A->ImpactPose==2 &&
			A->State==EFighterState::Idle && B->State==EFighterState::Knockdown && B->PosXZ.Y==0);
		Reset(); GM->P2Mode=EP2ControlMode::DummyCrouchGuard;
		Tick(BTN_Heavy,1,-1); Run(13);
		TestTrue(TEXT("3H blocked low"), B->State==EFighterState::CrouchBlockstun);
	}
	A->SwitchCharacter(Id::David);
	Reset(); Tick(BTN_Special1); Run(12);
	Unfreeze(); TestTrue(TEXT("Fire costs two Holy bars"),A->HolyMeter==2);
	// Simulate a continuous victim stun across multiple cancels, removing any lingering projectiles.
	for(ADreamAshProjectile* P:GM->ActiveProjectiles) if(IsValid(P)) P->Destroy();
	GM->ActiveProjectiles.Reset();
	B->StunRemaining=200;
	for(int I=1;I<=3;++I)
	{
		A->State=EFighterState::Attack; A->ActiveMove=A->Spec.Moves.FindChecked("5M");
		A->StateFrame=11; A->bMoveHasConnected=true;
		const int Meter=A->SuperMeter;
		Tick(0,1); Tick(); Tick(0,1);
		TestTrue(TEXT("Escalating dash cost"),A->State==EFighterState::DashForward && A->SuperMeter==Meter-1000*I);
		Unfreeze();Tick();
	}
	A->State=EFighterState::Idle; Tick(BTN_Special1); Run(4);
	TestTrue(TEXT("Fire recasts within a combo"), A->CurrentMoveId=="5S1" && A->HolyMeter==0);
	Tick(BTN_Special1,1);Run(4);
	TestTrue(TEXT("Empty Holy meter blocks further casts"), A->CurrentMoveId!="6S1" && A->HolyMeter==0);
	B->StunRemaining=1;Tick();Tick();
	TestTrue(TEXT("Dash resets while Holy persists"), A->DashPrice()==1000 && A->HolyMeter==0);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshBalanceAndLinksTest, "DreamAsh.Combat.BalanceAndLinks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshBalanceAndLinksTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AshBalanceLab"));
	if (!TestNotNull(TEXT("Game world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* GM = World->SpawnActor<ADreamAshGameMode>();
	auto* A = World->SpawnActor<ADreamAshFighter>();
	auto* B = World->SpawnActor<ADreamAshFighter>();
	GM->FighterP1 = A; GM->FighterP2 = B; GM->bTrainingMode = true;
	GM->bTestP1Override = true;
	using Id = EDreamAshCharacterId;
	A->InitFighter(0, Id::Reiju, { -55, 0 }, 1, GM);
	B->InitFighter(1, Id::Reiju, { 55, 0 }, -1, GM);

	auto Reset = [&](double Left = -55, double Right = 55, int Sign = 1)
	{
		for (ADreamAshProjectile* Shot : GM->ActiveProjectiles) if (IsValid(Shot)) Shot->Destroy();
		GM->ActiveProjectiles.Reset();
		GM->SuperFlashFramesRemaining = GM->HitstopFramesRemaining = GM->RoundTransitionFrames = 0;
		GM->P2Mode = EP2ControlMode::CPUFighter;
		GM->TrainingResetDelay = -1;
		A->ResetForNewRound({ Left, 0 }, Sign);
		B->ResetForNewRound({ Right, 0 }, -Sign);
		A->SuperMeter = 10000;
		B->SuperMeter = 10000;
	};
	auto Tick = [&](int Btn = 0, int X = 0, int Y = 0)
	{
		GM->TestP1Buttons = Btn; GM->TestP1DirX = X; GM->TestP1DirZ = Y;
		GM->StepDeterministicFrame(nullptr);
	};
	auto Run = [&](int Count) { while (Count-- > 0) Tick(); };
	auto Unfreeze = [&]() { for (int I = 0; I < 80 && (GM->SuperFlashFramesRemaining || GM->HitstopFramesRemaining); ++I) Tick(); };

	// 1. Reiju 5.R1 charge (+500 per charge) on 6.R1 (Passing Bell), used on cast
	Reset(-120, 120);
	A->Beads = 3;
	Tick(BTN_Special2, 1, 0);
	Run(3); // 3-frame Super chord leniency before grounded R1 starts
	TestEqual(TEXT("6.R1 consumes beads immediately on cast"), A->Beads, 0);
	for (int I = 0; I < 25 && B->ComboCounter == 0; ++I) Tick();
	TestEqual(TEXT("6.R1 gains +500 per charge (800 + 3*500 = 2300)"), B->Spec.MaxHP - B->CurrentHP, 2300);

	// 2. Reiju 5.R1 charge (+500 per charge) on j.R1 (Phoenix Fist), used on cast
	Reset(-60, 40);
	A->State = EFighterState::Airborne; A->PosXZ.Y = 60; A->VelXZ = { 0, 0 };
	B->State = EFighterState::Airborne; B->PosXZ.Y = 180; B->VelXZ = { 0, 0 };
	A->Beads = 2;
	Tick(BTN_Special2, 0, 0);
	TestEqual(TEXT("j.R1 consumes beads immediately on cast"), A->Beads, 0);
	for (int I = 0; I < 20 && B->ComboCounter == 0; ++I) Tick();
	TestEqual(TEXT("j.R1 gains +500 per charge (880 + 2*500 = 1880)"), B->Spec.MaxHP - B->CurrentHP, 1880);

	// 3. Reiju 5.R1 charge (+500 per charge) on 2.R1 Burst (both self & enemy damage increase!)
	for (bool bGuard : { false, true })
	{
		Reset(-55, 55);
		if (bGuard) GM->P2Mode = EP2ControlMode::DummyStandGuard;
		A->Beads = 2;
		Tick(BTN_Special2, 0, -1);
		Run(3);
		TestEqual(TEXT("Burst consumes beads on cast"), A->Beads, 0);
		TestEqual(TEXT("Burst self-damage increases by +500 per bead (1000 + 2*500 = 2000)"), A->Spec.MaxHP - A->CurrentHP, 2000);
		TestEqual(TEXT("Burst opponent damage increases by +500 per bead"), B->Spec.MaxHP - B->CurrentHP, bGuard ? 0 : 2000);
	}

	// 4. Reiju can only cast ONE 6.R1 punch per combo
	Reset(-100, 100);
	Tick(BTN_Special2, 1, 0);
	for (int I = 0; I < 25 && B->ComboCounter == 0; ++I) Tick();
	Unfreeze();
	TestTrue(TEXT("First 6.R1 hit marks Passing Bell spent in combo"), B->ComboCounter == 1 && A->bUsedPassingBellInCombo);
	B->StunRemaining = 60;
	A->State = EFighterState::Idle; A->CurrentMoveId = NAME_None; A->PassFrames = 0;
	Tick(BTN_Special2, A->FacingSign, 0);
	Run(3);
	TestTrue(TEXT("Second 6.R1 blocked during same combo"), A->CurrentMoveId != "6S2");
	B->ComboCounter = 0; B->StunRemaining = 0; B->State = EFighterState::Idle;
	Tick(); // clears combo costs
	TestFalse(TEXT("Passing Bell limit resets when combo ends"), A->bUsedPassingBellInCombo);
	A->State = EFighterState::Idle; A->CurrentMoveId = NAME_None; A->PassFrames = 0;
	Tick(BTN_Special2, A->FacingSign, 0);
	Run(3);
	TestTrue(TEXT("6.R1 allowed again in next combo"), A->CurrentMoveId == "6S2");

	// 5. Reiju 6.D (6S1) links into 6.R1 (6S2)
	for (double LeftX : { -55.0, 580.0 })
	{
		const double RightX = (LeftX < 0.0) ? 55.0 : 880.0;
		Reset(LeftX, RightX);
		Tick(BTN_Special1, 1, 0);
		for (int I = 0; I < 30 && B->ComboCounter == 0; ++I) Tick();
		Unfreeze();
		TestTrue(TEXT("6.D (Meridian Ray) connected"), B->ComboCounter == 1 && A->CurrentMoveId == "6S1" && A->bMoveHasConnected);
		Tick(BTN_Special2, 1, 0);
		Run(3);
		TestTrue(TEXT("6.D cancels/links cleanly into 6.R1"), A->CurrentMoveId == "6S2");
		for (int I = 0; I < 30 && B->ComboCounter < 2; ++I) Tick();
		TestEqual(TEXT("6.D -> 6.R1 connects as a continuous 2-hit combo"), B->ComboCounter, 2);
	}

	// 6. Universal 6B (6M) -> 3C (3H) link for ALL 5 characters!
	for (auto Fighter : { Id::Reiju, Id::Carmilla, Id::Mule, Id::David, Id::Ludora })
	{
		A->SwitchCharacter(Fighter);
		Reset(-65, 65);
		if (Fighter == Id::Ludora)
		{
			A->Dolls[1].Pos = { -20, 0 };
			Tick(BTN_Medium, -1, 0);
			Tick(0, 1, 0); // release Man puppet -> 6M
			for (int I = 0; I < 35 && B->ComboCounter == 0; ++I) Tick();
			Unfreeze();
			TestTrue(TEXT("Ludora 6B connected"), B->ComboCounter == 1);
			Tick(BTN_Heavy, 1, -1); // 3C sweep
			for (int I = 0; I < 20 && B->ComboCounter < 2; ++I) Tick();
			TestTrue(TEXT("Ludora 6B -> 3C connects into knockdown"), B->ComboCounter == 2 && B->State == EFighterState::Knockdown);
			Reset(-65,65);
			for(auto& D:A->Dolls) D.HP=0;
		}
		{
			Tick(BTN_Medium, 1, 0);
			for (int I = 0; I < 35 && B->ComboCounter == 0; ++I) Tick();
			Unfreeze();
			TestTrue(FString::Printf(TEXT("%s 6B connected"), *A->Spec.FolderKey), B->ComboCounter == 1 && A->CurrentMoveId == "6M");
			Tick(BTN_Heavy, 1, -1);
			TestTrue(FString::Printf(TEXT("%s 6B links into 3C"), *A->Spec.FolderKey), A->CurrentMoveId == "3H");
			for (int I = 0; I < 20 && B->ComboCounter < 2; ++I) Tick();
			TestTrue(FString::Printf(TEXT("%s 6B -> 3C connects into knockdown"), *A->Spec.FolderKey), B->ComboCounter == 2 && B->State == EFighterState::Knockdown);
		}
	}

	// 7. Reiju j.R1 (jS2) links into j.D (jS1) AND j.D dive foot hitbox drives airborne enemy to the ground!
	A->SwitchCharacter(Id::Reiju);
	Reset(-55, 55);
	A->State = EFighterState::Airborne; A->PosXZ.Y = 70; A->VelXZ = { 0, 0 };
	B->State = EFighterState::Airborne; B->PosXZ.Y = 175; B->VelXZ = { 0, 0 };
	Tick(BTN_Special2, 0, 0); // j.R1 Phoenix Fist
	for (int I = 0; I < 20 && B->ComboCounter == 0; ++I) Tick();
	Unfreeze();
	TestTrue(TEXT("Reiju j.R1 connected"), B->ComboCounter == 1 && A->CurrentMoveId == "jS2");
	Tick(BTN_Special1, 0, 0); // cancel j.R1 -> j.D Solar Impact
	TestTrue(TEXT("Reiju j.R1 links into j.D"), A->CurrentMoveId == "jS1");
	for (int I = 0; I < 15 && B->ComboCounter < 2; ++I) Tick();
	TestTrue(TEXT("Reiju j.D foot hitbox hits airborne enemy and drives them downward"),
		B->ComboCounter == 2 && B->VelXZ.Y < -1500.0 && B->bForcedDown);
	Unfreeze();
	for (int I = 0; I < 30 && B->PosXZ.Y > 0.5; ++I) Tick();
	TestTrue(TEXT("Airborne enemy hit by j.D travels straight to the ground into knockdown"),
		B->PosXZ.Y <= 0.5 && B->State == EFighterState::Knockdown);

	// 8. Reiju j.D dive foot hitbox vs STANDING enemy -> knocked down!
	Reset(-40, 20);
	A->State = EFighterState::Airborne; A->PosXZ.Y = 140; A->VelXZ = { 0, 0 };
	Tick(BTN_Special1, 0, 0); // j.D
	for (int I = 0; I < 20 && B->ComboCounter == 0; ++I) Tick();
	TestTrue(TEXT("Reiju j.D foot hitbox hits standing enemy while descending and knocks them down"),
		B->ComboCounter == 1 && A->PosXZ.Y > 0.5 && B->State == EFighterState::Knockdown);

	// 9. Mule can only do TWO 2H's (Skyhook) per combo
	A->SwitchCharacter(Id::Mule);
	Reset(-55, 55);
	B->State = EFighterState::Airborne; B->PosXZ.Y = 110; B->VelXZ = { 0, 320 };
	auto RunSkyhook = [&]() -> bool
	{
		Tick(BTN_Heavy, 0, -1);
		if (A->CurrentMoveId != "2H") return false;
		for (int T = 0; T < 20 && !B->bCaught; ++T) Tick();
		if (!B->bCaught) return false;
		Unfreeze();
		for (int I = 0; I < 30 && B->bCaught; ++I) Tick();
		Unfreeze();
		Tick(0,A->FacingSign); Tick(); Tick(0,A->FacingSign); // dash cancel after slam
		Unfreeze();
		Run(5); // wait for bounce
		return true;
	};
	TestTrue(TEXT("Mule 1st 2H succeeds"), RunSkyhook() && A->SkyhookCountInCombo == 1);
	TestTrue(TEXT("Mule 2nd 2H succeeds"), RunSkyhook() && A->SkyhookCountInCombo == 2);
	Tick(BTN_Heavy, 0, -1);
	TestTrue(TEXT("Mule 3rd 2H blocked in same combo"), A->CurrentMoveId != "2H");
	// Reset combo -> 2H allowed again
	B->ComboCounter = 0; B->StunRemaining = 0; B->State = EFighterState::Airborne; B->PosXZ.Y = 110; B->VelXZ = { 0, 320 };
	A->State = EFighterState::Idle; A->CurrentMoveId = NAME_None;
	Tick(); // triggers ResetCosts()
	TestEqual(TEXT("Mule 2H counter clears on combo drop"), A->SkyhookCountInCombo, 0);
	Tick(BTN_Heavy, 0, -1);
	TestTrue(TEXT("Mule 2H allowed again after combo drops"), A->CurrentMoveId == "2H");

	// 10. Every character's 5H and 6H are jump-cancelable ON HIT (and NOT on block or whiff!)
	for (auto Fighter : { Id::Carmilla, Id::Reiju, Id::Mule, Id::David, Id::Ludora })
	{
		A->SwitchCharacter(Fighter);
		for (bool bForward6H : { false, true })
		{
			const int32 DirX = bForward6H ? 1 : 0;
			const TCHAR* MoveLabel = bForward6H ? TEXT("6H") : TEXT("5H");

			if (Fighter == Id::Ludora)
			{
				// Ludora's Blob puppet (Dolls[2]) executes 5H and 6H on release; jump-cancelable on hit only!
				for (int32 Case = 0; Case < 3; ++Case) // 0 = hit, 1 = block, 2 = whiff
				{
					Reset(Case == 2 ? -400.0 : -65.0, Case == 2 ? 400.0 : 65.0);
					if (Case == 1) GM->P2Mode = EP2ControlMode::DummyStandGuard;
					A->Dolls[2].Pos = { Case == 2 ? -350.0 : -15.0, 0.0 };
					Tick(BTN_Heavy, -1, 0);
					Tick(0, DirX, 0); // release Heavy -> Blob 5H / 6H
					const auto& Claw=A->Spec.ShadowMoves.FindChecked(MoveLabel);
					const int EarlyRecovery=AshPuppet::EndOfStrike(Claw)+1;
					for(int I=0;I<EarlyRecovery && !A->Dolls[2].bHit && A->Dolls[2].Tick>=0;++I)Tick();
					Unfreeze();
					TestTrue(TEXT("Check jump cancel while the puppet is busy"),A->Dolls[2].Tick>=0);
					TestEqual(TEXT("Claw landed before cancel check"),A->Dolls[2].bHit,Case!=2);
					Tick(BTN_Heavy, 0, 1); // hold Heavy + Up to jump-cancel Blob
					if (Case == 0)
					{
						TestTrue(FString::Printf(TEXT("Ludora %s jump-cancels on hit"), MoveLabel), A->Dolls[2].Lift > 0.0 && A->Dolls[2].Tick < 0);
					}
					else
					{
						TestTrue(FString::Printf(TEXT("Ludora %s cannot jump-cancel on %s"), MoveLabel, Case == 1 ? TEXT("block") : TEXT("whiff")),
							A->Dolls[2].Lift <= 0.0);
					}
				}
			}
			{
				for (int32 Case = 0; Case < 3; ++Case) // 0 = hit, 1 = block, 2 = whiff
				{
					Reset(Case == 2 ? -420.0 : -60.0, Case == 2 ? 420.0 : 60.0);
					if(Fighter==Id::Ludora) for(auto& D:A->Dolls) D.HP=0;
					if (Case == 1) GM->P2Mode = EP2ControlMode::DummyStandGuard;
					Tick(BTN_Heavy, DirX, 0);
					if (Case == 2)
					{
						// Whiff: advance into active/early recovery frames while STILL in Attack state, then try jumping!
						for (int I = 0; I < 20 && A->State == EFighterState::Attack && A->StateFrame < A->ActiveMove.StartupFrames + 2; ++I) Tick();
						TestEqual(FString::Printf(TEXT("%s %s still in Attack on whiff"), *A->Spec.FolderKey, MoveLabel),
							A->State, EFighterState::Attack);
					}
					else
					{
						for (int I = 0; I < 35 && !A->bMoveHasConnected && A->State == EFighterState::Attack; ++I) Tick();
						Unfreeze();
					}
					Tick(0, 0, 1); // input Up (jump cancel!)
					if (Case == 0)
					{
						TestTrue(FString::Printf(TEXT("%s %s jump-cancels on hit"), *A->Spec.FolderKey, MoveLabel),
							A->State == EFighterState::JumpStartup);
					}
					else
					{
						TestTrue(FString::Printf(TEXT("%s %s cannot jump-cancel on %s"), *A->Spec.FolderKey, MoveLabel, Case == 1 ? TEXT("block") : TEXT("whiff")),
							A->State != EFighterState::JumpStartup);
					}
				}
			}
		}
	}

	// 8. Recovery VFX moved from Training Bot HP refill -> exact wakeup-to-neutral frame & Air Tech frame
	{
		auto HasRestoreVfx = [](const ADreamAshFighter* F) -> bool
		{
			for (int32 i = 0; i < F->Impacts.count; ++i)
			{
				if (F->Impacts.events[i].type == AshImpact::Kind::Restore && F->Impacts.events[i].age == 0)
				{
					return true;
				}
			}
			return false;
		};

		// 8a. Ground Wakeup -> exact frame returning to neutral emits Restore VFX (and NOT on RiseTicks - 1)
		Reset();
		B->State = EFighterState::Wakeup;
		B->StateFrame = 0;
		for (int32 f = 1; f < ADreamAshFighter::RiseTicks; ++f)
		{
			B->StepFighterFrame(0, 0, 0, A);
			TestFalse(TEXT("No Restore VFX before final Wakeup frame"), HasRestoreVfx(B));
		}
		B->StepFighterFrame(0, 0, 0, A);
		TestEqual(TEXT("Wakeup transitions to Idle on RiseTicks"), B->State, EFighterState::Idle);
		TestTrue(TEXT("Exact wakeup-to-neutral frame emits Restore VFX"), HasRestoreVfx(B));

		// 8b. Air Tech recovery emits Restore VFX on the exact tech frame
		Reset();
		B->PosXZ = { 260, 180 };
		B->State = EFighterState::AirHitstun;
		B->StunRemaining = 1;
		B->bForcedDown = false;
		B->StepFighterFrame(0, 0, BTN_Light, A);
		TestEqual(TEXT("Air Tech transitions to Airborne"), B->State, EFighterState::Airborne);
		TestTrue(TEXT("Exact Air Tech recovery frame emits Restore VFX"), HasRestoreVfx(B));

		// 8c. Training Bot HP refill no longer emits Restore VFX
		Reset();
		GM->bTrainingMode = true;
		B->CurrentHP = 5000;
		B->ComboCounter = 0;
		GM->TrainingResetDelay = 1;
		GM->StepDeterministicFrame(nullptr);
		TestEqual(TEXT("Training Bot HP still refills cleanly"), B->CurrentHP, B->Spec.MaxHP);
		TestFalse(TEXT("Training Bot HP refill does NOT emit Restore VFX"), HasRestoreVfx(B));

		// 9. Universal 15,000 MaxHP across all playable characters (including Yuriho)
		for (EDreamAshCharacterId Cid : { EDreamAshCharacterId::Carmilla, EDreamAshCharacterId::Reiju, EDreamAshCharacterId::Mule,
			EDreamAshCharacterId::Ludora, EDreamAshCharacterId::David, EDreamAshCharacterId::Yuriho })
		{
			const FDreamAshCharacterSpec Spec = FDreamAshRoster::BuildCharacterSpec(Cid);
			TestEqual(FString::Printf(TEXT("%s has 15000 MaxHP"), *Spec.FolderKey), Spec.MaxHP, 15000);
		}

		// 10. Mule j.R1 (Orbital Driver) deals additional ground-slam damage equal to Mule's 5H when enemy hits the ground
		A->SwitchCharacter(EDreamAshCharacterId::Mule);
		B->SwitchCharacter(EDreamAshCharacterId::Reiju);
		Reset(-120, -40);
		A->PosXZ = { -120, 260 }; A->VelXZ = { 0, 260 }; A->State = EFighterState::Airborne; A->SuperMeter = 5000;
		B->PosXZ = { -40, 260 };  B->VelXZ = { 0, 260 }; B->State = EFighterState::Airborne;
		Tick(BTN_Special2);
		for (int32 f = 0; f < 16 && !B->bCaught; ++f) Tick();
		TestTrue(TEXT("Mule j.R1 catches airborne opponent"), B->bCaught && A->ThrowTick >= 0);
		const int32 HpAfterGrab = B->CurrentHP;
		const int32 ComboAfterGrab = B->ComboCounter;
		for (int32 f = 0; f < 30 && A->ThrowTick >= 0; ++f) Tick();
		const int32 Mule5HDmg = A->Spec.Moves.FindChecked("5H").Damage;
		const int32 ExpectedSlamDmg = FMath::RoundToInt(Mule5HDmg * FMath::Max(0.20f, 1.0f - ComboAfterGrab * 0.08f));
		TestEqual(TEXT("Mule j.R1 ground slam increments combo counter"), B->ComboCounter, ComboAfterGrab + 1);
		TestEqual(TEXT("Mule j.R1 ground slam deals 5H-tier damage on ground impact"), HpAfterGrab - B->CurrentHP, ExpectedSlamDmg);

		// 11. Priest David j.D (Heaven's Decree) & j.R1 (Penance Axe)
		A->SwitchCharacter(EDreamAshCharacterId::David);
		B->SwitchCharacter(EDreamAshCharacterId::Reiju);

		// 11a. j.D (Heaven's Decree): mid-air hover stall + 45-degree downward golden cross projectile + once-per-combo rite tracking
		Reset(-180, 95);
		A->PosXZ = { -180, 210 }; A->State = EFighterState::Airborne; A->VelXZ = { 0, -50 };
		Tick(BTN_Special1);
		TestEqual(TEXT("David j.D starts Heaven's Decree (jS1)"), A->CurrentMoveId, FName("jS1"));
		TestTrue(TEXT("David j.D gives slight upward air hover stall"), A->VelXZ.Y > 100.f);
		for (int32 f = 0; f < 14 && GM->Shots().Num() == 0; ++f) Tick();
		TestEqual(TEXT("David j.D spawns diagonal cross projectile"), GM->Shots().Num(), 1);
		if (GM->Shots().Num() == 1)
		{
			const FVector2D Spd = GM->Shots()[0]->GetMove().ProjectileSpeed;
			TestTrue(TEXT("Heaven's Decree travels diagonally downward"), Spd.X > 0.0 && Spd.Y < 0.0);
		}
		for (int32 f = 0; f < 35 && B->ComboCounter == 0; ++f) Tick();
		TestTrue(TEXT("Heaven's Decree hits opponent and costs one Holy bar"), B->ComboCounter >= 1 && A->HolyMeter==3);

		// 11b. j.R1 (Penance Axe): costs 10 Meter, dives diagonally downward, spikes airborne foe into ground bounce
		Reset(-140, 20);
		A->PosXZ = { -140, 260 }; A->State = EFighterState::Airborne; A->SuperMeter = 5000;
		B->PosXZ = { 0, 150 };    B->VelXZ = { 0, 480 }; B->State = EFighterState::Airborne;
		Tick(BTN_Special2);
		TestEqual(TEXT("David j.R1 starts Penance Axe (jS2)"), A->CurrentMoveId, FName("jS2"));
		TestEqual(TEXT("Penance Axe spends 10 Meter"), A->SuperMeter, 4000);
		bool bSawBounce = false;
		for (int32 f = 0; f < 32; ++f)
		{
			Tick();
			if (B->bBounce) bSawBounce = true;
		}
		TestTrue(TEXT("Penance Axe hits airborne opponent and triggers ground bounce"), B->ComboCounter >= 1 && bSawBounce);

		// 11c. j.R1 (Penance Axe) breaks crouching guard as an overhead!
		Reset(-140, 20);
		A->PosXZ = { -140, 210 }; A->State = EFighterState::Airborne; A->SuperMeter = 5000;
		B->PosXZ = { 10, 0 }; B->State = EFighterState::Crouch;
		GM->P2Mode = EP2ControlMode::DummyCrouchGuard;
		Tick(BTN_Special2);
		for (int32 f = 0; f < 26 && B->ComboCounter == 0; ++f) Tick();
		TestTrue(TEXT("Penance Axe breaks crouching guard as overhead"), B->ComboCounter >= 1 && B->CurrentHP < B->Spec.MaxHP);

		// 12. All light inputs preserve the existing jump or juggle arc.
		using State=EFighterState;
		B->SwitchCharacter(Id::Reiju);
		int LightCases=0;
		for(int Fighter=0;Fighter<DreamAshRosterSize;++Fighter)
		{
			A->SwitchCharacter(Id(Fighter));
			for(const auto* Bank:{&A->Spec.Moves,&A->Spec.ShadowMoves})
			for(const auto& Pair:*Bank)
			{
				const auto& M=Pair.Value;
				if(!Pair.Key.ToString().EndsWith(TEXT("L")))continue;
				const auto Label=A->Spec.FolderKey+(M.bRemote?TEXT(" puppet "):TEXT(" "))+Pair.Key.ToString();
				for(double Speed:{260.,0.,-48.,-320.})
				for(int Sign:{1,-1})
				{
					Reset(-80.*Sign,40.*Sign,Sign);
					B->PosXZ.Y=160;
					B->VelXZ.Y=Speed;
					B->State=Speed<0 ? State::AirHitstun : State::Airborne;
					const bool Hit=B->CheckAndResolveIncomingHitbox(A,M,B->GetWorldBodyHurtbox().CenterOffset,{8,8},M.bRemote);
					TestTrue(Label+TEXT(" airborne contact"),Hit && B->State==State::AirHitstun && !B->bForcedDown);
					TestEqual(Label+TEXT(" no vertical impulse"),B->VelXZ.Y,Speed);
					B->StepFighterFrame(0,0,0,A);
					TestEqual(Label+TEXT(" gravity resumes"),B->VelXZ.Y,Speed-B->Spec.GravityPerFrame);
					const double Start=A->PosXZ.X;
					for(int t=0;t<5;++t) A->StepFighterFrame(0,0,0,B);
					const double Distance=Id(Fighter)==Id::Mule && Pair.Key=="5L"?2.5:6.5;
					TestTrue(Label+TEXT(" recoil away from opponent"),FMath::IsNearlyEqual((Start-A->PosXZ.X)*Sign,Distance,.001) && A->RecoilTicks==0);
					++LightCases;
				}
			}
			// 13. The feet clear a sweep on the fifth tick of a neutral jump,
			// while a body-height attack still connects at the same position.
			for(int Sign:{1,-1})
			{
				Reset(-55.*Sign,55.*Sign,Sign);
				const auto Stand=A->GetWorldBodyHurtbox();
				const auto Label=A->Spec.FolderKey+TEXT(" jump");
				A->StepFighterFrame(0,1,0,B);
				A->StepFighterFrame(0,0,0,B);
				TestTrue(Label+TEXT(" two grounded ticks"),A->State==State::JumpStartup && A->PosXZ.Y==0);
				A->StepFighterFrame(0,0,0,B);
				TestTrue(Label+TEXT(" takeoff on frame three"),A->State==State::Airborne && A->VelXZ.Y==A->Spec.JumpVelocityZ);
				A->StepFighterFrame(0,0,0,B);
				A->StepFighterFrame(0,0,0,B);
				const auto Body=A->GetWorldBodyHurtbox();
				TestTrue(Label+TEXT(" only feet tucked"),FMath::IsNearlyEqual(Body.CenterOffset.Y-Body.HalfExtents.Y-A->PosXZ.Y,12.,.001)
					&& Body.HalfExtents.X==Stand.HalfExtents.X &&
					FMath::IsNearlyEqual(Body.CenterOffset.Y+Body.HalfExtents.Y-A->PosXZ.Y,Stand.HalfExtents.Y*2,.001));
				auto Probe=[&](FName Key)
				{
					const auto& Move=B->Spec.Moves.FindChecked(Key);
					const auto& Box=Move.Hitbox;
					return A->CheckAndResolveIncomingHitbox(B,Move,B->PosXZ+FVector2D(-Sign*Box.CenterOffset.X,Box.CenterOffset.Y),Box.HalfExtents,false);
				};
				TestFalse(Label+TEXT(" clears Reaping Sweep"),Probe("3H"));
				TestTrue(Label+TEXT(" torso still vulnerable"),Probe("5L"));
				const auto Launched=A->GetWorldBodyHurtbox();
				TestTrue(Label+TEXT(" hitstun restores legs"),Launched.HalfExtents.Equals(Stand.HalfExtents,.001));
			}
		}
		for(int I=0;I<DreamAshRosterSize;++I)
		{
			const auto Who=Id(I);
			A->SwitchCharacter(Who);
			Reset();
			const auto Title=A->Spec.FolderKey+TEXT(" balance ");
			TestTrue(Title+TEXT("health and jumps"),A->CurrentHP==15000 && A->AirJumpsRemaining==(Who==Id::Yuriho?2:Who==Id::Mule?0:1));
			auto Hit=[&](FName Name)
			{
				const auto& M=A->Spec.Moves.FindChecked(Name);
				return B->CheckAndResolveIncomingHitbox(A,M,B->GetWorldBodyHurtbox().CenterOffset,{8,8},false);
			};
			for(int j=0;j<3;++j)
			{
				int Before=B->CurrentHP;
				TestTrue(Title+TEXT("light contact"),Hit("5L"));
				const int Base=FMath::RoundToInt(A->Spec.Moves.FindChecked("5L").Damage*(1.f-(B->ComboCounter-1)*.08f));
				TestEqual(Title+TEXT("move-specific damage"),Before-B->CurrentHP,(Base*(100-7*j)+50)/100);
				TestTrue(Title+TEXT("move-specific recoil"),FMath::IsNearlyEqual(-5.*A->RecoilStep,(Who==Id::Mule?2.5:6.5)*(1.+.07*j),.001));
				if(!j) Hit("5M");
			}
			B->StunRemaining=1; B->StepFighterFrame(0,0,0,A);
			TestTrue(Title+TEXT("combo reset"),B->HitsByMove.IsEmpty() && Hit("5L") && B->HitsByMove.FindRef("5L")==1);
			Reset();
			Hit("6H"); const double V=B->VelXZ.X;
			Hit("6H"); TestTrue(Title+TEXT("launcher separation"),B->VelXZ.X>V);
			Reset();
			Tick(BTN_Heavy,1,-1);
			TestEqual(Title+TEXT("sweep starts lockout"),A->SweepCooldown,42);
			for(int i=0;i<14 && !B->ComboCounter;++i) Tick();
			TestTrue(Title+TEXT("sweep immediate recovery"),A->State==State::Idle && A->SweepCooldown>0 && B->bForcedDown);
			A->StepFighterFrame(0,0,0,B);
			A->StepFighterFrame(1,-1,BTN_Heavy,B);
			TestTrue(Title+TEXT("sweep cannot repeat"),A->CurrentMoveId!="3H");
			A->StepFighterFrame(0,0,BTN_AltSuper,B);
			TestTrue(Title+TEXT("sweep confirms to L2"),A->CurrentMoveId=="AltSuper");
		}
		A->SwitchCharacter(Id::David); Reset();
		for(int i=0;i<6;++i)
		{
			A->SuperMeter=10000;
			Tick(BTN_Special2); Run(41);
		}
		TestEqual(TEXT("Heal charges Holy up to eight"),A->HolyMeter,8);
		Reset();
		Tick(BTN_Special1,0,-1); Run(16);
		TestTrue(TEXT("Orbit consumes two bars"),!GM->Shots().IsEmpty() && A->HolyMeter==2);
		A->CheckAndResolveIncomingHitbox(B,B->Spec.Moves.FindChecked("5L"),A->GetWorldBodyHurtbox().CenterOffset,{9,9},false);
		TestTrue(TEXT("Damage clears priest spells"),!A->Orbit && !GM->Shots().ContainsByPredicate([](auto& P){return IsValid(P);}));
		A->SwitchCharacter(Id::Carmilla); Reset();
		Tick(BTN_Special2,1); Run(5);
		TestTrue(TEXT("Bat timer distinct"),A->FamiliarTicks[1]>350 && !A->FamiliarTicks[0] && !A->FamiliarTicks[2]);
		for(auto Name:{"6S2","2S2"})
		{
			Reset();
			auto M=A->Spec.Moves.FindChecked(Name);
			TestTrue(TEXT("Bat and rat stun"),B->CheckAndResolveIncomingHitbox(A,M,B->GetWorldBodyHurtbox().CenterOffset,{8,8},true) && B->StunRemaining==60);
			if(M.Pattern=="Rat")
			{
				B->State=State::Knockdown;
				TestTrue(TEXT("Rat is low and misses prone"),M.Height==EAttackHeight::Low &&
					!B->CheckAndResolveIncomingHitbox(A,M,B->GetWorldBodyHurtbox().CenterOffset,{8,8},true));
			}
		}
		A->SwitchCharacter(Id::Yuriho); Reset();
		B->PosXZ.Y=102; B->State=State::Airborne; B->VelXZ.Y=-170;
		B->CheckAndResolveIncomingHitbox(A,A->Spec.Moves.FindChecked("6S1"),B->GetWorldBodyHurtbox().CenterOffset,{8,8},true);
		B->StepFighterFrame(0,0,0,A);
		TestTrue(TEXT("Fuma does not suspend gravity"),B->StunRemaining==59 && B->PosXZ.Y<102.);
		B->StunRemaining=1; B->StepFighterFrame(0,0,0,A);
		TestTrue(TEXT("Dummy techs on first available tick"),B->State==State::Airborne && !B->ComboCounter);
		Reset();
		Tick(BTN_Medium);Tick(BTN_Special2,1);Tick();
		TestTrue(TEXT("Shadow placement cancels startup"),A->ShadowLive);
		A->State=State::StandBlockstun; A->StunRemaining=10;
		Tick(BTN_Special2);
		TestTrue(TEXT("Shadow return cancels guard"),!A->ShadowLive && A->CurrentMoveId=="5S2");
		for(auto Who:{Id::Carmilla,Id::Yuriho})
		for(int Sign:{1,-1})
		{
			A->SwitchCharacter(Who);
			Reset(-50.*Sign,50.*Sign,Sign);
			A->State=B->State=State::Airborne;
			A->PosXZ.Y=B->PosXZ.Y=145.;
			A->VelXZ.Y=B->VelXZ.Y=130.;
			int Presses=1;
			Tick(BTN_Heavy);
			int Peak=0;
			for(int i=0;i<100;++i)
			{
				const bool Next=Presses<(Who==Id::Carmilla?2:3) && A->bMoveHasConnected && GM->HitstopFramesRemaining==0;
				Tick(Next?BTN_Heavy:0);
				if(Next)++Presses;
				Peak=FMath::Max(Peak,B->ComboCounter);
				if(Peak==3 && B->State==State::Knockdown)break;
			}
			TestTrue(FString::Printf(TEXT("%s air string facing %d hits %d ends down (state %d)"),*A->Spec.FolderKey,Sign,Peak,int(B->State)),
				Peak==3 && B->State==State::Knockdown && B->bForcedDown);
		}
		A->SwitchCharacter(Id::Carmilla);
		for(bool Block:{false,true})
		{
			Reset();
			A->State=State::Attack;
			A->CurrentMoveId="jHH";
			A->ActiveMove=A->Spec.Moves.FindChecked("jHH");
			A->StateFrame=A->ActiveMove.StartupFrames;
			A->PosXZ.Y=58.;
			B->StepFighterFrame(Block?1:0,0,0,A);
			A->StepOffenseFrame(B);
			if(Block)
				TestTrue(TEXT("Guarded heel rebounds without damage"),A->bHeelRebound && A->VelXZ.X<0 && A->VelXZ.Y>0 &&
					A->HeelTick<0 && B->CurrentHP==15000);
			else
			{
				TestTrue(TEXT("Grounded heel is a strike"),A->HeelTick>=0 && !B->bCaught && B->bForcedDown);
				const int Hp=B->CurrentHP;
				for(int i=0;i<18 && B->CurrentHP==Hp;++i)
				{
					B->StepFighterFrame(0,0,0,A);
					A->AdvanceHeel(B);
				}
				TestTrue(TEXT("Heel has one grounded followup"),B->CurrentHP<Hp && B->ComboCounter==2 && B->State==State::Knockdown);
			}
		}
		AddInfo(FString::Printf(TEXT("Verified %d airborne light and recoil cases across the roster"),LightCases));
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshPauseSettingsTest, "DreamAsh.UI.PauseSettingsKeybinds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshPauseSettingsTest::RunTest(const FString& Parameters)
{
	// 1. Settings & Keybindings conflict-swap + defaults + audio routing
	FDreamAshSettings S;
	S.ResetAllDefaults();
	TestEqual(TEXT("Default Pause key is Tab"), S.KbKeys[static_cast<int32>(EDreamAshKbAction::Pause)], EKeys::Tab);
	TestEqual(TEXT("Default Lab Reset key is BackSpace"), S.KbKeys[static_cast<int32>(EDreamAshKbAction::TrainingReset)], EKeys::BackSpace);
	// Swap Light (U) with Heavy (O) -> Light becomes O, Heavy becomes U
	S.SetKbKey(static_cast<int32>(EDreamAshKbAction::Light), EKeys::O);
	TestEqual(TEXT("Light rebound to O"), S.KbKeys[static_cast<int32>(EDreamAshKbAction::Light)], EKeys::O);
	TestEqual(TEXT("Heavy swapped cleanly to U"), S.KbKeys[static_cast<int32>(EDreamAshKbAction::Heavy)], EKeys::U);
	// Swap Gamepad Light (1<<5) with Heavy (1<<6)
	S.SetGpButton(static_cast<int32>(EDreamAshGpAction::Light), 1u << 6);
	TestEqual(TEXT("Gamepad Light rebound to X/Square"), S.GpButtons[static_cast<int32>(EDreamAshGpAction::Light)], 1u << 6);
	TestEqual(TEXT("Gamepad Heavy swapped to B/Circle"), S.GpButtons[static_cast<int32>(EDreamAshGpAction::Heavy)], 1u << 5);
	S.ResetKeybindingsToDefaults();
	TestEqual(TEXT("Keyboard reset restores U for Light"), S.KbKeys[static_cast<int32>(EDreamAshKbAction::Light)], EKeys::U);
	TestEqual(TEXT("Gamepad reset restores B/Circle for Light"), S.GpButtons[static_cast<int32>(EDreamAshGpAction::Light)], 1u << 5);

	S.MasterVolume = 80; S.SfxVolume = 50; S.VoiceVolume = 100;
	S.ApplyAudio();
	TestTrue(TEXT("Audio master gain set to 0.8"), FMath::IsNearlyEqual(AshAudio::MasterGain(), 0.8f, 0.01f));
	TestTrue(TEXT("Audio SFX gain set to 0.5"), FMath::IsNearlyEqual(AshAudio::SfxGain(), 0.5f, 0.01f));
	TestTrue(TEXT("Audio Voice gain set to 1.0"), FMath::IsNearlyEqual(AshAudio::VoiceGain(), 1.0f, 0.01f));
	AshAudio::SetVolumes(100, 100, 100);

	// 2. Training Lab Reset + Pause + Pause->Settings->Pause round-trip in a live GameMode world
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AshPauseSettingsLab"));
	if (!TestNotNull(TEXT("Game world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* GM = World->SpawnActor<ADreamAshGameMode>();
	auto* A = World->SpawnActor<ADreamAshFighter>();
	auto* B = World->SpawnActor<ADreamAshFighter>();
	GM->FighterP1 = A; GM->FighterP2 = B;
	GM->AppState = EDreamAshAppState::Battle;
	GM->bTrainingMode = true;
	A->InitFighter(0, EDreamAshCharacterId::Reiju, { -260, 0 }, 1, GM);
	B->InitFighter(1, EDreamAshCharacterId::Mule, { 260, 0 }, -1, GM);

	// Move fighters far apart, damage dummy, then call ResetTrainingPositions
	A->PosXZ = { 540, 120 }; B->PosXZ = { 910, 40 }; B->CurrentHP = 1234;
	GM->Settings.TrainingStartPos = 0; // Center
	GM->Settings.TrainingMeterMode = 2; // Max 100%
	GM->ResetTrainingPositions();
	TestTrue(TEXT("Center reset restores P1=-260, P2=+260"), FMath::IsNearlyEqual(A->PosXZ.X, -260.0, 1.0) && FMath::IsNearlyEqual(B->PosXZ.X, 260.0, 1.0));
	TestEqual(TEXT("Reset restores dummy HP"), B->CurrentHP, B->Spec.MaxHP);
	TestEqual(TEXT("Reset refills meter in Max 100% mode"), A->SuperMeter, 10000);

	GM->Settings.TrainingStartPos = 1; // Left Corner
	GM->ResetTrainingPositions();
	TestTrue(TEXT("Left Corner reset puts P2 at -980 and P1 at -780"), FMath::IsNearlyEqual(A->PosXZ.X, -780.0, 1.0) && FMath::IsNearlyEqual(B->PosXZ.X, -980.0, 1.0));

	// Pause menu has 9 items in Training Lab and 5 items in Local Versus
	TestEqual(TEXT("Training Lab pause menu has 9 options"), GM->GetPauseItemCount(), 9);
	GM->bTrainingMode = false;
	TestEqual(TEXT("Local Versus pause menu has 5 options"), GM->GetPauseItemCount(), 5);
	GM->bTrainingMode = true;

	// Pause -> Settings -> Back returns cleanly to Paused Battle with fighters intact
	GM->OpenBattlePause();
	TestTrue(TEXT("OpenBattlePause sets bBattlePaused"), GM->bBattlePaused);
	GM->OpenSettings(EDreamAshAppState::Battle);
	TestEqual(TEXT("OpenSettings enters Settings state"), GM->AppState, EDreamAshAppState::Settings);
	GM->CloseSettings();
	TestEqual(TEXT("CloseSettings returns to Battle"), GM->AppState, EDreamAshAppState::Battle);
	TestTrue(TEXT("Battle remains paused after closing Settings"), GM->bBattlePaused);
	TestNotNull(TEXT("FighterP1 preserved across Settings visit"), GM->FighterP1.Get());
	GM->CloseBattlePause();
	TestFalse(TEXT("CloseBattlePause resumes Battle"), GM->bBattlePaused);

	// Dummy behavior cycle covers all 6 Training Lab modes including CPU Fighter
	for (int32 Idx = 0; Idx < 6; ++Idx)
	{
		GM->SetTrainingDummyBehaviorIndex(Idx);
		TestEqual(TEXT("Dummy behavior index round-trips"), GM->GetTrainingDummyBehaviorIndex(), Idx);
	}
	TestTrue(TEXT("Index 5 enables CPU fighter in Training Lab"), GM->bTrainingDummyCPU);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshVoiceDialogueTest, "DreamAsh.Voice.DialogueAndMatchFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshVoiceDialogueTest::RunTest(const FString& Parameters)
{
	// 1. Verify all 10 Count Varkul announcer .pcm clips exist with valid durations
	static const TCHAR* AnnKeys[] = {
		TEXT("vo_time"), TEXT("vo_time_come"), TEXT("vo_round1"), TEXT("vo_round2"),
		TEXT("vo_round3"), TEXT("vo_final_round"), TEXT("vo_action"), TEXT("vo_ko"),
		TEXT("vo_timeover"), TEXT("vo_victory")
	};
	for (const TCHAR* K : AnnKeys)
	{
		const float Dur = AshAudio::GetDurationSeconds(K);
		TestTrue(FString::Printf(TEXT("Announcer PCM exists and valid: %s (%.2fs)"), K, Dur), Dur > 0.3f && Dur < 6.0f);
	}

	// 1b. Verify all 44 layered combat SFX .pcm clips exist with crisp arcade durations
	static const TCHAR* CombatSfxKeys[] = {
		TEXT("sfx_swing_l_0"), TEXT("sfx_swing_l_1"), TEXT("sfx_swing_l_2"),
		TEXT("sfx_swing_m_0"), TEXT("sfx_swing_m_1"), TEXT("sfx_swing_m_2"),
		TEXT("sfx_swing_h_0"), TEXT("sfx_swing_h_1"), TEXT("sfx_swing_h_2"),
		TEXT("sfx_swing_claw_0"), TEXT("sfx_swing_claw_1"), TEXT("sfx_swing_claw_2"),
		TEXT("sfx_swing_mech_0"), TEXT("sfx_swing_mech_1"), TEXT("sfx_swing_mech_2"),
		TEXT("sfx_cast_magic_0"), TEXT("sfx_cast_magic_1"),
		TEXT("sfx_hit_l_0"), TEXT("sfx_hit_l_1"), TEXT("sfx_hit_l_2"),
		TEXT("sfx_hit_m_0"), TEXT("sfx_hit_m_1"), TEXT("sfx_hit_m_2"),
		TEXT("sfx_hit_h_0"), TEXT("sfx_hit_h_1"), TEXT("sfx_hit_h_2"),
		TEXT("sfx_hit_slash_0"), TEXT("sfx_hit_slash_1"), TEXT("sfx_hit_slash_2"),
		TEXT("sfx_hit_metal_0"), TEXT("sfx_hit_metal_1"), TEXT("sfx_hit_metal_2"),
		TEXT("sfx_hit_counter"), TEXT("sfx_hit_super"),
		TEXT("sfx_guard_l_0"), TEXT("sfx_guard_l_1"),
		TEXT("sfx_guard_h_0"), TEXT("sfx_guard_h_1"),
		TEXT("sfx_armor_hit"), TEXT("sfx_throw_grab"), TEXT("sfx_throw_slam"),
		TEXT("sfx_knockdown"), TEXT("sfx_dash_cancel"), TEXT("sfx_super_flash")
	};
	for (const TCHAR* K : CombatSfxKeys)
	{
		const float Dur = AshAudio::GetDurationSeconds(K);
		TestTrue(FString::Printf(TEXT("Combat SFX PCM valid: %s (%.3fs)"), K, Dur), Dur >= 0.10f && Dur <= 1.0f);
	}

	// 1c. Verify all 50 fighter combat voice clips (10 Super Distortions + 15 Attack + 15 Hurt + 10 KO)
	for (int32 s = 0; s < 5; ++s)
	{
		const TCHAR* FK = AshDialogue::FighterKey(static_cast<EDreamAshCharacterId>(s));
		for (int32 v = 0; v < 2; ++v)
		{
			const FString SuperK = FString::Printf(TEXT("vo_super_%s_%d"), FK, v);
			const float SDur = AshAudio::GetDurationSeconds(*SuperK);
			TestTrue(FString::Printf(TEXT("Super Distortion VO valid: %s (%.2fs)"), *SuperK, SDur), SDur >= 1.1f && SDur <= 6.5f);

			const FString KoK = FString::Printf(TEXT("vo_ko_%s_%d"), FK, v);
			const float KDur = AshAudio::GetDurationSeconds(*KoK);
			TestTrue(FString::Printf(TEXT("KO VO valid: %s (%.2fs)"), *KoK, KDur), KDur >= 0.9f && KDur <= 6.0f);
		}
		for (int32 v = 0; v < 3; ++v)
		{
			const FString AtkK = FString::Printf(TEXT("vo_atk_%s_%d"), FK, v);
			const float ADur = AshAudio::GetDurationSeconds(*AtkK);
			TestTrue(FString::Printf(TEXT("Attack VO valid: %s (%.2fs)"), *AtkK, ADur), ADur >= 0.25f && ADur <= 2.4f);

			const FString HurtK = FString::Printf(TEXT("vo_hurt_%s_%d"), FK, v);
			const float HDur = AshAudio::GetDurationSeconds(*HurtK);
			TestTrue(FString::Printf(TEXT("Hurt grunt VO valid (short non-sentence): %s (%.2fs)"), *HurtK, HDur), HDur >= 0.14f && HDur <= 1.10f);
		}
	}

	// 2. Verify all 5x5 = 25 matchups have 4 unique paired opening conversations (200 lines),
	//    3 unique RoundWin lines (75), and 3 unique MatchWin lines (75) — all 350 .pcm files on disk!
	TSet<FString> SeenIntro, SeenRoundWin, SeenMatchWin;
	for (int32 s = 0; s < 5; ++s)
	{
		const EDreamAshCharacterId Spk = static_cast<EDreamAshCharacterId>(s);
		for (int32 o = 0; o < 5; ++o)
		{
			const EDreamAshCharacterId Opp = static_cast<EDreamAshCharacterId>(o);
			for (int32 v = 0; v < AshDialogue::NumIntroVariants; ++v)
			{
				const FString LineA = AshDialogue::IntroChatLine(Spk, Opp, v, 0);
				const FString LineB = AshDialogue::IntroChatLine(Spk, Opp, v, 1);
				TestTrue(TEXT("Paired opening lines non-empty & distinct"), !LineA.IsEmpty() && !LineB.IsEmpty() && LineA != LineB);
				TestFalse(TEXT("Unique intro line A"), SeenIntro.Contains(LineA));
				TestFalse(TEXT("Unique intro line B"), SeenIntro.Contains(LineB));
				SeenIntro.Add(LineA);
				SeenIntro.Add(LineB);
				const FString KA = AshDialogue::IntroChatVoiceKey(Spk, Opp, v, 0);
				const FString KB = AshDialogue::IntroChatVoiceKey(Spk, Opp, v, 1);
				TestTrue(FString::Printf(TEXT("PCM exists: %s"), *KA), AshAudio::GetDurationSeconds(*KA) > 0.5f);
				TestTrue(FString::Printf(TEXT("PCM exists: %s"), *KB), AshAudio::GetDurationSeconds(*KB) > 0.5f);
			}
			TSet<FString> PairRWin, PairMWin;
			for (int32 v = 0; v < AshDialogue::NumRoundWinVariants; ++v)
			{
				const FString RWinL = AshDialogue::RoundWinLine(Spk, Opp, v);
				TestFalse(TEXT("Unique round-win line"), SeenRoundWin.Contains(RWinL));
				SeenRoundWin.Add(RWinL);
				PairRWin.Add(RWinL);
				const FString KRWin = AshDialogue::RoundWinVoiceKey(Spk, Opp, v);
				TestTrue(FString::Printf(TEXT("PCM exists: %s"), *KRWin), AshAudio::GetDurationSeconds(*KRWin) > 0.5f);
			}
			for (int32 v = 0; v < AshDialogue::NumMatchWinVariants; ++v)
			{
				const FString MWinL = AshDialogue::MatchWinLine(Spk, Opp, v);
				TestFalse(TEXT("Unique match-win line"), SeenMatchWin.Contains(MWinL));
				TestFalse(TEXT("Match victory line strictly distinct from round finish"), PairRWin.Contains(MWinL));
				SeenMatchWin.Add(MWinL);
				PairMWin.Add(MWinL);
				const FString KMWin = AshDialogue::MatchWinVoiceKey(Spk, Opp, v);
				TestTrue(FString::Printf(TEXT("PCM exists: %s"), *KMWin), AshAudio::GetDurationSeconds(*KMWin) > 0.5f);
			}
		}
	}

	// 3. Verify live paired banter -> no-repeat rematch -> mirror match -> round finish -> 2-round MatchResults
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AshVoiceFlowLab"));
	if (!TestNotNull(TEXT("Game world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* GM = World->SpawnActor<ADreamAshGameMode>();
	auto* A = World->SpawnActor<ADreamAshFighter>();
	auto* B = World->SpawnActor<ADreamAshFighter>();
	GM->FighterP1 = A; GM->FighterP2 = B;
	GM->SelectedChar[0] = EDreamAshCharacterId::Carmilla;
	GM->SelectedChar[1] = EDreamAshCharacterId::Reiju;
	GM->AppState = EDreamAshAppState::Battle;
	GM->bTrainingMode = false;
	A->InitFighter(0, EDreamAshCharacterId::Carmilla, { -260, 0 }, 1, GM);
	B->InitFighter(1, EDreamAshCharacterId::Reiju, { 260, 0 }, -1, GM);

	GM->StartRoundIntro(true);
	const int32 FirstChatVar = GM->ActiveIntroChatVariant;
	TestEqual(TEXT("Match opens in IntroBanterP1"), GM->RoundIntroPhase, ERoundIntroPhase::IntroBanterP1);
	TestEqual(TEXT("P1 opening subtitle matches paired opener"), GM->DialogueSubtitleText,
		FString(AshDialogue::IntroChatLine(EDreamAshCharacterId::Carmilla, EDreamAshCharacterId::Reiju, FirstChatVar, 0)));

	// Advance into IntroBanterP2 (matching direct reply!)
	for (int32 f = 0; f < 420 && GM->RoundIntroPhase == ERoundIntroPhase::IntroBanterP1; ++f) GM->StepDeterministicFrame(nullptr);
	TestEqual(TEXT("Transitions to IntroBanterP2"), GM->RoundIntroPhase, ERoundIntroPhase::IntroBanterP2);
	TestEqual(TEXT("P2 reply matches same paired conversation variant"), GM->DialogueSubtitleText,
		FString(AshDialogue::IntroChatLine(EDreamAshCharacterId::Carmilla, EDreamAshCharacterId::Reiju, FirstChatVar, 1)));

	// Starting a rematch must pick a DIFFERENT conversation variant (no back-to-back repeats!)
	GM->StartRoundIntro(true);
	TestNotEqual(TEXT("Rematch picks a fresh conversation variant"), GM->ActiveIntroChatVariant, FirstChatVar);

	// Skip banter -> immediately launches Count Varkul "Time..."
	GM->SkipIntroBanter();
	TestEqual(TEXT("SkipIntroBanter enters Time phase"), GM->RoundIntroPhase, ERoundIntroPhase::Time);
	TestTrue(TEXT("Dialogue subtitle cleared on skip"), GM->DialogueSubtitleText.IsEmpty());

	// Advance until Action finishes and fight unlocks
	for (int32 f = 0; f < 500 && GM->RoundTransitionFrames > 0; ++f) GM->StepDeterministicFrame(nullptr);
	TestEqual(TEXT("Fight unlocked"), GM->RoundTransitionFrames, 0);

	// Super Distortion flash alternates SuperVoiceToggle and pauses normal attack barks cleanly
	A->SuperVoiceToggle = 0;
	A->AttackVoiceCooldown = 0;
	GM->TriggerSuperFlash(A, TEXT("Crimson Eclipse"));
	TestEqual(TEXT("SuperFlash increments SuperVoiceToggle"), A->SuperVoiceToggle, 1);
	TestTrue(TEXT("SuperFlash sets AttackVoiceCooldown so barks never overlap Super VO"), A->AttackVoiceCooldown >= 120);
	GM->SuperFlashFramesRemaining = 0;

	// Round 1 KO by P1 (Carmilla) -> must queue mid-match Round Finish line (NOT 2-round Match Victory!)
	B->CurrentHP = 0;
	GM->StepDeterministicFrame(nullptr);
	TestTrue(TEXT("Round 1 KO schedules delayed round-win voice"), GM->PendingRoundWinDelayFrames > 0 && GM->PendingRoundWinSide == 0);
	const int32 RWinVar = GM->PendingRoundWinVariant;
	for (int32 f = 0; f < 100 && GM->DialogueSubtitleText.IsEmpty(); ++f) GM->StepDeterministicFrame(nullptr);
	TestEqual(TEXT("Round 1 finish displays Carmilla RoundWinLine"), GM->DialogueSubtitleText,
		FString(AshDialogue::RoundWinLine(EDreamAshCharacterId::Carmilla, EDreamAshCharacterId::Reiju, RWinVar)));

	// Enter Match Results for 2-round win -> must display Carmilla MatchWinLine (different from RoundWinLine!)
	GM->EnterMatchResults(0);
	TestEqual(TEXT("MatchResults displays Carmilla MatchWinLine"), GM->MatchWinQuoteText,
		FString(AshDialogue::MatchWinLine(EDreamAshCharacterId::Carmilla, EDreamAshCharacterId::Reiju, GM->ActiveMatchWinVariant)));
	TestTrue(TEXT("MatchResults quote differs from Round 1 quote"),
		GM->MatchWinQuoteText != FString(AshDialogue::RoundWinLine(EDreamAshCharacterId::Carmilla, EDreamAshCharacterId::Reiju, RWinVar)));
	TestTrue(TEXT("Match victory voice delayed cleanly after Count Varkul Victory call"), GM->PendingMatchWinVoiceDelay > 0.5f);

	// Mirror match check (Ludora vs Ludora): respawn fighters after EnterMatchResults cleaned up prior actors
	auto* A2 = World->SpawnActor<ADreamAshFighter>();
	auto* B2 = World->SpawnActor<ADreamAshFighter>();
	GM->FighterP1 = A2; GM->FighterP2 = B2;
	GM->SelectedChar[0] = GM->SelectedChar[1] = EDreamAshCharacterId::Ludora;
	A2->InitFighter(0, EDreamAshCharacterId::Ludora, { -260, 0 }, 1, GM);
	B2->InitFighter(1, EDreamAshCharacterId::Ludora, { 260, 0 }, -1, GM);
	GM->AppState = EDreamAshAppState::Battle;
	GM->StartRoundIntro(true);
	TestEqual(TEXT("Mirror match uses MIRROR CLASH tag"), GM->DialogueTagText, FString(TEXT("MIRROR CLASH")));
	const int32 MirrorVar = GM->ActiveIntroChatVariant;
	TestEqual(TEXT("Mirror P1 line matches Ludora mirror opener"), GM->DialogueSubtitleText,
		FString(AshDialogue::IntroChatLine(EDreamAshCharacterId::Ludora, EDreamAshCharacterId::Ludora, MirrorVar, 0)));
	for (int32 f = 0; f < 420 && GM->RoundIntroPhase == ERoundIntroPhase::IntroBanterP1; ++f) GM->StepDeterministicFrame(nullptr);
	TestEqual(TEXT("Mirror P2 replies with matching confused mirror response"), GM->DialogueSubtitleText,
		FString(AshDialogue::IntroChatLine(EDreamAshCharacterId::Ludora, EDreamAshCharacterId::Ludora, MirrorVar, 1)));

	// 4. Verify all 7 stereo BGM tracks (MainMenuTheme, MainMenuAltTheme, 5 stage themes), 40% volume,
	//    MainMenuTheme -> MainMenuAltTheme -> silence -> re-entry restart, and per-stage song mapping!
	static const TCHAR* BgmKeys[] = {
		TEXT("bgm_main_menu"), TEXT("bgm_main_menu_alt"),
		TEXT("bgm_stage_0"), TEXT("bgm_stage_1"), TEXT("bgm_stage_2"), TEXT("bgm_stage_3"), TEXT("bgm_stage_4")
	};
	for (const TCHAR* BK : BgmKeys)
	{
		const double BD = AshAudio::GetMusicDurationSeconds(BK);
		TestTrue(FString::Printf(TEXT("BGM stereo PCM valid: %s (%.2fs)"), BK, BD), BD > 60.0 && BD < 300.0);
	}
	AshAudio::SetVolumes(100, 100, 100);
	GM->bInFrontEndMenus = false;
	GM->MainMenuMusicPhase = 0;
	GM->EnterMainMenu();
	TestEqual(TEXT("Main Menu starts with bgm_main_menu"), AshAudio::CurrentMusicKey(), FString(TEXT("bgm_main_menu")));
	TestEqual(TEXT("MainMenuMusicPhase is 1"), GM->MainMenuMusicPhase, 1);
	TestFalse(TEXT("Main menu music does not loop"), AshAudio::IsMusicLooping());
	TestTrue(TEXT("Music plays at exact 40% volume"), FMath::IsNearlyEqual(AshAudio::CurrentMusicGain(), 0.40f, 0.005f));

	// Navigating MainMenu -> Settings -> CloseSettings preserves active music without restarting
	GM->OpenSettings(EDreamAshAppState::MainMenu);
	GM->CloseSettings();
	TestEqual(TEXT("Returning from Settings keeps bgm_main_menu playing"), AshAudio::CurrentMusicKey(), FString(TEXT("bgm_main_menu")));

	// Advance past bgm_main_menu duration -> automatically starts bgm_main_menu_alt
	GM->UpdateMusic(float(AshAudio::GetMusicDurationSeconds(TEXT("bgm_main_menu")) + 0.5));
	TestEqual(TEXT("Main Menu advances to bgm_main_menu_alt"), AshAudio::CurrentMusicKey(), FString(TEXT("bgm_main_menu_alt")));
	TestEqual(TEXT("MainMenuMusicPhase is 2"), GM->MainMenuMusicPhase, 2);
	TestTrue(TEXT("Alt main menu music plays at 40% volume"), FMath::IsNearlyEqual(AshAudio::CurrentMusicGain(), 0.40f, 0.005f));

	// Advance past bgm_main_menu_alt duration -> stops playing music and stays silent
	GM->UpdateMusic(float(AshAudio::GetMusicDurationSeconds(TEXT("bgm_main_menu_alt")) + 0.5));
	TestEqual(TEXT("MainMenuMusicPhase is 3 (silent)"), GM->MainMenuMusicPhase, 3);
	TestFalse(TEXT("No more music plays on Main Menu after both tracks finish"), AshAudio::IsMusicActive());
	GM->UpdateMusic(10.0f);
	TestFalse(TEXT("Remains silent on Main Menu"), AshAudio::IsMusicActive());

	// Entering each character's stage plays its matching looping stage song at 40% volume
	for (int32 StageId = 0; StageId < 5; ++StageId)
	{
		GM->bTrainingMode = false;
		GM->LobbyBehavior = EDreamAshLobbyBehavior::CpuBattle;
		GM->SelectedChar[0] = static_cast<EDreamAshCharacterId>(StageId);
		GM->SelectedChar[1] = EDreamAshCharacterId::Reiju;
		GM->EnterBattle();
		const FString ExpectedStageBgm = FString::Printf(TEXT("bgm_stage_%d"), StageId);
		TestEqual(FString::Printf(TEXT("Stage %d plays %s"), StageId, *ExpectedStageBgm), AshAudio::CurrentMusicKey(), ExpectedStageBgm);
		TestTrue(TEXT("Stage music loops"), AshAudio::IsMusicLooping());
		TestTrue(TEXT("Stage music plays at 40% volume"), FMath::IsNearlyEqual(AshAudio::CurrentMusicGain(), 0.40f, 0.005f));
	}

	// Returning to Main Menu after a battle restarts MainMenuTheme fresh!
	GM->EnterMainMenu();
	TestEqual(TEXT("Re-entering Main Menu restarts bgm_main_menu"), AshAudio::CurrentMusicKey(), FString(TEXT("bgm_main_menu")));
	TestEqual(TEXT("MainMenuMusicPhase reset to 1"), GM->MainMenuMusicPhase, 1);
	AshAudio::StopMusic();

	// 5. Verify Mule voice +30% volume boost applies strictly to Mule's voice clips
	TestTrue(TEXT("Mule super gets +30%"), FMath::IsNearlyEqual(AshAudio::VoiceRoleGain(TEXT("vo_super_mule_0")), 1.30f, 0.001f));
	TestTrue(TEXT("Mule atk gets +30%"), FMath::IsNearlyEqual(AshAudio::VoiceRoleGain(TEXT("vo_atk_mule_1")), 1.30f, 0.001f));
	TestTrue(TEXT("Mule hurt gets +30%"), FMath::IsNearlyEqual(AshAudio::VoiceRoleGain(TEXT("vo_hurt_mule_2")), 1.30f, 0.001f));
	TestTrue(TEXT("Mule ko gets +30%"), FMath::IsNearlyEqual(AshAudio::VoiceRoleGain(TEXT("vo_ko_mule_0")), 1.30f, 0.001f));
	TestTrue(TEXT("Mule round-win gets +30%"), FMath::IsNearlyEqual(AshAudio::VoiceRoleGain(TEXT("vo_rwin_mule_vs_carmilla_v0")), 1.30f, 0.001f));
	TestTrue(TEXT("Mule match-win gets +30%"), FMath::IsNearlyEqual(AshAudio::VoiceRoleGain(TEXT("vo_mwin_mule_vs_reiju_v2")), 1.30f, 0.001f));
	TestTrue(TEXT("Mule P1 chat opener gets +30%"), FMath::IsNearlyEqual(AshAudio::VoiceRoleGain(TEXT("vo_chat_mule_vs_ludora_v1_a")), 1.30f, 0.001f));
	TestTrue(TEXT("Mule P2 chat reply gets +30%"), FMath::IsNearlyEqual(AshAudio::VoiceRoleGain(TEXT("vo_chat_carmilla_vs_mule_v3_b")), 1.30f, 0.001f));
	TestTrue(TEXT("Carmilla replying to Mule stays 1.0x"), FMath::IsNearlyEqual(AshAudio::VoiceRoleGain(TEXT("vo_chat_mule_vs_carmilla_v0_b")), 1.00f, 0.001f));
	TestTrue(TEXT("Reiju beating Mule stays 1.0x"), FMath::IsNearlyEqual(AshAudio::VoiceRoleGain(TEXT("vo_rwin_reiju_vs_mule_v1")), 1.00f, 0.001f));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshStage3DAndShadowsTest, "DreamAsh.Stage3D.LightingAndShadows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshStage3DAndShadowsTest::RunTest(const FString& Parameters)
{
	// 1. Directional ray projection math: verify all 7 stages (0..6) project shadows away from their light source onto Z=0
	for (int32 StageId = 0; StageId < 7; ++StageId)
	{
		const FAshStageLightProfile P = ADreamAshStage3DActor::GetLightProfile(StageId);
		TestTrue(FString::Printf(TEXT("Stage %d light source is above floor (Z > 0.25)"), StageId), P.LightDirToSource.Z > 0.25);
		const FVector HeadPt(0.f, 0.f, 200.f);
		const FVector2D FloorHit = ADreamAshStage3DActor::ProjectPointToFloor(HeadPt, P);
		// Since all stage key lights come from behind the fighting lane (LightDirToSource.Y < 0), shadows project forward (+Y)
		TestTrue(FString::Printf(TEXT("Stage %d projects head shadow forward across 3D floor (+Y)"), StageId), FloorHit.Y > 40.f);
		if (P.LightDirToSource.X > 0.15)
		{
			TestTrue(FString::Printf(TEXT("Stage %d right-side light casts shadow left (-X)"), StageId), FloorHit.X < -20.f);
		}
		else if (P.LightDirToSource.X < -0.15)
		{
			TestTrue(FString::Printf(TEXT("Stage %d left-side light casts shadow right (+X)"), StageId), FloorHit.X > 20.f);
		}
	}

	// 2. Live 3D Stage build + Tripo 3D hero props + per-character live silhouette shadow meshes
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AshStage3DShadowLab"));
	if (!TestNotNull(TEXT("Game world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	auto* GM = World->SpawnActor<ADreamAshGameMode>();
	GM->SelectedChar[0] = EDreamAshCharacterId::Carmilla;
	GM->SelectedChar[1] = EDreamAshCharacterId::Mule;
	GM->bTrainingMode = false;
	GM->LobbyBehavior = EDreamAshLobbyBehavior::CpuBattle;
	GM->EnterBattle();
	AshAudio::StopMusic();
	AshAudio::StopVoices();

	if (!TestNotNull(TEXT("Stage3D actor spawned by EnterBattle"), GM->Stage3D.Get()))
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		return false;
	}
	TestNull(TEXT("Legacy 2D flat Panorama disabled in favor of 3D stage"), GM->Panorama.Get());
	TestEqual(TEXT("Legacy generic oval ContactShadows disabled"), GM->ContactShadows.Num(), 0);

	// Verify all 7 stages (0..6) build faithful unstretched backdrops + 3D perspective floors, plus Stage 5 rain & Stage 6 roses!
	for (int32 StageId = 0; StageId < 7; ++StageId)
	{
		GM->Stage3D->BuildStage(StageId);
		TestEqual(FString::Printf(TEXT("Stage %d BuiltStageId"), StageId), GM->Stage3D->BuiltStageId, StageId);
		TestTrue(FString::Printf(TEXT("Stage %d built backdrop + 3D floor layers (got %d)"), StageId, GM->Stage3D->LoadedTripoPropCount),
			GM->Stage3D->LoadedTripoPropCount >= 2);
		UProceduralMeshComponent* FgFX = GM->Stage3D->GetWeatherMeshComponent();
		const int32 NumSec0 = (FgFX && FgFX->GetProcMeshSection(0)) ? FgFX->GetProcMeshSection(0)->ProcVertexBuffer.Num() : 0;
		const int32 NumSec1 = (FgFX && FgFX->GetProcMeshSection(1)) ? FgFX->GetProcMeshSection(1)->ProcVertexBuffer.Num() : 0;
		TestTrue(FString::Printf(TEXT("Stage %d spawns live 3D atmospheric FX (Sec0=%d, Sec1=%d)"), StageId, NumSec0, NumSec1),
			(NumSec0 + NumSec1) >= 24);
		if (StageId == 0)
		{
			TestTrue(TEXT("Carmilla Stage 0 spawns additive radial-glow floating candle embers (Section 1)"), NumSec1 >= 40);
		}
		if (StageId == 5)
		{
			TestTrue(TEXT("Yuriho Stage 5 builds live 3D falling rain streaks (Section 0)"), NumSec0 >= 100);
		}
		if (StageId == 6)
		{
			TestTrue(TEXT("Viardic Stage 6 foreground roses maintain strict 1:1 uniform aspect scale"),
				GM->Stage3D->AreForegroundRosesUniformlyScaled());
			UProceduralMeshComponent* BgFX = GM->Stage3D->GetWeatherBgMeshComponent();
			const int32 BgSec0 = (BgFX && BgFX->GetProcMeshSection(0)) ? BgFX->GetProcMeshSection(0)->ProcVertexBuffer.Num() : 0;
			const int32 BgSec1 = (BgFX && BgFX->GetProcMeshSection(1)) ? BgFX->GetProcMeshSection(1)->ProcVertexBuffer.Num() : 0;
			TestTrue(FString::Printf(TEXT("Viardic Stage 6 builds live 3-tier fountain water, glints & ripples (BgSec0=%d, BgSec1=%d)"), BgSec0, BgSec1),
				BgSec0 >= 400 && BgSec1 >= 60);
		}
	}

	// Verify character-specific shadow textures & directional vertex skew on Stage 1 (Dojo: sun from right -> shadow skews left -X)
	// vs Stage 4 (Church: sunrise from left -> shadow skews right +X)
	ADreamAshFighter* P1 = GM->FighterP1.Get();
	ADreamAshFighter* P2 = GM->FighterP2.Get();
	P1->PosXZ = { -200.0, 0.0 };
	P2->PosXZ = { +200.0, 0.0 };
	P1->RefreshVisualSprite();
	P2->RefreshVisualSprite();

	GM->Stage3D->BuildStage(1); // Dojo (sun at +X)
	GM->Stage3D->UpdateFrame(FVector(0.f, 740.f, 178.f), P1, P2);

	UTexture2D* TexP1 = GM->Stage3D->GetLastFighterShadowTexture(0);
	UTexture2D* TexP2 = GM->Stage3D->GetLastFighterShadowTexture(1);
	TestNotNull(TEXT("P1 shadow bound to Carmilla texture"), TexP1);
	TestNotNull(TEXT("P2 shadow bound to Mule texture"), TexP2);
	TestNotEqual(TEXT("P1 and P2 shadows use each character's own distinct silhouette texture"), TexP1, TexP2);

	UProceduralMeshComponent* ShadowCompP1 = GM->Stage3D->GetFighterShadowComponent(0);
	const FProcMeshSection* SecDojo = ShadowCompP1 ? ShadowCompP1->GetProcMeshSection(0) : nullptr;
	if (TestNotNull(TEXT("P1 directional shadow mesh section built"), SecDojo) && SecDojo->ProcVertexBuffer.Num() >= 4)
	{
		const FVector BootCenter = 0.5f * (SecDojo->ProcVertexBuffer[0].Position + SecDojo->ProcVertexBuffer[1].Position);
		const int32 TopIdx = SecDojo->ProcVertexBuffer.Num() - 2;
		const FVector HeadCenterDojo = 0.5f * (SecDojo->ProcVertexBuffer[TopIdx].Position + SecDojo->ProcVertexBuffer[TopIdx + 1].Position);
		TestTrue(TEXT("Dojo (right sun) skews character shadow head to the left (-X)"), HeadCenterDojo.X < BootCenter.X - 40.f);
		TestTrue(TEXT("Dojo (rear sun) projects character shadow forward (+Y)"), HeadCenterDojo.Y > BootCenter.Y + 60.f);

		// Switch to Stage 4 (Church: left sunrise) -> shadow head must flip to the right (+X)!
		GM->Stage3D->BuildStage(4);
		GM->Stage3D->UpdateFrame(FVector(0.f, 740.f, 178.f), P1, P2);
		const FProcMeshSection* SecChurch = ShadowCompP1->GetProcMeshSection(0);
		const FVector HeadCenterChurch = 0.5f * (SecChurch->ProcVertexBuffer[TopIdx].Position + SecChurch->ProcVertexBuffer[TopIdx + 1].Position);
		TestTrue(TEXT("Church (left sunrise) skews character shadow head to the right (+X)"), HeadCenterChurch.X > BootCenter.X + 40.f);

		// Airborne jump shifts even the shadow's boot vertices along the light ray!
		P1->PosXZ.Y = 200.0;
		GM->Stage3D->UpdateFrame(FVector(0.f, 740.f, 178.f), P1, P2);
		const FVector AirborneBootCenter = 0.5f * (SecChurch->ProcVertexBuffer[0].Position + SecChurch->ProcVertexBuffer[1].Position);
		TestTrue(TEXT("Airborne fighter shadow shifts along light ray on floor"),
			AirborneBootCenter.X > BootCenter.X + 30.f && AirborneBootCenter.Y > BootCenter.Y + 40.f);
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAshMenuDioramaTest, "DreamAsh.UI.MenuDioramaDirector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAshMenuDioramaTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AshMenuDioramaLab"));
	if (!TestNotNull(TEXT("Game world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());

	auto* GM = World->SpawnActor<ADreamAshGameMode>();
	auto* Diorama = World->SpawnActor<ADreamAshMenuDioramaActor>();
	if (!TestNotNull(TEXT("Diorama spawned"), Diorama))
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		return false;
	}

	Diorama->InitializeDiorama(GM, 0);
	AshAudio::StopMusic();
	AshAudio::StopVoices();

	// Verify Scene 0 is Carmilla first, Scene 1 is Viardic second, camera pans smoothly, and crossfade advances scenes cleanly
	TestEqual(TEXT("Main Menu starts on Scene 0 (Carmilla)"), Diorama->GetActiveSceneIndex(), 0);
	TestTrue(TEXT("Scene 0 title names Carmilla"), FString(ADreamAshMenuDioramaActor::GetSceneTitle(0)).Contains(TEXT("CARMILLA")));
	TestTrue(TEXT("Scene 1 title names Viardic"), FString(ADreamAshMenuDioramaActor::GetSceneTitle(1)).Contains(TEXT("VIARDIC")));

	FVector Cam0, Cam1;
	FRotator Rot0, Rot1;
	Diorama->GetCameraView(Cam0, Rot0);
	for (int32 i = 0; i < 60; ++i)
	{
		Diorama->TickDiorama(1.f / 60.f);
	}
	Diorama->GetCameraView(Cam1, Rot1);
	TestTrue(TEXT("3D menu camera pans horizontally across Carmilla's parlor"), !FMath::IsNearlyEqual(Cam0.X, Cam1.X, 0.5f));

	// Trigger crossfade to next scene -> must transition cleanly into Scene 1 (Viardic)!
	Diorama->RequestNextScene();
	for (int32 i = 0; i < 40; ++i)
	{
		Diorama->TickDiorama(1.f / 30.f);
	}
	TestEqual(TEXT("Crossfade advances from Carmilla (0) to Viardic (1)"), Diorama->GetActiveSceneIndex(), 1);
	TestTrue(TEXT("Crossfade veil returns to transparent after transition"), Diorama->GetTransitionFadeAlpha() < 0.05f);

	// Step through remaining cast hangout scenes (2..4) and verify clean builds
	for (int32 s = 2; s < ADreamAshMenuDioramaActor::NumScenes; ++s)
	{
		Diorama->SetSceneImmediate(s, 1.5f);
		TestEqual(FString::Printf(TEXT("Scene %d active"), s), Diorama->GetActiveSceneIndex(), s);
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif

