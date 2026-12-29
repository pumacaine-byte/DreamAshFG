#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DreamAshTypes.h"
#include "DreamAshProjectile.generated.h"

class ADreamAshFighter;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class DREAMASH_API ADreamAshProjectile : public AActor
{
	GENERATED_BODY()

public:
	ADreamAshProjectile();

	void InitProjectile(ADreamAshFighter* InOwnerFighter, const FDreamAshMoveDef& SourceMove, int32 InFacingSign, FVector2D StartPosXZ);
	void StepFrame(ADreamAshFighter* OpponentFighter);
	void Intercept(ADreamAshProjectile* Incoming);

	const FDreamAshMoveDef& GetMove() const { return MoveData; }
	int32 Age=0, NextContact=0, AltStyle=0;
	FVector2D Anchor{0,0};
	double StormStride=0.;
	int GetFacing() const { return FacingSign; }
	bool IsScreen() const { return MoveData.Pattern=="Plate"; }
	bool IsExpired() const { return bExpired; }
	ADreamAshFighter* GetOwnerFighter() const { return OwnerFighter.Get(); }
	FVector2D GetPosXZ() const { return PosXZ; }
	FVector2D GetHalfExtents() const { return HalfExtents; }

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> VisualMesh;

	UPROPERTY(Transient)
	TObjectPtr<ADreamAshFighter> OwnerFighter;

	FDreamAshMoveDef MoveData;
	FVector2D PosXZ = FVector2D::ZeroVector;
	FVector2D VelocityPerSec = FVector2D::ZeroVector;
	FVector2D HalfExtents = FVector2D(38.f, 28.f);
	int32 FacingSign = 1;
	int32 RemainingFrames = 110;
	bool bExpired = false;
};
