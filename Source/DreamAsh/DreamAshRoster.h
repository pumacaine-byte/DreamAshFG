#pragma once

#include "CoreMinimal.h"
#include "DreamAshTypes.h"

namespace AshPuppet
{
	// Order is girl, man, beast. Preserve authored motion and the time
	// between the three claws. All commands start on the release tick.
	inline constexpr int32 Health[]={100,300,500};
	inline constexpr int32 At(int32 Slot,int32 Authored)
	{
		return Slot==0?(Authored+1)/2:Slot==2?(4*Authored+1)/3:Authored;
	}
	inline constexpr int TalonStart(int Index){return 8+At(2,7+Index*7)-At(2,7);}
	inline constexpr int TalonEnd(int Index){return TalonStart(Index)+At(2,11+Index*7)-At(2,7+Index*7);}
	inline int StrikeIndex(const FDreamAshMoveDef& Move,int Tick)
	{
		if(Move.MoveId=="5H")
		{
			for(int i=0;i<3;i++)if(Tick>=TalonStart(i) && Tick<TalonEnd(i))return i;
			return -1;
		}
		return Tick>=Move.StartupFrames && Tick<Move.StartupFrames+Move.ActiveFrames?0:-1;
	}
	inline int EndOfStrike(const FDreamAshMoveDef& Move)
	{
		return Move.MoveId=="5H"?TalonEnd(2):Move.StartupFrames+Move.ActiveFrames;
	}
	// Square canvas sizes. The neutral blob fills 255 of 405 rows,
	// while the man fills 362 of 370. Match visible silhouettes.
	inline constexpr float Canvas[]={146.f,211.f,344.f};
	inline constexpr double BlobScale=Canvas[2]/160.;
	inline constexpr double BlobBody=Canvas[2]*255./405.;
	static_assert(BlobBody>Canvas[1]*362./370.);
}

namespace AshLance
{
	inline constexpr float Size=1.25f;
	inline constexpr float TravelRate=.75f;
	inline constexpr float Windup=1.25f;
}

struct FDreamAshCharacterSpec
{
	EDreamAshCharacterId Id = EDreamAshCharacterId::Carmilla;
	FString DisplayName;
	FString Title;
	FString FolderKey; // "carmilla", "reiju", "aegis09"
	int32 MaxHP = 15000;
	float WalkForwardSpeed = 420.f;
	float WalkBackwardSpeed = 320.f;
	float DashSpeed = 860.f;
	int32 DashFrames = 15;
	int32 BackdashFrames = 16;
	int32 BackdashInvulnFrames = 6;
	float JumpVelocityZ = 980.f;
	float ForwardJumpSpeedX = 390.f;
	float GravityPerFrame = 36.f;
	int32 MaxAirJumps = 1;     // Double jump count
	int32 MaxAirDashes = 1;    // Air dash count
	float AirDashSpeed = 820.f;
	int32 AirDashFrames = 14;
	FVector2D StandingHurtboxHalf = FVector2D(52.f, 108.f);
	FVector2D CrouchingHurtboxHalf = FVector2D(56.f, 70.f);
	FVector2D PushboxHalf = FVector2D(42.f, 92.f);
	FLinearColor ThemeColor = FLinearColor::Red;
	TMap<FName, FDreamAshMoveDef> Moves;
	// Puppet releases use the same directional notation, independently of the fighter.
	TMap<FName, FDreamAshMoveDef> ShadowMoves;
};

class DREAMASH_API FDreamAshRoster
{
public:
	static FDreamAshCharacterSpec BuildCharacterSpec(EDreamAshCharacterId CharacterId);
};
