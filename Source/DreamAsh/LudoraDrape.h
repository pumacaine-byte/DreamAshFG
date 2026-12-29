#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "WaltzMotion.h"
#include "AshWind.h"
#include "ViardicRig.h"
#include "LudoraDrape.generated.h"

class ADreamAshFighter;
class UPaperSpriteComponent;
class UMaterialInstanceDynamic;
class UTexture2D;

/** Presentation only. Registered to the existing Paper2D component, so camera
 * scale, throw pivots, facing, floor position and depth order stay shared. */
UCLASS()
class DREAMASH_API ULudoraDrape : public UProceduralMeshComponent
{
    GENERATED_BODY()
public:
    ULudoraDrape(const FObjectInitializer& ObjectInitializer);
    void ResetMotion();
    bool Present(const ADreamAshFighter& Fighter,UPaperSpriteComponent* Sprite,int32 SimulationTick);

    UTexture2D* SurfaceTexture(UTexture2D* Plate) const;
    const ViardicRig::Track& BladeMotion() const { return Duellist; }
private:
    ViardicRig::Track Duellist;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> RigAtlas;
    // Both rigs share the dynamic mesh and preserve the Paper2D pivot.
    Atelier::Motion Wind;
    TUniquePtr<Atelier::Surface> Garment;
    Waltz::Motion Motion;
    int32 LastStep=INDEX_NONE,PreviousPose=INDEX_NONE,PreviousFrame=INDEX_NONE;
    int32 PreviousState=INDEX_NONE,PreviousCast=INDEX_NONE;
    bool bLanded=false;
    TArray<Waltz::Envelope> Surface;
    TArray<FVector> Positions;
    TArray<FVector2D> Coordinates;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Ink;
    TWeakObjectPtr<UTexture2D> PreviousTexture;

    void AdvanceMotion(const ADreamAshFighter& Fighter,int32 Pose);
};

