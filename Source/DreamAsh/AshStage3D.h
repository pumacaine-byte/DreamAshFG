#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProceduralMeshComponent.h"
#include "AshStage3D.generated.h"

class ADreamAshFighter;
class ADirectionalLight;
class APointLight;
class ASkyLight;
class UMaterial;
class UMaterialInstanceDynamic;
class UPaperSpriteComponent;
class UTexture2D;

namespace AshStage3DShared
{
	DREAMASH_API UTexture2D* LoadTexture(const FString& RelPathFromStages3D, TextureAddress AddrX, TextureAddress AddrY, bool bSRGB = true);
	DREAMASH_API UMaterial* GetLitMaterial();
	DREAMASH_API UMaterial* GetVistaMaterial();
	DREAMASH_API UMaterial* GetShadowMaterial();
	DREAMASH_API UMaterial* GetWeatherMaterial();
	DREAMASH_API UMaterial* GetGlowMaterial();
}

/** Per-stage 3D lighting direction, atmosphere, and floor shadow tint. */
struct DREAMASH_API FAshStageLightProfile
{
	/** Normalized vector pointing FROM the stage floor TOWARD the primary light source (Z > 0). */
	FVector LightDirToSource = FVector(0.06f, -0.74f, 0.67f);
	FLinearColor SunColor = FLinearColor(1.f, 0.95f, 0.88f, 1.f);
	float SunIntensity = 5.5f;
	FLinearColor SkyColor = FLinearColor(0.45f, 0.52f, 0.72f, 1.f);
	float SkyIntensity = 1.8f;
	/** Stage-tinted floor shadow ink & base opacity. */
	FLinearColor ShadowColor = FLinearColor(0.012f, 0.010f, 0.026f, 1.f);
	float ShadowMaxOpacity = 0.78f;
	/** Artistic multiplier on projected floor shadow length so shadows read crisply across the 3D floor. */
	float ShadowLengthScale = 0.88f;
	float FloorRoughness = 0.28f;
	float FloorMetallic = 0.08f;
};

/** Stage-faithful 2.5D/3D arena actor:
 *  - Unstretched 1:1 original 2D stage artwork anchored seamlessly to Z=0 at Y = -410
 *  - Real 3D normal-mapped perspective floor matched to each stage's painted floor & reflections
 *  - Sub-pixel-grounded 5-tap soft-penumbra directional character-silhouette floor shadows
 *  - Stage-specific live 3D atmospheric elements (3D rain & puddle ripples on Crossing, foreground bottom roses & drifting petals on Court of Roses). */
UCLASS()
class DREAMASH_API ADreamAshStage3DActor : public AActor
{
	GENERATED_BODY()

public:
	ADreamAshStage3DActor();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Builds the faithful unstretched backdrop, 3D normal-mapped floor, lights, and atmospheric props for StageId (0..6). */
	void BuildStage(int32 InStageId);

	/** Updates panoramic backdrop tracking, live weather/petals, and directional character-silhouette floor shadows. */
	void UpdateFrame(const FVector& CameraLoc, ADreamAshFighter* P1, ADreamAshFighter* P2);

	/** Deterministic query helper (also used by automated tests). */
	static FAshStageLightProfile GetLightProfile(int32 StageId);

	/** Computes floor (X, Y) projection of a world 3D point (X, Y, Z) onto Z=0 for StageId's light direction. */
	static FVector2D ProjectPointToFloor(const FVector& WorldPoint, const FAshStageLightProfile& Profile);

	UProceduralMeshComponent* GetFighterShadowComponent(int32 SlotIdx) const { return (SlotIdx >= 0 && SlotIdx < 2) ? FighterShadowMesh[SlotIdx].Get() : nullptr; }
	UTexture2D* GetLastFighterShadowTexture(int32 SlotIdx) const { return (SlotIdx >= 0 && SlotIdx < 2) ? LastShadowTex[SlotIdx].Get() : nullptr; }
	UProceduralMeshComponent* GetWeatherMeshComponent() const { return WeatherFgMesh.Get(); }
	UProceduralMeshComponent* GetWeatherBgMeshComponent() const { return WeatherBgMesh.Get(); }
	int32 GetForegroundRoseCount() const { return RoseBeds.Num(); }
	bool AreForegroundRosesUniformlyScaled() const;
	void AdvanceStageAnimTime(float ExtraSeconds) { StageAnimTime += ExtraSeconds; }

	int32 BuiltStageId = -1;
	FAshStageLightProfile ActiveProfile;
	int32 LoadedTripoPropCount = 0;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> FloorMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> VistaMesh;

	/** Midground & foreground live 3D weather/petal meshes (Crossing rain & splash ripples; Court of Roses drifting petals). */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> WeatherBgMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> WeatherFgMesh;

	/** Live character-silhouette projected ground shadow meshes for P1 & P2. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> FighterShadowMesh[2];

	/** Live projected ground shadow meshes for active puppets / shadow doubles (up to 6). */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> SubShadowMesh[6];

	struct FRoseBedPlacement
	{
		FVector BaseLoc = FVector::ZeroVector;
		float HeightUU = 0.f;
		float SwayPhase = 0.f;
	};

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPaperSpriteComponent>> RoseBeds;

	TArray<FRoseBedPlacement> RoseBedPlacements;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FighterShadowMID[2];

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SubShadowMID[6];

	TWeakObjectPtr<UTexture2D> LastShadowTex[2];
	TWeakObjectPtr<UTexture2D> LastSubShadowTex[6];

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> SpawnedLightActors;

	float VistaWorldWidth = 2140.f;
	float VistaWorldHeight = 726.f;
	float CurrentVistaCenterX = 0.f;
	float CurrentVistaScale = 1.f;
	float SeamY = -410.f;
	float StageAnimTime = 1.25f;

	FVector VistaUVToWorld(float U, float V, float YOffset = 1.6f) const;
	void ClearSpawnedStage();
	void SpawnStageLighting(int32 StageId);
	void BuildFaithfulBackdrop(int32 StageId);
	void BuildFaithful3DFloorAndDecor(int32 StageId);
	void UpdateStageWeatherAndPetals(const FVector& CameraLoc);

	void UpdateSingleCharacterShadow(int32 SlotIdx, ADreamAshFighter* Fighter);
	void UpdatePuppetAndDoubleShadows(ADreamAshFighter* P1, ADreamAshFighter* P2);
};
