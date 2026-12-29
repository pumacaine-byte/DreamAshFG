#include "DreamAshFighter.h"
#include "EclipseMantle.h"
#include "AshAudio.h"
#include "AshDialogue.h"
#include "AshFighterArt.h"
#include "AshArena.h"
#include "AshAlt.h"
#include "YurihoCels.h"
#include "ViardicCels.h"
#include "ViardicCut.h"
#include "MirrorSlice.h"
#include "ViceRig.h"
#include "ScarletCels.h"
#include "AshExposure.h"
#include "AshCelLight.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "DreamAshGameMode.h"
#include "DreamAshProjectile.h"
#include "DreamAshSpriteCache.h"
#include "PaperSpriteComponent.h"
#include "PaperSprite.h"
#include "DreamAshFX.h"
#include "DreamAshCat.h"
#include "Engine/Texture2D.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

static bool BoxesOverlap2D(const FVector2D& CenterA, const FVector2D& HalfA, const FVector2D& CenterB, const FVector2D& HalfB)
{
	return FMath::Abs(CenterA.X - CenterB.X) <= (HalfA.X + HalfB.X)
		&& FMath::Abs(CenterA.Y - CenterB.Y) <= (HalfA.Y + HalfB.Y);
}

ADreamAshFighter::ADreamAshFighter()
{
	PrimaryActorTick.bCanEverTick = false;

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	SetRootComponent(RootScene);

	SpriteComp = CreateDefaultSubobject<UPaperSpriteComponent>(TEXT("SpriteComp"));
	SpriteComp->SetupAttachment(RootScene);
	SpriteComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpriteComp->SetCastShadow(false);
	SpriteComp->TranslucencySortPriority = 10;
	NearGauntlet=CreateDefaultSubobject<UPaperSpriteComponent>(TEXT("NearGauntlet"));
	NearGauntlet->SetupAttachment(SpriteComp);
	NearGauntlet->SetRelativeLocation(FVector(0,4,0));
	NearGauntlet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NearGauntlet->SetCastShadow(false);
	NearGauntlet->TranslucencySortPriority=16;
	NearGauntlet->SetVisibility(false);
	Mantle=CreateDefaultSubobject<UEclipseMantle>(TEXT("EclipseMantle"));
	Mantle->SetupAttachment(RootScene);
}

void ADreamAshFighter::InitFighter(int32 InPlayerIndex, EDreamAshCharacterId CharId, FVector2D SpawnPosXZ, int32 InitialFacing, ADreamAshGameMode* InGameMode)
{
	PlayerIndex = InPlayerIndex;
	GameModeRef = InGameMode;
	Spec = FDreamAshRoster::BuildCharacterSpec(CharId);
	SpriteComp->SetRelativeRotation(FRotator::ZeroRotator);
	SpriteComp->SetRelativeScale3D(FVector::OneVector);
	SpriteComp->TranslucencySortPriority = (PlayerIndex == 0) ? 12 : 10;

	ResetForNewRound(SpawnPosXZ, InitialFacing);
}

void ADreamAshFighter::SwitchCharacter(EDreamAshCharacterId NewCharId)
{
	Spec = FDreamAshRoster::BuildCharacterSpec(NewCharId);
	if(GetWorld())
		if(auto* Cache=UDreamAshSpriteCache::Get(this))Cache->PreloadCharacterFrames(Spec.FolderKey);
	const int32 SavedMeter = SuperMeter;
	ResetForNewRound(PosXZ, FacingSign);
	SuperMeter = SavedMeter;
	if (PosXZ.Y > 0) State = EFighterState::Airborne;
}

void ADreamAshFighter::ResetForNewRound(FVector2D SpawnPosXZ, int32 InitialFacing)
{
	PosXZ = SpawnPosXZ;
	VelXZ = FVector2D::ZeroVector;
	FacingSign = InitialFacing;
	State = EFighterState::Idle;
	StateFrame = 0;
	StunRemaining = 0;
	CurrentHP = Spec.MaxHP;
	HolyMeter=4;
	SweepCooldown=L2Window=AirChainBuffer=0;
	for(auto& Time:FamiliarTicks) Time=0;
	HeelTick=-1;
	bHeelRebound=false;
	EclipseFrames=0;
	ShadowLive=FumaStunned=bLongStun=false;
	StormCarryTicks=0;
	MirrorCuts=MirrorHits=MirrorBudget=0;
	ShadowCharge=ShadowX=ShadowZ=0;
	ShadowAim=ShadowPos=SpawnPosXZ;
	KnifeOrigin=SpawnPosXZ.X;
	Impacts=AshImpact::Track{};
	Specials=AshShow::Track{};
	Beads = BurstCooldown = RingHead = 0;
	Recall=Orbit=Bound=Charge=ReleaseWaltz=HeldDolls=0;
	ConductorPose=DanceOrigin=0;
	PresentationTick=0;
	Footwork=AshCadence::Walk{};
	QuietStep=YurihoWalk::Track{};
	SwordMotion=ViardicMotion::Track{};
	bReverseSwipe=bNextSwipe=false;
	Posture=AshCadence::Posture{};
	Crown=AshCadence::Regalia{};
	bDriveHeld=false;
	SpriteComp->SetVisibility(true);
	ResetCosts();
	bPendingThrowKO=bConducting=bOwnSweep=bCaught=bSkySlam=false;
	ThrowTick=-1; ReleaseTicks=ThrowBuffer=0; LockCel=SlamAge=-1; LockPitch=0.; bDiveImpact=false; RecoilStep=0; RecoilTicks=0;
	bSweepFall=bUsedPhoenix=bBounce=bShield=false;
	PlateCooldown=PassFrames=ImpactPose=0; SweepFollowTick=-100; LastWaveSerial=-1;
	Stagger.Initialize(75279+PlayerIndex);
	if(Spec.Id==EDreamAshCharacterId::Ludora) RecallShadows(false,false);
	PendingSuperButtonsSeen = PendingSuperChordFramesLeft = 0;
	bForcedDown = bWallPending = bMoveWasBlocked = false;
	++CastSerial;
	CalloutTimer = HitFlashAmount = TrailCooldown = 0;
	LastCalloutText.Empty();
	ComboCounter = 0; HitsByMove.Reset();
	ComboDamage = 0;
	bComboEscapable = false;
	CurrentMoveId = NAME_None;
	bMoveHasConnected = false;
	AirJumpsRemaining = Spec.MaxAirJumps;
	AirDashesRemaining = Spec.MaxAirDashes;
	bAirDashBackward = false;
	VisualLandFrames = 0;
	KOGroundFrames = 0;
	AttackVoiceCooldown = 0;
	HurtVoiceCooldown = 0;
	FMemory::Memzero(InputRing, sizeof(InputRing));
	PrevRawButtons = 0;
	FrozenLifetime = 0;
	RefreshVisualSprite();
}

int32 ADreamAshFighter::ToRelativeNumpad(int32 RawX, int32 RawZ) const
{
	const int32 RelForward = RawX * FacingSign; // +1 = Toward Opponent (6), -1 = Away/Block (4)
	if (RawZ < 0)
	{
		if (RelForward < 0) return 1;
		if (RelForward > 0) return 3;
		return 2;
	}
	if (RawZ > 0)
	{
		if (RelForward < 0) return 7;
		if (RelForward > 0) return 9;
		return 8;
	}
	if (RelForward < 0) return 4;
	if (RelForward > 0) return 6;
	return 5;
}

bool ADreamAshFighter::DetectDoubleTap(int32 TargetNumpadDir, int32 WindowFrames) const
{
	// Sequence reading backward from RingHead: [TargetDir just entered] <- [Neutral 5] <- [TargetDir held previously]
	const FInputFrameSample& Cur = InputRing[RingHead];
	const FInputFrameSample& Prev = InputRing[(RingHead - 1 + BufferSize) % BufferSize];
	if (Cur.NumpadDir != TargetNumpadDir || Prev.NumpadDir == TargetNumpadDir)
	{
		return false;
	}
	bool bSawNeutral = false;
	for (int32 i = 1; i <= WindowFrames; ++i)
	{
		const int32 Dir = InputRing[(RingHead - i + BufferSize) % BufferSize].NumpadDir;
		if (!bSawNeutral)
		{
			if (Dir == 5) bSawNeutral = true;
		}
		else if (Dir == TargetNumpadDir)
		{
			return true;
		}
	}
	return false;
}

bool ADreamAshFighter::IsFullyInvulnerableNow() const
{
	if (State == EFighterState::Knockdown) return !IsProne();
	if (State == EFighterState::KO)
	{
		return true;
	}
	if (State == EFighterState::Wakeup)
	{
		return true;
	}
	if (State == EFighterState::Backdash && StateFrame < Spec.BackdashInvulnFrames)
	{
		return true;
	}
	if (State == EFighterState::Attack && ActiveMove.bFullStartupInvuln)
	{
		if (StateFrame < ActiveMove.StartupFrames + ActiveMove.ActiveFrames)
		{
			return true;
		}
	}
	return false;
}

bool ADreamAshFighter::IsHeadInvulnerableNow() const
{
	// Universal 2H Anti-Air rule: Head/Air invulnerable from frame 1 through end of active frames!
	if (State == EFighterState::Attack && ActiveMove.bHeadInvulnerable)
	{
		return StateFrame < (ActiveMove.StartupFrames + ActiveMove.ActiveFrames);
	}
	return false;
}

FBox2DFrame ADreamAshFighter::GetWorldPushbox() const
{
	FBox2DFrame B;
	B.HalfExtents = Spec.PushboxHalf;
	B.CenterOffset = FVector2D(PosXZ.X, PosXZ.Y + Spec.PushboxHalf.Y);
	return B;
}

// The five down drawings lie head-back, with the legs in front of the pivot.
// Keep the floor hurtboxes below chest-height strikes and cover low projectiles.
static FBox2DFrame DownBox(const ADreamAshFighter& Fighter,bool Head)
{
	const double HalfLength=Fighter.Spec.StandingHurtboxHalf.Y;
	const double HalfHeight=Fighter.Spec.StandingHurtboxHalf.X*(Head?.44:.52);
	FBox2DFrame Box;
	Box.HalfExtents=FVector2D(HalfLength*(Head?.20:.80),HalfHeight);
	Box.CenterOffset=Fighter.PosXZ+FVector2D(HalfLength*(Head?-.78:.18)*Fighter.FacingSign,HalfHeight);
	return Box;
}

FBox2DFrame ADreamAshFighter::GetWorldBodyHurtbox() const
{
	if (IsProne()) return DownBox(*this,false);
	const bool bCrouching = (State == EFighterState::Crouch || State == EFighterState::CrouchBlockstun || State == EFighterState::CrouchHitstun)
		|| (State == EFighterState::Attack && (CurrentMoveId == "2L" || CurrentMoveId == "2M" || CurrentMoveId == "3H" || (ActiveMove.Pattern=="Parry" && CurrentMoveId=="2S1")));
	FBox2DFrame B;
	B.HalfExtents = bCrouching ? Spec.CrouchingHurtboxHalf : FVector2D(Spec.StandingHurtboxHalf.X, Spec.StandingHurtboxHalf.Y * 0.72f);
	B.CenterOffset = FVector2D(PosXZ.X, PosXZ.Y + B.HalfExtents.Y);
	// Tuck the feet while jumping, attacking or guarding in the air.
	// Keep the shoulder line and width fixed. Launched victims still use the full box.
	if (PosXZ.Y > .5 && !bCaught && (State == EFighterState::Airborne || State == EFighterState::AirDash ||
		State == EFighterState::AirBlockstun || (State == EFighterState::Attack && ActiveMove.bAirMove)))
	{
		constexpr double FootClearance = 12.0;
		B.HalfExtents.Y -= FootClearance * .5;
		B.CenterOffset.Y += FootClearance * .5;
	}
	return B;
}

FBox2DFrame ADreamAshFighter::GetWorldHeadHurtbox() const
{
	if (IsProne()) return DownBox(*this,true);
	const bool bCrouching = State == EFighterState::Crouch || State == EFighterState::CrouchBlockstun || State == EFighterState::CrouchHitstun
		|| (State == EFighterState::Attack && (CurrentMoveId == "2L" || CurrentMoveId == "2M" || CurrentMoveId == "3H" || (ActiveMove.Pattern=="Parry" && CurrentMoveId=="2S1")));
	FBox2DFrame B;
	if (bCrouching)
	{
		B.HalfExtents = FVector2D(Spec.CrouchingHurtboxHalf.X * 0.75f, 22.f);
		B.CenterOffset = FVector2D(PosXZ.X + FacingSign * 8.f, PosXZ.Y + Spec.CrouchingHurtboxHalf.Y * 1.85f);
	}
	else
	{
		B.HalfExtents = FVector2D(Spec.StandingHurtboxHalf.X * 0.72f, Spec.StandingHurtboxHalf.Y * 0.28f);
		B.CenterOffset = FVector2D(PosXZ.X, PosXZ.Y + Spec.StandingHurtboxHalf.Y * 1.72f);
	}
	return B;
}

bool ADreamAshFighter::GetActiveWorldHitbox(FBox2DFrame& OutBox,FStrikeList* Sections) const
{
	if(Sections)Sections->Reset();
	if (State != EFighterState::Attack || ActiveMove.bTrickFeint || ActiveMove.bUtility || ActiveMove.bRemote || ActiveMove.bSpawnsLightningCat)
	{
		return false;
	}
	if(ActiveMove.Pattern=="MirrorSlice" && MirrorSlice::IndexAt(StateFrame)<0)return false;
	// Reiju's j.D (jS1 / Solar Impact): active stomp hitbox at his feet while traveling to the ground.
	if (ActiveMove.Pattern == "Quake")
	{
		if (!bProjectileSpawnedThisMove && PosXZ.Y > 0.5f && StateFrame >= 1)
		{
			OutBox.HalfExtents = FVector2D(82.f, 74.f);
			OutBox.CenterOffset = FVector2D(PosXZ.X + 42.f * FacingSign, PosXZ.Y + 52.f);
			return true;
		}
		return false;
	}
	if (ActiveMove.bSpawnsProjectile)
	{
		return false;
	}
	if (StateFrame >= ActiveMove.StartupFrames && StateFrame < (ActiveMove.StartupFrames + ActiveMove.ActiveFrames))
	{
		if(Spec.Id==EDreamAshCharacterId::Viardic && CurrentMoveId!="Riposte" && ActiveMove.Height!=EAttackHeight::Throw && !ActiveMove.bBurst)
		{
			FStrikeList Temp;
			auto& Parts=Sections?*Sections:Temp;
			ViardicCels::Strike(*this,Parts);
			FBox2D Bounds(ForceInit);
			for(const auto& Part:Parts)
			{
				Bounds+=Part.CenterOffset-Part.HalfExtents;
				Bounds+=Part.CenterOffset+Part.HalfExtents;
			}
			OutBox.CenterOffset=Bounds.GetCenter();
			OutBox.HalfExtents=Bounds.GetExtent();
			return true;
		}
		OutBox.HalfExtents = ActiveMove.Hitbox.HalfExtents;
		OutBox.CenterOffset = FVector2D(
			PosXZ.X + ActiveMove.Hitbox.CenterOffset.X * FacingSign,
			PosXZ.Y + ActiveMove.Hitbox.CenterOffset.Y);
		return true;
	}
	return false;
}

static bool IsBloodDrive(FName Pattern)
{
	return Pattern=="Seal" || Pattern=="Blood" || Pattern=="Dive";
}

bool ADreamAshFighter::AutoTech() const
{
	return GameModeRef && GameModeRef->FighterP2.Get()==this && GameModeRef->P2Mode!=EP2ControlMode::LocalPlayer2;
}

void ADreamAshFighter::ClearRites()
{
	if(Spec.Id!=EDreamAshCharacterId::David)return;
	Orbit=0;
	if(GameModeRef)
		for(auto& P:GameModeRef->Shots())
			if(IsValid(P) && P->GetOwnerFighter()==this) P->Destroy();
}

bool ADreamAshFighter::TryStartMove(FName MoveId, bool bAirAlt,bool bFeint)
{
	const FDreamAshMoveDef* Found = Spec.Moves.Find(MoveId);
	if (!Found)
	{
		return false;
	}
	const bool Priest=Spec.Id==EDreamAshCharacterId::David;
	const int Price=!Priest ? 0 : MoveId=="jS1" || MoveId=="6S1" ? 1 : MoveId=="2S1" || MoveId=="5S1" ? 2 : 0;
	if(HolyMeter<Price) return false;
	const int Pet=Found->Pattern=="Cat"?0:Found->Pattern=="Bat"?1:Found->Pattern=="Rat"?2:-1;
	if(Pet>=0 && FamiliarTicks[Pet]>0) return false;
	if(SweepCooldown>0 && ((MoveId=="3H" && !bFeint) || (bFeint && MoveId=="6M")))return false;
	if(Spec.Id==EDreamAshCharacterId::Reiju && MoveId=="6S2" && bUsedPassingBellInCombo) return false;
	if(Spec.Id==EDreamAshCharacterId::Mule && MoveId=="2H" && SkyhookCountInCombo>=2) return false;
	if(Found->bRemote || Found->Pattern=="Shield") return false;
	if((Found->Pattern=="Plate" && PlateCooldown>0) || (Found->Pattern=="Phoenix" && bUsedPhoenix)) return false;
	if(Found->Pattern=="ShadowReturn" && !ShadowLive)return false;
	if(Found->Pattern=="Eclipse" && InEclipse()) return false;
	const bool Drain=IsBloodDrive(Found->Pattern) && !InEclipse();
	if(Drain && CurrentHP<=100) return false;
	if (Found->MeterCost > SuperMeter || (Found->bBurst && BurstCooldown > 0))
	{
		return false;
	}

	if (Found->MeterCost > 0)
	{
		SuperMeter -= Found->MeterCost;
		if (Found->MeterCost >= 5000 && GameModeRef)
		{
			GameModeRef->TriggerSuperFlash(this, Found->DisplayName, MoveId=="AltSuper");
			LastCalloutText = TEXT("SUPER DISTORTION!!");
			CalloutTimer = 1.6f;
		}
	}

	HolyMeter-=Price;
	if(Pet>=0) FamiliarTicks[Pet]=360;
	if(MoveId=="3H" && !bFeint) SweepCooldown=42;
	bHeelRebound=false;
	HeelTick=-1;
	AirChainBuffer=0;
	if(MoveId=="jH" || MoveId=="jHH" || MoveId=="jHHH")
		for(auto& Input:InputRing)Input.PressedButtons&=~BTN_Heavy;
	const bool bFromPhoenix = (State == EFighterState::Attack && CurrentMoveId == "jS2");
	State = EFighterState::Attack;
	StateFrame = 0;
	CurrentMoveId = MoveId;
	ActiveMove = *Found;
	if(Spec.Id==EDreamAshCharacterId::Viardic && MoveId=="5L")
	{
		bReverseSwipe=bNextSwipe;
		bNextSwipe=!bNextSwipe;
	}
	if(bFeint)
	{
		ActiveMove.bTrickFeint=true;
		ActiveMove.DisplayName=TEXT("Trick Attack");
		ActiveMove.CancelMask=GC_None;
		ActiveMove.StartupFrames=TrickSwitchFrame+1;
		ActiveMove.SelfImpulse.X=MoveId=="3H"?168.:355.;
	}
	bDriveHeld=ActiveMove.Pattern=="Parry" && (InputRing[RingHead].HeldButtons & BTN_Special1)!=0;
	if(ActiveMove.Pattern=="Guillotine")
	{
		// Coil in the air, keeping the approach short enough to strike directly below.
		const double N=ActiveMove.StartupFrames;
		VelXZ.X=FMath::Clamp(VelXZ.X*.35,-125.,155.);
		VelXZ.Y=FMath::Clamp((142.-PosXZ.Y)*60./N+.5*Spec.GravityPerFrame*(N-1),90.,855.);
	}
	if (bAirAlt && MoveId=="AltSuper")
	{
		// Air casts keep a little of the jump or dash momentum. Only this
		// instance is airborne, so the next ground cast uses the normal spec.
		ActiveMove.bAirMove=true;
		VelXZ.X=FMath::Clamp(VelXZ.X*.48,-310.,310.);
		if (ActiveMove.Pattern=="FaultLine")
		{
			// Land by the release tick, including from a double jump. The first
			// integration occurs now, before the first tick of attack gravity.
			const int N=ActiveMove.StartupFrames;
			VelXZ.Y=FMath::Min(VelXZ.Y, .5*Spec.GravityPerFrame*(N-1)-60.*PosXZ.Y/N);
		}
		else VelXZ.Y*=.55;
	}
	MirrorCuts=MirrorHits=MirrorBudget=0;
	bMoveHasConnected = false;
	bMoveWasBlocked = false;
	bArmorAbsorbedHit = false;
	bProjectileSpawnedThisMove = false;
	ActiveMove.CastSerial = ++CastSerial;
	Charge=0;
	bShield=false;
	if(Drain) CurrentHP-=100;
	using Art=AshShow::Art;
	if(ActiveMove.Pattern=="Eclipse")
	{
		EclipseFrames=EclipseDuration;
		Specials.Start(Art::Ascend,PosXZ,FacingSign,42);
	}
	else if(MoveId=="Super" && ActiveMove.Pattern!="LastWord" && Spec.Id!=EDreamAshCharacterId::Yuriho)
	{
		const Art Style=ActiveMove.Pattern=="Chains"?Art::Judgment:ActiveMove.Pattern=="Waltz"?Art::Waltz:
			Spec.Id==EDreamAshCharacterId::Mule?Art::Core:Art::Suns;
		Specials.Start(Style,PosXZ,FacingSign,Style==Art::Waltz?23:41);
	}
	if(ActiveMove.bBurst) Specials.Start(Art::Burst,PosXZ,FacingSign,25);
	if(ActiveMove.bPiercingStep) Specials.Start(Art::Focus,PosXZ,FacingSign,20,Beads);
	if(ActiveMove.Pattern=="Phoenix"){ bUsedPhoenix=true; VelXZ={FacingSign*195.,180}; }
	if(ActiveMove.Pattern=="Quake") VelXZ = bFromPhoenix ? FVector2D(FacingSign * 300., 680.) : FVector2D(VelXZ.X * .26, -255.);
	if(ActiveMove.Pattern=="Decree") VelXZ = FVector2D(-FacingSign * 110., 210.);
	if(ActiveMove.Pattern=="Penance") VelXZ = FVector2D(FacingSign * 160., 260.);
	StormCarryTicks=PassFrames=ImpactPose=0;
	if(ActiveMove.Pattern=="Heal")
	{
		CurrentHP=FMath::Min(Spec.MaxHP,CurrentHP+500);
		HolyMeter=FMath::Min(8,HolyMeter+1);
	}
	if(ActiveMove.Pattern=="Waltz") ReleaseWaltz=58;
	// Layered combat attack SFX + rate-limited in-character attack callouts (skip Super — TriggerSuperFlash handles it!)
	if (bFeint)AshAudio::Play(this,TEXT("sfx_swing_l_0"),.32f,.91f);
	if (!bFeint && MoveId != "Super" && MoveId != "AltSuper" && ActiveMove.Pattern != "Eclipse" && ActiveMove.Pattern!="Parry")
	{
		const int32 SfxVar = (AudioVariantCounter++) % 3;
		if (ActiveMove.bBurst || ActiveMove.Pattern == "Phoenix" || ActiveMove.Pattern == "Rocket" || ActiveMove.bUtility || ActiveMove.Pattern == "Heal" || ActiveMove.bSpawnsLightningCat)
		{
			const FString CastKey = FString::Printf(TEXT("sfx_cast_magic_%d"), SfxVar & 1);
			AshAudio::Play(this, *CastKey, ActiveMove.bBurst ? 0.86f : 0.72f);
		}
		else if (ActiveMove.bPiercingStep)
		{
			const FString SwingKey = FString::Printf(TEXT("sfx_swing_h_%d"), SfxVar);
			AshAudio::Play(this, *SwingKey, 0.78f);
			AshAudio::Play(this, TEXT("dash"), 0.72f, 0.82f);
		}
		else if (!ActiveMove.bSpawnsProjectile)
		{
			const bool bIsLight = (MoveId == "5L" || MoveId == "2L" || MoveId == "6L" || MoveId == "jL" || ActiveMove.Damage < 500);
			const bool bIsHeavy = (MoveId == "5H" || MoveId == "2H" || MoveId == "6H" || MoveId == "3H" || MoveId == "jH" || MoveId == "j2H"
				|| MoveId == "5S1" || MoveId == "6S1" || MoveId == "2S1" || MoveId == "jS1"
				|| MoveId == "5S2" || MoveId == "6S2" || MoveId == "2S2" || MoveId == "jS2"
				|| ActiveMove.Damage >= 800);
			const TCHAR* Prefix = bIsLight ? TEXT("sfx_swing_l")
				: (Spec.Id == EDreamAshCharacterId::Carmilla || Spec.Id == EDreamAshCharacterId::Ludora
					|| ((Spec.Id == EDreamAshCharacterId::Yuriho || Spec.Id==EDreamAshCharacterId::Viardic) && bIsHeavy && MoveId!="3H")) ? TEXT("sfx_swing_claw")
				: (Spec.Id == EDreamAshCharacterId::Mule) ? TEXT("sfx_swing_mech")
				: (bIsHeavy ? TEXT("sfx_swing_h") : TEXT("sfx_swing_m"));
			const float SwingGain = bIsLight ? 0.50f : (bIsHeavy ? 0.70f : 0.58f);
			const FString SwingKey = FString::Printf(TEXT("%s_%d"), Prefix, SfxVar);
			AshAudio::Play(this, *SwingKey, SwingGain);
		}

		// Occasional attack callout on Heavy normals & Specials only (~30% chance, >=2.75s cooldown; Supers always vocalize!)
		const bool bHeavyOrSpecial = (MoveId == "5H" || MoveId == "2H" || MoveId == "6H" || MoveId == "3H" || MoveId == "jH" || MoveId == "j2H"
			|| MoveId == "5S1" || MoveId == "6S1" || MoveId == "2S1" || MoveId == "jS1"
			|| MoveId == "5S2" || MoveId == "6S2" || MoveId == "2S2" || MoveId == "jS2");
		if (Spec.Id!=EDreamAshCharacterId::Viardic && bHeavyOrSpecial && AttackVoiceCooldown <= 0 && Stagger.FRand() < 0.30f)
		{
			const FString AtkVo = FString::Printf(TEXT("vo_atk_%s_%d"), AshDialogue::FighterKey(Spec.Id), SfxVar);
			AshAudio::PlayFighterVoice(this, PlayerIndex, *AtkVo, 0.85f, false);
			AttackVoiceCooldown = 165;
		}
	}
	for (auto& Entry : InputRing) Entry.PressedButtons = 0;
	PendingSuperButtonsSeen = PendingSuperChordFramesLeft = 0;
	if (Spec.Id == EDreamAshCharacterId::Reiju && MoveId == "6S2")
	{
		bUsedPassingBellInCombo = true;
	}
	if (Spec.Id == EDreamAshCharacterId::Mule && MoveId == "2H")
	{
		++SkyhookCountInCombo;
		LastSkyhookCastSerial = ActiveMove.CastSerial;
	}
	// Each Reiju 5.R1 Prayer Bead adds +500 damage to his next R1 attack (6.R1, j.R1, or 2.R1 Burst),
	// consumed immediately on cast, and also increases Burst self-damage by the same amount.
	const bool bReijuBeadSpender = (Spec.Id == EDreamAshCharacterId::Reiju)
		&& (ActiveMove.bPiercingStep || ActiveMove.bBurst || ActiveMove.Pattern == "Phoenix");
	const int32 BeadBonusDamage = bReijuBeadSpender ? (Beads * 500) : 0;
	if (bReijuBeadSpender)
	{
		ActiveMove.Damage += BeadBonusDamage;
		Beads = 0;
	}
	if (ActiveMove.bBurst)
	{
		BurstCooldown = 480;
		CurrentHP = FMath::Max(0, CurrentHP - (1000 + BeadBonusDamage));
		bForcedDown = bWallPending = false;
		StunRemaining = ComboCounter = ComboDamage = 0; HitsByMove.Reset();
		VelXZ = FVector2D::ZeroVector;
	}

	if (!ActiveMove.bAirMove)
	{
		// 25-frame 6M overheads start with a short coil gather (35% speed) and bound forward on frame 7
		// so the fighter stays dynamically in motion all the way to contact instead of stalling mid-startup!
		const double InitialDriveScale = (MoveId == "6M") ? 0.35 : 1.0;
		VelXZ.X = ActiveMove.SelfImpulse.X * InitialDriveScale * FacingSign;
		if(ActiveMove.Pattern=="ScatterKnife")
		{
			KnifeOrigin=PosXZ.X;
			VelXZ={-605.*FacingSign,695};
			ActiveMove.bAirMove=true;
			AshAudio::Play(this,TEXT("dash"),.50f,1.16f);
		}
	}
	return true;
}

bool ADreamAshFighter::TryStartDashCancel()
{
	// Players can Dash Cancel their attacks on hit or block for 10 Meter (1000 internal units)!
	if (State != EFighterState::Attack || !bMoveHasConnected)
	{
		return false;
	}
	if (ThrowTick>=0 || (Spec.Id==EDreamAshCharacterId::Mule && PosXZ.Y>.5)) return false;
	const int32 Price=DashPrice();
	if ((ActiveMove.CancelMask & GC_DashCancel) == 0 || SuperMeter < Price)
	{
		return false;
	}

	if (ThrowBuffer<=0 && !DetectDoubleTap(6,12))
	{
		return false;
	}

	ThrowBuffer=ReleaseTicks=0;
	SuperMeter -= Price;
	++DashLinks;
	AshAudio::Play(this, TEXT("sfx_dash_cancel"), 0.82f);
	EmitImpact(AshImpact::Kind::Cancel,PosXZ+FVector2D(0,104),-FacingSign,1,Spec.ThemeColor); // 10 Meter!
	StateFrame = 0;
	LastCalloutText = FString::Printf(TEXT("DASH CANCEL  -%d"),Price/100);
	CalloutTimer = 1.1f;

	if (PosXZ.Y > 0.f)
	{
		State = EFighterState::AirDash;
		bAirDashBackward = false;
		VelXZ = FVector2D(Spec.AirDashSpeed * FacingSign, 0.f);
	}
	else
	{
		State = EFighterState::DashForward;
		VelXZ = FVector2D(Spec.DashSpeed * FacingSign, 0.f);
	}

	if (GameModeRef)
	{
		GameModeRef->AddHitstop(4);
	}
	return true;
}

bool ADreamAshFighter::TryExecuteCancelsOrAttacks(const FInputFrameSample& CurInput)
{
	const bool bAir = (PosXZ.Y > 0.5f && State!=EFighterState::DashForward) || State == EFighterState::Airborne || State == EFighterState::AirDash
		|| (State == EFighterState::Attack && ActiveMove.bAirMove);
	if (bShield || bConducting) return false;
	const bool bInAttack = (State == EFighterState::Attack);
	uint32 AllowedCancels = bInAttack ? (bMoveHasConnected ? ActiveMove.CancelMask : GC_None) : 0xFFFFFFFFu;
	const bool bUnsafeBlock=bInAttack && bMoveWasBlocked && ActiveMove.PunishFrames==9;
	if(bUnsafeBlock) AllowedCancels &= GC_Special | GC_SuperDistortion | GC_DashCancel;
	// A blocked jab can still chain up in strength. Repeating it leaves a gap.
	if(bInAttack && bMoveWasBlocked)AllowedCancels &= ~GC_SelfRapid;

	if (bInAttack && !bMoveHasConnected)
	{
		return false;
	}

	// Inside an attack, remember presses made during this move's startup/active (buffered gatling
	// inputs like 5M -> 2M pressed before the hit connects). The window stops just short of the
	// press that started the move so it can never re-trigger a cancel by itself.
	const int32 PressLeniency = bInAttack ? FMath::Clamp(StateFrame, 1, 12) : 5;

	// Most recent press of ButtonBit inside the window; its stored direction is used for move
	// selection so a buffered down+Medium still reads as 2M even if the stick moved on before connect.
	auto FindRecentPress = [this](uint16 ButtonBit, int32 Window) -> const FInputFrameSample*
	{
		for (int32 i = 0; i < Window; ++i)
		{
			const FInputFrameSample& S = InputRing[(RingHead - i + BufferSize) % BufferSize];
			if ((S.PressedButtons & ButtonBit) != 0)
			{
				return &S;
			}
		}
		return nullptr;
	};

	// 1. 10-Meter Dash Cancel check first when inside an active/recovery cancel window!
	if (bInAttack && TryStartDashCancel())
	{
		return true;
	}

	// L2 is a single buffered edge. It never doubles as a Drive or R1 press.
	if ((AllowedCancels & GC_SuperDistortion) && SuperMeter >= 5000 &&
		FindRecentPress(BTN_AltSuper, PressLeniency))
	{
		for (auto& Entry : InputRing) Entry.PressedButtons &= ~BTN_AltSuper;
		return TryStartMove("AltSuper",bAir);
	}

	// Sample the parry line and dash vector on the button edge. The ground
	// super macro sets both bits and still goes to the standard chord handler.
	if(Spec.Id==EDreamAshCharacterId::Viardic && (AllowedCancels & GC_Special) &&
		(CurInput.HeldButtons & (BTN_Special1|BTN_Special2))!=(BTN_Special1|BTN_Special2))
	{
		if(const auto* Press=FindRecentPress(BTN_Special2,PressLeniency))
		{
			const int D=Press->NumpadDir;
			const int X=(D-1)%3-1, Z=(D-1)/3-1;
			FVector2D Aim(X*FacingSign,Z);
			if(!bAir && Z<0)Aim={double((X?X:-1)*FacingSign),0};
			if(D==5)Aim={double(FacingSign),0};
			if(TryStartMove(bAir?"jS2":D<4?"2S2":D==6?"6S2":"5S2"))
			{
				VelXZ=Aim.GetSafeNormal()*3120.;
				ActiveMove.bAirMove=bAir || Z>0;
				RecoilTicks=0;
				EmitImpact(AshImpact::Kind::Dash,PosXZ+FVector2D(0,68),-FacingSign,1.2f,Spec.ThemeColor);
				AshAudio::Play(this,TEXT("dash"),.65f,1.22f);
				return true;
			}
		}
		if(const auto* Press=FindRecentPress(BTN_Special1,PressLeniency))
			return TryStartMove(bAir?"jS1":Press->NumpadDir<=3?"2S1":Press->NumpadDir==6?"6S1":"5S1");
	}

	// Air R1 and Drive have no distortion chord. Sample the direction with
	// the press, including down-back and down-forward during hitstop.
	// Reiju's j.R1 (jS2 / Phoenix Fist) links into his j.D (jS1 / Solar Impact) on contact.
	const bool bReijuAirLink = bAir && bInAttack && Spec.Id == EDreamAshCharacterId::Reiju
		&& CurrentMoveId == "jS2" && bMoveHasConnected;
	if (bAir && ((AllowedCancels & GC_Special) || bReijuAirLink))
	{
		if (!bReijuAirLink && Spec.Moves.Contains("jS2") && FindRecentPress(BTN_Special2, PressLeniency)) return TryStartMove("jS2");
		if (const auto* Press = FindRecentPress(BTN_Special1, bReijuAirLink ? 16 : PressLeniency); Press && Spec.Moves.Contains("jS1"))
			return TryStartMove(Press->NumpadDir <= 3 && Spec.Moves.Contains("j2S1") ? "j2S1" : "jS1");
	}

	// 2. Simultaneous Triangle + R1 (3-frame chord leniency) -> Super Distortion (50 Meter!)
	const uint16 SuperChord = (BTN_Special1 | BTN_Special2);
	if ((CurInput.PressedButtons & SuperChord) != 0)
	{
		PendingSuperButtonsSeen |= (CurInput.PressedButtons & SuperChord);
		if (PendingSuperChordFramesLeft <= 0)
		{
			PendingSuperChordFramesLeft = 3;
		}
	}
	const bool bSuperTriggered = ((PendingSuperButtonsSeen & SuperChord) == SuperChord)
		|| (((CurInput.HeldButtons & SuperChord) == SuperChord) && ((CurInput.PressedButtons & SuperChord) != 0));

	// An attempted refresh must not spend heat on a stray familiar or
	// consume a buffered Drive after the chord window closes.
	if (!bAir && bSuperTriggered && InEclipse())
	{
		PendingSuperButtonsSeen=PendingSuperChordFramesLeft=0;
		for(auto& Entry:InputRing) Entry.PressedButtons&=~SuperChord;
		return false;
	}
	if (!bAir && bSuperTriggered && SuperMeter >= 5000 && ((AllowedCancels & GC_SuperDistortion) != 0))
	{
		PendingSuperButtonsSeen = 0;
		PendingSuperChordFramesLeft = 0;
		if (TryStartMove("Super"))
		{
			return true;
		}
	}

	// 2b. Grounded Normal Attacks -> Trick Attack (L1 / LB / Left Shift) chain cancel on hit or block!
	const bool bCanChainTrickFromNormal = bInAttack && !bUnsafeBlock && bMoveHasConnected && !bAir && PosXZ.Y <= 0.5f
		&& !ActiveMove.bTrickFeint && !ActiveMove.bTrickFinish
		&& !ActiveMove.bUtility && !ActiveMove.bRemote
		&& !ActiveMove.bSpawnsProjectile && !ActiveMove.bSpawnsLightningCat
		&& ActiveMove.MeterCost == 0 && ActiveMove.Height != EAttackHeight::Throw
		&& (CurrentMoveId == "5L" || CurrentMoveId == "2L" || CurrentMoveId == "6L"
		 || CurrentMoveId == "5M" || CurrentMoveId == "2M" || CurrentMoveId == "6M"
		 || CurrentMoveId == "5H" || CurrentMoveId == "2H" || CurrentMoveId == "6H" || CurrentMoveId == "3H");
	if (bCanChainTrickFromNormal)
	{
		if (const FInputFrameSample* TrickPress = FindRecentPress(BTN_TrickAttack, PressLeniency))
		{
			const bool bCrouchTrickToOverhead = (TrickPress->NumpadDir >= 1 && TrickPress->NumpadDir <= 3);
			if (TryStartMove(bCrouchTrickToOverhead ? "3H" : "6M", false, true))
			{
				return true;
			}
		}
	}

	const int32 Dir = CurInput.NumpadDir;

	// 3. R1 = Specialty Alternate Moves (S2)
	// Reiju's 6.D (6S1 / Meridian Ray) links into his 6.R1 (6S2 / Passing Bell) on contact.
	const bool bReijuRayLink = !bAir && bInAttack && Spec.Id == EDreamAshCharacterId::Reiju
		&& CurrentMoveId == "6S1" && bMoveHasConnected;
	if (Spec.Id!=EDreamAshCharacterId::Yuriho && !bAir && PendingSuperChordFramesLeft <= 1 && ((AllowedCancels & GC_Special) != 0 || bReijuRayLink))
	{
		if (const FInputFrameSample* Press = FindRecentPress(BTN_Special2, bReijuRayLink ? 24 : PressLeniency))
		{
			const int32 PDir = Press->NumpadDir;
			if (bReijuRayLink)
			{
				if (PDir == 6 && Spec.Moves.Contains("6S2") && TryStartMove("6S2")) return true;
			}
			else
			{
				if (PDir >= 1 && PDir <= 3 && Spec.Moves.Contains("2S2")) return TryStartMove("2S2");
				if (PDir == 6 && Spec.Moves.Contains("6S2") && TryStartMove("6S2")) return true;
				if (TryStartMove("5S2")) return true;
			}
		}
	}

	// 4. Triangle = Specialty Moves (S1)
	const bool Witch=Spec.Id==EDreamAshCharacterId::Ludora;
	const bool LinkLance=Witch && bInAttack && ActiveMove.bSpawnsProjectile && bMoveHasConnected;
	if ((!bAir || Witch) && PendingSuperChordFramesLeft <= 1 && ((AllowedCancels & GC_Special) != 0 || LinkLance))
	{
		if (const FInputFrameSample* Press = FindRecentPress(BTN_Special1, LinkLance ? 24 : PressLeniency))
		{
			const int PDir=Press->NumpadDir;
			const FName Cast=bAir ? FName("jS1") : PDir<=3 ? FName("2S1") : PDir==6 ? FName("6S1") : FName("5S1");
			if(LinkLance && Cast==CurrentMoveId) return false;
			return TryStartMove(Spec.Moves.Contains(Cast)?Cast:FName("5S1"));
		}
	}

	// 5. Square = Heavy (2H Anti-Air, 6H Command Heavy, 5H, j.H)
	if (const FInputFrameSample* Press = FindRecentPress(BTN_Heavy, PressLeniency))
	{
		const int32 PDir = Press->NumpadDir;
		const bool bPDown = (PDir == 1 || PDir == 2 || PDir == 3);
		const bool bPFwd = (PDir == 6);
		if (bAir)
		{
			const FName AirHeavy=bPDown && Spec.Moves.Contains("j2H") ? FName("j2H") : FName("jH");
			if ((!bInAttack || ((AllowedCancels & GC_Heavy) != 0 && CurrentMoveId != AirHeavy)) && TryStartMove(AirHeavy)) return true;
		}
		else
		{
			// Universal 6B (6M Overhead) -> 3C (3H Reaping Sweep) link for all characters!
			const bool bLink6MTo3H = bInAttack && !bMoveWasBlocked && !ActiveMove.bTrickFinish && CurrentMoveId == "6M" && bMoveHasConnected;
			if(PDir==3 && (!bInAttack || (AllowedCancels & (GC_Heavy|GC_CommandNormal)) || bLink6MTo3H)) return TryStartMove("3H");
			// Down + Heavy = Universal Anti-Air Launcher!
			if (bPDown && (!bInAttack || ((AllowedCancels & (GC_Heavy | GC_CommandNormal)) != 0 && CurrentMoveId != "2H")))
			{
				if (TryStartMove("2H")) return true;
			}
			if (bPFwd && (!bInAttack || ((AllowedCancels & GC_CommandNormal) != 0 && CurrentMoveId != "6H")))
			{
				if (TryStartMove("6H")) return true;
			}
			if ((!bInAttack || ((AllowedCancels & GC_Heavy) != 0 && CurrentMoveId != "5H" && CurrentMoveId != "6H" && CurrentMoveId != "2H")))
			{
				if (TryStartMove("5H")) return true;
			}
		}
	}

	// 6. Cross (X) = Medium (2M Low, 6M Overhead!, 5M, j.M)
	if (const FInputFrameSample* Press = FindRecentPress(BTN_Medium, PressLeniency))
	{
		const int32 PDir = Press->NumpadDir;
		const bool bPDown = (PDir == 1 || PDir == 2 || PDir == 3);
		const bool bPFwd = (PDir == 6);
		if (bAir)
		{
			if ((!bInAttack || ((AllowedCancels & GC_Medium) != 0 && CurrentMoveId != "jM")) && TryStartMove("jM")) return true;
		}
		else
		{
			if (bPFwd && (!bInAttack || ((AllowedCancels & GC_CommandNormal) != 0 && CurrentMoveId != "6M")))
			{
				if (TryStartMove("6M")) return true;
			}
			if (bPDown && (!bInAttack || ((AllowedCancels & GC_Medium) != 0 && CurrentMoveId!="2M")))
			{
				if (TryStartMove("2M")) return true;
			}
			if (!bInAttack || ((AllowedCancels & GC_Medium) != 0 && CurrentMoveId != "5M"))
			{
				if (TryStartMove("5M")) return true;
			}
		}
	}

	// 7. Circle = Light (2L Low, 6L Advancing Poke, 5L Rapid Chain, j.L)
	if (const FInputFrameSample* Press = FindRecentPress(BTN_Light, PressLeniency))
	{
		const int32 PDir = Press->NumpadDir;
		const bool bPDown = (PDir == 1 || PDir == 2 || PDir == 3);
		const bool bPFwd = (PDir == 6);
		if (bAir)
		{
			if ((!bInAttack || (AllowedCancels & GC_SelfRapid) != 0) && TryStartMove("jL")) return true;
		}
		else
		{
			if (bPFwd && (!bInAttack || ((AllowedCancels & GC_CommandNormal) != 0 && CurrentMoveId != "6L")))
			{
				if (TryStartMove("6L")) return true;
			}
			if (bPDown && (!bInAttack || (AllowedCancels & GC_SelfRapid) != 0))
			{
				if (TryStartMove("2L")) return true;
			}
			if (!bInAttack || (AllowedCancels & GC_SelfRapid) != 0)
			{
				if (TryStartMove("5L")) return true;
			}
		}
	}

	// 8. Jump Cancel on Hit (e.g. after 2H Anti-Air Launcher or 5L!)
	if (bInAttack && !bMoveWasBlocked && ((AllowedCancels & GC_JumpCancel) != 0) && (Dir == 7 || Dir == 8 || Dir == 9))
	{
		if (bAir)
		{
			// Double Jump Cancel: air normals that connect can be cancelled straight into the air
			// jump (no squat pose mid-air), leaving her airborne and free to chain another air normal.
			if (AirJumpsRemaining <= 0)
			{
				return false;
			}
			--AirJumpsRemaining;
			CurrentMoveId = NAME_None;
			State = EFighterState::Airborne;
			StateFrame = 0;
			VelXZ.Y = Spec.JumpVelocityZ * 0.88f;
			if (Dir == 9) VelXZ.X = Spec.ForwardJumpSpeedX * FacingSign;
			else if (Dir == 7) VelXZ.X = -Spec.ForwardJumpSpeedX * 0.85f * FacingSign;
			return true;
		}
		State = EFighterState::JumpStartup;
		StateFrame = 0;
		CurrentMoveId = NAME_None;
		JumpDirX = (Dir == 9) ? FacingSign : ((Dir == 7) ? -FacingSign : 0);
		return true;
	}

	return false;
}

// Preserve short human taps made while both combat clocks are frozen.
void ADreamAshFighter::BufferInHitstop(int32 X,int32 Y,uint16 Held)
{
	if (FrozenLifetime>0) --FrozenLifetime;
	const uint16 Pressed=Held & ~PrevRawButtons;
	PrevRawButtons=Held;
	if (Pressed)
	{
		FrozenInput={ToRelativeNumpad(X,Y),Held,Pressed};
		FrozenLifetime=10;
	}
}

// R1 uses the live stick for aiming and the release edge for commitment.
// Keep the planted position separate from the preview until payment succeeds.
bool ADreamAshFighter::StepShadowself(FInputFrameSample& Input,uint16 Held,ADreamAshFighter* Other)
{
	using St=EFighterState;
	const bool Hurt=State==St::StandHitstun || State==St::CrouchHitstun || State==St::AirHitstun ||
		State==St::KO || State==St::Knockdown;
	// A simultaneous Drive + R1 is the super chord. A previous Drive press
	// must not suppress an independent R1 cancel during its recovery.
	const bool Drive=(Input.HeldButtons&BTN_Special1) && (Input.PressedButtons&BTN_Special1);
	if(Hurt || bCaught || Drive || !Other)
	{
		ShadowCharge=0;
		return false;
	}
	auto Legal=[&](FVector2D P)
	{
		P.X=FMath::Clamp(P.X,Other->PosXZ.X-AshArena::MaxGap,Other->PosXZ.X+AshArena::MaxGap);
		P.X=FMath::Clamp(P.X,-1020.,1020.);
		P.Y=FMath::Clamp(P.Y,0.,280.);
		return P;
	};
	const int Dir=Input.NumpadDir;
	if(!ShadowCharge)
	{
		if(!(Input.PressedButtons&BTN_Special2)) return false;
		if(Dir==5)
		{
			if(!ShadowLive || !TryStartMove("5S2")) return false;
			StunRemaining=MirrorHits=MirrorCuts=0;
			const auto From=PosXZ;
			PosXZ=Legal(ShadowPos);
			VelXZ=FVector2D::ZeroVector;
			ShadowLive=false;
			ActiveMove.bAirMove=PosXZ.Y>.5;
			FacingSign=PosXZ.X<=Other->PosXZ.X?1:-1;
			RecoilTicks=0;
			Specials.Connect(AshShow::Art::Mist,From,PosXZ,FacingSign,16,1);
			AshAudio::Play(this,TEXT("dash"),.62f,1.26f);
			return true;
		}
		if(SuperMeter<1000) return false;
		StunRemaining=MirrorHits=MirrorCuts=0;
		// Entering the aim is a special cancel. Do not leave the old hitbox active.
		CurrentMoveId=NAME_None;
		State=PosXZ.Y>.5 ? St::Airborne : St::Idle;
		StateFrame=0;
		VelXZ.X=0;
		PassFrames=0;
	}
	if(Dir!=5)
	{
		ShadowX=((Dir-1)%3-1)*FacingSign;
		ShadowZ=(Dir-1)/3-1;
		ShadowCharge=FMath::Min(ShadowCharge+1,ShadowMaxCharge);
	}
	const double Reach=162.+(ShadowCharge-1)*12.;
	// Down snaps to the pavement. Straight down on the ground sets a short retreat.
	const double X=ShadowX?ShadowX*Reach:ShadowZ<0 && PosXZ.Y<1?-FacingSign*Reach*.66:0.;
	const double Y=ShadowZ>0?PosXZ.Y+Reach*.48:ShadowZ<0?0.:PosXZ.Y;
	ShadowAim=Legal({PosXZ.X+X,Y});
	Input.NumpadDir=5;
	Input.PressedButtons=0;
	if(Held&BTN_Special2)
	{
		if(PosXZ.Y>0)
		{
			VelXZ.Y-=Spec.GravityPerFrame;
			PosXZ.Y=FMath::Max(0.,PosXZ.Y+VelXZ.Y/60.);
			if(PosXZ.Y<=0)
			{
				VelXZ.Y=0; State=St::Idle;
				AirJumpsRemaining=Spec.MaxAirJumps;
				AirDashesRemaining=Spec.MaxAirDashes;
			}
		}
		return true;
	}
	ShadowCharge=0;
	if(!TryStartMove("6S2")) return false;
	ActiveMove.bAirMove=PosXZ.Y>.5;
	ShadowPos=ShadowAim;
	ShadowLive=true;
	Specials.Connect(AshShow::Art::Mist,PosXZ,ShadowPos,FacingSign,14);
	return true;
}

// Each flight is solved from the release hand to an offset from the original
// takeoff point. Backing into the wall therefore shortens the fan naturally.
void ADreamAshFighter::ThrowKnifeFan()
{
	if(!GameModeRef || !GetWorld())return;
	const FVector2D Hand=PosXZ+FVector2D(73.*FacingSign,88);
	for(int Lane=0;Lane<3;++Lane)
	{
		auto* Knife=GetWorld()->SpawnActor<ADreamAshProjectile>();
		if(!Knife)continue;
		const FVector2D Target(KnifeOrigin+(65.+84.*Lane)*FacingSign,0);
		const FVector2D Velocity=(Target-Hand).GetSafeNormal()*(1180.+Lane*65.);
		auto Shot=ActiveMove;
		Shot.ProjectileSpeed={Velocity.X*FacingSign,Velocity.Y};
		Knife->InitProjectile(this,Shot,FacingSign,Hand);
		GameModeRef->RegisterProjectile(Knife);
	}
	AshAudio::Play(this,TEXT("sfx_swing_claw_2"),.68f,1.28f);
}

void ADreamAshFighter::StepFighterFrame(int32 RawDirX, int32 RawDirZ, uint16 RawHeldButtons, ADreamAshFighter* Opponent)
{
	// The activation tick is sample zero. This runs before throw and stun
	// returns, but the game mode skips this step during all super flashes and hitstop.
	if(EclipseFrames>0 && --EclipseFrames==0 && CurrentHP>0)
		Specials.Start(AshShow::Art::Scatter,PosXZ,FacingSign,23);
	++PresentationTick;
	if(SweepCooldown>0) --SweepCooldown;
	for(auto& Time:FamiliarTicks) if(Time>0)--Time;
	if (CalloutTimer > 0.f)
	{
		CalloutTimer = FMath::Max(0.f, CalloutTimer - (1.f / 60.f));
	}
	if (VisualLandFrames > 0)
	{
		--VisualLandFrames;
	}
	if (AttackVoiceCooldown > 0)
	{
		--AttackVoiceCooldown;
	}
	if (HurtVoiceCooldown > 0)
	{
		--HurtVoiceCooldown;
	}

	if (PendingSuperChordFramesLeft > 0)
	{
		if (--PendingSuperChordFramesLeft == 0)
		{
			PendingSuperButtonsSeen = 0;
		}
	}

	// Update facing when grounded and in neutral / crouch / walk states
	if (Opponent && PosXZ.Y <= 0.1f)
	{
		if (State == EFighterState::Idle || State == EFighterState::WalkForward || State == EFighterState::WalkBackward
			|| State == EFighterState::Crouch || State == EFighterState::Wakeup
			|| State == EFighterState::StandBlockstun || State == EFighterState::CrouchBlockstun)
		{
			if (FMath::Abs(Opponent->PosXZ.X - PosXZ.X) > 4.f)
			{
				FacingSign = (Opponent->PosXZ.X >= PosXZ.X) ? 1 : -1;
			}
		}
	}

	// Push input sample to 60Hz ring buffer
	RingHead = (RingHead + 1) % BufferSize;
	FInputFrameSample& Sample = InputRing[RingHead];
	Sample.NumpadDir = ToRelativeNumpad(RawDirX, RawDirZ);
	Sample.HeldButtons = RawHeldButtons;
	Sample.PressedButtons = RawHeldButtons & (~PrevRawButtons);
	PrevRawButtons = RawHeldButtons;
	if (FrozenLifetime>0 && Sample.PressedButtons==0)
	{
		Sample=FrozenInput;
	}
	FrozenLifetime=0;

	if (!Opponent || Opponent->ComboCounter<=0) ResetCosts();
	if (bCaught)
	{
		if(Opponent && Opponent->ThrowTick>=0) return;
		bCaught=false;
		LockCel=SlamAge=-1;
		if (bPendingThrowKO) { State=EFighterState::KO; CurrentHP=0; bPendingThrowKO=false; }
	}
	if (IsFloorPinned()) RecoilTicks=0;
	if (RecoilTicks>0)
	{
		--RecoilTicks;
		PosXZ.X=FMath::Clamp(PosXZ.X+RecoilStep,-1020.,1020.);
	}
	if (SlamAge>=0)
	{
		if (State!=EFighterState::AirHitstun && State!=EFighterState::KO) SlamAge=-1;
		else SlamAge=FMath::Min(SlamAge+1,60);
	}
	// A fresh hit, including a detached projectile or puppet, opens a short
	// confirm even if this move normally has no cancel mask. Hold it through a throw.
	if(L2Window>0 && ThrowTick<0)
	{
		--L2Window;
		const bool FreeToCancel=State!=EFighterState::KO && State!=EFighterState::Knockdown && State!=EFighterState::Wakeup &&
			State!=EFighterState::StandHitstun && State!=EFighterState::CrouchHitstun && State!=EFighterState::AirHitstun &&
			State!=EFighterState::StandBlockstun && State!=EFighterState::CrouchBlockstun && State!=EFighterState::AirBlockstun;
		if(FreeToCancel && SuperMeter>=5000)
		{
			for(int i=0;i<6;++i)
			{
				if(!(InputRing[(RingHead+BufferSize-i)%BufferSize].PressedButtons&BTN_AltSuper))continue;
				if(TryStartMove("AltSuper",PosXZ.Y>.5))
				{
					for(auto& Entry:InputRing)Entry.PressedButtons&=~BTN_AltSuper;
					L2Window=PassFrames=ReleaseTicks=0;
					bConducting=false;
					return;
				}
			}
		}
	}
	// Each link consumes one new button edge. Holding H never plays the string.
	if(State==EFighterState::Attack && ActiveMove.bAirMove &&
		((CurrentMoveId=="jH" && Spec.Moves.Contains("jHH")) ||
		(CurrentMoveId=="jHH" && Spec.Moves.Contains("jHHH"))))
	{
		if(Sample.PressedButtons&BTN_Heavy) AirChainBuffer=8;
		if(AirChainBuffer>0)
		{
			--AirChainBuffer;
			if(bMoveHasConnected && PosXZ.Y>.5 && TryStartMove(CurrentMoveId=="jH"?"jHH":"jHHH"))
			{
				VelXZ={FacingSign*115.,FMath::Clamp(VelXZ.Y*.35,115.,285.)};
				if(ActiveMove.Pattern=="HeelDrive" && Opponent && !Opponent->IsFloorPinned())
				{
					const double Target=Opponent->PosXZ.Y+Opponent->Spec.StandingHurtboxHalf.Y*1.50;
					VelXZ.Y=FMath::Clamp((Target-PosXZ.Y)*12.+90.,-240.,1420.);
				}
				return;
			}
		}
	}
	if(HeelTick>=0 && State==EFighterState::Attack && CurrentMoveId=="jHH") return;
	if (ThrowTick>=0)
	{
		// Preserve a confirmed L2 until the grapple releases both fighters.
		if(L2Window>0 && (Sample.PressedButtons&BTN_AltSuper))
		{
			FrozenInput=Sample;
			FrozenInput.PressedButtons=BTN_AltSuper;
			FrozenLifetime=1;
		}
		if (DetectDoubleTap(6,12) || DetectDoubleTap(4,12)) ThrowBuffer=12;
		return;
	}
	if(ThrowBuffer>0) --ThrowBuffer;
	if(ReleaseTicks>0 && State!=EFighterState::Attack) ReleaseTicks=ThrowBuffer=0;
	if(ReleaseTicks>0) --ReleaseTicks;
	if (BurstCooldown > 0) --BurstCooldown;
	if(Orbit>0) --Orbit;
	if(Bound>0) --Bound;
	if(Recall>0) --Recall;
	if(ReleaseWaltz>0 && --ReleaseWaltz==0) RecallShadows(false,false);
	const bool Free=State==EFighterState::Idle || State==EFighterState::Crouch ||
		State==EFighterState::WalkForward || State==EFighterState::WalkBackward;
	const bool Chord=(Sample.HeldButtons & (BTN_Special1|BTN_Special2))==(BTN_Special1|BTN_Special2);
	if(PlateCooldown>0) --PlateCooldown;
	ImpactPose=0;
	const bool Mobile=Free || State==EFighterState::JumpStartup || State==EFighterState::Airborne ||
		State==EFighterState::DashForward || State==EFighterState::Backdash ||
		State==EFighterState::AirBlockstun || State==EFighterState::StandBlockstun || State==EFighterState::CrouchBlockstun;
	if(Spec.Id==EDreamAshCharacterId::Yuriho && StepShadowself(Sample,RawHeldButtons,Opponent))return;
	const bool ShootPlate=Spec.Id==EDreamAshCharacterId::Mule && Free && Sample.NumpadDir==6 &&
		(Sample.PressedButtons&BTN_Special1) && !Chord && PlateCooldown==0;
	if(ShootPlate && TryStartMove("6S1")) return;
	bShield=Spec.Id==EDreamAshCharacterId::Mule && !PlateCooldown && Mobile && (!Chord || bShield) && (Sample.HeldButtons&BTN_Special1);
	if(bShield)
	{
		Sample.PressedButtons = 0;
		PendingSuperButtonsSeen=PendingSuperChordFramesLeft=0;
	}
	if(Spec.Id==EDreamAshCharacterId::Ludora)
	{
		SteerShadows(Sample,RawDirX,RawDirZ,Opponent);
		if (bConducting)
		{
			if (State==EFighterState::Attack && ActiveMove.bSpawnsProjectile && !bProjectileSpawnedThisMove)
			{
				CurrentMoveId=NAME_None;
				State=PosXZ.Y>.5?EFighterState::Airborne:EFighterState::Idle;
				StateFrame=0;
				VelXZ.X=0;
			}
			PendingSuperButtonsSeen=PendingSuperChordFramesLeft=0;
			if (Free || State==EFighterState::Idle || State==EFighterState::DashForward || State==EFighterState::Backdash || State==EFighterState::JumpStartup)
			{
				State=EFighterState::Idle;
				VelXZ=FVector2D::ZeroVector;
				return;
			}
			if (State==EFighterState::Airborne || State==EFighterState::AirDash)
			{
				State=EFighterState::Airborne;
				VelXZ.X=0;
				Sample.NumpadDir=5;
			}
		}
		if(Free && Recall>0 && !Chord)
		{
			State=EFighterState::Idle;
			VelXZ=FVector2D::ZeroVector;
			return;
		}
	}
	if(Free && Spec.Id==EDreamAshCharacterId::David && !Chord && (Sample.PressedButtons & BTN_Special2) &&
		!(PendingSuperButtonsSeen & BTN_Special1) && TryStartMove("5S2")) return;
	const bool bStunned = State == EFighterState::StandHitstun || State == EFighterState::CrouchHitstun || State == EFighterState::AirHitstun;
	if (bStunned && Sample.NumpadDir <= 3 && (Sample.PressedButtons & BTN_Special2)
		&& !(Sample.HeldButtons & BTN_Special1) && Spec.Id == EDreamAshCharacterId::Reiju && TryStartMove("2S2"))
		return;

	if(FumaStunned && (StunRemaining<=1 || !bStunned)) FumaStunned=false;
	if(!bStunned) { StormCarryTicks=0; bLongStun=false; }
	++StateFrame;

	// Hold altitude and use unattenuated velocity until the next bolt.
	// Hitstop pauses both clocks. A burst or another hit cancels the carry.
	if(StormCarryTicks>0) --StunRemaining;
	else switch (State)
	{
	case EFighterState::KO:
		VelXZ.X *= 0.85f;
		if (PosXZ.Y > 0.f)
		{
			VelXZ.Y -= Spec.GravityPerFrame;
		}
		if (PosXZ.Y <= 0.f && VelXZ.Y <= 0.f)
		{
			++KOGroundFrames;
		}
		break;

	case EFighterState::Knockdown:
		VelXZ.X *= 0.82f;
		if(bSweepFall && PosXZ.Y>0.) VelXZ.Y-=Spec.GravityPerFrame;
		else {VelXZ.Y=0.;PosXZ.Y=0.;}
		if (StateFrame >= DownTicks && PosXZ.Y<=0.)
		{
			State = EFighterState::Wakeup;
			StateFrame = 0;
		}
		break;

	case EFighterState::Wakeup:
		VelXZ = FVector2D::ZeroVector;
		if (StateFrame >= RiseTicks)
		{
			// First vulnerable frame is neutral. Guard reads this tick's direction.
			ComboCounter = ComboDamage = StunRemaining = StateFrame = 0; HitsByMove.Reset();
			bForcedDown = bWallPending = bComboEscapable = bSweepFall = false;
			State = Sample.NumpadDir <= 3 ? EFighterState::Crouch : EFighterState::Idle;
			EmitImpact(AshImpact::Kind::Restore, PosXZ + FVector2D(0, 86), FacingSign, 1.f, FLinearColor::Green);
			// Buffered reversals and guard work immediately. A jab uses the
			// same four vulnerable startup ticks here as it does in neutral.
			TryExecuteCancelsOrAttacks(Sample);
		}
		break;

	case EFighterState::StandBlockstun:
	case EFighterState::CrouchBlockstun:
		VelXZ.X *= 0.84f;
		// Live stand/crouch guard switching inside blockstun (authentic BlazBlue defense!)
		if (Sample.NumpadDir == 1 || Sample.NumpadDir == 2 || Sample.NumpadDir == 3)
		{
			State = EFighterState::CrouchBlockstun;
		}
		else
		{
			State = EFighterState::StandBlockstun;
		}
		if (--StunRemaining <= 0)
		{
			State = (Sample.NumpadDir <= 3) ? EFighterState::Crouch : EFighterState::Idle;
			StateFrame = 0;
			TryExecuteCancelsOrAttacks(Sample);
		}
		break;

	case EFighterState::AirBlockstun:
		VelXZ.X *= 0.92f;
		VelXZ.Y -= Spec.GravityPerFrame;
		if (--StunRemaining <= 0)
		{
			State = EFighterState::Airborne;
			StateFrame = 0;
			TryExecuteCancelsOrAttacks(Sample);
		}
		break;

	case EFighterState::StandHitstun:
	case EFighterState::CrouchHitstun:
		VelXZ.X *= 0.84f;
		if (--StunRemaining <= 0)
		{
			ComboCounter = 0; HitsByMove.Reset();
			ComboDamage = 0;
			bComboEscapable = false;
			State = EFighterState::Idle;
			StateFrame = 0;
		}
		break;

	case EFighterState::AirHitstun:
		if((Opponent && Opponent->MirrorHits>0 && Opponent->MirrorAge()>=0 && Opponent->MirrorCuts<MirrorSlice::Count && StunRemaining>1))
		{ --StunRemaining; VelXZ=FVector2D::ZeroVector; break; }
		VelXZ.X *= 0.98f;
		VelXZ.Y -= Spec.GravityPerFrame;
		--StunRemaining;
		// Air tech recovery if stun expired before hitting ground!
		if (!bForcedDown && StunRemaining <= 0 && (AutoTech() || (Sample.PressedButtons & (BTN_Light | BTN_Medium | BTN_Heavy)) != 0))
		{
			ComboCounter = 0; HitsByMove.Reset();
			ComboDamage = 0;
			bComboEscapable = false;
			State = EFighterState::Airborne;
			StateFrame = 0;
			VelXZ.Y = 380.f;
			LastCalloutText = TEXT("AIR TECH!");
			CalloutTimer = 0.8f;
			EmitImpact(AshImpact::Kind::Restore, PosXZ + FVector2D(0, 86), FacingSign, 1.f, FLinearColor::Green);
		}
		break;

	case EFighterState::JumpStartup:
		VelXZ = FVector2D::ZeroVector;
		// Two grounded ticks including the input tick. Preserve the jump arc.
		if (StateFrame >= 2)
		{
			State = EFighterState::Airborne;
			StateFrame = 0;
			VelXZ.X = JumpDirX * Spec.ForwardJumpSpeedX;
			VelXZ.Y = Spec.JumpVelocityZ;
		}
		break;

	case EFighterState::DashForward:
		VelXZ.X = Spec.DashSpeed * FacingSign;
		SuperMeter = FMath::Min(10000, SuperMeter + 12); // Passive Tension gain for advancing!
		if (TryExecuteCancelsOrAttacks(Sample))
		{
			break;
		}
		if (Sample.NumpadDir == 7 || Sample.NumpadDir == 8 || Sample.NumpadDir == 9)
		{
			State = EFighterState::JumpStartup;
			StateFrame = 0;
			JumpDirX = FacingSign;
			break;
		}
		if (StateFrame >= Spec.DashFrames)
		{
			State = EFighterState::Idle;
			StateFrame = 0;
			VelXZ.X = 0.f;
		}
		break;

	case EFighterState::Backdash:
		VelXZ.X = -Spec.DashSpeed * 0.82f * FacingSign;
		if (StateFrame >= Spec.BackdashFrames)
		{
			State = EFighterState::Idle;
			StateFrame = 0;
			VelXZ.X = 0.f;
		}
		break;

	case EFighterState::AirDash:
		VelXZ.Y = 0.f;
		if (TryExecuteCancelsOrAttacks(Sample))
		{
			break;
		}
		if (StateFrame >= Spec.AirDashFrames)
		{
			State = EFighterState::Airborne;
			StateFrame = 0;
		}
		break;

	case EFighterState::Airborne:
		VelXZ.Y -= Spec.GravityPerFrame;
		if (TryExecuteCancelsOrAttacks(Sample))
		{
			break;
		}
		// Air Dash (66 forward / 44 backward)
		{
			const bool bDashFwd = DetectDoubleTap(6, 12);
			const bool bDashBack = !bDashFwd && DetectDoubleTap(4, 12);
			if (AirDashesRemaining > 0 && (bDashFwd || bDashBack))
			{
				--AirDashesRemaining;
				State = EFighterState::AirDash;
				StateFrame = 0;
				bAirDashBackward = bDashBack;
				EmitImpact(AshImpact::Kind::AirStep,PosXZ+FVector2D(0,92),bDashBack?FacingSign:-FacingSign,1,Spec.ThemeColor);
				VelXZ = FVector2D(Spec.AirDashSpeed * (bDashBack ? -1.f : 1.f) * FacingSign, 0.f);
				break;
			}
		}
		// Double Jump
		if (AirJumpsRemaining > 0 && (InputRing[(RingHead - 1 + BufferSize) % BufferSize].NumpadDir < 7) && Sample.NumpadDir >= 7)
		{
			--AirJumpsRemaining;
			VelXZ.Y = Spec.JumpVelocityZ * 0.88f;
			if (Sample.NumpadDir == 9) VelXZ.X = Spec.ForwardJumpSpeedX * FacingSign;
			else if (Sample.NumpadDir == 7) VelXZ.X = -Spec.ForwardJumpSpeedX * 0.85f * FacingSign;
		}
		break;

	case EFighterState::Attack:
		// 25-frame Trick Attack: switches at TrickSwitchFrame (18f feint + 7f finish = 25f total startup),
		// leaving a deceptive phantom mirage at the feint posture right as the fighter snaps to the real attack!
		if(ActiveMove.bTrickFeint && StateFrame>=TrickSwitchFrame)
		{
			if (LastShownTex && LastShownSizeUU.X > 4.f && SpriteComp)
			{
				ADreamAshFXLibrary::SpawnAfterimage(GetWorld(), LastShownTex,
					SpriteComp->GetComponentLocation() + FVector(0., -10., 0.),
					FVector2D(LastShownSizeUU.X * FacingSign, LastShownSizeUU.Y),
					Spec.ThemeColor * 0.95f, 0.22f, 0.50f);
			}
			AshAudio::Play(this, TEXT("dash"), 0.42f, 1.30f);

			const bool High=CurrentMoveId=="3H";
			if(TryStartMove(High?"6M":"3H"))
			{
				constexpr int32 FinishWindup = TrickStartupFrames - TrickSwitchFrame; // 7f
				ActiveMove.bTrickFinish=true;
				ActiveMove.bHardKnockdown=true;
				ActiveMove.DisplayName=TEXT("Trick Attack");
				ActiveMove.CancelMask=GC_None;
				if (ActiveMove.StartupFrames < FinishWindup)
				{
					ActiveMove.StartupFrames = FinishWindup;
				}
				StateFrame = ActiveMove.StartupFrames - FinishWindup;
				VelXZ.X = FMath::Max(160.0, ActiveMove.SelfImpulse.X * (High ? 0.78 : 0.68)) * FacingSign;
			}
			else
			{
				State=EFighterState::Idle;
				StateFrame=0;
				CurrentMoveId=NAME_None;
			}
			break;
		}
		if (CurrentMoveId == "6M" && !ActiveMove.bTrickFinish && StateFrame == 7)
		{
			const double HopDrive = ActiveMove.bTrickFeint ? (ActiveMove.SelfImpulse.X * 1.15) : (ActiveMove.SelfImpulse.X * 0.84);
			VelXZ.X = HopDrive * FacingSign;
			EmitImpact(AshImpact::Kind::AirStep, PosXZ + FVector2D(-18. * FacingSign, 14.), -FacingSign, 0.72f, Spec.ThemeColor);
		}
		// Only a continuous hold extends this cast. Release commits to recovery,
		// even if Drive is tapped again before the ten guaranteed ticks end.
		if(CurrentMoveId=="3H" && Spec.Id==EDreamAshCharacterId::Yuriho && !ActiveMove.bTrickFeint && StateFrame<=ActiveMove.StartupFrames)
		{
			const double T=double(StateFrame)/ActiveMove.StartupFrames;
			VelXZ.X=FacingSign*(990.-660.*T);
			if(StateFrame==2)EmitImpact(AshImpact::Kind::Dash,{PosXZ.X,4},-FacingSign,.85f,Spec.ThemeColor);
		}
		if (ActiveMove.Pattern=="Parry" && bDriveHeld)
		{
			bDriveHeld=(Sample.HeldButtons & BTN_Special1)!=0;
			if(bDriveHeld && StateFrame==ActiveMove.ActiveFrames &&
				ActiveMove.ActiveFrames<Spec.Moves.FindChecked(CurrentMoveId).ActiveFrames+ViardicCels::HoldBonus)
				++ActiveMove.ActiveFrames;
		}
		if (ActiveMove.bBurst && StateFrame >= ActiveMove.ActiveFrames)
		{
			FallFromBurst();
			break;
		}
		if (ActiveMove.Pattern=="Hammer" && StateFrame==ActiveMove.StartupFrames-1 && (RawHeldButtons&BTN_Heavy) && Charge<45)
		{
			++Charge;
			--StateFrame;
			ActiveMove.Damage+=14;
		}
		if(ActiveMove.Pattern=="Skyhook" && StateFrame<10) VelXZ.X=StateFrame<=7 ? FacingSign*760. : 0.;
		if(ActiveMove.Pattern=="Phoenix" && StateFrame==4) VelXZ={FacingSign*280.,835};
		if(ActiveMove.Pattern=="Quake" && !bProjectileSpawnedThisMove && StateFrame>=3) VelXZ.Y=-1830;
		if(ActiveMove.Pattern=="Penance" && !bMoveHasConnected)
		{
			if(StateFrame < ActiveMove.StartupFrames)
			{
				VelXZ.Y += Spec.GravityPerFrame * 0.55f; // Crisp mid-air Taekwondo flip windup
			}
			else
			{
				if(StateFrame == ActiveMove.StartupFrames)
				{
					AshAudio::Play(this, TEXT("sfx_swing_h_0"), 0.80f);
				}
				VelXZ = FVector2D(FacingSign * 940.f, -1180.f);
			}
		}
		if(ActiveMove.Pattern=="Suplex" && CurrentMoveId=="6S2" && StateFrame>=10 && StateFrame<19)
			VelXZ.X=1450*FacingSign;
		if(ActiveMove.Pattern=="Waltz" && StateFrame==16)
		{
			bMoveHasConnected=false;
			ActiveMove.Pattern="Axe";
			Specials.Start(AshShow::Art::Axe,PosXZ,FacingSign,28);
			AshAudio::Play(this, TEXT("sfx_swing_claw_1"), 0.80f);
			ActiveMove.StartupFrames=16;
			ActiveMove.RecoveryFrames=38;
			ActiveMove.Height=EAttackHeight::Overhead;
			ActiveMove.bHardKnockdown=true;
			ActiveMove.Hitbox.CenterOffset={94,103};
			ActiveMove.Hitbox.HalfExtents={88,88};
			ActiveMove.Damage=1060;
			ActiveMove.HitPushback={160,320};
		}
		if (ActiveMove.bUtility && StateFrame == ActiveMove.StartupFrames && Spec.Id==EDreamAshCharacterId::Reiju)
		{
			Beads = FMath::Min(10, Beads + 1);
		}
		if(ActiveMove.Pattern=="Vanish")
		{
			if(StateFrame==ActiveMove.ActiveFrames)VelXZ=FVector2D::ZeroVector;
			if(StateFrame>=ActiveMove.ActiveFrames)
			{
				if(Opponent && FMath::Abs(Opponent->PosXZ.X-PosXZ.X)>4.)
					FacingSign=Opponent->PosXZ.X>PosXZ.X?1:-1;
				if(PosXZ.Y>0)VelXZ.Y-=Spec.GravityPerFrame;
			}
		}
		else if(ActiveMove.Pattern=="Guillotine")
		{
			const int Beat=StateFrame-ActiveMove.StartupFrames;
			if(Beat==0)
			{
				VelXZ={VelXZ.X*.43,-440.};
				AshAudio::Play(this,TEXT("sfx_swing_claw_1"),.77f,.84f);
			}
			else if(Beat==ActiveMove.ActiveFrames)VelXZ.Y=-935.;
			else VelXZ.Y-=Spec.GravityPerFrame;
		}
		else if (ActiveMove.bPiercingStep)
		{
			VelXZ.X = IsPassing() ? FacingSign * 2400.f : 0.f;
		}
		else if (ActiveMove.bAirMove || PosXZ.Y > 0.f)
		{
			VelXZ.Y -= Spec.GravityPerFrame;
			if(ActiveMove.Pattern=="HeelDrive" && !bMoveHasConnected && StateFrame>=ActiveMove.StartupFrames)
				VelXZ.Y=-435.;
		}
		else
		{
			VelXZ.X *= 0.85f;
		}

		// R1: spawn Carmilla's Lightning Cat walker on the first active frame!
		if (ActiveMove.bSpawnsLightningCat && !bProjectileSpawnedThisMove && StateFrame == ActiveMove.StartupFrames)
		{
			bProjectileSpawnedThisMove = true;
			if (UWorld* W = GetWorld())
			{
				ADreamAshLightningCat* Cat = W->SpawnActor<ADreamAshLightningCat>(ADreamAshLightningCat::StaticClass(), GetActorLocation(), FRotator::ZeroRotator);
				if (Cat && GameModeRef)
				{
					ADreamAshFighter* Target = (GameModeRef->FighterP1.Get() == this) ? GameModeRef->FighterP2.Get() : GameModeRef->FighterP1.Get();
					GameModeRef->Familiars.Add(Cat);
					Cat->InitCat(this, Target, FacingSign, FVector2D(PosXZ.X + 70.f * FacingSign, PosXZ.Y + 30.f), GameModeRef);
				}
			}
		}

		// Spawn projectile on first active frame if move spawns one
		if(ActiveMove.Pattern=="ScatterKnife" && !bProjectileSpawnedThisMove && StateFrame==ActiveMove.StartupFrames)
		{
			bProjectileSpawnedThisMove=true;
			ThrowKnifeFan();
			VelXZ.X*=.46;
		}
		if (ActiveMove.bSpawnsProjectile && ActiveMove.Pattern!="Quake" && !bProjectileSpawnedThisMove && StateFrame == ActiveMove.StartupFrames)
		{
			bProjectileSpawnedThisMove = true;
			if (UWorld* W = GetWorld())
			{
				ADreamAshProjectile* Proj = W->SpawnActor<ADreamAshProjectile>(ADreamAshProjectile::StaticClass(), GetActorLocation(), FRotator::ZeroRotator);
				if (Proj)
				{
					const FVector2D BeforeWarp=PosXZ;
					if(ActiveMove.Pattern=="Dive" && !ActiveMove.bAirMove)
					{
						PosXZ.X=FMath::Clamp(PosXZ.X-150*FacingSign,-1020.,1020.);
						PosXZ.Y=146;
						VelXZ.Y=220;
					}
					FVector2D SpawnXZ(PosXZ.X + ActiveMove.Hitbox.CenterOffset.X * FacingSign, PosXZ.Y + ActiveMove.Hitbox.CenterOffset.Y);
					if (CurrentMoveId=="AltSuper" && ActiveMove.bAirMove)
					{
						if (ActiveMove.Pattern=="HorizonBreak")
						{
							// Aim once. The sun descends to the lane and then travels level.
							const double Run=Opponent?(Opponent->PosXZ.X-SpawnXZ.X)*FacingSign:300.;
							ActiveMove.ProjectileSpeed.Y=-ActiveMove.ProjectileSpeed.X*PosXZ.Y/FMath::Clamp(Run,110.,460.);
						}
						else SpawnXZ.Y=ActiveMove.Hitbox.CenterOffset.Y;
					}
					// The mark stays put once released. Dash out of it during the tell.
					if(Opponent && (ActiveMove.Pattern=="IvoryVerdict" || ActiveMove.Pattern=="BlackSquall"))
						SpawnXZ.X=Opponent->PosXZ.X;
					const FString CastKey = FString::Printf(TEXT("sfx_cast_magic_%d"), (AudioVariantCounter++) & 1);
					if(CurrentMoveId=="AltSuper")
					{
						static const TCHAR* Sound[]={TEXT("sfx_swing_claw_2"),TEXT("sfx_cast_magic_0"),
							TEXT("sfx_swing_mech_2"),TEXT("sfx_cast_magic_1"),TEXT("sfx_cast_magic_0"),TEXT("sfx_swing_h_2"),TEXT("sfx_swing_claw_1")};
						static constexpr float Pitch[]={.8f,.76f,.83f,1.23f,1.04f,1.14f,.78f};
						AshAudio::Play(this,Sound[int(Spec.Id)],.71f,Pitch[int(Spec.Id)]);
					}
					else if(Spec.Id==EDreamAshCharacterId::Yuriho)
						AshAudio::Play(this,ActiveMove.Pattern=="Fuma"?TEXT("sfx_swing_h_2"):TEXT("sfx_swing_l_1"),.69f,1.22f);
					else AshAudio::Play(this, *CastKey, 0.72f);
					
				Proj->InitProjectile(this, ActiveMove, FacingSign, SpawnXZ);
					if(ActiveMove.Pattern=="Plate") PlateCooldown=180;
					if(ActiveMove.Pattern=="Seal")
						PosXZ.X=FMath::Clamp(PosXZ.X+315*FacingSign,-1020.,1020.);
					if(ActiveMove.Pattern=="Seal" || (ActiveMove.Pattern=="Dive" && !ActiveMove.bAirMove))
						Specials.Connect(AshShow::Art::Blink,BeforeWarp,PosXZ,FacingSign,17);
					if (GameModeRef)
					{
						GameModeRef->RegisterProjectile(Proj);
					}
				}
			}
		}

		if (TryExecuteCancelsOrAttacks(Sample))
		{
			break;
		}

		if (!(ActiveMove.Pattern == "Quake" && !bProjectileSpawnedThisMove && PosXZ.Y > 0.5f)
			&& StateFrame >= (ActiveMove.StartupFrames + ActiveMove.ActiveFrames + ActiveMove.RecoveryFrames))
		{
			CurrentMoveId = NAME_None;
			State = (PosXZ.Y > 0.5f) ? EFighterState::Airborne : EFighterState::Idle;
			StateFrame = 0;
			if(ActiveMove.bTimedNormal)TryExecuteCancelsOrAttacks(Sample);
		}
		break;

	case EFighterState::Idle:
	case EFighterState::WalkForward:
	case EFighterState::WalkBackward:
	case EFighterState::Crouch:
	default:
		// Read the line once on the grounded button edge. Back alone stays
		// available for guard. Airborne presses never leak into a landing.
		if(Free && PosXZ.Y<=.5 && !bShield && !bConducting &&
			(Sample.PressedButtons&BTN_TrickAttack) &&
			(Sample.NumpadDir<=3 || Sample.NumpadDir==5 || Sample.NumpadDir==6) &&
			TryStartMove(Sample.NumpadDir<=3?"3H":"6M",false,true))break;
		if (TryExecuteCancelsOrAttacks(Sample))
		{
			break;
		}
		// Forward Dash (66)
		// The follow-through retains travel with neutral input, but is freely
		// interruptible by movement, attacks, guard or a jump after a clean hit.
		if(PassFrames>0 && RawDirZ==0 && (RawDirX==0 || RawDirX==PassSign) && !Sample.PressedButtons)
		{
			VelXZ.X=2400.*PassSign;
			--PassFrames;
			break;
		}
		PassFrames=0;
		if (PendingSuperChordFramesLeft > 1 && Sample.NumpadDir==6 && Spec.Id==EDreamAshCharacterId::Reiju)
		{
			VelXZ.X=0.f;
			break;
		}
		if (DetectDoubleTap(6, 12))
		{
			State = EFighterState::DashForward;
			StateFrame = 0;
			VelXZ.X = Spec.DashSpeed * FacingSign;
			break;
		}
		// Backdash (44)
		if (DetectDoubleTap(4, 12))
		{
			State = EFighterState::Backdash;
			StateFrame = 0;
			VelXZ.X = -Spec.DashSpeed * 0.82f * FacingSign;
			break;
		}
		// Jump (7, 8, 9)
		if (Sample.NumpadDir >= 7)
		{
			State = EFighterState::JumpStartup;
			StateFrame = 0;
			JumpDirX = (Sample.NumpadDir == 9) ? FacingSign : ((Sample.NumpadDir == 7) ? -FacingSign : 0);
			break;
		}
		// Crouch (1, 2, 3)
		if (Sample.NumpadDir <= 3)
		{
			if (State != EFighterState::Crouch)
			{
				StateFrame = 0;
			}
			State = EFighterState::Crouch;
			VelXZ.X = 0.f;
			break;
		}
		// Walk Forward (6) / Walk Back (4) / Idle (5)
		if (Sample.NumpadDir == 6)
		{
			if (State != EFighterState::WalkForward)
			{
				StateFrame = 0;
			}
			State = EFighterState::WalkForward;
			VelXZ.X = Spec.WalkForwardSpeed * FacingSign;
			SuperMeter = FMath::Min(10000, SuperMeter + 5);
		}
		else if (Sample.NumpadDir == 4)
		{
			if (State != EFighterState::WalkBackward)
			{
				StateFrame = 0;
			}
			State = EFighterState::WalkBackward;
			VelXZ.X = -Spec.WalkBackwardSpeed * FacingSign;
		}
		else
		{
			if (State != EFighterState::Idle)
			{
				StateFrame = 0;
			}
			State = EFighterState::Idle;
			VelXZ.X = 0.f;
		}
		break;
	}

	// Integrate 2D fighting plane kinematics (dt = 1/60s)
	if(Spec.Id==EDreamAshCharacterId::Mule)
	{
		if(State==EFighterState::DashForward || State==EFighterState::Backdash)
		{
			const double Length=State==EFighterState::DashForward ? Spec.DashFrames : Spec.BackdashFrames;
			PosXZ.Y=39.*FMath::Sin(PI*StateFrame/Length);
		}
		else if(State==EFighterState::Idle || (State==EFighterState::Attack && !ActiveMove.bAirMove)) PosXZ.Y=0;
	}
	if(IsProne())
	{
		VelXZ=FVector2D::ZeroVector;
		StunRemaining=Bound=RecoilTicks=0;
	}
	PosXZ += VelXZ * (1.f / 60.f);
	if(State==EFighterState::Attack && ActiveMove.Pattern=="Vanish" && PosXZ.Y>660.)
	{
		PosXZ.Y=660.; VelXZ.Y=0;
	}
	if(StormCarryTicks>0 && --StormCarryTicks==0) VelXZ=FVector2D::ZeroVector;
	if(bBounce && PosXZ.Y<=0 && State==EFighterState::AirHitstun)
	{
		PosXZ.Y=2; VelXZ.Y=520;
		bBounce=false;
		StunRemaining=FMath::Max(StunRemaining,20);
		AshAudio::Play(this, TEXT("sfx_knockdown"), 0.80f);
	}

	// Ground landing resolution
	if (PosXZ.Y <= 0.f)
	{
		const bool bWasInAir = (State == EFighterState::Airborne || State == EFighterState::AirDash
			|| State == EFighterState::AirBlockstun || State == EFighterState::AirHitstun
			|| (State == EFighterState::Attack && ActiveMove.bAirMove));
		PosXZ.Y = 0.f;
		VelXZ.Y = 0.f;
		AirJumpsRemaining = Spec.MaxAirJumps;
		AirDashesRemaining = Spec.MaxAirDashes;

		bUsedPhoenix=false;
		if(State==EFighterState::AirHitstun && bWasInAir)
			EmitImpact(AshImpact::Kind::Landing,{PosXZ.X,4},FacingSign,1.4f,Spec.ThemeColor);
		if(State==EFighterState::Attack && ActiveMove.Pattern=="Quake" && !bProjectileSpawnedThisMove) ReleaseQuake();
		else if(State==EFighterState::AirHitstun && bLongStun && StunRemaining>0 && !bForcedDown)
		{
			State=EFighterState::StandHitstun;
			StateFrame=0;
			VelXZ=FVector2D::ZeroVector;
		}
		else if (State == EFighterState::AirHitstun)
		{
			if(!Opponent || Opponent->HeelTick<0)
			{
				ComboCounter=ComboDamage=0;
				HitsByMove.Reset();
			}
			bComboEscapable = false;
			State = EFighterState::Knockdown;
			bSweepFall=false;
			StunRemaining=Bound=RecoilTicks=0;
			VelXZ=FVector2D::ZeroVector;
			StateFrame = 0;
			AshAudio::Play(this, TEXT("sfx_knockdown"), 0.76f);
		}
		else if(State==EFighterState::AirBlockstun)
		{
			State=EFighterState::StandBlockstun;
		}
		else if(bWasInAir && State==EFighterState::Attack && bMoveWasBlocked && ActiveMove.bTimedNormal)
		{
			// Keep the remaining commitment of a blocked air normal on landing.
			ActiveMove.bAirMove=false;
			VelXZ.X=0;
			VisualLandFrames=7;
		}
		else if(bWasInAir && State==EFighterState::Attack && (ActiveMove.Pattern=="Vanish" ||
			ActiveMove.Pattern=="Parry"))
		{
			// Preserve the counter and landing recovery. A dive ends on the floor.
			ActiveMove.bAirMove=false;
			VelXZ.X=0;
			if(ActiveMove.Pattern=="Vanish")StateFrame=FMath::Max(StateFrame,ActiveMove.ActiveFrames);
		}
		else if (bWasInAir && State==EFighterState::Attack && CurrentMoveId=="AltSuper")
		{
			// Never lose the paid projectile or skip its recovery on touchdown.
			ActiveMove.bAirMove=false;
			VelXZ.X=0;
			EmitImpact(AshImpact::Kind::Landing,{PosXZ.X,3},FacingSign,.84f,Spec.ThemeColor);
		}
		else if (bWasInAir && State==EFighterState::Attack && Spec.Id==EDreamAshCharacterId::Carmilla
			&& ActiveMove.bSpawnsProjectile && !bProjectileSpawnedThisMove)
		{
			// Preserve the committed cast through a late landing, then land on release.
			VelXZ.X=0;
		}
		else if (bWasInAir)
		{
			CurrentMoveId = NAME_None;
			State = EFighterState::Idle;
			StateFrame = 0;
			VelXZ.X = 0.f;
			VisualLandFrames = 7;
			EmitImpact(AshImpact::Kind::Landing,{PosXZ.X,3},FacingSign,.9f,Spec.ThemeColor);
		}
	}

	// Stage corner walls (-1020 .. +1020 UU)
	if (State == EFighterState::AirHitstun && bWallPending && FMath::Abs(PosXZ.X) >= 1020)
	{
		bWallPending = false;
		VelXZ = FVector2D(PosXZ.X > 0 ? -430 : 430, 640);
		StunRemaining = FMath::Max(22, StunRemaining);
		EmitImpact(AshImpact::Kind::Wall,{PosXZ.X>0?1020.:-1020.,PosXZ.Y+90},PosXZ.X>0?1:-1,1.05f,Spec.ThemeColor);
		LastCalloutText = TEXT("WALL BOUNCE");
		CalloutTimer = .7f;
	}
	PosXZ.X = FMath::Clamp(PosXZ.X, -1020.f, 1020.f);

	// Update Actor 3D Transform (X = left/right, Y = 0 plane, Z = vertical)
	SetActorLocation(FVector(PosXZ.X, 0.f, PosXZ.Y + 148.f));
	SetActorScale3D(FVector((FacingSign >= 0) ? 1.f : -1.f, 1.f, 1.f));
}

FVector2D ADreamAshFighter::MirrorFocus(const ADreamAshFighter& Rival) const
{
	// A miss still cuts the space in front of Yuriho. Never centre the
	// reflections on someone across the stage or behind her.
	const FVector2D Center=PosXZ+FVector2D(FacingSign*ActiveMove.Hitbox.CenterOffset.X,ActiveMove.Hitbox.CenterOffset.Y);
	const auto Body=Rival.GetWorldBodyHurtbox();
	if(!BoxesOverlap2D(Center,ActiveMove.Hitbox.HalfExtents,Body.CenterOffset,Body.HalfExtents))return Center;
	return Body.CenterOffset+FVector2D(0,14.);
}

void ADreamAshFighter::StepOffenseFrame(ADreamAshFighter* Opponent)
{
	if(Opponent && Spec.Id==EDreamAshCharacterId::Ludora) StrikeShadows(Opponent);
	if (!Opponent || State != EFighterState::Attack)return;
	const bool Mirror=ActiveMove.Pattern=="MirrorSlice";
	if(!Mirror && bMoveHasConnected)return;

	FBox2DFrame Hitbox;
	FStrikeList Sections;
	if (!GetActiveWorldHitbox(Hitbox,&Sections))
	{
		return;
	}

	// Print one stroke at the first live tick after pushbox separation. Both
	// endpoints and the facing belong to the stage, even through a cancel.
	if(Spec.Id==EDreamAshCharacterId::Viardic && StateFrame==ActiveMove.StartupFrames &&
		(CurrentMoveId=="5L" || CurrentMoveId=="5M"))
	{
		auto Tip=[&](int Beat)
		{
			const auto P=ViardicCels::Steel(ViardicCels::Contact(CurrentMoveId,Beat,bReverseSwipe)).Tip;
			return PosXZ+FVector2D(P.X*FacingSign,P.Y);
		};
		const bool Cut=CurrentMoveId=="5L";
		Specials.Connect(AshShow::Art::Rapier,Tip(0),Tip(ActiveMove.ActiveFrames-1),FacingSign,Cut?9:7,Cut?7:8);
	}
	if(Mirror)
	{
		const int Cut=MirrorSlice::IndexAt(StateFrame);
		if(Cut<MirrorCuts)return;
		MirrorCuts=Cut+1;
		Specials.Start(AshShow::Art::Mirror,MirrorFocus(*Opponent),FacingSign,Cut==MirrorSlice::Count-1?24:9,Cut);
		if(Cut>0 && (Cut&1))
			AshAudio::Play(this,TEXT("sfx_swing_claw_1"),Cut==MirrorSlice::Count-1?.53f:.19f,1.04f+.025f*Cut);
	}

	FDreamAshMoveDef StrikeMove = ActiveMove;
	if (ActiveMove.Pattern == "Quake" && !bProjectileSpawnedThisMove)
	{
		StrikeMove.Pattern = "QuakeDive";
		StrikeMove.Height = EAttackHeight::Air;
	}

	if(Sections.IsEmpty())Sections.Add(Hitbox);
	for(const auto& Part:Sections)
		Opponent->DamageShadows(StrikeMove,Part.CenterOffset,Part.HalfExtents,this);
	bool Parried=false;
	// Use the first actual contact for hit sparks and stop after one hit or parry.
	if (Sections.ContainsByPredicate([&](const FBox2DFrame& Part)
	{
		return Opponent->CheckAndResolveIncomingHitbox(this,StrikeMove,Part.CenterOffset,Part.HalfExtents,false,&Parried);
	}))
	{
		if(Parried)return;
		bMoveHasConnected = true;
		if(CurrentMoveId=="jH" && Spec.Moves.Contains("jHH") && !bMoveWasBlocked)
			VelXZ.Y=FMath::Max(VelXZ.Y,290.);
		if(ActiveMove.Pattern=="HeelDrive")
		{
			if(bMoveWasBlocked)
			{
				bHeelRebound=true;
				StateFrame=ActiveMove.StartupFrames+ActiveMove.ActiveFrames;
				ActiveMove.RecoveryFrames=19;
				VelXZ={-FacingSign*620.,515.};
			}
			else if(Opponent->CurrentHP>0 && Opponent->State==EFighterState::AirHitstun)
			{
				HeelTick=0;
				VelXZ=FVector2D::ZeroVector;
				AdvanceHeel(Opponent);
			}
		}
		if (ActiveMove.bBurst) FallFromBurst();
		if (ActiveMove.Pattern == "Penance")
		{
			// Safe-on-tip recoil hop on block; forward chase hop on hit to convert off ground bounce!
			VelXZ = bMoveWasBlocked ? FVector2D(-FacingSign * 260.f, 440.f) : FVector2D(FacingSign * 140.f, 360.f);
			StateFrame = ActiveMove.StartupFrames + ActiveMove.ActiveFrames;
		}
		if(!bMoveWasBlocked && (ActiveMove.bPiercingStep || ActiveMove.Pattern=="Sweep"))
		{
			if(ActiveMove.bPiercingStep)
			{
				PassFrames=FMath::Max(0,ActiveMove.StartupFrames+ActiveMove.ActiveFrames-1-StateFrame);
				PassSign=FacingSign;
			}
			ImpactPose=ActiveMove.bPiercingStep?1:2;
			if(Spec.Id==EDreamAshCharacterId::Yuriho && ImpactPose==2)SweepFollowTick=PresentationTick;
			CurrentMoveId=NAME_None;
			State=EFighterState::Idle; StateFrame=0; VelXZ=FVector2D::ZeroVector;
		}
	}
}

bool ADreamAshFighter::IsPassing() const
{
	return PassFrames>0 || (State == EFighterState::Attack && (ActiveMove.bPiercingStep || ActiveMove.Pattern=="Vanish") && StateFrame >= ActiveMove.StartupFrames
		&& StateFrame < ActiveMove.StartupFrames + ActiveMove.ActiveFrames);
}

void ADreamAshFighter::RecordProjectileContact(const FDreamAshMoveDef& Move)
{
	if (State == EFighterState::Attack && Move.CastSerial == ActiveMove.CastSerial && ActiveMove.bSpawnsProjectile)
		bMoveHasConnected = true;
}

void ADreamAshFighter::FallFromBurst()
{
	CurrentMoveId = NAME_None;
	State = CurrentHP <= 0 ? EFighterState::KO : EFighterState::AirHitstun;
	bForcedDown = true;
	StateFrame = 0;
	PosXZ.Y = FMath::Max(4., PosXZ.Y);
	VelXZ = FVector2D(-280 * FacingSign, 340);
	StunRemaining = 28;
}

bool ADreamAshFighter::EvaluateGuard(const FDreamAshMoveDef& Move, FString& OutGuardBreakReason) const
{
	if (bConducting || Move.Height == EAttackHeight::Throw) return false;
	switch (State)
	{
	case EFighterState::WalkBackward: case EFighterState::Idle: case EFighterState::Crouch:
	case EFighterState::StandBlockstun: case EFighterState::CrouchBlockstun:
	case EFighterState::Airborne: case EFighterState::AirBlockstun: break;
	default: return false;
	}
	const int32 Dir = InputRing[RingHead].NumpadDir;
	if (Dir != 1 && Dir != 4 && Dir != 7) return false;
	if (PosXZ.Y > .5) return true;
	if (Dir == 1 && (Move.Height == EAttackHeight::Overhead || Move.Height == EAttackHeight::Air))
		OutGuardBreakReason = TEXT("OVERHEAD");
	else if (Dir != 1 && Move.Height == EAttackHeight::Low)
		OutGuardBreakReason = TEXT("LOW HIT");
	return OutGuardBreakReason.IsEmpty();
}

void ADreamAshFighter::EmitImpact(AshImpact::Kind Type,FVector2D Where,int32 Outward,
	float Strength,FLinearColor Tint,float GuardOffset,bool bShot)
{
	AshImpact::Burst Event;
	Event.type=Type;
	Event.worldX=float(Where.X);
	Event.worldZ=float(Where.Y);
	Event.sign=Outward<0?-1:1;
	Event.power=FMath::Clamp(Strength,.53f,1.55f);
	Event.ink={Tint.R,Tint.G,Tint.B,1.f};
	Event.offset=GuardOffset;
	Event.projectile=bShot;
	Impacts.Add(Event);
}

// The knockback drawings lean away from the standing head box. Match the
// boot and the spark to the face on the same tick, including hitstop.
static FVector2D HeelContact(const ADreamAshFighter& Victim, int Beat)
{
	if(Victim.IsProne())return Victim.GetWorldHeadHurtbox().CenterOffset+FVector2D(0.,10.);
	const bool Reiju=Victim.Spec.Id==EDreamAshCharacterId::Reiju;
	const double Lean=Reiju ? (Beat<5?23.:54.) : 29.;
	const double Height=Reiju ? (Beat<5?213.:163.) : Victim.Spec.StandingHurtboxHalf.Y*1.81;
	return Victim.PosXZ+FVector2D(-Victim.FacingSign*Lean,Height);
}

bool ADreamAshFighter::CheckAndResolveIncomingHitbox(
	ADreamAshFighter* Attacker,
	const FDreamAshMoveDef& Move,
	FVector2D WorldBoxCenterXZ,
	FVector2D BoxHalfXZ,
	bool bIsProjectile, bool* OutParried)
{
	if(OutParried)*OutParried=false;
	if (!Attacker || Move.Pattern=="Eclipse" || bCaught || ThrowTick>=0 || IsFullyInvulnerableNow())
	{
		return false;
	}

	// A grounded strike can cash out damage, but a grab cannot latch onto a prone body.
	const bool FloorHit=IsProne();
	if (FloorHit && Move.Height==EAttackHeight::Throw) return false;
	if(Move.Pattern=="Rat" && (State==EFighterState::Knockdown || State==EFighterState::Wakeup))return false;

	// Snapshot pre-hit state for escapable-combo tracking (re-hit as stun expired, juggle with tech
	// resources left, or a blocked/covered hit all mean the defender could have gotten out).
	const int32 PreHitStun = StunRemaining;
	const int32 PreComboCount = ComboCounter;
	const EFighterState PreHitState = State;

	// Grounded throws miss airborne opponents
	if (Move.Pattern=="Chains" && PosXZ.Y>.5) return false;
	if((Move.Pattern=="Quake" || Move.Pattern=="QuakeDive") && LastWaveSerial==Move.CastSerial) return false;
	if (Move.Height == EAttackHeight::Throw && ((Move.Pattern=="Skyhook" || Move.Pattern=="Rocket") != (PosXZ.Y>.5)))
	{
		return false;
	}

	// Check Body Hurtbox & Head Hurtbox (respecting 2H Head/Air Invulnerability!)
	const FBox2DFrame BodyBox = GetWorldBodyHurtbox();
	const FBox2DFrame HeadBox = GetWorldHeadHurtbox();
	const bool bHitBody = BoxesOverlap2D(WorldBoxCenterXZ, BoxHalfXZ, BodyBox.CenterOffset, BodyBox.HalfExtents);
	const bool bHeadVulnerable = !IsHeadInvulnerableNow();
	const bool bHitHead = bHeadVulnerable && BoxesOverlap2D(WorldBoxCenterXZ, BoxHalfXZ, HeadBox.CenterOffset, HeadBox.HalfExtents);

	// Universal 2H Anti-Air rule: while Head-Invulnerable, airborne attacks (EAttackHeight::Air) whiff completely!
	if (IsHeadInvulnerableNow() && Move.Height == EAttackHeight::Air)
	{
		return false;
	}

	if (!bHitBody && !bHitHead)
	{
		return false;
	}

	// A parry requires actual contact, just like guard. Air attacks use the
	// high line. Ground anti-airs follow the same rules as other mids.
	if(State==EFighterState::Attack && ActiveMove.Pattern=="Parry" &&
		StateFrame>=ActiveMove.StartupFrames && StateFrame<ActiveMove.StartupFrames+ActiveMove.ActiveFrames &&
		Move.Height!=EAttackHeight::Throw && !Move.bUtility && Move.Damage>0)
	{
		const bool Low=CurrentMoveId=="2S1";
		const bool Match=Move.Height==EAttackHeight::Mid || Move.Height==EAttackHeight::AntiAirGround ||
			(Low ? Move.Height==EAttackHeight::Low : Move.Height==EAttackHeight::Overhead || Move.Height==EAttackHeight::Air);
		if(Match)
		{
			// End the stance on contact. The riposte is one instantaneous
			// collision, so no recovery or delayed blade can catch a late approach.
			if(OutParried)*OutParried=true;
			State=PosXZ.Y>.5?EFighterState::Airborne:Low?EFighterState::Crouch:EFighterState::Idle;
			StateFrame=0;
			CurrentMoveId=NAME_None;
			bMoveHasConnected=bMoveWasBlocked=false;
			FacingSign=Attacker->PosXZ.X<PosXZ.X?-1:1;
			ImpactPose=Low?5:4;
			if(Move.Pattern=="Quake" || Move.Pattern=="QuakeDive")LastWaveSerial=Move.CastSerial;
			const FVector2D At=PosXZ+FVector2D(51.*FacingSign,Low?78.:161.);
			Specials.Start(AshShow::Art::Rapier,At,FacingSign,10,1);
			AshAudio::Play(this,TEXT("sfx_armor_hit"),.84f,1.22f);
			if(GameModeRef)GameModeRef->AddHitstop(7);
			// A projectile is consumed. The retaliatory blade still has to
			// reach the owner. A deflected melee swing grants no hit cancels.
			if(!bIsProjectile && Move.MoveId!="LightningCat" && Attacker->State==EFighterState::Attack)
			{
				Attacker->StateFrame=Attacker->ActiveMove.StartupFrames+Attacker->ActiveMove.ActiveFrames;
				Attacker->ActiveMove.CancelMask=GC_None;
				Attacker->VelXZ.X=0;
			}
			const auto& Reply=Spec.Moves.FindChecked("Riposte");
			const auto& Box=Reply.Hitbox;
			const auto Center=PosXZ+FVector2D(FacingSign*Box.CenterOffset.X,Box.CenterOffset.Y);
			if(Attacker->CurrentHP>0 && Attacker->CheckAndResolveIncomingHitbox(this,Reply,Center,Box.HalfExtents,false))
				ImpactPose=3;
			else
				EmitImpact(AshImpact::Kind::Barrier,At,FacingSign,.78f,Spec.ThemeColor);
			LastCalloutText=ImpactPose==3?TEXT("REBUTTAL"):TEXT("PARRY"); CalloutTimer=.72f;
			return true;
		}
	}
	StormCarryTicks=PassFrames=ImpactPose=0;
	if(Move.Pattern=="Quake" || Move.Pattern=="QuakeDive") LastWaveSerial=Move.CastSerial;
	LastContact=Move.Pattern=="HeelDrive"?HeelContact(*this,0):WorldBoxCenterXZ;
	if(Move.Pattern=="Crosswind")LastContact=Attacker->PosXZ+FVector2D(98.*Attacker->FacingSign,158.);
	if(Move.Pattern=="Downpour")LastContact=Attacker->PosXZ+FVector2D(105.*Attacker->FacingSign,44.);
	using ImpactType=AshImpact::Kind;
	const float Strength=Move.MoveId=="Riposte"?.73f:FMath::Clamp(.55f+Move.Damage*.00057f,.69f,1.36f);
	const int32 Outward=bIsProjectile && FMath::Abs(WorldBoxCenterXZ.X-PosXZ.X)>10.
		? (WorldBoxCenterXZ.X>PosXZ.X?1:-1) : FacingSign;
	const FLinearColor AttackInk=Attacker->InEclipse()?FLinearColor(1,.015f,.055f):Attacker->Spec.ThemeColor;
	LockCel=SlamAge=-1;
	const bool bCurrent = !bIsProjectile || Move.CastSerial == Attacker->ActiveMove.CastSerial;
	const bool StormLink=Move.Pattern=="Bloodstorm" && !Move.bLaunches;
	const bool Mirror=Move.Pattern=="MirrorSlice";
	const int Cut=Mirror ? MirrorSlice::IndexAt(Attacker->StateFrame) : 0;
	if(Cut<0)return false;
	const bool AwardMeter=!Mirror || !Attacker->bMoveHasConnected;
	const bool Flurry=Mirror && Cut<MirrorSlice::Count-1;
	const bool SpecialContact=bIsProjectile || Move.bPiercingStep || Move.bBurst || Move.Pattern=="Phoenix"
		|| Move.Pattern=="QuakeDive" || Move.Pattern=="Penance" || Move.MoveId=="Super" || Move.Pattern=="Suplex" || Move.Pattern=="Rocket";
	auto ScatterContact=[&](FVector2D Contact,bool Deflected)
	{
		if(!SpecialContact)return;
		Attacker->Specials.Start(Deflected?AshShow::Art::Deflect:AshShow::Art::Shatter,Contact,
			Deflected?Outward:-Outward,Deflected?15:21,int(Attacker->Spec.Id),Attacker->InEclipse() || Move.MeterCost>=5000);
	};
	FString GuardBreakReason;
	if (EvaluateGuard(Move, GuardBreakReason))
	{
		if (bCurrent) Attacker->bMoveWasBlocked = true;
		if(AwardMeter)
		{
			Attacker->SuperMeter = FMath::Min(10000, Attacker->SuperMeter + Move.MeterGainOnHit / 2);
			SuperMeter = FMath::Min(10000, SuperMeter + 180);
		}

		const int32 AppliedChip = Mirror ? MirrorSlice::Damage(Move.ChipDamage,Cut) : Move.ChipDamage;
		if (AppliedChip > 0)
		{
			if(AppliedChip>0 && CurrentHP>1)ClearRites();
			CurrentHP = FMath::Max(1, CurrentHP - AppliedChip); // Classic 1 HP chip rule unless Super
		}
		StunRemaining = Flurry ? MirrorSlice::Beat[Cut+1]-MirrorSlice::Beat[Cut]+2 : Move.BlockstunFrames;
		if(!bIsProjectile && Move.PunishFrames>0)
		{
			const int Late=FMath::Clamp(Attacker->StateFrame-Move.StartupFrames,0,Move.ActiveFrames-1);
			StunRemaining=FMath::Max(1,Move.BlockstunFrames-Late);
		}
		const float PushVelX = -FacingSign * Move.BlockPushback.X * 2.1f;

		// Corner pushback transfer: if defender is in corner, push attacker back instead!
		if(Flurry) VelXZ.X=0.;
		else if (FMath::Abs(PosXZ.X) > 980.f && !bIsProjectile)
		{
			Attacker->VelXZ.X = -Attacker->FacingSign * Move.BlockPushback.X * 1.9f;
		}
		else
		{
			VelXZ.X = PushVelX;
		}

		if (PosXZ.Y > 0.5f)
		{
			State = EFighterState::AirBlockstun;
		}
		else
		{
			const int32 CurDir = InputRing[RingHead].NumpadDir;
			State = (CurDir <= 3) ? EFighterState::CrouchBlockstun : EFighterState::StandBlockstun;
		}
		StateFrame = 0;

		if (GameModeRef)
		{
			GameModeRef->AddHitstop(Flurry ? (Cut==0 ? 2 : 0) : FMath::Max(4, Move.HitstopFrames - 2));
		}
		{
			const bool bHeavyBlock = (Move.Damage >= 750 || Move.MeterCost >= 5000 || Move.BlockstunFrames >= 16);
			const FString GuardKey = FString::Printf(TEXT("%s_%d"), bHeavyBlock ? TEXT("sfx_guard_h") : TEXT("sfx_guard_l"), (AudioVariantCounter++) & 1);
			AshAudio::Play(this, *GuardKey, Flurry ? .27f : bHeavyBlock ? 0.74f : 0.64f);
		}
		HitFlashAmount = FMath::Max(HitFlashAmount, 0.3f);
		// Centre the shield on the defender, but put the white contact at the
		// incoming strike height. The two can be far apart on a low or overhead.
		const bool Low=State==EFighterState::CrouchBlockstun;
		const bool Air=State==EFighterState::AirBlockstun;
		const auto Size=Low?Spec.CrouchingHurtboxHalf:Spec.StandingHurtboxHalf;
		const double GuardZ=PosXZ.Y+Size.Y*1.065;
		const double Radius=Low?70.:Air?89.:104.;
		double Height=WorldBoxCenterXZ.Y;
		// Reiju's keys place the glove and toe above the middle of his broad
		// melee boxes. This only locates the guard flare, never the attack.
		if(!bIsProjectile && Attacker->Spec.Id==EDreamAshCharacterId::Reiju)
		{
			if(Move.MoveId=="5L" || Move.MoveId=="5H") Height=Attacker->PosXZ.Y+202;
			else if(Move.MoveId=="5M") Height=Attacker->PosXZ.Y+174;
			else if(Move.MoveId=="jH") Height=Attacker->PosXZ.Y+123;
		}
		Height=FMath::Clamp(Height,GuardZ-Radius*.83,GuardZ+Radius*.86);
		const float Offset=float(FMath::Clamp(GuardZ-Height,-.56*Radius,.62*Radius));
		const double Hand=Size.X+5-(Low?25.:38.)*FMath::Square(Offset/Radius);
		if(!Flurry)ScatterContact({PosXZ.X+Outward*Hand,Height},true);
		if(Flurry && Cut%3!=0)return true;
		EmitImpact(Low?ImpactType::LowGuard:Air?ImpactType::AirGuard:ImpactType::Guard,
			{PosXZ.X+Outward*Hand,Height},Outward,Strength,AttackInk,Offset,bIsProjectile);
		return true;
	}

	// Super Armor Check (1-hit armor for AEGIS-09 / Reiju armored moves; Throws & Supers break armor!)
	const int32 StrikeDamage=Attacker->ImpactDamage(Move.Damage);
	if (State == EFighterState::Attack && ActiveMove.bHasSuperArmor && !bArmorAbsorbedHit
		&& Move.Height != EAttackHeight::Throw && Move.MeterCost < 5000)
	{
		bArmorAbsorbedHit = true;
		ClearRites();
		CurrentHP = FMath::Max(1, CurrentHP - (StrikeDamage / 2));
		Attacker->SuperMeter = FMath::Min(10000, Attacker->SuperMeter + Move.MeterGainOnHit);
		LastCalloutText = TEXT("SUPER ARMOR!!");
		CalloutTimer = 0.9f;
		if (GameModeRef)
		{
			GameModeRef->AddHitstop(Move.HitstopFrames);
		}
		AshAudio::Play(this, TEXT("sfx_armor_hit"), 0.84f);
		HitFlashAmount = FMath::Max(HitFlashAmount, 0.5f);
		EmitImpact(ImpactType::Armor,LastContact,Outward,Strength,Spec.ThemeColor,0,bIsProjectile);
		return true;
	}

	// A real hit interrupts the flurry immediately, including its pending trails.
	if(MirrorAge()>=0)
	{
		int Keep=0;
		for(int I=0; I<Specials.count; ++I)
			if(Specials.marks[I].key.style!=AshShow::Art::Mirror)Specials.marks[Keep++]=Specials.marks[I];
		Specials.count=Keep;
	}
	// Clean Hit! Check Counter-Hit (defender was in startup/active of an attack!)
	if(Mirror)
	{
		LastContact=BodyBox.CenterOffset+FVector2D(0,14.);
		++Attacker->MirrorHits;
	}
	else if(!StormLink) ScatterContact(LastContact,false);
	const bool bCounterHit = (State == EFighterState::Attack);
	if (bCurrent) Attacker->bMoveWasBlocked = false;
	ShadowCharge=0;
	FumaStunned=false;
	if(AwardMeter)
	{
		Attacker->SuperMeter = FMath::Min(10000, Attacker->SuperMeter + Move.MeterGainOnHit);
		SuperMeter = FMath::Min(10000, SuperMeter + Move.MeterGainOnHit / 3);
	}

	++ComboCounter;
	if(PreComboCount==0) HitsByMove.Reset();
	// Count actual hits on this victim. The first hit of each move is unmodified.
	const int Repeats=HitsByMove.FindOrAdd(Move.MoveId)++;
	const double RepeatFactor=.07*Repeats;
	Attacker->L2Window=12;
	L2Window=0;
	HeelTick=-1;
	bHeelRebound=false;
	if (Attacker->Spec.Id == EDreamAshCharacterId::Reiju && Move.MoveId == "6S2")
	{
		Attacker->bUsedPassingBellInCombo = true;
	}
	if (Attacker->Spec.Id == EDreamAshCharacterId::Mule && Move.MoveId == "2H" && Attacker->LastSkyhookCastSerial != Move.CastSerial)
	{
		Attacker->LastSkyhookCastSerial = Move.CastSerial;
		++Attacker->SkyhookCountInCombo;
	}
	const bool bLightHit=(!bIsProjectile || Move.bRemote) &&
		(Move.MoveId=="5L" || Move.MoveId=="2L" || Move.MoveId=="6L" || Move.MoveId=="jL");
	if(Move.Height!=EAttackHeight::Throw && !Move.bBurst && !Move.bUtility && !Move.bSpawnsProjectile &&
		Move.MeterCost==0 && (Move.MoveId.ToString().Len()==2 || Move.MoveId=="j2H" || Move.MoveId=="jHH" || Move.MoveId=="jHHH"))
	{
		// Preserve Piston Knuckle's short recoil and the same five-tick duration.
		const bool bPiston=Attacker->Spec.Id==EDreamAshCharacterId::Mule && Move.MoveId=="5L";
		const double Distance=(bLightHit ? (bPiston ? 2.5 : 6.5) : 5.5)*(1.+RepeatFactor);
		Attacker->RecoilTicks=5;
		Attacker->RecoilStep=-Attacker->FacingSign*Distance/Attacker->RecoilTicks;
	}
	else if(Repeats>0 && Move.Height!=EAttackHeight::Throw && !Move.bUtility)
	{
		// Detached spells have no initial step. Accumulate just the repeat
		// surcharge, including any unfinished ticks from the previous pulse.
		const double Remainder=Attacker->RecoilStep*Attacker->RecoilTicks;
		Attacker->RecoilTicks=5;
		Attacker->RecoilStep=(Remainder-Attacker->FacingSign*5.5*RepeatFactor)/5.;
	}
	if (PreComboCount >= 1 && PreHitStun <= 0 && PreHitState == EFighterState::AirHitstun && !bForcedDown)
	{
		bComboEscapable = true;
	}
	// Anime fighter combo proration (minimum 20% for normals/specials, 35% floor for 50-Meter Super Distortion!)
	const float MinScale = (Move.MeterCost >= 5000) ? 0.35f : 0.20f;
	const float ComboScale = FMath::Max(MinScale, 1.0f - (ComboCounter - 1) * 0.08f);
	const float CounterMult = bCounterHit ? 1.12f : 1.0f;
	int32 FinalDmg = Move.bBurst ? Move.Damage : Move.Pattern=="Fire" ? 200 : FMath::Max(50, FMath::RoundToInt(StrikeDamage * ComboScale * CounterMult));

	if(Mirror)
	{
		if(Attacker->MirrorHits==1 || PreComboCount==0) Attacker->MirrorBudget=FinalDmg;
		FinalDmg=MirrorSlice::Damage(Attacker->MirrorBudget,Cut);
	}

	if(Repeats && FinalDmg>0)
		FinalDmg=FMath::Max(1,(FinalDmg*FMath::Max(0,100-7*Repeats)+50)/100);
	// Layered material-aware & weight-aware getting-hit impact SFX
	{
		const int32 HitVar = (AudioVariantCounter++) % 3;
		if (Move.Height == EAttackHeight::Throw)
		{
			AshAudio::Play(this, TEXT("sfx_throw_grab"), 0.84f);
		}
		else if(Flurry)
		{
			const FString Slice=FString::Printf(TEXT("sfx_hit_slash_%d"),Cut%3);
			AshAudio::Play(this,*Slice,Cut==0?.68f:.32f,1.06f+.035f*Cut);
		}
		else if (StormLink)
		{
			AshAudio::Play(this,TEXT("sfx_hit_m_1"),.46f,1.04f+.045f*FMath::Min(ComboCounter,5));
		}
		else if (Move.Pattern=="BlackSquall")
		{
			const FString KnifeHit=FString::Printf(TEXT("sfx_hit_slash_%d"),HitVar);
			AshAudio::Play(this,*KnifeHit,.75f,1.09f+.04f*HitVar);
		}
		else if (Move.MeterCost >= 5000 || Move.MoveId == "Super")
		{
			AshAudio::Play(this, TEXT("sfx_hit_super"), 0.94f);
		}
		else
		{
			const bool bMetalHit = (Spec.Id == EDreamAshCharacterId::Mule) || (Attacker->Spec.Id == EDreamAshCharacterId::Mule && Move.Damage >= 700);
			const bool bDagger = Attacker->Spec.Id == EDreamAshCharacterId::Yuriho &&
				(Move.MoveId == "5H" || Move.MoveId == "2H" || Move.MoveId == "6H" || Move.MoveId == "jH");
			const bool bSlashHit = !bIsProjectile && !bMetalHit && Move.Damage >= 500 &&
				(bDagger || Attacker->Spec.Id == EDreamAshCharacterId::Carmilla || Attacker->Spec.Id == EDreamAshCharacterId::Ludora);
			const TCHAR* HitPrefix = bMetalHit ? TEXT("sfx_hit_metal")
				: bSlashHit ? TEXT("sfx_hit_slash")
				: (Move.Damage >= 800 || Move.bLaunches || Move.bHardKnockdown) ? TEXT("sfx_hit_h")
				: (Move.Damage >= 500) ? TEXT("sfx_hit_m")
				: TEXT("sfx_hit_l");
			const float HitGain = (Move.Damage >= 800 || Move.bLaunches || Move.bHardKnockdown) ? 0.86f
				: (Move.Damage >= 500 ? 0.78f : 0.70f);
			const FString HitKey = FString::Printf(TEXT("%s_%d"), HitPrefix, HitVar);
			AshAudio::Play(this, *HitKey, HitGain);
			if (bCounterHit)
			{
				AshAudio::Play(this, TEXT("sfx_hit_counter"), 0.84f);
			}
		}
	}
	const int32 HealthTaken=FMath::Min(CurrentHP,FinalDmg);
	CurrentHP = FMath::Max(0, CurrentHP - FinalDmg);
	if(HealthTaken>0) ClearRites();
	ComboDamage += FinalDmg;
	bShield=false;
	// Guard and armor returned above. Never drain overkill, phantom damage to
	// puppets or blocked chip. Blood Drives keep their usual day/night heal.
	if(Attacker->CurrentHP>0 && HealthTaken>0)
	{
		const int32 Heal=IsBloodDrive(Move.Pattern) ? (GameModeRef && GameModeRef->IsNight()?600:300)
			: Attacker->InEclipse() ? (HealthTaken*15+50)/100 : 0;
		if(Heal>0)
		{
			Attacker->CurrentHP=FMath::Min(Attacker->Spec.MaxHP,Attacker->CurrentHP+Heal);
			if(Attacker->Spec.Id==EDreamAshCharacterId::Carmilla)
				Attacker->Specials.Start(AshShow::Art::Feed,LastContact,Attacker->FacingSign,23,0,Attacker->InEclipse());
		}
	}

	// Normal damage, scaling, meter, drain, hit confirms and projectile consumption
	// have resolved. No hitstop, stun, bind, launch, wall bounce or timer restart.
	if(FloorHit)
	{
		if(CurrentHP<=0)
		{
			if(GameModeRef && GameModeRef->IsTrainingDummyTarget(this)) CurrentHP=1;
			else
			{
				State=EFighterState::KO;
				StateFrame=0;
				KOGroundFrames=1;
				const FString KoVo = FString::Printf(TEXT("vo_ko_%s_%d"), AshDialogue::FighterKey(Spec.Id), (AudioVariantCounter++) & 1);
				AshAudio::PlayFighterVoice(this, PlayerIndex, *KoVo, 0.96f, true);
			}
		}
		HitFlashAmount=.65f;
		EmitImpact(ImpactType::Strike,LastContact,Outward,Strength*.78f,AttackInk);
		return true;
	}

	if (!GuardBreakReason.IsEmpty())
	{
		Attacker->LastCalloutText = GuardBreakReason;
		Attacker->CalloutTimer = 1.1f;
	}
	else if (bCounterHit)
	{
		Attacker->LastCalloutText = TEXT("COUNTER!!");
		Attacker->CalloutTimer = 1.1f;
	}

	CurrentMoveId = NAME_None;

	const bool bImmortalTrainingDummy = (GameModeRef && GameModeRef->IsTrainingDummyTarget(this));
	bPendingThrowKO=Move.Height==EAttackHeight::Throw && CurrentHP<=0 && !bImmortalTrainingDummy;
	if (CurrentHP <= 0 && !bImmortalTrainingDummy && !bPendingThrowKO)
	{
		State = EFighterState::KO;
		StateFrame = 0;
		VelXZ = FVector2D(-FacingSign * 420.f, 520.f);
		VisualLandFrames = 0;
		KOGroundFrames = 0;
		{
			const FString KoVo = FString::Printf(TEXT("vo_ko_%s_%d"), AshDialogue::FighterKey(Spec.Id), (AudioVariantCounter++) & 1);
			AshAudio::PlayFighterVoice(this, PlayerIndex, *KoVo, 0.96f, true);
		}
		if (GameModeRef)
		{
			GameModeRef->AddHitstop(22);
			GameModeRef->AddCameraShake(3.f);
		}
		HitFlashAmount = 1.f;
		EmitImpact(ImpactType::Finish,LastContact,Outward,1.43f,AttackInk);
		return true;
	}
	if (CurrentHP <= 0)
	{
		// Training dummy survives at 1 HP and keeps taking hitstun; the game mode refills it after the combo.
		CurrentHP = 1;
	}
	else if (!Flurry && !StormLink && HurtVoiceCooldown <= 0)
	{
		// Occasional short pain grunt ("Agh!"/"Ugh!") — never chatter during combos!
		const bool bBigHit = (bCounterHit || Move.Height == EAttackHeight::Throw || Move.MeterCost >= 5000 || Move.bLaunches || Move.bHardKnockdown);
		const bool bEligible = (ComboCounter == 1 && Move.Damage >= 520) || (bBigHit && Move.Damage >= 720);
		const float HurtChance = bBigHit ? 0.45f : 0.28f;
		if (bEligible && Stagger.FRand() < HurtChance)
		{
			const FString HurtVo = FString::Printf(TEXT("vo_hurt_%s_%d"), AshDialogue::FighterKey(Spec.Id), (AudioVariantCounter++) % 3);
			AshAudio::PlayFighterVoice(this, PlayerIndex, *HurtVo, 0.82f, false);
			HurtVoiceCooldown = 150;
		}
	}

	const int32 BonusStun = bCounterHit ? 5 : 0;
	const bool OneSecond=Move.Pattern=="Fuma" || Move.Pattern=="Bat" || Move.Pattern=="Rat";
	StunRemaining = OneSecond ? 60 : Move.HitstunFrames + (Move.Pattern=="Chains"?0:BonusStun) + (Move.bAirMove?3:0);
	Bound=Move.Pattern=="Chains"?240:0;
	bLongStun=OneSecond;
	FumaStunned=Move.Pattern=="Fuma";
	if(FumaStunned)
	{
		LastCalloutText=TEXT("STUN");
		CalloutTimer=.78f;
	}
	bBounce=Move.Height==EAttackHeight::Throw;

	bForcedDown = Move.bHardKnockdown || Move.bBurst || Move.Pattern == "QuakeDive";
	bWallPending = Move.bWallBounce;
	bSweepFall = Move.bTrickFinish || Move.Pattern == "Sweep" || (Move.Pattern == "QuakeDive" && PosXZ.Y <= 0.5f);
	if (StormLink)
	{
		// Grounded targets skid, airborne targets stay aloft. The sixth bolt
		// uses the normal Distortion launch and knockdown path below.
		State=PosXZ.Y>0.5 ? EFighterState::AirHitstun :
			(PreHitState==EFighterState::Crouch || PreHitState==EFighterState::CrouchHitstun ?
			EFighterState::CrouchHitstun : EFighterState::StandHitstun);
		StateFrame=RecoilTicks=0;
		StormCarryTicks=AshAlt::Storm::Gap;
		VelXZ=Move.HitPushback;
		HitFlashAmount=.39f;
		if(GameModeRef)
		{
			GameModeRef->AddHitstop(Move.HitstopFrames);
			GameModeRef->AddCameraShake(.48f);
		}
		return true;
	}
	if (Flurry)
	{
		// No repeated launches, meter awards, super flashes or heavy impact
		// freezes. Keep a short real stun spanning the next scheduled cut.
		StunRemaining=MirrorSlice::Beat[Cut+1]-MirrorSlice::Beat[Cut]+4;
		bForcedDown=false;
		State=PosXZ.Y>.5 ? EFighterState::AirHitstun :
			(PreHitState==EFighterState::Crouch || PreHitState==EFighterState::CrouchHitstun ?
			 EFighterState::CrouchHitstun : EFighterState::StandHitstun);
		StateFrame=0;
		VelXZ=FVector2D::ZeroVector;
		HitFlashAmount=Cut==0?.62f:.24f;
		if(GameModeRef && Cut==0)
		{
			GameModeRef->AddHitstop(2);
			GameModeRef->AddCameraShake(.82f);
		}
		return true;
	}
	if (Move.bTrickFinish || Move.Pattern == "Sweep")
	{
		State = EFighterState::Knockdown;
		VelXZ = { -FacingSign * 105., PosXZ.Y > 0 ? -180. : 0. };
		StateFrame = 0;
	}
	else if(Move.Pattern=="Downpour" || Move.Pattern=="HeelDrive")
	{
		State=EFighterState::AirHitstun;
		PosXZ.Y=FMath::Max(PosXZ.Y,2.);
		VelXZ={Move.Pattern=="Downpour"?-FacingSign*155.:0.,Move.Pattern=="Downpour"?-1450.:-1180.};
		StateFrame=0;
		bForcedDown=true;
		bBounce=bWallPending=false;
	}
	else if (Move.Pattern == "QuakeDive")
	{
		if (PosXZ.Y <= 0.5f)
		{
			// Grounded enemy hit by Reiju's diving j.D feet -> knocked down immediately!
			State = EFighterState::Knockdown;
			VelXZ = FVector2D(-FacingSign * 105.f, 0.f);
			StateFrame = 0;
		}
		else
		{
			// Airborne enemy hit by Reiju's diving j.D feet -> driven straight down to the ground!
			State = EFighterState::AirHitstun;
			StateFrame = 0;
			StunRemaining = FMath::Max(StunRemaining, 45);
			VelXZ = FVector2D(-FacingSign * 140.f, -1830.f);
		}
	}
	else if (Move.Pattern == "Penance" && PosXZ.Y > 0.5f)
	{
		// Priest David's j.R1 Penance Axe spikes airborne foes into a juicy ground bounce!
		State = EFighterState::AirHitstun;
		StateFrame = 0;
		bBounce = true;
		StunRemaining = FMath::Max(StunRemaining, 42);
		VelXZ = FVector2D(-FacingSign * 140.f, -1350.f);
	}
	else if (Move.bLaunches || Move.bHardKnockdown || Move.bWallBounce || PosXZ.Y > 0.5f)
	{
		State = EFighterState::AirHitstun;
		StateFrame = 0;
		// A light only changes horizontal momentum. Gravity continues from the
		// pre-hit vertical speed after hitstop, including during a juggle.
		const bool bKeepArc=bLightHit && PosXZ.Y>.5 && !Move.bLaunches && !Move.bHardKnockdown && !Move.bWallBounce;
		double LaunchZ = (Move.HitPushback.Y > 10.) ? Move.HitPushback.Y : 440.;
		if(Move.Pattern=="Guillotine")LaunchZ=Move.HitPushback.Y;
		if(bKeepArc || Move.Pattern=="Fuma")LaunchZ=VelXZ.Y;
		// Keep the next cut at blade height while the attacker rises into the link.
		if(Move.MoveId=="jH" && Attacker->Spec.Moves.Contains("jHH"))LaunchZ=125.;
		if(Move.Pattern=="Crosswind")LaunchZ=45.;
		const double Push=Move.HitPushback.X+(Move.MoveId=="6H"?85.*Repeats:0.);
		VelXZ = FVector2D(-FacingSign * Push, LaunchZ);
		
		if(bBounce)
		{
			bBounce=false;
			bCaught=true;
			Attacker->ThrowTick=0;
			Attacker->GrabStart=Attacker->PosXZ;
			Attacker->VictimStart=PosXZ;
			Attacker->bSkySlam=Move.Pattern=="Skyhook";
			Attacker->PoseCaptive(this);
			VelXZ=Attacker->VelXZ=FVector2D::ZeroVector;
			StunRemaining=36;
		}
		if(PosXZ.Y<=0 && !bCaught)
		{
			PosXZ.Y = 4.f;
		}
		// Wall-bounce check near corner!
	}
	else
	{
		State = (State == EFighterState::Crouch) ? EFighterState::CrouchHitstun : EFighterState::StandHitstun;
		StateFrame = 0;
		if (FMath::Abs(PosXZ.X) > 980.f && !bIsProjectile)
		{
			Attacker->VelXZ.X = -Attacker->FacingSign * Move.HitPushback.X * 1.6f;
		}
		else
		{
			VelXZ.X = -FacingSign * Move.HitPushback.X * 2.0f;
		}
	}

	if(FumaStunned && PosXZ.Y<=.5) VelXZ=FVector2D::ZeroVector;
	if (GameModeRef)
	{
		GameModeRef->AddHitstop(Move.HitstopFrames + (bCounterHit ? 4 : 0));
		GameModeRef->AddCameraShake(FMath::Clamp(float(Move.Damage) / 260.f, 0.5f, 2.2f) * (Move.MeterCost >= 5000 ? 1.8f : 1.f));
	}
	HitFlashAmount = 0.9f;
	const auto Style=Move.Height==EAttackHeight::Throw ? ImpactType::Grip :
		(bCounterHit || !GuardBreakReason.IsEmpty()) ? ImpactType::Counter : ImpactType::Strike;
	if(!Mirror) EmitImpact(Style,LastContact,Outward,Move.Pattern=="HeelDrive"?.52f:Strength,AttackInk,0,bIsProjectile);
	return true;
}

static int32 PickCueAt(const TArray<int32>& Seq, int32 PhaseFrame, int32 PhaseLen)
{
	if (Seq.Num() <= 0)
	{
		return -1;
	}
	const int32 Idx = FMath::Clamp((FMath::Max(0, PhaseFrame) * Seq.Num()) / FMath::Max(1, PhaseLen), 0, Seq.Num() - 1);
	return Seq[Idx];
}

// Maps an attack's 60Hz state frame onto curated frame indices of Carmilla's painted keys.
static int32 ResolveCarmillaAttackFrame(const FString& AnimKey, const FDreamAshMoveDef& Move, int32 SF, int32 TotalFrames)
{
	struct FPhaseCues
	{
		const TCHAR* Key;
		TArray<int32> Startup;
		TArray<int32> Active;
		TArray<int32> Recovery;
	};
	static const TArray<FPhaseCues> Tables = {
		{ TEXT("5L"), { 0,1 }, { 2 }, { 3,3,1,0 } },
		{ TEXT("5M"), { 0,1 }, { 2 }, { 2,3,3,0 } },
		{ TEXT("5H"), { 0,1 }, { 2 }, { 2,3,3,0 } },
		{ TEXT("wing"), { 0,1 }, { 2 }, { 2,3,3,0 } },
		{ TEXT("heel"), { 0,1,1 }, { 2 }, { 2,3,0 } },
		{ TEXT("trip"), { 0,1 }, { 2 }, { 2,1,0 } },
		{ TEXT("sting"), { 0 }, { 1 }, { 0 } },
		{ TEXT("2H"), { 0,1 }, { 2 }, { 2,3,3 } },
		{ TEXT("jL"), { 0,1 }, { 2 }, { 3,3,1,0 } },
		{ TEXT("jM"), { 0,1 }, { 2 }, { 2,3,3 } },
		{ TEXT("jH"), { 0,1 }, { 2 }, { 2,3,3 } },
		{ TEXT("S1_triangle"), { 0,1 }, { 2 }, { 2,3,3,0 } },
		{ TEXT("beckon"), { 0,1 }, { 2 }, { 2,3,3,0 } },
		{ TEXT("Super"), { 0,1 }, { 2 }, { 3 } },
	};

	for (const FPhaseCues& Table : Tables)
	{
		if (AnimKey != Table.Key)
		{
			continue;
		}
		int32 Cued;
		if (SF < Move.StartupFrames)
		{
			Cued = PickCueAt(Table.Startup, SF, Move.StartupFrames);
		}
		else if (SF < Move.StartupFrames + Move.ActiveFrames)
		{
			Cued = PickCueAt(Table.Active, SF - Move.StartupFrames, Move.ActiveFrames);
		}
		else
		{
			Cued = PickCueAt(Table.Recovery, SF - Move.StartupFrames - Move.ActiveFrames, Move.RecoveryFrames);
		}
		return FMath::Clamp(Cued, 0, FMath::Max(0, TotalFrames - 1));
	}
	return -1;
}

#include "ReijuCels.h"
#include "RosterCels.h"
// The eclipse opens behind the actor, below both fighters in the draw
// order. Its scale never propagates to her sprite, attachments or hitboxes.
void ADreamAshFighter::RefreshMantle(UDreamAshSpriteCache* Cache)
{
	if(!InEclipse() || bCaught || State==EFighterState::Knockdown || State==EFighterState::Wakeup)
	{
		Mantle->SetVisibility(false);
		Crown.last=-1;
		return;
	}
	const int Age=EclipseDuration-EclipseFrames;
	// The texture cache measures the opaque edge once during decoding.
	// Use that registration for attacks, jumps and guards as well as crouch.
	float Top=226;
	int X0,Y0,X1,Y1;
	if(LastShownTex && Cache->GetOpaqueBoundsPx(LastShownTex.Get(),X0,Y0,X1,Y1))
		Top=FMath::Clamp(float(LastShownSizeUU.Y)*(AshFighterArt::FloorFraction-float(Y0)/LastShownTex->GetSizeY()),124.f,249.f);
	float Center=-6.f;
	if(State==EFighterState::DashForward)Center=22.f;
	else if(State==EFighterState::Backdash)Center=-30.f;
	else if(State==EFighterState::Crouch || State==EFighterState::CrouchHitstun)Center=29.f;
	else if(LastShownAnim==TEXT("beckon") || LastShownAnim==TEXT("sting") || LastShownAnim==TEXT("trip"))Center=24.f;
	else if(LastShownAnim==TEXT("wing"))Center=16.f;
	else if(LastShownAnim==TEXT("S1_triangle") && LastShownFrameIdx>=2)Center=8.f;
	else if(LastShownAnim==TEXT("reap"))Center=-12.f;
	else if(LastShownAnim==TEXT("walk_fwd"))Center=-9.f;
	Crown.Pose(Age,Top,Center);
	Mantle->Pose(SpriteComp,float(Age),float(EclipseFrames),FMath::Clamp(float(VelXZ.X*FacingSign/1100.),-1.f,1.f),
		Crown.fold.position,State==EFighterState::Attack);
}

void ADreamAshFighter::RefreshVisualSprite()
{
	UDreamAshSpriteCache* Cache = UDreamAshSpriteCache::Get(this);
	if (!Cache)
	{
		return;
	}

	// Hit-flash decay on the 60Hz deterministic step; hitstop freezes the sim, so the flash holds
	// at its peak through the impact freeze like real fighting-game hit sparks.
	HitFlashAmount = FMath::Max(0.f, HitFlashAmount - 0.1f);

	const int StrideDir=State==EFighterState::WalkForward?1:State==EFighterState::WalkBackward?-1:0;
	if(Spec.Id==EDreamAshCharacterId::Yuriho)
        QuietStep.Advance(PresentationTick,PosXZ.X,FacingSign,StrideDir,State==EFighterState::Idle);
    else
        Footwork.Advance(int(Spec.Id),PresentationTick,PosXZ.X,FacingSign,StrideDir,State==EFighterState::Idle);
	Posture.Advance(PresentationTick,State==EFighterState::Crouch,State==EFighterState::Idle && !Recall && !bConducting);
	FString AnimKey = TEXT("idle");
	int32 FrameIdx = 0;

	if(Spec.Id==EDreamAshCharacterId::Viardic)
	{
		SwordMotion.Advance(PresentationTick,FacingSign,StrideDir!=0,State==EFighterState::Idle,
			State==EFighterState::DashForward || State==EFighterState::Backdash,ImpactPose,Footwork.phase);
		const auto Drawing=ViardicCels::Select(*this,GameModeRef);
		AnimKey=Drawing.Sheet; FrameIdx=Drawing.Index;
	}
	else if(State==EFighterState::Attack && CurrentMoveId=="AltSuper")
	{
		// Time each release drawing to the same simulation tick as its projectile.
		const int D=StateFrame-ActiveMove.StartupFrames;
		AnimKey=ActiveMove.AnimKey;
		using Id=EDreamAshCharacterId;
		if(ActiveMove.bAirMove)
		{
			switch(Spec.Id)
			{
			case Id::Carmilla:
				AnimKey=TEXT("nocturne");FrameIdx=D<-3?0:D<0?1:D<8?2:3;
				break;
			case Id::Reiju:
				AnimKey=TEXT("air");FrameIdx=D<-8?0:D<-5?2:D<-2?5:D<0?6:D<8?7:D<13?5:0;
				break;
			case Id::Mule:
				if(D<-10){AnimKey=TEXT("base");FrameIdx=5;}
				else {AnimKey=TEXT("hit");FrameIdx=D<0?6:7;}
				break;
			case Id::Ludora:
				AnimKey=TEXT("plunge");FrameIdx=D<-6?0:D<0?1:D<8?2:3;
				break;
			case Id::David:
				if(D<-4 || D>=10){AnimKey=TEXT("base");FrameIdx=D<0?5:6;}
				else {AnimKey=TEXT("hit");FrameIdx=D<0?11:9;}
				break;
			case Id::Yuriho:
				SweepFollowTick=-100;
				AnimKey=TEXT("aircast");FrameIdx=D<-7?0:D<-4?1:D<6?2:3;
				if(D>=-4 && D<0){AnimKey=TEXT("rain");FrameIdx=1;}
				break;
			}
		}
		else switch(Spec.Id)
		{
		case Id::Carmilla:
			FrameIdx=D<-4?0:D<0?1:D<6?2:D<14?3:0;
			break;
		case Id::Reiju:
			if(D>=7){ AnimKey=TEXT("sun");FrameIdx=D<12?5:D<17?6:7; }
			else FrameIdx=D<-9?0:D<-6?1:D<-3?2:D<0?4:5;
			if(D>=22){AnimKey=TEXT("cast");FrameIdx=0;}
			break;
		case Id::Mule:
			// Bring both fists above the helmet, hammer down, then uncoil.
			if(D<-11)FrameIdx=4;
			else if(D<-7)FrameIdx=8;
			else if(D<14){AnimKey=TEXT("hit");FrameIdx=D<0?6:D<9?7:8;}
			else FrameIdx=D<18?6:D<22?4:0;
			break;
		case Id::Ludora:
			FrameIdx=D<-7?4:D<-4?6:D<0?5:D<6?7:D<11?6:D<16?5:D<19?4:0;
			break;
		case Id::David:
			FrameIdx=D<-5?4:D<0?5:D<7?11:D<13?10:D<18?5:D<22?4:0;
			break;
		case Id::Yuriho:
			SweepFollowTick=-100;
			if(D<-6){ AnimKey=TEXT("pivot");FrameIdx=D<-8?0:1; }
			else if(D<9)FrameIdx=D<-4?0:D<-2?1:D<0?2:3;
			else if(D<17){ AnimKey=TEXT("stop");FrameIdx=D<12?0:D<15?1:2; }
			else { AnimKey=TEXT("fold");FrameIdx=FMath::Min((D-17)/2,3); }
			break;
		}
	}
	else if(Spec.Id==EDreamAshCharacterId::Yuriho)
	{
		if(State!=EFighterState::Idle)SweepFollowTick=-100;
		YurihoCels::Select(*this,GameModeRef,AnimKey,FrameIdx);
	}
	else if (Spec.FolderKey == TEXT("carmilla"))
	{
		switch (State)
		{
		case EFighterState::Idle:
			{
				bool bWinPose = false;
				bool bIntroPose = false;
				if (GameModeRef && GameModeRef->GetRoundTransitionFrames() > 0)
				{
					const ADreamAshFighter* Opp = (GameModeRef->FighterP1.Get() == this) ? GameModeRef->FighterP2.Get() : GameModeRef->FighterP1.Get();
					if (Opp)
					{
						const float MyPct = float(CurrentHP) / float(FMath::Max(1, Spec.MaxHP));
						const float OppPct = float(Opp->CurrentHP) / float(FMath::Max(1, Opp->Spec.MaxHP));
						if (Opp->State == EFighterState::KO && CurrentHP > 0)
						{
							bWinPose = true;
						}
						else if (Opp->CurrentHP > 0 && CurrentHP > 0 && MyPct > OppPct + 0.001f)
						{
							bWinPose = true;
						}
						else if (MyPct >= 1.f && OppPct >= 1.f)
						{
							bIntroPose = true;
						}
					}
				}
				if (bWinPose)
				{
					AnimKey = TEXT("win");
					const int Remaining=GameModeRef->GetRoundTransitionFrames();
					FrameIdx=Remaining>97?0:Remaining>79?1:2;
				}
				else if (bIntroPose)
				{
					AnimKey = TEXT("intro");
					const int Remaining=GameModeRef->GetRoundTransitionFrames();
					FrameIdx=Remaining>40?0:Remaining>30?1:Remaining>15?2:3;
				}
				else if (VisualLandFrames > 0)
				{
					AnimKey = TEXT("jump");
					FrameIdx = 4; // jump_land
				}
				else
				{
					AnimKey = TEXT("idle");
					FrameIdx=ScarletCels::Idle(StateFrame);
				}
			}
			break;
		case EFighterState::WalkForward:
		case EFighterState::WalkBackward:
			AnimKey = TEXT("walk_fwd");
			FrameIdx=Footwork.index;
			break;
		case EFighterState::Crouch:
			AnimKey = TEXT("crouch");
			FrameIdx = (StateFrame <= 2) ? 0 : 1;
			break;
		case EFighterState::StandBlockstun:
			AnimKey = TEXT("block_stand");
			break;
		case EFighterState::CrouchBlockstun:
			AnimKey = TEXT("block_crouch");
			break;
		case EFighterState::AirBlockstun:
			AnimKey=TEXT("block_air");
			FrameIdx=StateFrame<5?1:0;
			break;
		case EFighterState::JumpStartup:
			AnimKey = TEXT("jump");
			FrameIdx = 0; // jump_squat
			break;
		case EFighterState::Airborne:
			AnimKey = TEXT("jump");
			FrameIdx = (VelXZ.Y > 180.f) ? 1 : ((VelXZ.Y < -180.f) ? 3 : 2); // rise / air_idle / fall
			break;
		case EFighterState::DashForward:
			AnimKey = TEXT("dash_fwd");
			FrameIdx = (StateFrame < 4) ? 0 : 1;
			break;
		case EFighterState::Backdash:
			AnimKey = TEXT("dash_back");
			FrameIdx = (StateFrame < 4) ? 0 : 1;
			break;
		case EFighterState::AirDash:
			AnimKey = bAirDashBackward ? TEXT("air_dash_back") : TEXT("air_dash");
			FrameIdx = (StateFrame < 4) ? 0 : 1;
			break;
		case EFighterState::StandHitstun:
		case EFighterState::CrouchHitstun:
			AnimKey=TEXT("hit");
			FrameIdx=State==EFighterState::CrouchHitstun ? 1 : (StateFrame<5 ? 2:0);
			break;
		case EFighterState::AirHitstun:
			AnimKey=TEXT("hit");
			FrameIdx=StateFrame<4?2:3;
			break;
		case EFighterState::Knockdown:
			AnimKey=TEXT("getup");
			FrameIdx=0;
			break;
		case EFighterState::Wakeup:
			AnimKey=TEXT("getup");
			FrameIdx=StateFrame<2?1:StateFrame<5?2:3;
			break;
		case EFighterState::KO:
			AnimKey=TEXT("ko");
			FrameIdx=KOGroundFrames>0 ? 2 : (StateFrame<5?0:1);
			break;
		case EFighterState::Attack:
			{
				AnimKey = ActiveMove.AnimKey;
				if(AnimKey==TEXT("nocturne") || (ActiveMove.Pattern=="Dive" && bProjectileSpawnedThisMove))
				{
					AnimKey=TEXT("nocturne");
					const int Contact=ActiveMove.StartupFrames;
					if(StateFrame>=Contact+13) { AnimKey=TEXT("jump"); FrameIdx=PosXZ.Y>60?2:3; }
					else FrameIdx=StateFrame<Contact-1?0:StateFrame<Contact+6?(ActiveMove.Pattern=="Dive"?2:1):3;
					break;
				}
				if(CurrentMoveId=="Super" && GameModeRef && GameModeRef->SuperFlashFramesRemaining>0)
				{
					AnimKey=TEXT("Super");
					FrameIdx=GameModeRef->SuperFlashFramesRemaining>15?0:GameModeRef->SuperFlashFramesRemaining>6?1:2;
					break;
				}
				if(CurrentMoveId=="6M")
				{
					// 6-beat dynamic pixie leap-into-guillotine-heel windup across 25 frames (zero frozen hold!)
					if (StateFrame < ActiveMove.StartupFrames)
					{
						if (StateFrame < 4)       { AnimKey = TEXT("jump"); FrameIdx = 0; }
						else if (StateFrame < 8)  { AnimKey = TEXT("heel"); FrameIdx = 0; }
						else if (StateFrame < 13) { AnimKey = TEXT("jM");   FrameIdx = 0; }
						else if (StateFrame < 18) { AnimKey = TEXT("jM");   FrameIdx = 1; }
						else if (StateFrame < 22) { AnimKey = TEXT("heel"); FrameIdx = 1; }
						else                      { AnimKey = TEXT("jH");   FrameIdx = 1; }
						break;
					}
					AnimKey=TEXT("heel");
				}
				if(CurrentMoveId=="2M") AnimKey=TEXT("trip");
				if(CurrentMoveId=="2L") AnimKey=TEXT("sting");
				if(CurrentMoveId=="6H") AnimKey=TEXT("wing");
				if(CurrentMoveId=="jL") AnimKey=TEXT("jL");
				if(ActiveMove.Pattern=="Rat" || ActiveMove.Pattern=="Cat") AnimKey=TEXT("beckon");
				const int32 TotalAnimFrames = FMath::Max(1, Cache->GetAnimFrameCount(Spec.FolderKey, AnimKey));
				const bool bInRecovery = StateFrame >= ActiveMove.StartupFrames + ActiveMove.ActiveFrames;
				const int32 Cued = ResolveCarmillaAttackFrame(AnimKey, ActiveMove, StateFrame, TotalAnimFrames);
				if (Cued >= 0)
				{
					FrameIdx=Cued;
				}
				else if (StateFrame < ActiveMove.StartupFrames)
				{
					FrameIdx = 0;
				}
				else if (!bInRecovery)
				{
					FrameIdx = FMath::Clamp(1 + ((StateFrame - ActiveMove.StartupFrames) % FMath::Max(1, TotalAnimFrames - 2)), 0, TotalAnimFrames - 1);
				}
				else
				{
					FrameIdx = TotalAnimFrames - 1;
				}
			}
			break;
		default:
			AnimKey = TEXT("idle");
			FrameIdx = 0;
			break;
		}
	}
	else if (Spec.Id == EDreamAshCharacterId::Reiju)
	{
		ReijuCels::Select(*this, AnimKey, FrameIdx);
		if (GameModeRef && GameModeRef->SuperFlashFramesRemaining>0 && CurrentMoveId=="Super")
		{
			AnimKey = TEXT("sun");
			FrameIdx = FMath::Min(2,(24-GameModeRef->SuperFlashFramesRemaining)/8);
		}
	}
	else
	{
		RosterCels::Select(*this,AnimKey,FrameIdx);
		const bool Settle=AnimKey==TEXT("skill") && FrameIdx==0;
		if (Spec.Id==EDreamAshCharacterId::Ludora && (AnimKey==TEXT("idle") || Settle))
		{
			const int32 N=Cache->GetAnimFrameCount(Spec.FolderKey,TEXT("silk"));
			if (N>1)
			{
				AnimKey=TEXT("silk");
				const int32 Elapsed=StateFrame>=DanceOrigin ? StateFrame-DanceOrigin : StateFrame;
				// Release into the last beats of the approved 60-FPS silk idle before the wrap.
				const int32 Remaining=ActiveMove.StartupFrames+ActiveMove.ActiveFrames+ActiveMove.RecoveryFrames-StateFrame;
				const int32 Beat=Settle?60-FMath::Clamp(Remaining,1,5):Elapsed%60;
				FrameIdx=Beat*N/60;
			}
		}
	}

	const bool StandardCels=Spec.Id!=EDreamAshCharacterId::Viardic && Spec.Id!=EDreamAshCharacterId::Yuriho;
	const bool Swept=StandardCels && bSweepFall && State==EFighterState::Knockdown && StateFrame<SweepFallTicks;
	if(Swept && Spec.Id!=EDreamAshCharacterId::Yuriho)
	{
		if(Spec.Id==EDreamAshCharacterId::Carmilla){AnimKey=TEXT("hit"); FrameIdx=StateFrame<4?0:2;}
		else if(Spec.Id==EDreamAshCharacterId::Reiju)
		{
			const int Cel=ReijuCels::recoil[StateFrame<4?1:2];
			AnimKey=ReijuCels::Sheets[Cel/8];FrameIdx=Cel%8;
		}
		else {AnimKey=TEXT("base");FrameIdx=StateFrame<4?9:10;}
	}
	if(ImpactPose==1 || (PassFrames>0 && State==EFighterState::Idle))
	{
		AnimKey=ReijuCels::Sheets[8];FrameIdx=ImpactPose==1?2:4;
	}
	if(Spec.Id==EDreamAshCharacterId::David)
	{
		if(State==EFighterState::Crouch || State==EFighterState::CrouchBlockstun)
		{ AnimKey=TEXT("matins"); FrameIdx=0; }
		else if(State==EFighterState::Attack && (CurrentMoveId=="2L" || CurrentMoveId=="2M"))
		{
			AnimKey=TEXT("matins");
			const int Contact=StateFrame-ActiveMove.StartupFrames;
			FrameIdx=CurrentMoveId=="2L" ? (Contact>=-1 && Contact<5 ? 1:0):
				(Contact<-5 || Contact>=10?0:Contact<0 || Contact>=5?2:3);
		}
	}
	if(State==EFighterState::Attack && ActiveMove.Pattern=="Quake")
	{
		AnimKey=TEXT("ember");
		FrameIdx=bProjectileSpawnedThisMove ? 2 : StateFrame<3 ? 0:1;
	}
	if(State==EFighterState::Attack && ActiveMove.Pattern=="Phoenix")
	{
		AnimKey=TEXT("ember");FrameIdx=StateFrame<4 || StateFrame>20?0:3;
	}
	if(State==EFighterState::Attack && ActiveMove.Pattern=="Rocket")
	{
		AnimKey=TEXT("rocket");
		FrameIdx=ThrowTick>=0?(ThrowTick<8?1:2):bMoveHasConnected?3:0;
	}
	if(State==EFighterState::Attack && ActiveMove.Pattern=="Plate")
	{
		AnimKey=TEXT("skill");FrameIdx=StateFrame<6?4:StateFrame<18?5:0;
	}
	if(StandardCels) AshExposure::Select(*this,GameModeRef?GameModeRef->SuperFlashFramesRemaining:0,AnimKey,FrameIdx);
	if(StandardCels && (ImpactPose==2 || (State==EFighterState::Attack && CurrentMoveId=="3H")))
	{
		AnimKey=TEXT("reap");
		if (ImpactPose==2) FrameIdx=2;
		else if (ActiveMove.bTrickFeint) FrameIdx=StateFrame<6?0:StateFrame<TrickSwitchFrame-3?1:2;
		else
		{
			const int32 Contact = StateFrame - ActiveMove.StartupFrames;
			FrameIdx = Contact < -4 ? 0 : Contact < 0 ? 1 : Contact < ActiveMove.ActiveFrames ? 2 : 3;
		}
	}
	// Reuse each fighter's landing drawings during grounded recovery.
	// The block clock continues even if the fighter lands on the first active tick.
	if(State==EFighterState::Attack && bMoveWasBlocked && ActiveMove.bTimedNormal &&
		!ActiveMove.bAirMove && ActiveMove.Height==EAttackHeight::Air)
	{
		const int Left=ActiveMove.StartupFrames+ActiveMove.ActiveFrames+ActiveMove.RecoveryFrames-StateFrame;
		const bool Settle=Left<=3;
		switch(Spec.Id)
		{
		case EDreamAshCharacterId::Viardic:
			AnimKey=Settle?TEXT("poise"):TEXT("rush"); FrameIdx=Settle?2:0; break;
		case EDreamAshCharacterId::Carmilla:
			AnimKey=Settle?TEXT("idle"):TEXT("jump"); FrameIdx=Settle?0:4; break;
		case EDreamAshCharacterId::Reiju:
			AnimKey=Settle?TEXT("strike"):TEXT("motion"); FrameIdx=Settle?0:4; break;
		case EDreamAshCharacterId::Yuriho:
			AnimKey=Settle?TEXT("fold"):TEXT("jump"); FrameIdx=Settle?3-Left:Left>6?6:7; break;
		case EDreamAshCharacterId::Ludora:
			AnimKey=Settle?TEXT("silk"):TEXT("flight"); FrameIdx=Settle?60-Left:0; break;
		default:
			AnimKey=Settle?TEXT("idle"):TEXT("base"); FrameIdx=Settle?0:4; break;
		}
	}
	// Pose both halves of a throw in the same facing, even on the side-switch tick.
	if(State==EFighterState::Attack)
	{
		const int Q=StateFrame-ActiveMove.StartupFrames;
		if(ActiveMove.Pattern=="HeelDrive")
		{
			if(bHeelRebound)
			{
				AnimKey=TEXT("rebound");
				const int T=Q-ActiveMove.ActiveFrames;
				FrameIdx=T<5?0:T<10?1:T<17?2:3;
			}
			else if(HeelTick>=0)
			{
				AnimKey=TEXT("pursuit");
				FrameIdx=HeelTick<=1?1:HeelTick<=3?3:HeelTick<8?2:3;
			}
			else if(Q<0) {AnimKey=TEXT("pursuit");FrameIdx=0;}
			else {AnimKey=TEXT("jH");FrameIdx=Q<ActiveMove.ActiveFrames?2:3;}
		}
		if(ActiveMove.Pattern=="Crosswind" || ActiveMove.Pattern=="Downpour")
		{
			AnimKey=TEXT("pursuit");
			FrameIdx=(ActiveMove.Pattern=="Downpour"?2:0)+(Q>=0?1:0);
			if(Q>=ActiveMove.ActiveFrames+3){AnimKey=TEXT("jump"); FrameIdx=5;}
		}
		if(ActiveMove.bTrickFeint && StateFrame>=TrickSwitchFrame-4)
		{
			if(CurrentMoveId=="3H" && Spec.Id==EDreamAshCharacterId::Yuriho){AnimKey=TEXT("h3");FrameIdx=4;}
			if(CurrentMoveId=="3H" && Spec.Id==EDreamAshCharacterId::Viardic){AnimKey=TEXT("low");FrameIdx=1;}
			if(CurrentMoveId=="6M" && Spec.Id==EDreamAshCharacterId::Carmilla){AnimKey=TEXT("heel");FrameIdx=1;}
		}
	}
	SetActorScale3D(FVector(FacingSign,1.,1.));
	const bool Held=bCaught && LockCel>=0;
	const bool Released=SlamAge>=0 && (State==EFighterState::AirHitstun || State==EFighterState::KO);
	const bool React=Held || Released;
	if(React)
	{
		AnimKey=TEXT("held");
		if(Held) FrameIdx=LockCel;
		else if(SlamAge==0) FrameIdx=bDiveImpact?6:5; // hitstop holds first contact
		else if(SlamAge<4 || (State==EFighterState::KO && PosXZ.Y<6)) FrameIdx=6;
		else if(SlamAge<15 || VelXZ.Y>0) FrameIdx=7;
		else FrameIdx=PosXZ.Y>32 ? 2:6;
	}
	const bool Turn=ReleaseTicks>9 && ActiveMove.Pattern!="Rocket";
	const double Mirror=React?double(LockFacing*FacingSign):(Turn?-1.:1.);
	const double SweepTilt=Swept?FMath::SmoothStep(0.,double(SweepFallTicks),double(StateFrame)):0.;
	// The second rocket drawing already points head-first. Compensate for
	// its built-in rotation where the folded pose opens into the dive.
	double BootPitch=0.;
	if(ThrowTick>=0 && ActiveMove.Pattern=="Rocket")
	{
		const double T=ThrowTick;
		if(T<8) BootPitch=-48.*FMath::SmoothStep(3.,8.,T);
		else BootPitch=31.-27.*FMath::SmoothStep(7.,16.,T);
	}
	const double Angle=Held?LockPitch:Released && FrameIdx==7 ? FMath::Lerp(-9.,8.,FMath::SmoothStep(4.,15.,double(SlamAge))) : SweepTilt*78.+BootPitch;
	double CelScale=1.;
	if(Spec.Id==EDreamAshCharacterId::Carmilla && State==EFighterState::Attack && !React)
	{
		if(CurrentMoveId=="6M")
		{
			if(AnimKey==TEXT("heel")) CelScale=1.045;
			if(AnimKey==TEXT("jM") || AnimKey==TEXT("jH")) CelScale=1.095;
		}
		if(CurrentMoveId=="6H" && AnimKey==TEXT("wing")) CelScale=FrameIdx==2?.90:.94;
	}
	SpriteComp->SetRelativeScale3D(FVector(Mirror*CelScale,1.,CelScale));
	SpriteComp->SetRelativeRotation(FRotator(Angle*Mirror,0,0));
	SpriteComp->SetTranslucentSortPriority(React?14:(PlayerIndex==0?12:10));

	// A cut from the exact same foreground gauntlet follows the body transform.
	// Depth also works with masked materials, for which sort priority is ignored.
	const bool Clasp=ThrowTick>=0 && Spec.Id==EDreamAshCharacterId::Mule;
	const bool Follow=ReleaseTicks>12 && State==EFighterState::Attack;
	int32 Arm=-1;
	if(Clasp || Follow)
	{
		if(AnimKey==TEXT("yoke")) Arm=12+FrameIdx;
		if(AnimKey==TEXT("bridge") && FrameIdx>=2 && FrameIdx<=6) Arm=FrameIdx-2;
		if(AnimKey==TEXT("catch") && FrameIdx>=1 && FrameIdx<=4) Arm=FrameIdx+4;
		if(AnimKey==TEXT("rocket") && FrameIdx>=1 && FrameIdx<=3) Arm=FrameIdx+8;
	}
	if(Arm>=0) NearGauntlet->SetSprite(Cache->GetCharacterFrameSprite(Spec.FolderKey,TEXT("clasp"),Arm));
	NearGauntlet->SetVisibility(Arm>=0);
	if (UPaperSprite* NewSprite = Cache->GetCharacterFrameSprite(Spec.FolderKey, AnimKey, FrameIdx))
	{
		UTexture2D* ShownTex = NewSprite->GetBakedTexture();
		LastShownAnim = AnimKey;
		LastShownFrameIdx = FrameIdx;
		LastShownTexPath = ShownTex ? ShownTex->GetPathName() : TEXT("none");
		LastShownTex = ShownTex;

		if (ShownTex)
		{
			const float PPU = FMath::Max(1.f, NewSprite->GetPixelsPerUnrealUnit());
			LastShownSizeUU = FVector2D(float(ShownTex->GetSizeX()) / PPU, float(ShownTex->GetSizeY()) / PPU);
		}

		SpriteComp->SetSprite(NewSprite);
		// The actor's 148-unit origin stays fixed. Scale about the registration
		// line instead of the texture center, including when switching banks.
		const double CenterAboveFeet=LastShownSizeUU.Y*(AshFighterArt::FloorFraction-.5);
		FVector Local(0.,React?2.:0.,CenterAboveFeet*CelScale-148.-SweepTilt*55.*AshFighterArt::Scale);
		if(Spec.Id==EDreamAshCharacterId::Viardic)
			Local.Z-=ViardicPlates::Get(AnimKey,FrameIdx).Drop*ViardicCels::Scale;
		if(!React && (StrideDir || State==EFighterState::Idle)) Local.X=Footwork.offset;
		if(State==EFighterState::Attack && ActiveMove.bTrickFeint && CurrentMoveId=="3H")
		{
			const double Commit=FMath::SmoothStep(2.,double(TrickSwitchFrame-2),double(StateFrame));
			Local.X+=Commit*21.;
			Local.Z-=Commit*4.;
		}
		if(State==EFighterState::Attack && HeelTick>=2 && FrameIdx==3) Local.Z+=12.;
		// Smooth parabolic knee-coil & leaping overhead hop arc across 25f 6M startup (lands flush at Z=0 on active contact!)
		if(!React && !Held && State==EFighterState::Attack && CurrentMoveId=="6M" && StateFrame<ActiveMove.StartupFrames)
		{
			if(ActiveMove.bTrickFinish)
			{
				const int32 FinishWindup = FMath::Max(1, TrickStartupFrames - TrickSwitchFrame);
				const int32 Rem = FMath::Clamp(ActiveMove.StartupFrames - StateFrame, 0, FinishWindup);
				const double U = 1.0 - double(Rem) / double(FinishWindup);
				Local.Z += 34.0 * FMath::Sin(PI * U);
			}
			else if(StateFrame < 6)
			{
				const double Dip = FMath::Sin(PI * double(StateFrame) / 6.0);
				Local.Z -= 8.0 * Dip;
				Local.X -= 9.0 * Dip;
			}
			else
			{
				const double U = double(StateFrame - 6) / double(FMath::Max(1, 25 - 6));
				Local.Z += 30.0 * FMath::Sin(PI * FMath::Clamp(U, 0.0, 1.0));
			}
		}
		if(Held)
		{
			// Rotate around the belt, not the padded texture's center.
			const double Hip=ViceRig::Belt(Spec.FolderKey,LockCel)*AshFighterArt::Scale;
			const double Radius=CenterAboveFeet-Hip;
			const double Radians=FMath::DegreesToRadians(LockPitch);
			Local.X=(LockPoint.X-GetActorLocation().X-Radius*LockFacing*FMath::Sin(Radians))*FacingSign;
			Local.Z=FMath::Max(Hip,LockPoint.Y)+Radius*FMath::Cos(Radians)-GetActorLocation().Z;
		}
		// Hand and nozzle anchors are measured in the original 1024 x 768
		// rocket artwork. Rotate around the grip, not the canvas centre.
		const bool Diving=Clasp && ActiveMove.Pattern=="Rocket" && AnimKey==TEXT("rocket");
		if(Diving && GameModeRef)
		{
			const auto* Captive=PlayerIndex==0?GameModeRef->FighterP2.Get():GameModeRef->FighterP1.Get();
			if(Captive && Captive->bCaught)
			{
				const FVector Pix=FrameIdx==1?FVector(616,0,339):FVector(684,0,669);
				const FVector GripOffset=SpriteComp->GetRelativeRotation().RotateVector(
					FVector((Pix.X-512.)*LastShownSizeUU.X/1024.,0,(384.-Pix.Z)*LastShownSizeUU.Y/768.));
				const FVector2D Point=Captive->LockPoint-PosXZ;
				const double Weight=1.-.5*FMath::SmoothStep(16.,19.,double(ThrowTick));
				Local.X=Weight*FMath::Clamp(Point.X*FacingSign-GripOffset.X,-31.,31.);
				Local.Z+=Weight*FMath::Clamp(Point.Y-CenterAboveFeet-GripOffset.Z,-33.,33.);
			}
		}
		SpriteComp->SetRelativeLocation(Local);
		if(Diving && FrameIdx==2)
		{
			auto Sole=[&](double X,double Y)
			{
				const auto P=SpriteComp->GetComponentTransform().TransformPosition(
					FVector((X-512.)*LastShownSizeUU.X/1024.,0,(384.-Y)*LastShownSizeUU.Y/768.));
				return FVector2D(P.X,P.Z);
			};
			RocketNozzle[0]=Sole(267,244);
			RocketNozzle[1]=Sole(380,205);
			ExhaustAngle=-2.31f-FMath::DegreesToRadians(float(BootPitch));
		}

		// Dash afterimages placed slightly behind the fighter (Y = -12) relative to +Y camera.
		TrailCooldown -= 1.f;
		const bool Spinning=Spec.Id==EDreamAshCharacterId::Yuriho && State==EFighterState::Attack &&
			!ActiveMove.bUtility && CurrentMoveId!="5H" && !CurrentMoveId.ToString().EndsWith(TEXT("L")) &&
			StateFrame>=ActiveMove.StartupFrames/2 && StateFrame<ActiveMove.StartupFrames+ActiveMove.ActiveFrames;
		if (LastShownTex && Spec.Id!=EDreamAshCharacterId::Viardic && (Spinning || IsPassing() || State == EFighterState::DashForward || State == EFighterState::Backdash || State == EFighterState::AirDash) && TrailCooldown <= 0.f)
		{
			if (!Spinning && StateFrame<=1 && !IsPassing()) AshAudio::Play(this,TEXT("dash"),.4f);
			TrailCooldown = IsPassing() && ActiveMove.Pattern=="Vanish"?1.f:3.f;
			ADreamAshFXLibrary::SpawnAfterimage(GetWorld(), LastShownTex,
				SpriteComp->GetComponentLocation()+FVector(0.,-12.,0.),
				FVector2D(LastShownSizeUU.X*FacingSign,LastShownSizeUU.Y), InEclipse()?FLinearColor(1,.025f,.075f):Spec.ThemeColor*.9f,
				Spinning?.063f:InEclipse()?.29f:.22f,Spinning?.14f:InEclipse()?.57f:.42f);
		}

		if (DreamAshVisTraceEnabled())
		{
			const FString Line = FString::Printf(TEXT("%.3f f=%llu P%d st=%d sf=%d anim=%s idx=%d sprite=%s tex=%s res=%p\n"),
				FPlatformTime::Seconds(), (unsigned long long)GFrameCounter, PlayerIndex, (int32)State, StateFrame, *AnimKey, FrameIdx,
				*NewSprite->GetName(), *LastShownTexPath, ShownTex ? (void*)ShownTex->GetResource() : nullptr);
			FFileHelper::SaveStringToFile(Line, *(FPaths::ProjectSavedDir() / TEXT("vis_trace.log")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
		}
	}

	const float FlashBoost = 1.f + HitFlashAmount * 2.2f;
	RefreshMantle(Cache);
	const float Crimson=InEclipse()?FMath::Min(1.f,EclipseFrames/15.f):0.f;
	const FLinearColor Tone(FlashBoost,FlashBoost*(1-.19f*Crimson),FlashBoost*(1-.095f*Crimson),1.f);
	SpriteComp->SetSpriteColor(Tone);
	if(Arm>=0) NearGauntlet->SetSpriteColor(FLinearColor(FlashBoost,FlashBoost,FlashBoost,1.f));
	{
		if(!LightPass)LightPass=AshCel::Create(this);
		SpriteComp->SetVisibility(true,false);
		if(LightPass && LastShownTex)
		{
			UTexture2D* Plate=LastShownTex.Get();
			AshCel::Illuminate(LightPass,*this,GameModeRef,Plate,PresentationTick,Tone,LitPlate.Get()!=Plate);
			LitPlate=Plate;
			if(SpriteComp->GetMaterial(0)!=LightPass)SpriteComp->SetMaterial(0,LightPass);
		}
	}
}

UTexture2D* ADreamAshFighter::GetShownTexture() const
{
	if (SpriteComp && SpriteComp->GetSprite())
	{
		return SpriteComp->GetSprite()->GetBakedTexture();
	}
	return LastShownTex.Get();
}

// Timed throw locks. Both actors are sampled once, after both input steps.
// X and Z below are world units relative to the attacker's base. Angles are
// measured about the victim's belt. A common shift makes room at the wall.
void ADreamAshFighter::PoseCaptive(ADreamAshFighter* Other) const
{
	// Continuous grip track plus held anatomy drawings. Pitch is only follow-through
	// inside a drawing. The new cel owns the bulk of each change of orientation.
	struct Grip { int T, Cel; double X,Z,Pitch,EndPitch; };
	static constexpr Grip Bridge[]={
		{0,0,94,119,0,4},{2,0,62,118,4,8},{4,0,43,114,8,12},
		{6,1,41,144,-7,18},{9,1,52,205,18,30},
		{11,2,31,239,-24,0},{13,2,-23,253,0,26},
		{15,3,-90,226,-31,8},{18,3,-149,138,8,18},
		{19,4,-155,91,-10,8},{21,4,-153,60,8,11},
		{22,5,-149,43,0,0},{23,5,-149,43,0,0}};
	static constexpr Grip Hook[]={
		{0,1,65,213,-4,18},{3,1,23,256,18,32},{5,2,-4,269,-24,19},
		{8,2,-69,246,19,32},{10,3,-111,217,-24,14},
		{13,3,-137,150,14,22},{14,4,-142,111,-12,7},
		{16,4,-137,67,7,10},{17,5,-133,44,0,0},{18,5,-133,43,0,0}};
	static constexpr Grip Dive[]={
		{0,0,53,145,0,5},{4,1,50,154,-9,12},{7,1,68,118,12,25},
		{8,7,84,100,-11,9},{11,7,97,66,9,14},{12,2,95,56,-12,3},
		{15,6,89,53,-5,0},{18,6,91,39,0,0},{19,6,92,36,0,0}};
	const bool Rocket=ActiveMove.Pattern=="Rocket";
	const Grip* Track=Rocket?Dive:bSkySlam?Hook:Bridge;
	const int Last=Rocket?UE_ARRAY_COUNT(Dive)-1:bSkySlam?UE_ARRAY_COUNT(Hook)-1:UE_ARRAY_COUNT(Bridge)-1;
	int I=0;
	while(I<Last-1 && ThrowTick>=Track[I+1].T) ++I;
	const Grip& A=Track[I];
	const Grip& B=Track[I+1];
	const double U=FMath::Clamp(double(ThrowTick-A.T)/(B.T-A.T),0.,1.);
	const double Pull=1.-FMath::SmoothStep(0.,Rocket?4.:3.,double(ThrowTick));
	Other->LockCel=A.Cel;
	Other->LockFacing=Rocket?-FacingSign:FacingSign;
	Other->LockPitch=FMath::Lerp(A.Pitch,A.EndPitch,U);
	Other->bDiveImpact=Rocket;
	// Follow the enlarged glove until release. Ease the lateral difference
	// out before floor contact so the bounce still begins on its original root.
	const double Release=FMath::SmoothStep(Track[Last].T-4.,double(Track[Last].T),double(ThrowTick));
	const double Reach=FMath::Lerp(double(AshFighterArt::Scale),1.,Release);
	const FVector2D Palm=PosXZ+FVector2D(FacingSign*AshCadence::Arc(Track,Last,I,U,&Grip::X)*Reach,
		AshCadence::Arc(Track,Last,I,U,&Grip::Z)*AshFighterArt::Scale);
	const FVector2D Start=VictimStart+FVector2D(0,ViceRig::Belt(Other->Spec.FolderKey,A.Cel)*AshFighterArt::Scale);
	// Initial contact is already within the hands during the first impact freeze.
	// Absorb only the remaining play in the grip over the next few ticks.
	Other->LockPoint=Palm+(Start-Palm).GetClampedToMaxSize(18.*AshFighterArt::Scale)*Pull;
}

// The second kick is a guardable strike. Follow the victim's actual fall.
// Only the attacker is positioned here. A burst or interruption breaks pursuit.
void ADreamAshFighter::AdvanceHeel(ADreamAshFighter* Rival)
{
	if(HeelTick<0)return;
	if(!Rival || State!=EFighterState::Attack || ActiveMove.Pattern!="HeelDrive" ||
		!Rival->bForcedDown || (Rival->State!=EFighterState::AirHitstun && Rival->State!=EFighterState::Knockdown))
	{
		HeelTick=-1;
		return;
	}
	const bool Land=Rival->State==EFighterState::Knockdown;
	const FVector2D Foot=HeelContact(*Rival,Rival->StateFrame);
	const double Target=Foot.X-FacingSign*(Land?75.:86.);
	const double Blend=Land ? FMath::SmoothStep(1.,6.,double(HeelTick)) : 1.;
	PosXZ.X=FMath::Clamp(FMath::Lerp(PosXZ.X,Target,Blend),-1020.,1020.);
	PosXZ.Y=Land?0.:FMath::Max(6.,Foot.Y-9.);
	SetActorLocation(FVector(PosXZ.X,0.,PosXZ.Y+148.));
	if(!Land)
	{
		HeelTick=1;
		return;
	}
	if(++HeelTick==2)
	{
		EmitImpact(AshImpact::Kind::Slam,Foot,FacingSign,.85f,Spec.ThemeColor);
		if(GameModeRef){GameModeRef->AddCameraShake(2.4f);GameModeRef->AddHitstop(4);}
	}
	if(HeelTick==8)
	{
		auto Stomp=ActiveMove;
		Stomp.MoveId="HeelStomp";
		Stomp.Pattern="HeelStomp";
		Stomp.Damage=410;
		Stomp.bAirMove=false;
		Stomp.Height=EAttackHeight::Low;
		if(Rival->CheckAndResolveIncomingHitbox(this,Stomp,Foot,{51,31},false))
		{
			EmitImpact(AshImpact::Kind::Slam,Foot,FacingSign,1.18f,Spec.ThemeColor);
			AshAudio::Play(this,TEXT("sfx_throw_slam"),.88f,.87f);
			if(GameModeRef){GameModeRef->AddHitstop(9); GameModeRef->AddCameraShake(3.4f);}
		}
	}
	if(HeelTick>=15)
	{
		HeelTick=-1;
		State=EFighterState::Idle;
		StateFrame=0;
		CurrentMoveId=NAME_None;
	}
}

void ADreamAshFighter::AdvanceThrow(ADreamAshFighter* Other)
{
	if (ThrowTick<0 || !Other) return;
	if(!Other->bCaught || State!=EFighterState::Attack)
	{
		ThrowTick=-1; Other->bCaught=false; Other->LockCel=-1; return;
	}
	if(ActiveMove.Pattern=="Rocket"){ AdvanceRocket(Other); return; }
	struct Key {int T; double X,Z;};
	const double Dir=FacingSign;
	const Key Start{0,(VictimStart.X-GrabStart.X)*Dir,VictimStart.Y};
	const Key Bridge[]={Start,{4,51,8},{8,51,56},{12,10,122},
		{15,-48,147},{18,-105,105},{21,-139,37},{23,-149,0}};
	const Key Catch[]={Start,{3,50,154},{6,15,202},{9,-38,211},
		{12,-87,169},{14,-111,105},{16,-130,39},{18,-133,0}};
	const Key* Keys=bSkySlam?Catch:Bridge;
	const int N=bSkySlam?UE_ARRAY_COUNT(Catch):UE_ARRAY_COUNT(Bridge);
	const int T=++ThrowTick;
	int I=1;
	while(I<N-1 && T>Keys[I].T) ++I;
	const auto& A=Keys[I-1]; const auto& B=Keys[I];
	const double Alpha=double(T-A.T)/(B.T-A.T);
	const double Shift=FMath::Clamp(GrabStart.X,-827.,827.)-GrabStart.X;
	const double Ease=FMath::Clamp(T/14.,0.,1.);
	PosXZ.X=GrabStart.X+Shift*Ease*Ease*(3.-2.*Ease);
	Other->PosXZ={FMath::Clamp(PosXZ.X+Dir*FMath::Lerp(A.X,B.X,Alpha),-1020.,1020.),FMath::Lerp(A.Z,B.Z,Alpha)};
	PoseCaptive(Other);
	Other->StateFrame=T;
	if (T<Keys[N-1].T) return;
	ThrowTick=-1; ReleaseTicks=15;
	StateFrame=ActiveMove.StartupFrames+ActiveMove.ActiveFrames;
	Other->bCaught=false;
	Other->bBounce=true;
	Other->PosXZ.Y=1;
	Other->VelXZ={-Dir*108.,-200};
	Other->StunRemaining=37;
	Other->FacingSign=FacingSign;
	FacingSign=-FacingSign;
	Other->SlamAge=0;
	Other->LockCel=-1;
	Other->LastContact={Other->PosXZ.X,26};
	Other->HitFlashAmount=1.f;
	if(Other->bPendingThrowKO)
	{
		Other->bPendingThrowKO=false;
		Other->CurrentHP=0;
		Other->State=EFighterState::KO;
		Other->StateFrame=Other->KOGroundFrames=0;
		Other->bBounce=false;
		Other->VelXZ={-Dir*160,235};
		const FString KoVo = FString::Printf(TEXT("vo_ko_%s_%d"), AshDialogue::FighterKey(Other->Spec.Id), (Other->AudioVariantCounter++) & 1);
		AshAudio::PlayFighterVoice(Other, Other->PlayerIndex, *KoVo, 0.96f, true);
	}
	if(GameModeRef)
	{
		GameModeRef->AddHitstop(9);
		GameModeRef->AddCameraShake(2.3f);
	}
	Other->EmitImpact(AshImpact::Kind::Slam,{Other->PosXZ.X,9},FacingSign,1.18f,Spec.ThemeColor);
	Specials.Start(AshShow::Art::Crater,Other->PosXZ,FacingSign,23,0);
	AshAudio::Play(this, TEXT("sfx_throw_slam"), 0.94f);
}

void ADreamAshFighter::ReleaseQuake()
{
	bProjectileSpawnedThisMove=true;
	ActiveMove.bAirMove=false;
	VelXZ=FVector2D::ZeroVector;
	StateFrame=0;
	if(!GameModeRef || !GetWorld()) return;
	for(int32 Side:{-1,1})
	{
		auto* Wave=GetWorld()->SpawnActor<ADreamAshProjectile>(ADreamAshProjectile::StaticClass(),GetActorLocation(),FRotator::ZeroRotator);
		if(!Wave) continue;
		Wave->InitProjectile(this,ActiveMove,Side,PosXZ+FVector2D(Side*49.,46.));
		GameModeRef->RegisterProjectile(Wave);
	}
	GameModeRef->AddCameraShake(2.1f);
	AshAudio::Play(this, TEXT("sfx_throw_slam"), 0.90f);
	EmitImpact(AshImpact::Kind::Slam,{PosXZ.X,5},FacingSign,1.04f,Spec.ThemeColor);
}

void ADreamAshFighter::AdvanceRocket(ADreamAshFighter* Other)
{
	const int T=++ThrowTick;
	const double Dir=FacingSign;
	const double Clamp=FMath::SmoothStep(0.,5.,double(T));
	const double Pitch=FMath::SmoothStep(4.,11.,double(T));
	const double Drop=FMath::Square(FMath::Clamp((T-9.)/10.,0.,1.));
	const double X=FMath::Lerp(GrabStart.X,FMath::Clamp(GrabStart.X+Dir*36.,-887.,887.),Pitch);
	const double End=FMath::Clamp(X+Dir*148.,-913.,913.);
	PosXZ={FMath::Lerp(X,End,Drop),(GrabStart.Y+34.*Pitch)*(1.-Drop)};
	const FVector2D Hold(PosXZ.X+Dir*(53.+39.*Pitch),FMath::Max(0.,PosXZ.Y+20.-Pitch*98.));
	Other->PosXZ=VictimStart+(Hold-VictimStart)*Clamp;
	Other->PosXZ.X=FMath::Clamp(Other->PosXZ.X,-1020.,1020.);
	PoseCaptive(Other);
	Other->StateFrame=T;
	if(T<19) return;
	ThrowTick=-1;
	ReleaseTicks=15;
	ActiveMove.bAirMove=false;
	StateFrame=ActiveMove.StartupFrames+ActiveMove.ActiveFrames;
	AirJumpsRemaining=Spec.MaxAirJumps;
	VelXZ=FVector2D::ZeroVector;
	Other->bCaught=Other->bBounce=Other->bForcedDown=false;
	Other->bWallPending=true;
	Other->PosXZ.Y=3;
	Other->VelXZ={Dir*1440.,525.};
	Other->StunRemaining=38;
	Other->SlamAge=0;
	Other->LockCel=-1;
	Other->LastContact={Other->PosXZ.X,19};
	Other->HitFlashAmount=1.f;
	if (!Other->bPendingThrowKO)
	{
		++Other->ComboCounter;
		const FDreamAshMoveDef* Move5H = Spec.Moves.Find("5H");
		const int32 SlamBase = ImpactDamage(Move5H ? Move5H->Damage : 806);
		const float ComboScale = FMath::Max(0.20f, 1.0f - (Other->ComboCounter - 1) * 0.08f);
		const int32 SlamDmg = FMath::Max(50, FMath::RoundToInt(SlamBase * ComboScale));
		Other->CurrentHP = FMath::Max(0, Other->CurrentHP - SlamDmg);
		Other->ClearRites();
		Other->ComboDamage += SlamDmg;
		if (Other->CurrentHP <= 0)
		{
			if (GameModeRef && GameModeRef->IsTrainingDummyTarget(Other))
			{
				Other->CurrentHP = 1;
			}
			else
			{
				Other->bPendingThrowKO = true;
			}
		}
	}
	if(Other->bPendingThrowKO)
	{
		Other->bPendingThrowKO=Other->bWallPending=false;
		Other->CurrentHP=Other->StateFrame=Other->KOGroundFrames=0;
		Other->State=EFighterState::KO;
		const FString KoVo = FString::Printf(TEXT("vo_ko_%s_%d"), AshDialogue::FighterKey(Other->Spec.Id), (Other->AudioVariantCounter++) & 1);
		AshAudio::PlayFighterVoice(Other, Other->PlayerIndex, *KoVo, 0.96f, true);
	}
	if(GameModeRef){GameModeRef->AddHitstop(10);GameModeRef->AddCameraShake(3.1f);}
	Other->EmitImpact(AshImpact::Kind::Slam,{Other->PosXZ.X,10},FacingSign,1.37f,Spec.ThemeColor);
	Specials.Start(AshShow::Art::Crater,Other->PosXZ,FacingSign,23,1);
	AshAudio::Play(this, TEXT("sfx_throw_slam"), 0.98f);
}
