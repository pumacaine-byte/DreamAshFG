#include "EclipseMantle.h"
#include "AshEclipse.h"
#include "AshFighterArt.h"
#include "PaperSpriteComponent.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

UEclipseMantle::UEclipseMantle(const FObjectInitializer& Initializer):Super(Initializer)
{
    PrimaryComponentTick.bCanEverTick=false;
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
    SetCanEverAffectNavigation(false);
    SetCastShadow(false);
    TranslucencySortPriority=-3;
    SetVisibility(false);
}

void UEclipseMantle::Pose(UPaperSpriteComponent* Source,float Age,float Remaining,float Rush,float Fold,bool Casting)
{
    if(IsVisible() && Age==LastAge && GetNumSections())return;
    if(!MaterialInk)
    {
        auto* White=LoadObject<UTexture2D>(nullptr,TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
        UMaterialInterface* Base=LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Paper2D/TranslucentUnlitSpriteMaterial.TranslucentUnlitSpriteMaterial"));
        if(!White || !Base) return;
        MaterialInk=UMaterialInstanceDynamic::Create(Base,this);
        if(IsVisible() && Age==LastAge && GetNumSections())return;
    if(!MaterialInk) return;
        MaterialInk->SetTextureParameterValue(TEXT("SpriteTexture"),White);
        SetMaterial(0,MaterialInk);
    }
    if(!IsVisible() || Age<LastAge)
    {
        Trail=Rush;
        CastWeight=Casting?1.f:0.f;
    }
    else if(Age!=LastAge)
    {
        // Integrate only when the install clock steps. Hitstop holds the exact same wing pose.
        CastWeight=FMath::Lerp(CastWeight,Casting?1.f:0.f,.28f);
        Trail=FMath::Lerp(Trail,Rush,.24f);
    }
    LastAge=Age;
    SetRelativeLocation(FVector(0,-6,(137-58*Fold)*AshFighterArt::Scale-148));
    const int32 Old=Positions.Num();
    Positions.Reset(3400);
    Colors.Reset(3400);
    auto Vertex=[&](AshImpact::P P,AshImpact::Color C)
    {
        Positions.Add(FVector(P.x*AshFighterArt::Scale,0,-P.y*AshFighterArt::Scale));
        Colors.Add(FLinearColor(C.r,C.g,C.b,C.a).ToFColor(false));
    };
    auto Add=[&](AshImpact::P A,AshImpact::P B,AshImpact::P C,AshImpact::Color CA,AshImpact::Color CB,AshImpact::Color CC)
    {
        Vertex(A,CA);Vertex(B,CB);Vertex(C,CC);
    };
    AshEclipse::Wings(Age,Remaining,Trail,Fold,CastWeight,Add);
    if(Old!=Positions.Num() || GetNumSections()==0)
    {
        TArray<int32> Triangles;
        Triangles.Reserve(Positions.Num());
        for(int32 I=0;I<Positions.Num();I++) Triangles.Add(I);
        TArray<FVector2D> UV;
        UV.Init(FVector2D(.5,.5),Positions.Num());
        CreateMeshSection(0,Positions,Triangles,TArray<FVector>(),UV,Colors,TArray<FProcMeshTangent>(),false);
    }
    else UpdateMeshSection(0,Positions,TArray<FVector>(),TArray<FVector2D>(),Colors,TArray<FProcMeshTangent>());
    SetVisibility(true);
}
