#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DreamAshCat.generated.h"

class ADreamAshFighter;
class ADreamAshGameMode;
class USceneComponent;
class UProceduralMeshComponent;

/** Carmilla's R1 (10 Meter): a placeholder "cat" that walks forward in her facing direction and,
 *  on contact, calls lightning down on the opponent (unblockable-ish Mid strike + long stun).
 *  Graphics are deliberately primitive boxes until the 3D->2D art pipeline lands. */
UCLASS()
class DREAMASH_API ADreamAshLightningCat : public AActor
{
	GENERATED_BODY()

public:
	ADreamAshLightningCat();

	void StepFrame();

	void InitCat(ADreamAshFighter* InOwner, ADreamAshFighter* InTarget, int32 InFacing, FVector2D InSpawnXZ, ADreamAshGameMode* InGameMode);

private:
	/** Two-box placeholder cat (body + head) as a procedural mesh. */
	void BuildPlaceholderMesh();
	void StrikeTarget();

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> CatMesh;

	TWeakObjectPtr<ADreamAshFighter> Owner;
	TWeakObjectPtr<ADreamAshFighter> Target;
	TWeakObjectPtr<ADreamAshGameMode> GameMode;

	int32 FacingSign = 1;
	FVector2D PosXZ = FVector2D::ZeroVector;
	float WalkTime = 0.f;
	float LifeSeconds = 2.4f;
	int32 RoundNumber = 0;
	bool bStruck = false;
};
