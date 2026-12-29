#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "EclipseMantle.generated.h"

class UPaperSpriteComponent;
class UMaterialInstanceDynamic;

UCLASS()
class DREAMASH_API UEclipseMantle : public UProceduralMeshComponent
{
    GENERATED_BODY()
public:
    UEclipseMantle(const FObjectInitializer& Initializer);
    void Pose(UPaperSpriteComponent* Source,float Age,float Remaining,float Rush,float Fold,bool Casting);
private:
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> MaterialInk;
    TArray<FVector> Positions;
    TArray<FColor> Colors;
    float CastWeight=0,Trail=0,LastAge=-1;
};
