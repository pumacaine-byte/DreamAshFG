#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProceduralMeshComponent.h"
#include "AshStage3D.h"
#include "DreamAshTypes.h"
#include "AshMenuDiorama.generated.h"

class ADreamAshFighter;
class ADreamAshGameMode;
class UMaterialInstanceDynamic;
class UPaperSpriteComponent;
class UTexture2D;

/** Live 3D multi-scene off-hours storyline diorama director behind the DreamAsh Main Menu:
 *  - Cycles through 5 bespoke 4K `4x-UltraSharp` rooms with real 2K normal-mapped 3D floors & 3D lighting:
 *      0: Carmilla's Midnight Velvet Parlor ("VAMPIRE WORLD PLAN" chalkboard, fireplace, macarons, cat & rat chase)
 *      1: Viardic's Rose-Flooded Moonlit Conservatory (300 roses in vases/buckets/teapots + armor holding bouquet)
 *      2: Late-Night Canal Ramen Cart (Reiju, Mule & stranded Yuriho + cyan Shadow Double by "LAST TRAIN ENDED")
 *      3: Ludora's Midnight Witch Vinyl Lounge (spinning gramophone, tarot & grooving shadow marionettes)
 *      4: Priest David's Dawn Rooftop Terrace (morning kata, steaming tea & bat-wing sock clipped on clothesline)
 *  - Spawns real gameplay-animated `ADreamAshFighter` actors + animated familiars/puppets casting 5-tap soft-penumbra
 *    directional shadows onto the 3D floor while smoothly panning the 3D camera and crossfading between scenes. */
UCLASS()
class DREAMASH_API ADreamAshMenuDioramaActor : public AActor
{
	GENERATED_BODY()

public:
	static constexpr int32 NumScenes = 5;
	static constexpr int32 MaxDioramaFighters = 3;
	static constexpr int32 MaxDioramaProps = 4;

	ADreamAshMenuDioramaActor();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Initializes the diorama starting immediately on Scene 0 (Carmilla), followed by Scene 1 (Viardic). */
	void InitializeDiorama(ADreamAshGameMode* InGameMode, int32 StartScene = 0);

	/** Immediately switches to a specific scene (0..4) without waiting for fade (used on init & menu tour capture). */
	void SetSceneImmediate(int32 NewSceneId, float InitialElapsed = 0.f);

	/** Triggers a smooth cinema crossfade to the next scene (or explicit target scene). */
	void RequestNextScene(int32 ExplicitScene = -1);

	/** Advances 60 FPS character choreography, familiar animations, 3D room particles, floor shadows, and camera pan. */
	void TickDiorama(float DeltaSeconds);

	/** Current 3D camera location & rotation for `MenuCamera`. */
	void GetCameraView(FVector& OutLocation, FRotator& OutRotation) const;

	/** 0.0 during scene playback -> smoothly rises to 1.0 across scene switch -> returns to 0.0. */
	float GetTransitionFadeAlpha() const { return CrossfadeAlpha; }

	int32 GetActiveSceneIndex() const { return ActiveSceneId; }
	float GetSceneProgress01() const;

	static const TCHAR* GetSceneTitle(int32 SceneId);
	static const TCHAR* GetSceneCaption(int32 SceneId);
	static FLinearColor GetSceneAccentColor(int32 SceneId);
	static FAshStageLightProfile GetSceneLightProfile(int32 SceneId);
	static int32 GetSceneCelHomeStage(int32 SceneId);

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> FloorMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> VistaMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> ParticleBgMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> ParticleFgMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> FighterShadowMesh[MaxDioramaFighters];

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> PropShadowMesh[MaxDioramaProps];

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPaperSpriteComponent> PropSpriteComp[MaxDioramaProps];

	UPROPERTY(Transient)
	TObjectPtr<ADreamAshFighter> DioramaFighters[MaxDioramaFighters];

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FighterShadowMID[MaxDioramaFighters];

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PropShadowMID[MaxDioramaProps];

	TWeakObjectPtr<UTexture2D> LastFighterShadowTex[MaxDioramaFighters];
	TWeakObjectPtr<UTexture2D> LastPropShadowTex[MaxDioramaProps];

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> SpawnedLightActors;

	UPROPERTY(Transient)
	TObjectPtr<ADreamAshGameMode> GameModeRef;

	int32 ActiveSceneId = -1;
	int32 PendingSceneId = -1;
	bool bCrossfadingOut = false;
	bool bCrossfadingIn = false;
	float CrossfadeAlpha = 0.f;

	float SceneElapsed = 0.f;
	float SceneDuration = 11.2f;
	double StepAccumulator = 0.0;
	int32 SceneTickCount = 0;

	FAshStageLightProfile ActiveProfile;
	float VistaWorldWidth = 1240.f;
	float SeamY = -390.f;
	FVector CurrentCamLoc = FVector(15.f, 675.f, 178.f);
	FRotator CurrentCamRot = FRotator(-1.0f, -90.f, 0.f);

	void ClearSceneActors();
	void BuildSceneBackdropAndFloor(int32 SceneId);
	void SpawnSceneLighting(int32 SceneId);
	void SpawnSceneCast(int32 SceneId);

	void StepCastChoreography60Hz();
	void UpdateAnimatedPropsAndFamiliars();
	void UpdateRoomParticles();
	void UpdateFighterShadow(int32 SlotIdx);
	void UpdatePropShadow(int32 PropIdx, UTexture2D* Tex, const FVector& WorldRoot, float WidthUU, float HeightUU, int32 FaceSign, float OpacityScale);
	void UpdatePanningCamera();
};
