#pragma once

#include "CoreMinimal.h"
#include "DreamAshTypes.generated.h"

UENUM(BlueprintType)
enum class EDreamAshCharacterId : uint8
{
	Carmilla UMETA(DisplayName = "Carmilla Ashveil (Gothic Vampire)"),
	Reiju    UMETA(DisplayName = "Reiju (Monastery Guardian)"),
	Mule     UMETA(DisplayName = "Mule"),
	Ludora   UMETA(DisplayName = "Ludora"),
	David    UMETA(DisplayName = "Priest David"),
	Yuriho   UMETA(DisplayName = "Yuriho"),
	Viardic  UMETA(DisplayName = "Viardic")
};

inline constexpr int32 DreamAshRosterSize = int32(EDreamAshCharacterId::Viardic) + 1;

/** BlazBlue-style Attack Guard Height Rules */
UENUM(BlueprintType)
enum class EAttackHeight : uint8
{
	Mid         UMETA(DisplayName = "Mid (Blocked by Stand & Crouch)"),
	Low         UMETA(DisplayName = "Low (Beats Standing Guard; Must Crouch Block)"),
	Overhead    UMETA(DisplayName = "Overhead (Beats Crouching Guard; Must Stand Block)"),
	Air         UMETA(DisplayName = "Air Attack (Beats Crouching Guard; Must Stand or Air Block)"),
	AntiAirGround UMETA(DisplayName = "Grounded Anti-Air"),
	Throw       UMETA(DisplayName = "Unblockable Throw / Command Grab")
};

UENUM(BlueprintType)
enum class EFighterState : uint8
{
	Idle,
	WalkForward,
	WalkBackward,
	Crouch,
	JumpStartup,
	Airborne,
	DashForward,
	Backdash,
	AirDash,
	Attack,
	StandBlockstun,
	CrouchBlockstun,
	AirBlockstun,
	StandHitstun,
	CrouchHitstun,
	AirHitstun,
	Knockdown,
	Wakeup,
	KO
};

/** Bitmask flags for Revolver / Gatling & Meter Cancels */
enum EGatlingCancelFlags : uint32
{
	GC_None            = 0,
	GC_SelfRapid       = 1 << 0, // 5L -> 5L, 2L -> 2L
	GC_Medium          = 1 << 1, // L -> M / 2M
	GC_Heavy           = 1 << 2, // L/M -> H / 2H
	GC_CommandNormal   = 1 << 3, // L/M/H -> 6L / 6M (Overhead) / 6H / 2H (Anti-Air)
	GC_Special         = 1 << 4, // Normals & Command Normals -> Triangle (S1) / R1 (S2)
	GC_SuperDistortion = 1 << 5, // Normals & Specials -> Triangle + R1 (50 Meter!)
	GC_DashCancel      = 1 << 6, // Dash Cancel on Hit/Block (10 Meter!)
	GC_JumpCancel      = 1 << 7  // Jump Cancel on Hit (e.g. 5L / 2H anti-air launcher!)
};

/** Button bits for 60Hz Ring Input Buffer */
enum EFighterButtons : uint16
{
	BTN_None      = 0,
	BTN_Light     = 1 << 0, // Circle (PS) / J or U
	BTN_Medium    = 1 << 1, // Cross/X (PS) / K or I
	BTN_Heavy     = 1 << 2, // Square (PS) / L or O
	BTN_Special1  = 1 << 3, // Triangle (PS) / ; or P
	BTN_Special2  = 1 << 4, // R1 (PS) / H or [
	BTN_AltSuper  = 1 << 6, // L2 / LT
	BTN_TrickAttack = 1 << 5, // L1 / LB / Left Shift
	
};

USTRUCT(BlueprintType)
struct FBox2DFrame
{
	GENERATED_BODY()

	/** Offset relative to fighter root (X = forward facing direction, Z = vertical height above ground) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector2D CenterOffset = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector2D HalfExtents = FVector2D(40.f, 40.f);
};

USTRUCT(BlueprintType)
struct FDreamAshMoveDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName MoveId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	/** Animation clip name matching ArtPipeline/<char>/<AnimKey>_<idx>.png */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString AnimKey = TEXT("5L");

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bAirMove = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EAttackHeight Height = EAttackHeight::Mid;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 StartupFrames = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ActiveFrames = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 RecoveryFrames = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Damage = 400;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ChipDamage = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 HitstunFrames = 13;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 BlockstunFrames = 11;

	// Fighter normals count their input tick as frame one. A positive value
	// fixes the punish window, including when only the tip connects late.
	bool bTimedNormal = false;
	int32 PunishFrames = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 HitstopFrames = 7;

	/** Meter cost (0 for normals/specials, 5000 = 50.0% for Super Distortion!) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 MeterCost = 0; // Scaled 0..10000 (10000 = 100 Meter, 5000 = 50 Meter, 1000 = 10 Meter)

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 MeterGainOnHit = 450;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector2D HitPushback = FVector2D(180.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector2D BlockPushback = FVector2D(210.f, 0.f);

	/** Forward impulse velocity applied to attacker during startup/active */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector2D SelfImpulse = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bLaunches = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bHardKnockdown = false;

	// Per-cast flags, never set on an ordinary 6B or 3C in the roster.
	bool bTrickFeint = false;
	bool bTrickFinish = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bWallBounce = false;

	/** Universal 2H rule: Head/Air-attack invulnerable during startup + active! */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bHeadInvulnerable = false;

	/** Full invulnerability during startup + active (e.g. Super Distortion!) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bFullStartupInvuln = false;

	/** 1-hit Super Armor (e.g. AEGIS-09 / Reiju armored moves) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bHasSuperArmor = false;

	/** Spawns a projectile on first active frame (Carmilla Bat, Reiju Shockwave, AEGIS Plasma Beam) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bSpawnsProjectile = false;

	/** Spawns Carmilla's Lightning Cat walker on the first active frame (R1!) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bSpawnsLightningCat = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector2D ProjectileSpeed = FVector2D(680.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FLinearColor AccentColor = FLinearColor(1.f, 0.25f, 0.4f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FBox2DFrame Hitbox;

	uint32 CancelMask = GC_None;
	// Snapshot with a projectile. A late hit cannot unlock another move's cancels.
	int32 CastSerial = 0;
	FName Pattern;
	bool bRemote = false;
	bool bUtility = false;
	bool bPiercingStep = false;
	bool bBurst = false;
	bool bAccelerates = false;
};
