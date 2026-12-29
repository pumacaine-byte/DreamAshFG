#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DreamAshTypes.h"
#include "DreamAshRoster.h"
#include "AshImpacts.h"
#include "AshSignals.h"
#include "AshCadence.h"
#include "YurihoWalk.h"
#include "ViardicMotion.h"
#include "DreamAshFighter.generated.h"

class UPaperSpriteComponent;
class UEclipseMantle;
class UMaterialInstanceDynamic;
class UDreamAshSpriteCache;
class UTexture2D;
class ADreamAshGameMode;

UENUM(BlueprintType)
enum class EP2ControlMode : uint8
{
	CPUFighter,
	DummyStandGuard,
	DummyCrouchGuard,
	DummyAirGuard,
	DummyJumpTest2H,
	LocalPlayer2
};

struct FInputFrameSample
{
	int32 NumpadDir = 5;    // 1..9 relative to facing direction! (6 = Forward, 4 = Back, 2 = Down, 1 = Down-Back, 3 = Down-Forward)
	uint16 HeldButtons = 0;
	uint16 PressedButtons = 0;
};

UCLASS()
class DREAMASH_API ADreamAshFighter : public AActor
{
	GENERATED_BODY()

public:
	ADreamAshFighter();

	void InitFighter(int32 InPlayerIndex, EDreamAshCharacterId CharId, FVector2D SpawnPosXZ, int32 InitialFacing, ADreamAshGameMode* InGameMode);
	void ResetForNewRound(FVector2D SpawnPosXZ, int32 InitialFacing);
	void SwitchCharacter(EDreamAshCharacterId NewCharId);

	/** Deterministic 60 FPS combat frame step */
	void BufferInHitstop(int32 X,int32 Y,uint16 Held);
	void StepFighterFrame(int32 RawDirX, int32 RawDirZ, uint16 RawHeldButtons, ADreamAshFighter* Opponent);

	/** Resolves active melee hitbox against opponent */
	void StepOffenseFrame(ADreamAshFighter* Opponent);

	/** Called by melee or projectile hitboxes; returns true if the hitbox connected (hit, guard or parry) */
	bool CheckAndResolveIncomingHitbox(
		ADreamAshFighter* Attacker,
		const FDreamAshMoveDef& Move,
		FVector2D WorldBoxCenterXZ,
		FVector2D BoxHalfXZ,
		bool bIsProjectile, bool* OutParried = nullptr);

	void RefreshVisualSprite();

	// TEMP DIAGNOSTIC (black-silhouette artifact investigation): last sprite state pushed to SpriteComp
	FString LastShownAnim;
	int32 LastShownFrameIdx = -1;
	FString LastShownTexPath;

	// Visual FX state: white hit-flash decay, dash-afterimage cooldown, last shown frame for trails.
	float HitFlashAmount = 0.f;
	float TrailCooldown = 0.f;
	TObjectPtr<UTexture2D> LastShownTex;
	FVector2D LastShownSizeUU = FVector2D::ZeroVector;
	UTexture2D* GetShownTexture() const;

	// Accessors for HUD & Camera
	int32 PlayerIndex = 0;
	int32 FacingSign = 1; // +1 facing right (+X), -1 facing left (-X)
	FVector2D PosXZ = FVector2D::ZeroVector;
	FVector2D VelXZ = FVector2D::ZeroVector;

	FDreamAshCharacterSpec Spec;
	EFighterState State = EFighterState::Idle;
	int32 StateFrame = 0;
	int32 StunRemaining = 0;

	int32 CurrentHP = 15000;
	int32 SuperMeter = 2500;   // 0..10000 (10000 = 100.0% Meter; 5000 = 50% Super Distortion; 1000 = 10% Dash Cancel)
	int32 Beads = 0;
	static constexpr int32 ShadowMaxCharge=36;
	int32 ShadowCharge=0, ShadowX=0, ShadowZ=0;
	bool ShadowLive=false;
	FVector2D ShadowPos{0,0}, ShadowAim{0,0};
	double KnifeOrigin=0;
	bool FumaStunned=false, bLongStun=false;
	int32 StormCarryTicks=0;
	// The attack clock drives every cut. Contact only affects the victim.
	int32 MirrorCuts=0, MirrorHits=0, MirrorBudget=0;
	int32 MirrorAge() const
	{
		return State==EFighterState::Attack && ActiveMove.Pattern=="MirrorSlice" ? StateFrame : -1;
	}
	FVector2D MirrorFocus(const ADreamAshFighter& Rival) const;
	struct FMarionette
	{
		FVector2D Pos{0,0};
		double Lift=0;
		int32 HP=0, Face=1, Tick=-1, LastCast=-1, Serial=0;
		FName Command;
		bool bHit=false, bBlocked=false;
		int32 Life=0, Fade=0;
		static constexpr int32 FadeDuration=32;
		int Form() const
		{
			if(HP<=0) return Fade>FadeDuration-8?6:7;
			return Tick>=0 || Pos.Y>.5 || Life>=16 ? 0 : Life<8 ? 4 : 5;
		}
		float Opacity() const
		{
			return HP>0 ? (Tick>=0?1.f:.26f+.74f*FMath::SmoothStep(0.f,12.f,float(Life))) :
				FMath::SmoothStep(0.f,24.f,float(Fade));
		}
	};
	FMarionette Dolls[3];
	FRandomStream Stagger;
	int32 Recall=0, Orbit=0, Charge=0, Bound=0, ReleaseWaltz=0;
	bool bShield=false, bBounce=false, bUsedPhoenix=false, bSweepFall=false;
	int32 LastWaveSerial=-1, PlateCooldown=0, PassFrames=0, PassSign=1, ImpactPose=0;
	void ReleaseQuake();
	void AdvanceRocket(ADreamAshFighter* Other);
	FVector2D LastContact{0,0};
	AshImpact::Track Impacts;
	AshShow::Track Specials;
	AshCadence::Walk Footwork;
	ViardicMotion::Track SwordMotion;
	bool bReverseSwipe=false, bNextSwipe=false;
	YurihoWalk::Track QuietStep;
	// Presentation only. The universal sweep can hand control back on hit.
	int32 SweepFollowTick=-100;
	int32 AnimationTick() const {return PresentationTick;}
	AshCadence::Posture Posture;
	AshCadence::Regalia Crown;
	void EmitImpact(AshImpact::Kind Type,FVector2D Where,int32 Outward,float Strength,
		FLinearColor Tint,float GuardOffset=0.f,bool bShot=false);
	uint16 HeldDolls=0;
	// Visual time only. A command never waits for the hand to finish moving.
	int32 ConductorPose=0;
	bool bConducting=false, bOwnSweep=false;
	int32 DashLinks=0;
	int32 HolyMeter=4, SweepCooldown=0;
	int32 FamiliarTicks[3]{};
	int32 L2Window=0, AirChainBuffer=0;
	TMap<FName,int32> HitsByMove; // Received hits in this combo only.
	int32 HeelTick=-1;
	bool bHeelRebound=false;
	void AdvanceHeel(ADreamAshFighter* Rival);
	void ClearRites();
	bool AutoTech() const;
	bool bUsedPassingBellInCombo = false;
	int32 SkyhookCountInCombo = 0;
	int32 LastSkyhookCastSerial = -1;
	int32 DashPrice() const {return 1000*(DashLinks+1);}
	int32 ThrowTick=-1, ReleaseTicks=0, ThrowBuffer=0;
	bool bCaught=false, bSkySlam=false, bPendingThrowKO=false;
	double RecoilStep=0;
	// Visual contact is independent of the juggle root and the camera's subject.
	FVector2D LockPoint=FVector2D::ZeroVector;
	FVector2D RocketNozzle[2]{};
	float ExhaustAngle=0;
	int32 LockCel=-1, LockFacing=1, SlamAge=-1;
	double LockPitch=0.;
	bool bDiveImpact=false;
	void PoseCaptive(ADreamAshFighter* Other) const;
	int32 RecoilTicks=0;
	FVector2D GrabStart{}, VictimStart{};
	void AdvanceThrow(ADreamAshFighter* Other);
	void ResetCosts() { DashLinks=0; bUsedPassingBellInCombo=false; SkyhookCountInCombo=0; LastSkyhookCastSerial=-1; }
	int32 DanceOrigin=0;
	void RecallShadows(bool Forward,bool Preserve);
	void SteerShadows(FInputFrameSample& Input,int X,int Z,ADreamAshFighter* Other);
	void StrikeShadows(ADreamAshFighter* Other);
	void DamageShadows(const FDreamAshMoveDef& Move,FVector2D Center,FVector2D Half,const ADreamAshFighter* Source=nullptr);
	bool BlocksShot(FVector2D Center,FVector2D Half) const;
	// Crimson Eclipse is per fighter. Keep the immutable roster and spawned
	// shots unmodified so a projectile crossing the timeout uses the right damage.
	static constexpr int32 EclipseDuration=5*60;
	int32 EclipseFrames=0;
	bool InEclipse() const { return EclipseFrames>0 && CurrentHP>0 && Spec.Id==EDreamAshCharacterId::Carmilla; }
	int32 ImpactDamage(int32 Base) const { return InEclipse() ? (6*Base+2)/5 : Base; }
	int32 BurstCooldown = 0;
	int32 CastSerial = 0;
	bool bWallPending = false;
	bool bForcedDown = false;
	bool IsPassing() const;
	void FallFromBurst();
	void RecordProjectileContact(const FDreamAshMoveDef& Move);

	int32 ComboCounter = 0;
	int32 ComboDamage = 0;
	/** Set when any hit in the current combo was escapable (re-hit as stun expired, juggle with tech
	 *  resources left, or blocked/covered). HUD shows a dull-blue "N HITS?" for these combos. */
	bool bComboEscapable = false;
	FString LastCalloutText;
	float CalloutTimer = 0.f;

	FName CurrentMoveId = NAME_None;
	FDreamAshMoveDef ActiveMove;
	bool bMoveHasConnected = false;
	bool bMoveWasBlocked = false;
	bool bArmorAbsorbedHit = false;
	bool bProjectileSpawnedThisMove = false;

	int32 AirJumpsRemaining = 1;
	int32 AirDashesRemaining = 1;
	bool bAirDashBackward = false;
	int32 RoundsWon = 0;

	int32 VisualLandFrames = 0;
	int32 KOGroundFrames = 0;

	// Per-fighter audio pacing & variant cycling (prevents voice spam or robotic SFX repetition)
	int32 AttackVoiceCooldown = 0;
	int32 HurtVoiceCooldown = 0;
	int32 AudioVariantCounter = 0;
	int32 SuperVoiceToggle = 0;

	FBox2DFrame GetWorldPushbox() const;
	FBox2DFrame GetWorldBodyHurtbox() const;
	FBox2DFrame GetWorldHeadHurtbox() const;
	using FStrikeList=TArray<FBox2DFrame,TInlineAllocator<16>>;
	bool GetActiveWorldHitbox(FBox2DFrame& OutBox,FStrikeList* Sections=nullptr) const;
	bool IsHeadInvulnerableNow() const;
	bool IsFullyInvulnerableNow() const;
	static constexpr int32 SweepFallTicks=10;
	static constexpr int32 DownTicks=28;
	static constexpr int32 RiseTicks=8;
	/** Universal 25-frame Trick Attack timing (18f deceptive feint + 7f snap finish = 25f total startup, matching 25f 6B overheads). */
	static constexpr int32 TrickStartupFrames=25;
	static constexpr int32 TrickSwitchFrame=18;
	bool IsProne() const
	{
		return State==EFighterState::Knockdown && PosXZ.Y<=0. && (!bSweepFall || StateFrame>=SweepFallTicks);
	}
	bool IsFloorPinned() const
	{
		return IsProne() || State==EFighterState::Wakeup || (State==EFighterState::KO && PosXZ.Y<=0. && VelXZ.Y<=0.);
	}

private:
	bool StepShadowself(FInputFrameSample& Input,uint16 Held,ADreamAshFighter* Other);
	void ThrowKnifeFan();
	friend class FAshRulesTest;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPaperSpriteComponent> SpriteComp;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPaperSpriteComponent> NearGauntlet;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UEclipseMantle> Mantle;
	void RefreshMantle(UDreamAshSpriteCache* Cache);

	bool bDriveHeld=false;
	int32 PresentationTick=0;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LightPass;
	TWeakObjectPtr<UTexture2D> LitPlate;

	UPROPERTY(Transient)
	TObjectPtr<ADreamAshGameMode> GameModeRef;

	static constexpr int32 BufferSize = 60;
	FInputFrameSample InputRing[BufferSize];
	int32 RingHead = 0;
	uint16 PrevRawButtons = 0;
	FInputFrameSample FrozenInput;
	int32 FrozenLifetime = 0;

	int32 JumpDirX = 0;
	int32 PendingSuperChordFramesLeft = 0;
	uint16 PendingSuperButtonsSeen = 0;

	int32 ToRelativeNumpad(int32 RawX, int32 RawZ) const;
	bool DetectDoubleTap(int32 TargetNumpadDir, int32 WindowFrames = 13) const;

	bool TryExecuteCancelsOrAttacks(const FInputFrameSample& CurInput);
	bool TryStartMove(FName MoveId, bool bAirAlt=false,bool bFeint=false);
	bool TryStartDashCancel();

	bool EvaluateGuard(const FDreamAshMoveDef& Move, FString& OutGuardBreakReason) const;
};
