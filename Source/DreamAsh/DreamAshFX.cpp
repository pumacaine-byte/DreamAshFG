#include "DreamAshFX.h"
#include "DreamAshSpriteCache.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Engine/Engine.h"

// Shared runtime materials (built once): translucent for afterimages, additive for sparks/dust glow.
static TWeakObjectPtr<UMaterial> GFxTranslucentMaterial;
static TWeakObjectPtr<UMaterial> GFxAdditiveMaterial;

void DreamAshAddGraphExpression(UMaterial* Material, UMaterialExpression* Expression)
{
#if WITH_EDITOR
	if (Material && Expression)
	{
		Material->GetExpressionCollection().AddExpression(Expression);
	}
#endif
}

void DreamAshConnectMaterialInput(UMaterial* Material, EMaterialProperty Property, UMaterialExpression* Expression)
{
#if WITH_EDITORONLY_DATA
	if (!Material || !Expression)
	{
		return;
	}
	UMaterialEditorOnlyData* Data = Material->GetEditorOnlyData();
	if (!Data)
	{
		return;
	}
	switch (Property)
	{
	case MP_EmissiveColor:
		Data->EmissiveColor.Expression = Expression;
		break;
	case MP_OpacityMask:
		Data->OpacityMask.Expression = Expression;
		break;
	case MP_Opacity:
		Data->Opacity.Expression = Expression;
		break;
	default:
		break;
	}
#endif
}

static UMaterial* GetFxSharedMaterial(const bool bAdditive)
{
	TWeakObjectPtr<UMaterial>& Cached = bAdditive ? GFxAdditiveMaterial : GFxTranslucentMaterial;
	if (Cached.IsValid())
	{
		return Cached.Get();
	}

	UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
	Mat->AddToRoot();
	Mat->MaterialDomain = MD_Surface;
	Mat->BlendMode = bAdditive ? BLEND_Additive : BLEND_Translucent;
	Mat->SetShadingModel(MSM_Unlit);
	Mat->TwoSided = true;

#if WITH_EDITORONLY_DATA
	UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();

	UMaterialExpressionTextureSampleParameter2D* TexSample = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
	TexSample->ParameterName = FName("SpriteTexture");
	Mat->GetExpressionCollection().AddExpression(TexSample);

	UMaterialExpressionTextureCoordinate* TexCoord = NewObject<UMaterialExpressionTextureCoordinate>(Mat);
	Mat->GetExpressionCollection().AddExpression(TexCoord);
	TexSample->Coordinates.Expression = TexCoord;

	UMaterialExpressionVectorParameter* Tint = NewObject<UMaterialExpressionVectorParameter>(Mat);
	Tint->ParameterName = FName("FxTint");
	Tint->DefaultValue = FLinearColor::White;
	Mat->GetExpressionCollection().AddExpression(Tint);

	// Color = SpriteTexture * Tint
	UMaterialExpressionMultiply* ColorMul = NewObject<UMaterialExpressionMultiply>(Mat);
	ColorMul->A.Expression = TexSample;
	ColorMul->B.Expression = Tint;
	Mat->GetExpressionCollection().AddExpression(ColorMul);

	if (bAdditive)
	{
		// Additive glow: intensity lives in the scalar, folded into the color.
		UMaterialExpressionScalarParameter* Intensity = NewObject<UMaterialExpressionScalarParameter>(Mat);
		Intensity->ParameterName = FName("FxOpacity");
		Intensity->DefaultValue = 1.f;
		Mat->GetExpressionCollection().AddExpression(Intensity);

		UMaterialExpressionMultiply* IntensityMul = NewObject<UMaterialExpressionMultiply>(Mat);
		IntensityMul->A.Expression = ColorMul;
		IntensityMul->B.Expression = Intensity;
		Mat->GetExpressionCollection().AddExpression(IntensityMul);
		Ed->EmissiveColor.Expression = IntensityMul;
	}
	else
	{
		Ed->EmissiveColor.Expression = ColorMul;

		// Translucent alpha = texture alpha * FxOpacity
		UMaterialExpressionScalarParameter* Opacity = NewObject<UMaterialExpressionScalarParameter>(Mat);
		Opacity->ParameterName = FName("FxOpacity");
		Opacity->DefaultValue = 1.f;
		Mat->GetExpressionCollection().AddExpression(Opacity);

		// Alpha lives on texture sample output index 4 (0=RGB, 1=R, 2=G, 3=B, 4=A, 5=RGBA).
		UMaterialExpressionMultiply* OpacityMul = NewObject<UMaterialExpressionMultiply>(Mat);
		OpacityMul->A.Connect(4, TexSample);
		OpacityMul->B.Expression = Opacity;
		Mat->GetExpressionCollection().AddExpression(OpacityMul);
		Ed->Opacity.Expression = OpacityMul;
	}

	Mat->PostEditChange();
#endif
	Cached = Mat;
	return Mat;
}

ADreamAshFxQuad::ADreamAshFxQuad()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	QuadComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("QuadComp"));
	QuadComp->SetupAttachment(Root);
	QuadComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	QuadComp->SetCastShadow(false);
	// Roll = +90 deg rotates Plane normal (+Z) onto +Y (facing StageCamera at +Y) with +X right and -Z down.
	QuadComp->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));

	if (UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
	{
		QuadComp->SetStaticMesh(Plane);
	}
}

void ADreamAshFxQuad::Configure(const bool bAdditive, UTexture2D* Texture, FLinearColor Tint, float InLifeSeconds, float InStartOpacity, FVector InVelocityUU, float InEndScale)
{
	LifeSeconds = FMath::Max(0.05f, InLifeSeconds);
	Remaining = LifeSeconds;
	StartOpacity = InStartOpacity;
	Velocity = InVelocityUU;
	StartScale = 1.f;
	EndScale = InEndScale;

	UMaterial* Base = GetFxSharedMaterial(bAdditive);
	if (!Base)
	{
		Destroy();
		return;
	}
	Mid = UMaterialInstanceDynamic::Create(Base, this);
	if (Mid)
	{
		if (Texture)
		{
			Mid->SetTextureParameterValue(FName("SpriteTexture"), Texture);
		}
		Mid->SetVectorParameterValue(FName("FxTint"), Tint);
		Mid->SetScalarParameterValue(FName("FxOpacity"), StartOpacity);
		QuadComp->SetMaterial(0, Mid);
	}
}

void ADreamAshFxQuad::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Remaining -= DeltaSeconds;
	if (Remaining <= 0.f)
	{
		Destroy();
		return;
	}

	// Quadratic fade-out keeps the flash punchy at impact and clean at the tail.
	const float T = Remaining / LifeSeconds;
	const float Alpha = StartOpacity * T * T;
	if (Mid)
	{
		Mid->SetScalarParameterValue(FName("FxOpacity"), Alpha);
	}

	const float Scale = FMath::Lerp(StartScale, EndScale, 1.f - T);
	QuadComp->SetRelativeScale3D(FVector(Scale, Scale, 1.f));

	AddActorWorldOffset(Velocity * DeltaSeconds);
}

void ADreamAshFXLibrary::SpawnAfterimage(UWorld* World, UTexture2D* Texture, FVector Location, FVector2D SizeUU, FLinearColor Tint, float LifeSeconds, float Opacity)
{
	if (!World || !Texture)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADreamAshFxQuad* Quad = World->SpawnActor<ADreamAshFxQuad>(ADreamAshFxQuad::StaticClass(), Location, FRotator::ZeroRotator, Params);
	if (!Quad)
	{
		return;
	}
	// The rolled quad lies in X/Z. Use both dimensions of the scaled sprite
	// and its signed width to retain the original pose and facing.
	Quad->SetActorScale3D(FVector(SizeUU.X/100.,1.,SizeUU.Y/100.));
	Quad->Configure(false, Texture, Tint, LifeSeconds, Opacity, FVector::ZeroVector, 0.85f);
}
