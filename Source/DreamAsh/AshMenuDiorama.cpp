#include "AshMenuDiorama.h"
#include "DreamAshFighter.h"
#include "DreamAshGameMode.h"
#include "DreamAshSpriteCache.h"
#include "AshFighterArt.h"
#include "AshCelLight.h"
#include "PaperSprite.h"
#include "PaperSpriteComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PointLight.h"
#include "Engine/SkyLight.h"
#include "Engine/Texture2D.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"

namespace
{
	float MenuHash01(int32 Seed)
	{
		uint32 H = static_cast<uint32>(Seed) * 747796405u + 2891336453u;
		H = ((H >> ((H >> 28u) + 4u)) ^ H) * 277803737u;
		H = (H >> 22u) ^ H;
		return float(H & 0x00FFFFFFu) / float(0x01000000u);
	}

	float SmoothCos01(float T01)
	{
		const float C = FMath::Clamp(T01, 0.f, 1.f);
		return 0.5f - 0.5f * FMath::Cos(C * PI);
	}
}

ADreamAshMenuDioramaActor::ADreamAshMenuDioramaActor()
{
	PrimaryActorTick.bCanEverTick = false;

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	SetRootComponent(RootScene);

	auto MakeMesh = [&](const TCHAR* Name, int32 SortOrder = 0) -> UProceduralMeshComponent*
	{
		UProceduralMeshComponent* M = CreateDefaultSubobject<UProceduralMeshComponent>(Name);
		M->SetupAttachment(RootScene);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetGenerateOverlapEvents(false);
		M->SetCanEverAffectNavigation(false);
		M->SetCastShadow(false);
		M->TranslucencySortPriority = SortOrder;
		M->bUseAsyncCooking = true;
		return M;
	};

	FloorMesh      = MakeMesh(TEXT("MenuFloorMesh"), 0);
	VistaMesh      = MakeMesh(TEXT("MenuVistaMesh"), 0);
	ParticleBgMesh = MakeMesh(TEXT("MenuParticleBg"), -3);
	ParticleFgMesh = MakeMesh(TEXT("MenuParticleFg"), 14);

	for (int32 i = 0; i < MaxDioramaFighters; ++i)
	{
		FighterShadowMesh[i] = MakeMesh(*FString::Printf(TEXT("MenuFighterShadow_%d"), i), -8 + i);
		FighterShadowMesh[i]->SetVisibility(false);
	}
	for (int32 j = 0; j < MaxDioramaProps; ++j)
	{
		PropShadowMesh[j] = MakeMesh(*FString::Printf(TEXT("MenuPropShadow_%d"), j), -12 + j);
		PropShadowMesh[j]->SetVisibility(false);

		UPaperSpriteComponent* SC = CreateDefaultSubobject<UPaperSpriteComponent>(*FString::Printf(TEXT("MenuPropSprite_%d"), j));
		SC->SetupAttachment(RootScene);
		SC->SetMobility(EComponentMobility::Movable);
		SC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SC->SetCastShadow(false);
		SC->TranslucencySortPriority = 6 + j;
		SC->SetVisibility(false);
		PropSpriteComp[j] = SC;
	}
}

void ADreamAshMenuDioramaActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearSceneActors();
	Super::EndPlay(EndPlayReason);
}

const TCHAR* ADreamAshMenuDioramaActor::GetSceneTitle(int32 SceneId)
{
	static const TCHAR* Titles[NumScenes] = {
		TEXT("CARMILLA'S MIDNIGHT PARLOR"),
		TEXT("VIARDIC'S CONSERVATORY"),
		TEXT("CANAL RAMEN  ·  00:30"),
		TEXT("LUDORA'S VINYL PARLOR"),
		TEXT("SANCTUM BELL-TOWER ROOF"),
	};
	return Titles[FMath::Clamp(SceneId, 0, NumScenes - 1)];
}

const TCHAR* ADreamAshMenuDioramaActor::GetSceneCaption(int32 SceneId)
{
	static const TCHAR* Captions[NumScenes] = {
		TEXT("Step 1: Revise world conquest board.  Step 2: Keep the cat away from the macarons."),
		TEXT("Three hundred crimson roses arrived at midnight. He ran out of vases two hundred ago."),
		TEXT("Last train ended. Mule still insists Yuriho's noodle receipt is not an entry permit."),
		TEXT("Late-night vinyl session. The shadow marionettes refuse to stay off the rug."),
		TEXT("Morning kata and green tea at dawn. Somebody left one bat-wing sock in the laundry."),
	};
	return Captions[FMath::Clamp(SceneId, 0, NumScenes - 1)];
}

FLinearColor ADreamAshMenuDioramaActor::GetSceneAccentColor(int32 SceneId)
{
	static const FLinearColor Accents[NumScenes] = {
		FLinearColor(0.96f, 0.22f, 0.38f, 1.f), // 0 Carmilla crimson
		FLinearColor(0.84f, 0.72f, 1.00f, 1.f), // 1 Viardic moonlit silver-violet
		FLinearColor(1.00f, 0.62f, 0.24f, 1.f), // 2 Ramen lantern amber
		FLinearColor(0.74f, 0.38f, 1.00f, 1.f), // 3 Ludora witch violet
		FLinearColor(1.00f, 0.82f, 0.44f, 1.f), // 4 David dawn gold
	};
	return Accents[FMath::Clamp(SceneId, 0, NumScenes - 1)];
}

int32 ADreamAshMenuDioramaActor::GetSceneCelHomeStage(int32 SceneId)
{
	// Maps each menu room to the closest stage rim-lighting palette in AshCelLight!
	static constexpr int32 StageMap[NumScenes] = { 0, 6, 5, 3, 4 };
	return StageMap[FMath::Clamp(SceneId, 0, NumScenes - 1)];
}

FAshStageLightProfile ADreamAshMenuDioramaActor::GetSceneLightProfile(int32 SceneId)
{
	FAshStageLightProfile P;
	switch (FMath::Clamp(SceneId, 0, NumScenes - 1))
	{
	case 0: // Carmilla's Parlor: warm fireplace glow from back-left + cool gothic window moonlight from right
		P.LightDirToSource  = FVector(-0.34f, -0.62f, 0.70f).GetSafeNormal();
		P.SunColor          = FLinearColor(1.00f, 0.82f, 0.66f);
		P.SunIntensity      = 4.8f;
		P.SkyColor          = FLinearColor(0.48f, 0.36f, 0.56f);
		P.SkyIntensity      = 2.1f;
		P.ShadowColor       = FLinearColor(0.014f, 0.006f, 0.018f, 1.f);
		P.ShadowMaxOpacity  = 0.74f;
		P.ShadowLengthScale = 0.82f;
		P.FloorRoughness    = 0.38f;
		P.FloorMetallic     = 0.05f;
		break;

	case 1: // Viardic's Conservatory: bright full moon streaming through arched glass conservatory on upper-left
		P.LightDirToSource  = FVector(-0.44f, -0.56f, 0.70f).GetSafeNormal();
		P.SunColor          = FLinearColor(0.80f, 0.88f, 1.00f);
		P.SunIntensity      = 5.2f;
		P.SkyColor          = FLinearColor(0.46f, 0.52f, 0.74f);
		P.SkyIntensity      = 2.2f;
		P.ShadowColor       = FLinearColor(0.008f, 0.010f, 0.024f, 1.f);
		P.ShadowMaxOpacity  = 0.78f;
		P.ShadowLengthScale = 0.88f;
		P.FloorRoughness    = 0.20f;
		P.FloorMetallic     = 0.08f;
		break;

	case 2: // Canal Ramen Cart: warm yatai lanterns on left + crisp station fluorescent/vending glow on right
		P.LightDirToSource  = FVector(-0.28f, -0.64f, 0.71f).GetSafeNormal();
		P.SunColor          = FLinearColor(0.96f, 0.86f, 0.74f);
		P.SunIntensity      = 4.6f;
		P.SkyColor          = FLinearColor(0.32f, 0.48f, 0.66f);
		P.SkyIntensity      = 2.0f;
		P.ShadowColor       = FLinearColor(0.005f, 0.009f, 0.018f, 1.f);
		P.ShadowMaxOpacity  = 0.80f;
		P.ShadowLengthScale = 0.84f;
		P.FloorRoughness    = 0.16f;
		P.FloorMetallic     = 0.14f;
		break;

	case 3: // Ludora's Vinyl Lounge: starry arched windows & warm brass gramophone candles on upper-right
		P.LightDirToSource  = FVector(0.32f, -0.62f, 0.71f).GetSafeNormal();
		P.SunColor          = FLinearColor(0.94f, 0.80f, 0.96f);
		P.SunIntensity      = 4.7f;
		P.SkyColor          = FLinearColor(0.46f, 0.34f, 0.64f);
		P.SkyIntensity      = 2.1f;
		P.ShadowColor       = FLinearColor(0.012f, 0.006f, 0.022f, 1.f);
		P.ShadowMaxOpacity  = 0.74f;
		P.ShadowLengthScale = 0.82f;
		P.FloorRoughness    = 0.34f;
		P.FloorMetallic     = 0.06f;
		break;

	case 4: // David's Dawn Rooftop: radiant golden morning sun rising on upper-right horizon
	default:
		P.LightDirToSource  = FVector(0.42f, -0.58f, 0.69f).GetSafeNormal();
		P.SunColor          = FLinearColor(1.00f, 0.84f, 0.58f);
		P.SunIntensity      = 5.6f;
		P.SkyColor          = FLinearColor(0.74f, 0.58f, 0.66f);
		P.SkyIntensity      = 2.3f;
		P.ShadowColor       = FLinearColor(0.024f, 0.014f, 0.022f, 1.f);
		P.ShadowMaxOpacity  = 0.76f;
		P.ShadowLengthScale = 0.90f;
		P.FloorRoughness    = 0.30f;
		P.FloorMetallic     = 0.05f;
		break;
	}
	return P;
}

float ADreamAshMenuDioramaActor::GetSceneProgress01() const
{
	return FMath::Clamp(SceneElapsed / FMath::Max(1.f, SceneDuration), 0.f, 1.f);
}

void ADreamAshMenuDioramaActor::InitializeDiorama(ADreamAshGameMode* InGameMode, int32 StartScene)
{
	GameModeRef = InGameMode;
	AshCel::Warm();
	SetSceneImmediate(FMath::Clamp(StartScene, 0, NumScenes - 1), 0.f);
}

void ADreamAshMenuDioramaActor::ClearSceneActors()
{
	for (int32 i = 0; i < MaxDioramaFighters; ++i)
	{
		if (IsValid(DioramaFighters[i]))
		{
			DioramaFighters[i]->Destroy();
		}
		DioramaFighters[i] = nullptr;
		if (FighterShadowMesh[i])
		{
			FighterShadowMesh[i]->ClearAllMeshSections();
			FighterShadowMesh[i]->SetVisibility(false);
		}
		LastFighterShadowTex[i].Reset();
	}

	for (int32 j = 0; j < MaxDioramaProps; ++j)
	{
		if (PropSpriteComp[j])
		{
			PropSpriteComp[j]->SetVisibility(false);
			PropSpriteComp[j]->SetSprite(nullptr);
		}
		if (PropShadowMesh[j])
		{
			PropShadowMesh[j]->ClearAllMeshSections();
			PropShadowMesh[j]->SetVisibility(false);
		}
		LastPropShadowTex[j].Reset();
	}

	if (FloorMesh) FloorMesh->ClearAllMeshSections();
	if (VistaMesh) VistaMesh->ClearAllMeshSections();
	if (ParticleBgMesh) { ParticleBgMesh->ClearAllMeshSections(); ParticleBgMesh->SetVisibility(false); }
	if (ParticleFgMesh) { ParticleFgMesh->ClearAllMeshSections(); ParticleFgMesh->SetVisibility(false); }

	for (AActor* LightActor : SpawnedLightActors)
	{
		if (IsValid(LightActor))
		{
			LightActor->Destroy();
		}
	}
	SpawnedLightActors.Reset();
}

void ADreamAshMenuDioramaActor::SetSceneImmediate(int32 NewSceneId, float InitialElapsed)
{
	ClearSceneActors();

	ActiveSceneId = (NewSceneId % NumScenes + NumScenes) % NumScenes;
	PendingSceneId = -1;
	bCrossfadingOut = false;
	bCrossfadingIn = false;
	CrossfadeAlpha = 0.f;
	SceneElapsed = 0.f;
	StepAccumulator = 0.0;
	SceneTickCount = 0;
	ActiveProfile = GetSceneLightProfile(ActiveSceneId);

	if (GameModeRef)
	{
		GameModeRef->HomeStage = GetSceneCelHomeStage(ActiveSceneId);
	}

	BuildSceneBackdropAndFloor(ActiveSceneId);
	SpawnSceneLighting(ActiveSceneId);
	SpawnSceneCast(ActiveSceneId);

	// Fast-forward deterministic choreography if an initial elapsed offset was requested (e.g. MenuTour mid-pan shots)
	const int32 WarmTicks = FMath::Clamp(FMath::RoundToInt(InitialElapsed * 60.f), 1, 900);
	for (int32 t = 0; t < WarmTicks; ++t)
	{
		StepCastChoreography60Hz();
	}
	SceneElapsed = FMath::Max(0.f, InitialElapsed);

	UpdatePanningCamera();
	UpdateAnimatedPropsAndFamiliars();
	UpdateRoomParticles();
	for (int32 i = 0; i < MaxDioramaFighters; ++i)
	{
		UpdateFighterShadow(i);
	}
}

void ADreamAshMenuDioramaActor::RequestNextScene(int32 ExplicitScene)
{
	const int32 Next = (ExplicitScene >= 0) ? (ExplicitScene % NumScenes) : ((ActiveSceneId + 1) % NumScenes);
	if (Next == ActiveSceneId && !bCrossfadingOut) return;
	PendingSceneId = Next;
	bCrossfadingOut = true;
	bCrossfadingIn = false;
}

void ADreamAshMenuDioramaActor::BuildSceneBackdropAndFloor(int32 SceneId)
{
	// Exact 4096x2048 power-of-two dimensions emitted by Pipeline/build_menu_diorama_assets.py (zero stretching!)
	static constexpr int32 SeamPx[NumScenes] = { 1880, 1898, 1786, 1862, 1843 };
	static constexpr int32 ExtPx[NumScenes]  = {  168,  150,  262,  186,  205 };

	const int32 S = FMath::Clamp(SceneId, 0, NumScenes - 1);
	SeamY = -390.f;
	const float OrigUpperWorldH = 548.f;
	const float UUPerPixel = OrigUpperWorldH / float(SeamPx[S]);
	const float TotalTexH = float(SeamPx[S] + ExtPx[S]); // 2048
	const float ZTop = TotalTexH * UUPerPixel;
	VistaWorldWidth = 4096.f * UUPerPixel; // ~1194..1257 UU (wide panning headroom at 1:1 aspect ratio!)
	const float HalfW = VistaWorldWidth * 0.5f;

	{
		TArray<FVector> V = {
			FVector(-HalfW, SeamY, 0.f),
			FVector(+HalfW, SeamY, 0.f),
			FVector(+HalfW, SeamY, ZTop),
			FVector(-HalfW, SeamY, ZTop),
		};
		TArray<FVector> N = { FVector(0, 1, 0), FVector(0, 1, 0), FVector(0, 1, 0), FVector(0, 1, 0) };
		TArray<FVector2D> UV = {
			FVector2D(0.f, 1.f),
			FVector2D(1.f, 1.f),
			FVector2D(1.f, 0.f),
			FVector2D(0.f, 0.f),
		};
		TArray<FColor> C = { FColor::White, FColor::White, FColor::White, FColor::White };
		TArray<int32> I = { 0, 2, 1, 0, 3, 2 };

		VistaMesh->CreateMeshSection(0, V, I, N, UV, C, TArray<FProcMeshTangent>(), false);
		VistaMesh->SetVisibility(true);

		if (UMaterial* Base = AshStage3DShared::GetVistaMaterial())
		{
			if (UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this))
			{
				const FString File = FString::Printf(TEXT("menu_backdrop_%d.png"), S);
				Mid->SetTextureParameterValue(FName("VistaTex"), AshStage3DShared::LoadTexture(File, TA_Clamp, TA_Clamp, true));
				Mid->SetVectorParameterValue(FName("VistaTint"), FLinearColor::White);
				VistaMesh->SetMaterial(0, Mid);
			}
		}
	}

	// Subdivided 3D perspective floor mesh at Z = 0, welded along Y = SeamY (-390 UU) forward to Y = +460 UU
	{
		const float XMin = -1800.f, XMax = 1800.f;
		const float YMin = SeamY,   YMax = 460.f;
		const float UHalfSpan = HalfW;
		const int32 DivX = 32, DivY = 14;

		TArray<FVector> V;
		TArray<FVector> N;
		TArray<FVector2D> UV;
		TArray<FColor> C;
		TArray<int32> I;
		TArray<FProcMeshTangent> Tangents;

		for (int32 iy = 0; iy < DivY; ++iy)
		{
			const float fy0 = float(iy) / float(DivY);
			const float fy1 = float(iy + 1) / float(DivY);
			const float y0 = FMath::Lerp(YMin, YMax, fy0);
			const float y1 = FMath::Lerp(YMin, YMax, fy1);
			for (int32 ix = 0; ix < DivX; ++ix)
			{
				const float fx0 = float(ix) / float(DivX);
				const float fx1 = float(ix + 1) / float(DivX);
				const float x0 = FMath::Lerp(XMin, XMax, fx0);
				const float x1 = FMath::Lerp(XMin, XMax, fx1);

				const float u0 = (x0 + UHalfSpan) / (2.f * UHalfSpan);
				const float u1 = (x1 + UHalfSpan) / (2.f * UHalfSpan);

				const int32 Base = V.Num();
				V.Add(FVector(x0, y1, 0.f));
				V.Add(FVector(x1, y1, 0.f));
				V.Add(FVector(x1, y0, 0.f));
				V.Add(FVector(x0, y0, 0.f));
				for (int32 k = 0; k < 4; ++k)
				{
					N.Add(FVector(0.f, 0.f, 1.f));
					C.Add(FColor::White);
					Tangents.Add(FProcMeshTangent(1.f, 0.f, 0.f));
				}
				UV.Add(FVector2D(u0, fy1));
				UV.Add(FVector2D(u1, fy1));
				UV.Add(FVector2D(u1, fy0));
				UV.Add(FVector2D(u0, fy0));

				I.Add(Base + 0); I.Add(Base + 1); I.Add(Base + 2);
				I.Add(Base + 0); I.Add(Base + 2); I.Add(Base + 3);
			}
		}

		FloorMesh->CreateMeshSection(0, V, I, N, UV, C, Tangents, false);
		FloorMesh->SetVisibility(true);

		if (UMaterial* Base = AshStage3DShared::GetLitMaterial())
		{
			if (UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this))
			{
				const FString AlbedoFile = FString::Printf(TEXT("menu_floor_%d.png"), S);
				const FString NormalFile = FString::Printf(TEXT("menu_floor_%d_n.png"), S);
				Mid->SetTextureParameterValue(FName("AlbedoTex"), AshStage3DShared::LoadTexture(AlbedoFile, TA_Mirror, TA_Clamp, true));
				Mid->SetTextureParameterValue(FName("NormalTex"), AshStage3DShared::LoadTexture(NormalFile, TA_Mirror, TA_Clamp, false));
				Mid->SetVectorParameterValue(FName("ColorTint"), FLinearColor::White);
				Mid->SetScalarParameterValue(FName("Roughness"), ActiveProfile.FloorRoughness);
				Mid->SetScalarParameterValue(FName("Metallic"), ActiveProfile.FloorMetallic);
				Mid->SetScalarParameterValue(FName("EmissiveBoost"), 0.44f);
				Mid->SetScalarParameterValue(FName("NormalStrength"), 0.90f);
				FloorMesh->SetMaterial(0, Mid);
			}
		}
	}

	if (UMaterial* WeatherMat = AshStage3DShared::GetWeatherMaterial())
	{
		ParticleBgMesh->SetMaterial(0, WeatherMat);
		ParticleFgMesh->SetMaterial(0, WeatherMat);
	}
	if (UMaterial* GlowMat = AshStage3DShared::GetGlowMaterial())
	{
		ParticleBgMesh->SetMaterial(1, GlowMat);
		ParticleFgMesh->SetMaterial(1, GlowMat);
	}
}

void ADreamAshMenuDioramaActor::SpawnSceneLighting(int32 SceneId)
{
	UWorld* W = GetWorld();
	if (!W) return;

	const FRotator SunRot = (-ActiveProfile.LightDirToSource).Rotation();
	if (ADirectionalLight* Sun = W->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FVector(0.f, -280.f, 650.f), SunRot))
	{
		if (UDirectionalLightComponent* LC = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			LC->SetMobility(EComponentMobility::Movable);
			LC->SetIntensity(ActiveProfile.SunIntensity);
			LC->SetLightColor(ActiveProfile.SunColor);
			LC->SetCastShadows(false);
		}
		SpawnedLightActors.Add(Sun);
	}

	if (ASkyLight* Sky = W->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FVector(0.f, 0.f, 480.f), FRotator::ZeroRotator))
	{
		if (USkyLightComponent* SC = Sky->GetLightComponent())
		{
			SC->SetMobility(EComponentMobility::Movable);
			SC->SetIntensity(ActiveProfile.SkyIntensity);
			SC->SetLightColor(ActiveProfile.SkyColor);
		}
		SpawnedLightActors.Add(Sky);
	}

	auto AddPoint = [&](FVector Loc, FLinearColor Col, float Intensity, float Radius)
	{
		if (APointLight* PL = W->SpawnActor<APointLight>(APointLight::StaticClass(), Loc, FRotator::ZeroRotator))
		{
			if (UPointLightComponent* PC = PL->PointLightComponent)
			{
				PC->SetMobility(EComponentMobility::Movable);
				PC->SetLightColor(Col);
				PC->SetIntensityUnits(ELightUnits::Unitless);
				PC->SetIntensity(Intensity);
				PC->SetAttenuationRadius(Radius);
				PC->SetCastShadows(false);
			}
			SpawnedLightActors.Add(PL);
		}
	};

	switch (SceneId)
	{
	case 0: // Carmilla Parlor: warm crackling hearth firelight on left + cool moonlight by gothic window on right
		AddPoint(FVector(-260.f, -180.f, 165.f), FLinearColor(1.0f, 0.52f, 0.20f), 4200.f, 820.f);
		AddPoint(FVector(+320.f, -150.f, 220.f), FLinearColor(0.66f, 0.78f, 1.00f), 3000.f, 760.f);
		break;
	case 1: // Viardic Conservatory: silver conservatory moonbeams on left + warm brass banker's desk lamp on right
		AddPoint(FVector(-240.f, -170.f, 240.f), FLinearColor(0.74f, 0.86f, 1.00f), 4400.f, 880.f);
		AddPoint(FVector(+280.f, -150.f, 175.f), FLinearColor(1.0f, 0.76f, 0.36f), 3600.f, 740.f);
		break;
	case 2: // Canal Ramen: warm amber yatai paper lanterns on left + cool cyan vending machine glow on far right
		AddPoint(FVector(-180.f, -160.f, 185.f), FLinearColor(1.0f, 0.58f, 0.22f), 4800.f, 820.f);
		AddPoint(FVector(+380.f, -160.f, 175.f), FLinearColor(0.22f, 0.86f, 1.00f), 4000.f, 780.f);
		break;
	case 3: // Ludora Lounge: violet marionette aura on sofa + warm golden brass gramophone & candle glow
		AddPoint(FVector(-120.f, -175.f, 170.f), FLinearColor(0.78f, 0.32f, 1.00f), 3800.f, 780.f);
		AddPoint(FVector(+240.f, -160.f, 190.f), FLinearColor(1.0f, 0.74f, 0.38f), 3800.f, 780.f);
		break;
	case 4: // David Dawn Roof: warm golden sunrise across rooftop flagstones
	default:
		AddPoint(FVector(+240.f, -180.f, 230.f), FLinearColor(1.0f, 0.78f, 0.44f), 4600.f, 920.f);
		break;
	}
}

void ADreamAshMenuDioramaActor::SpawnSceneCast(int32 SceneId)
{
	UWorld* W = GetWorld();
	if (!W) return;

	auto SpawnCastMember = [&](int32 Slot, EDreamAshCharacterId CharId, float StartX, int32 Facing, float YDepthOffset = 0.f) -> ADreamAshFighter*
	{
		ADreamAshFighter* F = W->SpawnActor<ADreamAshFighter>(ADreamAshFighter::StaticClass(), FVector(StartX, YDepthOffset, 148.f), FRotator::ZeroRotator);
		if (F)
		{
			F->InitFighter(Slot, CharId, FVector2D(StartX, 0.f), Facing, GameModeRef);
			F->SetActorLocation(FVector(StartX, YDepthOffset, 148.f));
			DioramaFighters[Slot] = F;
		}
		return F;
	};

	switch (SceneId)
	{
	case 0: // Scene 0 (FIRST): Carmilla inspecting her "VAMPIRE WORLD PLAN" board in her midnight parlor
		SpawnCastMember(0, EDreamAshCharacterId::Carmilla, 82.f, +1, -8.f);
		break;

	case 1: // Scene 1 (SECOND): Viardic calmly surveying the 300 roses, pink letter & rose-holding knight armor
		SpawnCastMember(0, EDreamAshCharacterId::Viardic, 56.f, +1, -10.f);
		break;

	case 2: // Scene 2 (THIRD): Reiju, Mule & stranded Yuriho at the midnight canal ramen stand
		SpawnCastMember(0, EDreamAshCharacterId::Reiju,  -92.f, +1, -34.f);
		SpawnCastMember(1, EDreamAshCharacterId::Mule,   +44.f, +1, -52.f);
		SpawnCastMember(2, EDreamAshCharacterId::Yuriho, +172.f, -1, -28.f);
		break;

	case 3: // Scene 3 (FOURTH): Ludora swaying beside her brass-horn gramophone with her 3 marionettes
		SpawnCastMember(0, EDreamAshCharacterId::Ludora, +96.f, -1, -6.f);
		break;

	case 4: // Scene 4 (FIFTH): Priest David practicing calm dawn footwork under the bat-sock clothesline
	default:
		SpawnCastMember(0, EDreamAshCharacterId::David, +68.f, +1, -10.f);
		break;
	}
}

void ADreamAshMenuDioramaActor::StepCastChoreography60Hz()
{
	const int32 T = SceneTickCount++;

	// Drives a real gameplay ADreamAshFighter between calm off-hours world-X waypoints at a relaxed stroll pace (0.38x combat speed)
	// so walk animations play authentically while every character stays 100% framed inside the open center-right viewport!
	auto DriveFighter = [&](int32 Slot, int32 DirX, int32 DirZ, int32 DesiredFacing, float YDepth, float MinX, float MaxX)
	{
		ADreamAshFighter* F = DioramaFighters[Slot];
		if (!IsValid(F)) return;
		const double PrevX = F->PosXZ.X;
		if (DirX != 0)
		{
			F->FacingSign = (DirX > 0) ? +1 : -1;
		}
		else if (DesiredFacing != 0)
		{
			F->FacingSign = DesiredFacing;
		}
		// Stop walking automatically once the character reaches the target waypoint boundary
		if ((DirX > 0 && PrevX >= MaxX - 1.0) || (DirX < 0 && PrevX <= MinX + 1.0))
		{
			DirX = 0;
			if (DesiredFacing != 0) F->FacingSign = DesiredFacing;
		}
		F->StepFighterFrame(DirX, DirZ, 0, nullptr);
		// Damp horizontal displacement to a relaxed off-hours stroll so characters don't sprint across the room
		const double StepDelta = (F->PosXZ.X - PrevX) * 0.38;
		F->PosXZ.X = FMath::Clamp(PrevX + StepDelta, double(MinX), double(MaxX));
		F->SetActorLocation(FVector(float(F->PosXZ.X), YDepth, float(F->PosXZ.Y) + 148.f));
		F->RefreshVisualSprite();
	};

	switch (ActiveSceneId)
	{
	case 0: // Carmilla: strolls lazily between hearth rug (X=+18) and her "VAMPIRE WORLD PLAN" chalkboard & macarons (X=+124)
	{
		const int32 C = T % 660;
		int32 DX = 0, DZ = 0, Face = +1;
		if (C < 70)        { DX = +1; Face = +1; } // Leisurely walk up to her "VAMPIRE WORLD PLAN" board
		else if (C < 250)  { DX =  0; Face = +1; } // Poised ScarletCels idle admiring her castle-heart plan
		else if (C < 305)  { DX =  0; DZ = -1; Face = -1; } // Turn & crouch briefly as her cat chases the rat past
		else if (C < 430)  { DX = -1; Face = -1; } // Stroll back toward the warm fireplace rug
		else               { DX =  0; Face = +1; } // Turn back toward chalkboard & tea table
		DriveFighter(0, DX, DZ, Face, -8.f, +14.f, +126.f);
		break;
	}

	case 1: // Viardic: paces calmly across moonlit oak floor (X=-8 .. +118) -> 25-frame sword-plant beside piano, pink letter & rose-holding armor
	{
		const int32 C = T % 680;
		int32 DX = 0, Face = +1;
		if (C < 95)        { DX = +1; Face = +1; } // 40-frame regal walk toward desk, pink letter & rose-holding armor
		else if (C < 340)  { DX =  0; Face = +1; } // 25-frame SwordMotion plant + calm idle surveying the 300 roses & armor bouquet
		else if (C < 455)  { DX = -1; Face = -1; } // Turns & paces calmly toward moonlit conservatory glass
		else               { DX =  0; Face = +1; } // Turns back, plants sword in quiet disbelief at the rose buckets
		DriveFighter(0, DX, 0, Face, -10.f, -12.f, +118.f);
		break;
	}

	case 2: // Ramen Hangout: Reiju by steaming bowls, Mule guarding station walkway, Yuriho stranded under "LAST TRAIN ENDED"
	{
		// Reiju: chill breathing idle right in front of the steaming yatai ramen bowls
		DriveFighter(0, 0, 0, +1, -34.f, -105.f, -75.f);

		// Mule: short mechanical sentry shifts between Reiju's ramen counter and Yuriho
		const int32 CM = T % 540;
		int32 MX = 0, MFace = +1;
		if (CM < 45)       { MX = +1; MFace = +1; }
		else if (CM < 260) { MX =  0; MFace = +1; }
		else if (CM < 305) { MX = -1; MFace = -1; }
		else               { MX =  0; MFace = +1; }
		DriveFighter(1, MX, 0, MFace, -52.f, +26.f, +68.f);

		// Yuriho: 120-frame breathing/blinking idle under "LAST TRAIN ENDED", pacing slightly toward her Shadow Double
		const int32 CY = T % 620;
		int32 YX = 0, YFace = -1;
		if (CY < 230)      { YX =  0; YFace = -1; }
		else if (CY < 285) { YX = +1; YFace = +1; }
		else if (CY < 420) { YX =  0; YFace = -1; }
		else if (CY < 475) { YX = -1; YFace = -1; }
		else               { YX =  0; YFace = -1; }
		DriveFighter(2, YX, 0, YFace, -28.f, +154.f, +196.f);
		break;
	}

	case 3: // Ludora's Vinyl Lounge: dancer-like sway & slow steps beside the brass-horn gramophone
	{
		const int32 C = T % 560;
		int32 DX = 0, Face = -1;
		if (C < 180)       { DX =  0; Face = -1; }
		else if (C < 250)  { DX = -1; Face = -1; }
		else if (C < 420)  { DX =  0; Face = +1; }
		else if (C < 490)  { DX = +1; Face = +1; }
		else               { DX =  0; Face = -1; }
		DriveFighter(0, DX, 0, Face, -6.f, +42.f, +116.f);
		break;
	}

	case 4: // Priest David's Dawn Roof: calm morning footwork kata between teapot & makiwara post under bat-sock clothesline
	default:
	{
		const int32 C = T % 600;
		int32 DX = 0, DZ = 0, Face = +1;
		if (C < 85)        { DX = +1; Face = +1; }
		else if (C < 275)  { DX =  0; Face = +1; }
		else if (C < 325)  { DX =  0; DZ = -1; Face = -1; }
		else if (C < 415)  { DX = -1; Face = -1; }
		else               { DX =  0; Face = +1; }
		DriveFighter(0, DX, DZ, Face, -10.f, +28.f, +124.f);
		break;
	}
	}
}

void ADreamAshMenuDioramaActor::UpdateAnimatedPropsAndFamiliars()
{
	UDreamAshSpriteCache* Cache = UDreamAshSpriteCache::Get(this);
	if (!Cache) return;

	for (int32 j = 0; j < MaxDioramaProps; ++j)
	{
		if (PropSpriteComp[j]) PropSpriteComp[j]->SetVisibility(false);
		if (PropShadowMesh[j]) PropShadowMesh[j]->SetVisibility(false);
	}

	auto PlaceUIFamiliar = [&](int32 Slot, const TCHAR* Prefix, int32 NumFrames, float Fps,
		const FVector& WorldFooterLoc, float TargetHeightUU, int32 FaceSign,
		const FLinearColor& ColorTint = FLinearColor::White, float ShadowStrength = 0.68f)
	{
		if (Slot < 0 || Slot >= MaxDioramaProps || !PropSpriteComp[Slot]) return;
		const int32 Frame = FMath::Max(0, FMath::FloorToInt(SceneElapsed * Fps)) % FMath::Max(1, NumFrames);
		UTexture2D* Tex = Cache->GetUITexture(FString::Printf(TEXT("%s%d.png"), Prefix, Frame));
		if (!Tex) return;

		UPaperSprite* Spr = Cache->StageLayer(Tex);
		if (!Spr) return;

		const float TexW = FMath::Max(1.f, float(Tex->GetSizeX()));
		const float TexH = FMath::Max(1.f, float(Tex->GetSizeY()));
		const float Scale = TargetHeightUU / TexH;
		const float WidthUU = TexW * Scale;

		UPaperSpriteComponent* SC = PropSpriteComp[Slot];
		SC->SetSprite(Spr);
		SC->SetSpriteColor(ColorTint);
		SC->SetRelativeScale3D(FVector((FaceSign >= 0 ? 1.f : -1.f) * Scale, 1.f, Scale));
		SC->SetRelativeLocation(FVector(WorldFooterLoc.X, WorldFooterLoc.Y, WorldFooterLoc.Z + TargetHeightUU * 0.46f));
		SC->SetVisibility(true);

		if (ShadowStrength > 0.02f)
		{
			UpdatePropShadow(Slot, Tex, WorldFooterLoc, WidthUU, TargetHeightUU, FaceSign, ShadowStrength * ColorTint.A);
		}
	};

	const float T = SceneElapsed;

	switch (ActiveSceneId)
	{
	case 0: // Carmilla's Parlor: Black cat chasing rat across the center 3D Persian rug + two fluttering bat "staff members"!
	{
		const float ChasePhase = FMath::Sin(T * 0.90f);
		const float ChaseDir = FMath::Cos(T * 0.90f) >= 0.f ? 1.f : -1.f;
		const float CatX = 18.f + ChasePhase * 110.f;
		const float RatX = CatX + ChaseDir * 58.f;
		PlaceUIFamiliar(0, TEXT("cat"), 4, 8.5f, FVector(CatX, +36.f, 0.f), 58.f, int32(ChaseDir), FLinearColor::White, 0.72f);
		PlaceUIFamiliar(1, TEXT("rat"), 4, 11.f, FVector(RatX, +42.f, 0.f), 32.f, int32(ChaseDir), FLinearColor::White, 0.62f);

		const float Bat1X = 195.f + FMath::Sin(T * 1.4f) * 28.f;
		const float Bat1Z = 258.f + FMath::Sin(T * 3.1f) * 14.f;
		PlaceUIFamiliar(2, TEXT("bat"), 4, 10.f, FVector(Bat1X, -115.f, Bat1Z), 44.f, -1, FLinearColor::White, 0.34f);

		const float Bat2X = -75.f + FMath::Cos(T * 1.1f) * 34.f;
		const float Bat2Z = 282.f + FMath::Cos(T * 2.7f) * 14.f;
		PlaceUIFamiliar(3, TEXT("bat"), 4, 9.5f, FVector(Bat2X, -135.f, Bat2Z), 40.f, +1, FLinearColor::White, 0.30f);
		break;
	}

	case 1: // Viardic's Conservatory: Carmilla's courier bat hovering nervously beside the rose-holding knight armor!
	{
		const float BatX = 278.f + FMath::Sin(T * 1.6f) * 20.f;
		const float BatZ = 248.f + FMath::Sin(T * 3.4f) * 11.f;
		PlaceUIFamiliar(0, TEXT("bat"), 4, 10.f, FVector(BatX, -105.f, BatZ), 44.f, -1, FLinearColor::White, 0.36f);
		break;
	}

	case 2: // Ramen Hangout: Yuriho's translucent cyan Shadow Double waiting by the closed station gate + stray midnight cat by the ramen stools!
	{
		const int32 IdleFrame = FMath::Max(0, SceneTickCount) % 120;
		if (UPaperSprite* YSpr = Cache->GetCharacterFrameSprite(TEXT("yuriho"), TEXT("idle"), IdleFrame))
		{
			if (UTexture2D* YTex = YSpr->GetBakedTexture())
			{
				const float PPU = FMath::Max(1.f, YSpr->GetPixelsPerUnrealUnit());
				const float W = float(YTex->GetSizeX()) / PPU;
				const float H = float(YTex->GetSizeY()) / PPU;
				const float Pulse = 0.54f + 0.10f * FMath::Sin(T * 2.6f);
				const float DoubleX = 246.f + FMath::Sin(T * 0.6f) * 6.f;
				UPaperSpriteComponent* SC = PropSpriteComp[0];
				SC->SetSprite(YSpr);
				SC->SetSpriteColor(FLinearColor(0.08f, 0.74f, 1.00f, Pulse));
				SC->SetRelativeScale3D(FVector(-1.f, 1.f, 1.f));
				SC->SetRelativeLocation(FVector(DoubleX, -68.f, H * (AshFighterArt::FloorFraction - 0.5f)));
				SC->SetVisibility(true);
				UpdatePropShadow(0, YTex, FVector(DoubleX, -68.f, 0.f), W, H * 0.92f, -1, 0.44f);
			}
		}

		// Hungry midnight alley cat pacing near Reiju's ramen counter hoping for chashu pork
		const float CatWalk = FMath::Sin(T * 0.55f);
		const int32 CatFace = (FMath::Cos(T * 0.55f) >= 0.f) ? 1 : -1;
		PlaceUIFamiliar(1, TEXT("cat"), 4, 6.5f, FVector(-142.f + CatWalk * 28.f, +12.f, 0.f), 54.f, CatFace, FLinearColor::White, 0.70f);
		break;
	}

	case 3: // Ludora's Vinyl Lounge: All 3 shadow marionettes (doll, man, blob) grooving to the gramophone record!
	{
		const FLinearColor PuppetTint(1.30f, 1.24f, 1.48f, 0.92f);
		const float Bob0 = FMath::Abs(FMath::Sin(T * 3.2f)) * 14.f;
		const float Bob1 = FMath::Abs(FMath::Sin(T * 2.8f + 1.1f)) * 12.f;
		const float Bob2 = FMath::Abs(FMath::Sin(T * 3.6f + 2.2f)) * 10.f;
		PlaceUIFamiliar(0, TEXT("doll"), 4, 6.5f, FVector(-34.f + FMath::Sin(T * 1.1f) * 20.f, +16.f, 12.f + Bob0), 112.f, +1, PuppetTint, 0.58f);
		PlaceUIFamiliar(1, TEXT("man"),  4, 6.0f, FVector(+206.f + FMath::Cos(T * 0.9f) * 18.f, -34.f, 16.f + Bob1), 136.f, -1, PuppetTint, 0.58f);
		PlaceUIFamiliar(2, TEXT("blob"), 4, 7.5f, FVector(+252.f + FMath::Sin(T * 1.4f) * 18.f, +10.f,  6.f + Bob2),  78.f, -1, PuppetTint, 0.58f);
		break;
	}

	case 4: // Priest David's Dawn Roof: peaceful dawn solitude (no familiars)
	default:
		break;
	}
}

void ADreamAshMenuDioramaActor::UpdateRoomParticles()
{
	if (!ParticleBgMesh || !ParticleFgMesh) return;

	TArray<FVector> BgV, FgV, BgGV, FgGV;
	TArray<FVector> BgN, FgN, BgGN, FgGN;
	TArray<FVector2D> BgUV, FgUV, BgGUV, FgGUV;
	TArray<FColor> BgC, FgC, BgGC, FgGC;
	TArray<int32> BgI, FgI, BgGI, FgGI;

	auto PushPetalQuad = [](TArray<FVector>& V, TArray<FVector>& N, TArray<FVector2D>& UV, TArray<FColor>& C, TArray<int32>& I,
		const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, const FColor& ColA, const FColor& ColB)
	{
		const int32 B = V.Num();
		V.Add(P0); V.Add(P1); V.Add(P2); V.Add(P3);
		for (int32 k = 0; k < 4; ++k) N.Add(FVector(0.f, 1.f, 0.f));
		UV.Add(FVector2D(0, 0)); UV.Add(FVector2D(1, 0)); UV.Add(FVector2D(1, 1)); UV.Add(FVector2D(0, 1));
		C.Add(ColA); C.Add(ColA); C.Add(ColB); C.Add(ColB);
		I.Add(B + 0); I.Add(B + 2); I.Add(B + 1);
		I.Add(B + 0); I.Add(B + 3); I.Add(B + 2);
	};

	auto PushGlowOrb = [&](bool bFg, const FVector& Center, float HalfW, float HalfH, const FColor& Col)
	{
		auto& V = bFg ? FgGV : BgGV;
		auto& N = bFg ? FgGN : BgGN;
		auto& UV = bFg ? FgGUV : BgGUV;
		auto& C = bFg ? FgGC : BgGC;
		auto& I = bFg ? FgGI : BgGI;

		const int32 B = V.Num();
		V.Add(Center + FVector(-HalfW, 0.f, -HalfH));
		V.Add(Center + FVector(+HalfW, 0.f, -HalfH));
		V.Add(Center + FVector(+HalfW, 0.f, +HalfH));
		V.Add(Center + FVector(-HalfW, 0.f, +HalfH));
		for (int32 k = 0; k < 4; ++k) { N.Add(FVector(0.f, 1.f, 0.f)); C.Add(Col); }
		UV.Add(FVector2D(0.f, 1.f)); UV.Add(FVector2D(1.f, 1.f));
		UV.Add(FVector2D(1.f, 0.f)); UV.Add(FVector2D(0.f, 0.f));
		I.Add(B + 0); I.Add(B + 2); I.Add(B + 1);
		I.Add(B + 0); I.Add(B + 3); I.Add(B + 2);
	};

	const float T = SceneElapsed;

	switch (ActiveSceneId)
	{
	case 0: // Carmilla Parlor: delicate pinpoint fireplace hearth sparks drifting upward
		for (int32 e = 0; e < 34; ++e)
		{
			const float Life = FMath::Fmod(MenuHash01(e * 31 + 3) + T * (0.09f + 0.05f * MenuHash01(e * 31 + 5)), 1.f);
			const float Y = FMath::Lerp(-330.f, 35.f, MenuHash01(e * 31 + 7));
			const float X = -240.f + Life * 340.f + (MenuHash01(e * 31 + 11) - 0.35f) * 460.f + FMath::Sin(T * 1.8f + e) * 16.f;
			const float Z = 22.f + Life * 340.f;
			const float Env = FMath::Sin(Life * PI) * (0.68f + 0.32f * FMath::Sin(T * 7.5f + e * 2.1f));
			const uint8 A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Env * 175.f), 12, 190));
			const float Rad = FMath::Lerp(1.6f, 3.3f, MenuHash01(e * 31 + 13));
			PushGlowOrb(Y > 12.f, FVector(X, Y, Z), Rad, Rad, (e % 4 == 0) ? FColor(255, 86, 124, A) : FColor(255, 152, 58, A));
		}
		break;

	case 1: // Viardic Conservatory: delicate crimson rose petals + fine silver moonbeam dust motes
		for (int32 p = 0; p < 28; ++p)
		{
			const float Y = FMath::Lerp(-320.f, 45.f, MenuHash01(p * 43 + 1));
			const bool bFg = (Y > 12.f);
			const float Fall = 22.f + 14.f * MenuHash01(p * 43 + 3);
			const float Z = 400.f - FMath::Fmod(MenuHash01(p * 43 + 5) * 395.f + T * Fall, 395.f);
			const float X = (MenuHash01(p * 43 + 7) - 0.45f) * 900.f + FMath::Sin(T * 1.5f + p * 0.8f) * 24.f;
			const float Ang = T * 2.2f + p * 1.3f;
			const float Sz = bFg ? 3.2f : 2.5f;
			const FVector Maj(FMath::Cos(Ang) * Sz, 0.f, FMath::Sin(Ang) * Sz * 0.65f);
			const FVector Min(-FMath::Sin(Ang) * Sz * 0.42f, Sz * 0.22f, FMath::Cos(Ang) * Sz * 0.42f);
			const FVector CPos(X, Y, Z);
			const FColor C0 = (p % 4 == 0) ? FColor(232, 118, 148, 180) : FColor(198, 26, 58, 195);
			const FColor C1 = (p % 4 == 0) ? FColor(232, 118, 148,  70) : FColor(198, 26, 58,  80);
			if (bFg) PushPetalQuad(FgV, FgN, FgUV, FgC, FgI, CPos - Maj, CPos - Min, CPos + Maj, CPos + Min, C0, C1);
			else     PushPetalQuad(BgV, BgN, BgUV, BgC, BgI, CPos - Maj, CPos - Min, CPos + Maj, CPos + Min, C0, C1);
		}
		for (int32 m = 0; m < 24; ++m)
		{
			const float X = -340.f + MenuHash01(m * 19 + 1) * 740.f + FMath::Sin(T * 1.1f + m) * 14.f;
			const float Y = FMath::Lerp(-320.f, 40.f, MenuHash01(m * 19 + 3));
			const float Z = 32.f + FMath::Fmod(MenuHash01(m * 19 + 5) * 340.f + T * 11.f, 340.f);
			const uint8 A = static_cast<uint8>(75 + FMath::RoundToInt(45.f * FMath::Sin(T * 2.8f + m)));
			PushGlowOrb(false, FVector(X, Y, Z), 2.3f, 2.3f, FColor(188, 214, 255, A));
		}
		break;

	case 2: // Canal Ramen: warm amber lantern motes + subtle rising ramen steam wisps over the yatai bowls
		for (int32 s = 0; s < 22; ++s)
		{
			const float Life = FMath::Fmod(MenuHash01(s * 23 + 1) + T * (0.20f + 0.07f * MenuHash01(s * 23 + 3)), 1.f);
			const float BowlX = (s % 2 == 0) ? -172.f : -110.f;
			const float X = BowlX + (MenuHash01(s * 23 + 5) - 0.5f) * 20.f + FMath::Sin(T * 2.0f + s) * 8.f * Life;
			const float Z = 134.f + Life * 80.f;
			const uint8 A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(FMath::Sin(Life * PI) * 52.f), 5, 58));
			const float Rad = FMath::Lerp(4.2f, 9.5f, Life);
			PushGlowOrb(false, FVector(X, -320.f, Z), Rad, Rad * 1.15f, FColor(232, 224, 212, A));
		}
		for (int32 g = 0; g < 22; ++g)
		{
			const float X = (MenuHash01(g * 29 + 1) - 0.45f) * 880.f + FMath::Sin(T * 1.2f + g) * 14.f;
			const float Y = FMath::Lerp(-300.f, 45.f, MenuHash01(g * 29 + 3));
			const float Z = 24.f + FMath::Fmod(MenuHash01(g * 29 + 7) * 300.f + T * 13.f, 300.f);
			const uint8 A = static_cast<uint8>(75 + FMath::RoundToInt(45.f * FMath::Sin(T * 3.1f + g)));
			const FColor Col = (X > 200.f) ? FColor(95, 220, 255, A) : FColor(255, 174, 86, A);
			PushGlowOrb(false, FVector(X, Y, Z), 2.4f, 2.4f, Col);
		}
		break;

	case 3: // Ludora Lounge: delicate pulsing violet marionette sparks & warm candle motes
		for (int32 f = 0; f < 34; ++f)
		{
			const float Y = FMath::Lerp(-320.f, 45.f, MenuHash01(f * 37 + 1));
			const float X = (MenuHash01(f * 37 + 3) - 0.46f) * 900.f + FMath::Sin(T * 1.35f + f * 1.1f) * 20.f;
			const float Z = 26.f + MenuHash01(f * 37 + 5) * 330.f + FMath::Cos(T * 1.5f + f) * 14.f;
			const float Pulse = 0.5f + 0.5f * FMath::Sin(T * 3.8f + f * 1.7f);
			const uint8 A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((0.26f + 0.74f * Pulse) * 175.f), 16, 185));
			const float Rad = FMath::Lerp(1.8f, 3.6f, Pulse);
			const FColor Col = (f % 3 == 0) ? FColor(255, 208, 122, A) : FColor(198, 106, 255, A);
			PushGlowOrb(Y > 12.f, FVector(X, Y, Z), Rad, Rad, Col);
		}
		break;

	case 4: // David Dawn Roof: fine golden sunrise dust motes + drifting white morning petals
	default:
		for (int32 m = 0; m < 30; ++m)
		{
			const float Y = FMath::Lerp(-310.f, 45.f, MenuHash01(m * 41 + 1));
			const float X = (MenuHash01(m * 41 + 3) - 0.45f) * 920.f + FMath::Sin(T * 1.0f + m) * 18.f;
			const float Z = 24.f + FMath::Fmod(MenuHash01(m * 41 + 5) * 340.f + T * 13.f, 340.f);
			const uint8 A = static_cast<uint8>(85 + FMath::RoundToInt(55.f * FMath::Sin(T * 2.9f + m)));
			PushGlowOrb(false, FVector(X, Y, Z), 2.4f, 2.4f, FColor(255, 220, 142, A));
		}
		for (int32 p = 0; p < 18; ++p)
		{
			const float Y = FMath::Lerp(-290.f, 40.f, MenuHash01(p * 53 + 1));
			const bool bFg = (Y > 12.f);
			const float Z = 390.f - FMath::Fmod(MenuHash01(p * 53 + 3) * 385.f + T * 22.f, 385.f);
			const float X = (MenuHash01(p * 53 + 7) - 0.45f) * 880.f + FMath::Cos(T * 1.4f + p) * 24.f;
			const float Ang = T * 2.0f + p;
			const float Sz = bFg ? 2.9f : 2.3f;
			const FVector Maj(FMath::Cos(Ang) * Sz, 0.f, FMath::Sin(Ang) * Sz * 0.60f);
			const FVector Min(-FMath::Sin(Ang) * Sz * 0.42f, Sz * 0.20f, FMath::Cos(Ang) * Sz * 0.42f);
			const FVector CPos(X, Y, Z);
			const FColor C0(255, 248, 236, 180);
			const FColor C1(255, 224, 182,  80);
			if (bFg) PushPetalQuad(FgV, FgN, FgUV, FgC, FgI, CPos - Maj, CPos - Min, CPos + Maj, CPos + Min, C0, C1);
			else     PushPetalQuad(BgV, BgN, BgUV, BgC, BgI, CPos - Maj, CPos - Min, CPos + Maj, CPos + Min, C0, C1);
		}
		break;
	}

	auto CommitDual = [](UProceduralMeshComponent* Comp,
		const TArray<FVector>& V0, const TArray<int32>& I0, const TArray<FVector>& N0, const TArray<FVector2D>& UV0, const TArray<FColor>& C0,
		const TArray<FVector>& V1, const TArray<int32>& I1, const TArray<FVector>& N1, const TArray<FVector2D>& UV1, const TArray<FColor>& C1)
	{
		if (V0.Num() > 0) Comp->CreateMeshSection(0, V0, I0, N0, UV0, C0, TArray<FProcMeshTangent>(), false);
		else Comp->ClearMeshSection(0);
		if (V1.Num() > 0) Comp->CreateMeshSection(1, V1, I1, N1, UV1, C1, TArray<FProcMeshTangent>(), false);
		else Comp->ClearMeshSection(1);
		Comp->SetVisibility(V0.Num() > 0 || V1.Num() > 0);
	};

	CommitDual(ParticleBgMesh, BgV, BgI, BgN, BgUV, BgC, BgGV, BgGI, BgGN, BgGUV, BgGC);
	CommitDual(ParticleFgMesh, FgV, FgI, FgN, FgUV, FgC, FgGV, FgGI, FgGN, FgGUV, FgGC);
}

void ADreamAshMenuDioramaActor::UpdateFighterShadow(int32 SlotIdx)
{
	if (SlotIdx < 0 || SlotIdx >= MaxDioramaFighters) return;
	UProceduralMeshComponent* Comp = FighterShadowMesh[SlotIdx];
	ADreamAshFighter* Fighter = DioramaFighters[SlotIdx];
	if (!Comp) return;

	if (!IsValid(Fighter))
	{
		Comp->SetVisibility(false);
		return;
	}

	UTexture2D* SpriteTex = Fighter->GetShownTexture();
	if (!SpriteTex || Fighter->LastShownSizeUU.X < 4.f || Fighter->LastShownSizeUU.Y < 4.f)
	{
		Comp->SetVisibility(false);
		return;
	}

	if (!FighterShadowMID[SlotIdx])
	{
		if (UMaterial* Base = AshStage3DShared::GetShadowMaterial())
		{
			FighterShadowMID[SlotIdx] = UMaterialInstanceDynamic::Create(Base, this);
			Comp->SetMaterial(0, FighterShadowMID[SlotIdx]);
		}
	}
	if (UMaterialInstanceDynamic* Mid = FighterShadowMID[SlotIdx])
	{
		if (LastFighterShadowTex[SlotIdx].Get() != SpriteTex)
		{
			Mid->SetTextureParameterValue(FName("ShadowTex"), SpriteTex);
		}
		Mid->SetVectorParameterValue(FName("ShadowColor"), ActiveProfile.ShadowColor);
		Mid->SetScalarParameterValue(FName("ShadowOpacity"), ActiveProfile.ShadowMaxOpacity);
	}
	else if (FApp::CanEverRender())
	{
		Comp->SetVisibility(false);
		return;
	}
	LastFighterShadowTex[SlotIdx] = SpriteTex;

	static constexpr int32 Strips = 12;
	const int32 NumVerts = (Strips + 1) * 2;
	TArray<FVector> Verts;
	TArray<FVector> Norms;
	TArray<FVector2D> UVs;
	TArray<FColor> Cols;
	Verts.Reserve(NumVerts);
	Norms.Reserve(NumVerts);
	UVs.Reserve(NumVerts);
	Cols.Reserve(NumVerts);

	const float W = float(Fighter->LastShownSizeUU.X);
	const float H = float(Fighter->LastShownSizeUU.Y);
	const float FloorV = AshFighterArt::FloorFraction;
	const float BaseY = float(Fighter->GetActorLocation().Y);
	const float ShadowPlaneZ = 1.25f + SlotIdx * 0.15f;

	UPaperSpriteComponent* MainSprComp = nullptr;
	{
		TInlineComponentArray<UPaperSpriteComponent*> SprComps(Fighter);
		for (UPaperSpriteComponent* SC : SprComps)
		{
			if (SC && !SC->GetName().Contains(TEXT("Gauntlet")))
			{
				MainSprComp = SC;
				break;
			}
		}
	}
	const bool bHasComp = (MainSprComp != nullptr);
	const FTransform SprXf = bHasComp ? MainSprComp->GetComponentTransform() : FTransform::Identity;

	for (int32 r = 0; r <= Strips; ++r)
	{
		const float Frac = float(r) / float(Strips);
		const float TexV = FMath::Lerp(FloorV, 0.015f, Frac);
		const float BlurAmt = FMath::Clamp(Frac * 0.82f, 0.f, 1.f);
		const float PenumbraFade = FMath::Lerp(1.0f, 0.44f, Frac);
		const FColor VColor(
			static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(BlurAmt * 255.f), 0, 255)),
			255, 255,
			static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(PenumbraFade * 255.f), 0, 255)));

		const float Spread = 1.f + 0.05f * Frac;
		for (int32 side = 0; side < 2; ++side)
		{
			const float TexU = (side == 0) ? 0.f : 1.f;
			FVector WorldPt;
			if (bHasComp)
			{
				WorldPt = SprXf.TransformPosition(FVector((TexU - 0.5f) * W * Spread, 0.f, (0.5f - TexV) * H));
			}
			else
			{
				const float Facing = (Fighter->FacingSign >= 0) ? 1.f : -1.f;
				const float LocalU = (Facing > 0.f) ? (TexU - 0.5f) : (0.5f - TexU);
				WorldPt = FVector(float(Fighter->PosXZ.X) + LocalU * W * Spread, BaseY, (FloorV - TexV) * H);
			}
			WorldPt.Z = FMath::Max(0.f, float(WorldPt.Z));

			const FVector2D Proj = ADreamAshStage3DActor::ProjectPointToFloor(FVector(WorldPt.X, BaseY, WorldPt.Z), ActiveProfile);
			Verts.Add(FVector(Proj.X, Proj.Y, ShadowPlaneZ));
			Norms.Add(FVector::UpVector);
			UVs.Add(FVector2D(TexU, TexV));
			Cols.Add(VColor);
		}
	}

	if (Comp->GetNumSections() == 0)
	{
		TArray<int32> Tris;
		Tris.Reserve(Strips * 6);
		for (int32 r = 0; r < Strips; ++r)
		{
			const int32 b = r * 2;
			Tris.Add(b + 0); Tris.Add(b + 2); Tris.Add(b + 1);
			Tris.Add(b + 1); Tris.Add(b + 2); Tris.Add(b + 3);
		}
		Comp->CreateMeshSection(0, Verts, Tris, Norms, UVs, Cols, TArray<FProcMeshTangent>(), false);
	}
	else
	{
		Comp->UpdateMeshSection(0, Verts, Norms, UVs, Cols, TArray<FProcMeshTangent>());
	}
	Comp->SetVisibility(true);
}

void ADreamAshMenuDioramaActor::UpdatePropShadow(int32 PropIdx, UTexture2D* Tex, const FVector& WorldRoot,
	float WidthUU, float HeightUU, int32 FaceSign, float OpacityScale)
{
	if (PropIdx < 0 || PropIdx >= MaxDioramaProps || !Tex || !PropShadowMesh[PropIdx]) return;
	UProceduralMeshComponent* Comp = PropShadowMesh[PropIdx];

	if (!PropShadowMID[PropIdx])
	{
		if (UMaterial* Base = AshStage3DShared::GetShadowMaterial())
		{
			PropShadowMID[PropIdx] = UMaterialInstanceDynamic::Create(Base, this);
			Comp->SetMaterial(0, PropShadowMID[PropIdx]);
		}
	}
	UMaterialInstanceDynamic* Mid = PropShadowMID[PropIdx];
	if (!Mid) return;

	if (LastPropShadowTex[PropIdx].Get() != Tex)
	{
		Mid->SetTextureParameterValue(FName("ShadowTex"), Tex);
		LastPropShadowTex[PropIdx] = Tex;
	}
	const float AltFade = FMath::Clamp(1.f - float(WorldRoot.Z) / 420.f, 0.22f, 1.f);
	Mid->SetVectorParameterValue(FName("ShadowColor"), ActiveProfile.ShadowColor);
	Mid->SetScalarParameterValue(FName("ShadowOpacity"), ActiveProfile.ShadowMaxOpacity * OpacityScale * AltFade);

	const float ZPlane = 0.95f + PropIdx * 0.05f;
	const float ULeft  = (FaceSign >= 0) ? 0.f : 1.f;
	const float URight = (FaceSign >= 0) ? 1.f : 0.f;
	const float BaseZ  = FMath::Max(0.f, float(WorldRoot.Z));
	const FVector2D B0 = ADreamAshStage3DActor::ProjectPointToFloor(FVector(WorldRoot.X - WidthUU * 0.5f, WorldRoot.Y, BaseZ), ActiveProfile);
	const FVector2D B1 = ADreamAshStage3DActor::ProjectPointToFloor(FVector(WorldRoot.X + WidthUU * 0.5f, WorldRoot.Y, BaseZ), ActiveProfile);
	const FVector2D T0 = ADreamAshStage3DActor::ProjectPointToFloor(FVector(WorldRoot.X - WidthUU * 0.52f, WorldRoot.Y, BaseZ + HeightUU), ActiveProfile);
	const FVector2D T1 = ADreamAshStage3DActor::ProjectPointToFloor(FVector(WorldRoot.X + WidthUU * 0.52f, WorldRoot.Y, BaseZ + HeightUU), ActiveProfile);

	TArray<FVector> Verts = {
		FVector(B0.X, B0.Y, ZPlane), FVector(B1.X, B1.Y, ZPlane),
		FVector(T0.X, T0.Y, ZPlane), FVector(T1.X, T1.Y, ZPlane),
	};
	TArray<FVector> Norms = { FVector::UpVector, FVector::UpVector, FVector::UpVector, FVector::UpVector };
	TArray<FVector2D> UVs = { FVector2D(ULeft, 0.96f), FVector2D(URight, 0.96f), FVector2D(ULeft, 0.04f), FVector2D(URight, 0.04f) };
	TArray<FColor> Cols = { FColor(16,255,255,255), FColor(16,255,255,255), FColor(196,255,255,130), FColor(196,255,255,130) };

	if (Comp->GetNumSections() == 0)
	{
		TArray<int32> Tris = { 0, 2, 1, 1, 2, 3 };
		Comp->CreateMeshSection(0, Verts, Tris, Norms, UVs, Cols, TArray<FProcMeshTangent>(), false);
	}
	else
	{
		Comp->UpdateMeshSection(0, Verts, Norms, UVs, Cols, TArray<FProcMeshTangent>());
	}
	Comp->SetVisibility(true);
}

void ADreamAshMenuDioramaActor::UpdatePanningCamera()
{
	// Per-scene smooth cinema camera pan & subtle depth dolly across the 3D room,
	// keeping characters & visual punchlines framed cleanly in the center-right open space!
	struct FCamTrack { float X0; float X1; float Y0; float Y1; float Z0; float Z1; float Yaw0; float Yaw1; };
	static constexpr FCamTrack Tracks[NumScenes] = {
		{ -34.f, +52.f, 678.f, 650.f, 178.f, 174.f, -90.8f, -89.2f }, // 0 Carmilla Parlor: pan from hearth toward chalkboard & tea table
		{ -24.f, +64.f, 682.f, 654.f, 180.f, 175.f, -90.6f, -89.0f }, // 1 Viardic Conservatory: pan from moonbeams toward rose-holding armor
		{ -46.f, +62.f, 692.f, 666.f, 176.f, 173.f, -90.8f, -89.1f }, // 2 Canal Ramen: pan from steaming yatai bowls to "LAST TRAIN ENDED" gate
		{ +52.f, -32.f, 676.f, 652.f, 178.f, 175.f, -89.2f, -90.7f }, // 3 Ludora Vinyl Lounge: glide from gramophone across marionette rug
		{ -30.f, +56.f, 680.f, 654.f, 180.f, 176.f, -90.5f, -89.2f }, // 4 David Dawn Roof: pan from bell tower sunrise to bat-sock clothesline
	};

	const FCamTrack& Tr = Tracks[FMath::Clamp(ActiveSceneId, 0, NumScenes - 1)];
	const float E = SmoothCos01(GetSceneProgress01());

	CurrentCamLoc = FVector(
		FMath::Lerp(Tr.X0, Tr.X1, E),
		FMath::Lerp(Tr.Y0, Tr.Y1, E),
		FMath::Lerp(Tr.Z0, Tr.Z1, E) + FMath::Sin(SceneElapsed * 0.7f) * 1.4f);
	CurrentCamRot = FRotator(-1.05f, FMath::Lerp(Tr.Yaw0, Tr.Yaw1, E), 0.f);

	// Subtle 3D depth parallax on the rear room wall while guaranteeing 100% viewport coverage (zero edge bleed!)
	if (VistaMesh)
	{
		const float DepthDist = FMath::Max(200.f, float(CurrentCamLoc.Y) - SeamY);
		const float VisWidthAtSeam = 2.f * DepthDist * FMath::Tan(FMath::DegreesToRadians(27.f));
		const float SafeMargin = FMath::Max(0.f, (VistaWorldWidth - VisWidthAtSeam) * 0.44f);
		const float PanOffset = FMath::Clamp(float(CurrentCamLoc.X) / 80.f, -1.f, 1.f) * SafeMargin;
		VistaMesh->SetRelativeLocation(FVector(float(CurrentCamLoc.X) - PanOffset, 0.f, 0.f));
	}
}

void ADreamAshMenuDioramaActor::GetCameraView(FVector& OutLocation, FRotator& OutRotation) const
{
	OutLocation = CurrentCamLoc;
	OutRotation = CurrentCamRot;
}

void ADreamAshMenuDioramaActor::TickDiorama(float DeltaSeconds)
{
	if (ActiveSceneId < 0) return;

	const float ClampedDt = FMath::Clamp(DeltaSeconds, 0.f, 0.05f);
	SceneElapsed += ClampedDt;

	// Auto-advance every SceneDuration seconds
	if (!bCrossfadingOut && !bCrossfadingIn && SceneElapsed >= SceneDuration)
	{
		RequestNextScene((ActiveSceneId + 1) % NumScenes);
	}

	// Smooth 0.42s fade-out -> instant hidden scene swap at peak ink veil -> 0.45s fade-in
	if (bCrossfadingOut)
	{
		CrossfadeAlpha = FMath::Min(1.f, CrossfadeAlpha + ClampedDt / 0.42f);
		if (CrossfadeAlpha >= 0.999f)
		{
			const int32 TargetScene = (PendingSceneId >= 0) ? PendingSceneId : ((ActiveSceneId + 1) % NumScenes);
			SetSceneImmediate(TargetScene, 0.f);
			CrossfadeAlpha = 1.f;
			bCrossfadingIn = true;
		}
	}
	else if (bCrossfadingIn)
	{
		CrossfadeAlpha = FMath::Max(0.f, CrossfadeAlpha - ClampedDt / 0.45f);
		if (CrossfadeAlpha <= 0.001f)
		{
			CrossfadeAlpha = 0.f;
			bCrossfadingIn = false;
		}
	}

	// Step real 60 FPS character sprites & physics deterministically
	StepAccumulator += ClampedDt;
	int32 Steps = 0;
	while (StepAccumulator >= (1.0 / 60.0) && Steps < 4)
	{
		StepAccumulator -= (1.0 / 60.0);
		StepCastChoreography60Hz();
		++Steps;
	}

	UpdatePanningCamera();
	UpdateAnimatedPropsAndFamiliars();
	UpdateRoomParticles();
	for (int32 i = 0; i < MaxDioramaFighters; ++i)
	{
		UpdateFighterShadow(i);
	}
}
