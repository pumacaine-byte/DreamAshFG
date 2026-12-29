#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "DreamAshFX.generated.h"

class UMaterial;
class UMaterialExpression;

/** UE 5.9 moved the material graph off UMaterial: expressions live in the editor expression
 *  collection and property wiring lives on UMaterialEditorOnlyData. These helpers hide that. */
DREAMASH_API void DreamAshAddGraphExpression(UMaterial* Material, UMaterialExpression* Expression);
DREAMASH_API void DreamAshConnectMaterialInput(UMaterial* Material, EMaterialProperty Property, UMaterialExpression* Expression);

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UTexture2D;

/** A fading billboard for the fighter silhouette left behind by a dash. */
UCLASS()
class DREAMASH_API ADreamAshFxQuad : public AActor
{
	GENERATED_BODY()

public:
	ADreamAshFxQuad();

	virtual void Tick(float DeltaSeconds) override;

	/** bAdditive selects the glow material (sparks/dust); otherwise translucent (afterimages). */
	void Configure(bool bAdditive, UTexture2D* Texture, FLinearColor Tint, float LifeSeconds, float StartOpacity, FVector VelocityUU, float EndScale);

private:
	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> QuadComp;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Mid;

	FVector Velocity = FVector::ZeroVector;
	float LifeSeconds = 0.2f;
	float Remaining = 0.2f;
	float StartOpacity = 0.5f;
	float StartScale = 1.f;
	float EndScale = 1.f;
};

/** Fire-and-forget combat eye-candy spawners (no actors persisted beyond their lifetime). */
class DREAMASH_API ADreamAshFXLibrary
{
public:
	static void SpawnAfterimage(UWorld* World, UTexture2D* Texture, FVector Location, FVector2D SizeUU, FLinearColor Tint, float LifeSeconds, float Opacity);
};
