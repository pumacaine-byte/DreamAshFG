#include "DreamAshCat.h"
#include "AshFighterArt.h"
#include "DreamAshFighter.h"
#include "DreamAshGameMode.h"
#include "DreamAshFX.h"
#include "DreamAshTypes.h"
#include "ProceduralMeshComponent.h"

ADreamAshLightningCat::ADreamAshLightningCat()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	CatMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("CatMesh"));
	CatMesh->SetupAttachment(Root);
	CatMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CatMesh->SetCastShadow(false);

	BuildPlaceholderMesh();
}

void ADreamAshLightningCat::BuildPlaceholderMesh()
{
	if (!CatMesh)
	{
		return;
	}

	// Placeholder cat silhouette: body box + head box (+ ear nubs), in UU.
	struct FBoxSpec { FVector Center; FVector Half; };
	const FBoxSpec Boxes[] = {
		{ FVector(0.f, 0.f, 14.f),  FVector(17.f, 9.f, 11.f) },   // body
		{ FVector(16.f, 0.f, 26.f), FVector(8.f, 7.f, 7.f) },     // head
		{ FVector(14.f, 4.f, 34.f), FVector(2.f, 2.f, 4.f) },     // ear L
		{ FVector(14.f, -4.f, 34.f),FVector(2.f, 2.f, 4.f) },     // ear R
		{ FVector(-18.f, 0.f, 22.f),FVector(3.f, 2.f, 8.f) },     // tail up
	};

	TArray<FVector> Verts;
	TArray<FVector> Norms;
	TArray<int32> Tris;
	TArray<FVector2D> UVs;
	TArray<FColor> Colors;
	TArray<FProcMeshTangent> Tangents;

	for (const FBoxSpec& B : Boxes)
	{
		const int32 Base = Verts.Num();
		const FVector C = B.Center, H = B.Half;
		// 8 corners
		Verts.Append({
			C + FVector(-H.X, -H.Y, -H.Z), C + FVector(H.X, -H.Y, -H.Z),
			C + FVector(H.X, H.Y, -H.Z),  C + FVector(-H.X, H.Y, -H.Z),
			C + FVector(-H.X, -H.Y, H.Z),  C + FVector(H.X, -H.Y, H.Z),
			C + FVector(H.X, H.Y, H.Z),   C + FVector(-H.X, H.Y, H.Z)});
		for (int32 i = 0; i < 8; ++i)
		{
			Norms.Add(FVector::ZeroVector);
			UVs.Add(FVector2D::ZeroVector);
			Colors.Add(FColor(41, 26, 56, 255)); // dark gothic cat
			Tangents.Add(FProcMeshTangent(FVector::ForwardVector, false));
		}
		// 12 triangles (2 per face)
		const int32 F[6][4] = {
			{0,1,2,3}, {4,5,6,7}, {0,1,5,4}, {2,3,7,6}, {1,2,6,5}, {3,0,4,7}
		};
		for (const auto& Q : F)
		{
			Tris.Append({ Base + Q[0], Base + Q[1], Base + Q[2] });
			Tris.Append({ Base + Q[0], Base + Q[2], Base + Q[3] });
		}
	}

	CatMesh->CreateMeshSection(0, Verts, Tris, Norms, UVs, Colors, Tangents, false);
}

void ADreamAshLightningCat::InitCat(ADreamAshFighter* InOwner, ADreamAshFighter* InTarget, int32 InFacing, FVector2D InSpawnXZ, ADreamAshGameMode* InGameMode)
{
	Owner = InOwner;
	Target = InTarget;
	GameMode = InGameMode;
	FacingSign = (InFacing != 0) ? InFacing : 1;
	PosXZ = InSpawnXZ;
	RoundNumber = InGameMode ? InGameMode->GetRoundNumber() : 0;
	SetActorLocation(FVector(PosXZ.X, 0.f, PosXZ.Y + 14.f));
	// Face the walk direction: placeholder mesh points +X; mirror for leftward walks.
	CatMesh->SetRelativeScale3D(FVector(FacingSign,1.,1.)*AshFighterArt::Scale);
}

void ADreamAshLightningCat::StrikeTarget()
{
	ADreamAshFighter* Tgt = Target.Get();
	ADreamAshFighter* Own = Owner.Get();
	if (Tgt && Own)
	{
		FDreamAshMoveDef M;
		M.MoveId = TEXT("LightningCat");
		M.DisplayName = TEXT("Lightning Cat");
		M.Height = EAttackHeight::Mid;
		M.Damage = 350;
		M.ChipDamage = 0;
		M.HitstunFrames = 74; // long lightning stun!
		M.BlockstunFrames = 26;
		M.HitstopFrames = 12;
		M.MeterGainOnHit = 600;
		M.HitPushback = FVector2D(90.f, 260.f);
		M.AccentColor = FLinearColor(0.65f, 0.85f, 1.f, 1.f);
		const bool FloorHit=Tgt->IsProne();
		if(!Tgt->CheckAndResolveIncomingHitbox(Own,M,FVector2D(PosXZ.X,PosXZ.Y+40.f),FVector2D(30.f,46.f),false)) return;
		bStruck=true;
		if(FloorHit) { Destroy(); return; }
	}
	// The receiver already emitted the correct strike or guard contact.
	if (GameMode.IsValid())
	{
		GameMode->AddHitstop(10);
		GameMode->AddCameraShake(2.2f);
	}
	Destroy();
}

void ADreamAshLightningCat::StepFrame()
{
	constexpr float Dt = 1.f / 60.f;
	LifeSeconds -= Dt;
	WalkTime += Dt;

	ADreamAshFighter* Tgt = Target.Get();
	if (LifeSeconds <= 0.f || !Owner.IsValid() || !Tgt
		|| (GameMode.IsValid() && GameMode->GetRoundNumber() != RoundNumber))
	{
		Destroy();
		return;
	}

	PosXZ.X += FacingSign * 230.f * Dt;
	const float Bob = FMath::Sin(WalkTime * 14.f) * 5.f;
	SetActorLocation(FVector(PosXZ.X, 0.f, PosXZ.Y + 14.f + Bob));

	if (bStruck)
	{
		return;
	}

	const FBox2DFrame Body = Tgt->GetWorldBodyHurtbox();
	const FVector2D CatCenter(PosXZ.X, PosXZ.Y + 30.f);
	const FVector2D CatHalf(26.f, 26.f);
	if (FMath::Abs(CatCenter.X - Body.CenterOffset.X) <= (CatHalf.X + Body.HalfExtents.X)
		&& FMath::Abs(CatCenter.Y - Body.CenterOffset.Y) <= (CatHalf.Y + Body.HalfExtents.Y))
	{
		StrikeTarget();
	}
}
