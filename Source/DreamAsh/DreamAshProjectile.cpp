#include "DreamAshProjectile.h"
#include "DreamAshFighter.h"
#include "AshAudio.h"
#include "AshSpellId.h"
#include "AshAlt.h"
#include "DreamAshFX.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

static TWeakObjectPtr<UMaterial> GSharedProjectileUnlitMat;

static UMaterial* GetProjectileUnlitMaterial()
{
	if (GSharedProjectileUnlitMat.IsValid())
	{
		return GSharedProjectileUnlitMat.Get();
	}
	UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
	Mat->AddToRoot();
	Mat->MaterialDomain = MD_Surface;
	Mat->BlendMode = BLEND_Opaque;
	Mat->SetShadingModel(MSM_Unlit);
#if WITH_EDITORONLY_DATA
	UMaterialExpressionVectorParameter* ColParam = NewObject<UMaterialExpressionVectorParameter>(Mat);
	ColParam->ParameterName = FName("Color");
	ColParam->DefaultValue = FLinearColor(1.f, 0.45f, 0.1f, 1.f);
	Mat->GetExpressionCollection().AddExpression(ColParam);
	DreamAshConnectMaterialInput(Mat, MP_EmissiveColor, ColParam);
	Mat->PostEditChange();
#endif
	GSharedProjectileUnlitMat = Mat;
	return Mat;
}

ADreamAshProjectile::ADreamAshProjectile()
{
	PrimaryActorTick.bCanEverTick = false;

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	SetRootComponent(VisualMesh);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		VisualMesh->SetStaticMesh(SphereMesh.Object);
	}
}

void ADreamAshProjectile::InitProjectile(ADreamAshFighter* InOwnerFighter, const FDreamAshMoveDef& SourceMove, int32 InFacingSign, FVector2D StartPosXZ)
{
	OwnerFighter = InOwnerFighter;
	MoveData = SourceMove;
	FacingSign = InFacingSign;
	PosXZ = StartPosXZ;
	VelocityPerSec = FVector2D(SourceMove.ProjectileSpeed.X * FacingSign, SourceMove.ProjectileSpeed.Y);
	HalfExtents = SourceMove.Hitbox.HalfExtents;
	VisualMesh->SetVisibility(false);
	Anchor=PosXZ;
	const auto Style=AshShow::Projectile(MoveData);
	if(OwnerFighter && MoveData.MoveId!="AltSuper" && Style!=AshShow::Art::None && Style!=AshShow::Art::Shuriken && Style!=AshShow::Art::Knife)
		OwnerFighter->Specials.Start(AshShow::Art::Portal,Anchor,FacingSign,16,int(Style),OwnerFighter->InEclipse());
	const FName Kind=MoveData.Pattern;
	if(MoveData.MoveId=="AltSuper" && OwnerFighter)
	{
		AltStyle=Kind=="HorizonBreak" ? 1 : int(OwnerFighter->Spec.Id);
		RemainingFrames=AshAlt::Get(AltStyle).life;
		if(Kind=="Bloodstorm")
		{
			// Fit the line to the stage once, preserving all six strikes even
			// when the first one is already against the corner.
			Anchor.X=FMath::Clamp(Anchor.X,-1020.,1020.);
			PosXZ=Anchor;
			StormStride=FMath::Min(double(AshAlt::Storm::Stride),
				(1020.-Anchor.X*FacingSign)/(AshAlt::Storm::Count-1));
		}
		const auto Origin=OwnerFighter->PosXZ;
		OwnerFighter->Specials.Connect(AshShow::Art::AltRelease,Origin,FVector2D(Origin.X,0),FacingSign,17,AltStyle);
		if(AltStyle==2)
		{
			AshAudio::Play(OwnerFighter,TEXT("sfx_throw_slam"),.59f,.89f);
			OwnerFighter->EmitImpact(AshImpact::Kind::Slam,OwnerFighter->PosXZ+FVector2D(FacingSign*28,4),
				FacingSign,.62f,MoveData.AccentColor);
		}
	}
	if(Kind=="Fuma") RemainingFrames=340;
	if(Kind=="Rat") RemainingFrames=240;
	if(Kind=="Seal") RemainingFrames=120;
	if(Kind=="Orbit") RemainingFrames=OwnerFighter->Orbit=180;
	if(Kind=="Fire") RemainingFrames=150;

	SetActorLocation(FVector(PosXZ.X, 12.f, PosXZ.Y));
	VisualMesh->SetWorldScale3D(FVector(0.95f, 0.35f, 0.55f));

	if (UMaterial* BaseMat = GetProjectileUnlitMaterial())
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMat, this);
		Mid->SetVectorParameterValue(TEXT("Color"), SourceMove.AccentColor * 1.4f);
		VisualMesh->SetMaterial(0, Mid);
	}
}

void ADreamAshProjectile::StepFrame(ADreamAshFighter* OpponentFighter)
{
	if (bExpired)
	{
		return;
	}

	if(MoveData.Pattern=="HorizonBreak")
	{
		const double Speed=FMath::Min(1620.,825.+Age*27.);
		VelocityPerSec.X=FacingSign*Speed;
		VelocityPerSec.Y=MoveData.ProjectileSpeed.Y*Speed/MoveData.ProjectileSpeed.X;
	}
	if (MoveData.bAccelerates)
	{
		const double Speed = FMath::Min(1180., VelocityPerSec.Size() + 11.);
		VelocityPerSec = VelocityPerSec.GetSafeNormal() * Speed;
	}
	PosXZ += VelocityPerSec * (1.f / 60.f);
	if(MoveData.MoveId=="AltSuper" && MoveData.bAirMove)
		PosXZ.Y=FMath::Max(PosXZ.Y,MoveData.Hitbox.CenterOffset.Y);
	const FName Kind=MoveData.Pattern;
	const int Frame=Age++;
	if(Kind=="Rat") PosXZ=Anchor+FVector2D(115*FacingSign*FMath::Sin(Frame*.105),10*FMath::Cos(Frame*.105));
	if(Kind=="Bat") PosXZ.Y=Anchor.Y+76*FMath::Sin(Frame*.147);
	if(Kind=="Orbit") PosXZ=OwnerFighter->PosXZ+FVector2D(FacingSign*140*FMath::Cos(Frame*.105),115+92*FMath::Sin(Frame*.105));
	const bool Storm=Kind=="Bloodstorm", Rain=Kind=="BlackSquall";
	const bool Repeat=Storm || Rain || Kind=="Fire" || Kind=="Orbit";
	const bool Pulse=MoveData.MoveId=="AltSuper" ? AshAlt::Get(AltStyle).Live(Frame)
		: Kind!="Fire" || Frame%30==0;
	const int Bolt=Storm && Pulse ? (Frame-AshAlt::Storm::Strike(0))/AshAlt::Storm::Gap : -1;
	const bool Finisher=Bolt==AshAlt::Storm::Count-1;
	if(Bolt>=0)
	{
		PosXZ.X=Anchor.X+FacingSign*Bolt*StormStride;
		AshAudio::Play(this,TEXT("sfx_bloodstorm"),Finisher?.77f:Bolt==0?.62f:.44f,Finisher?.73f:1.12f-.057f*Bolt);
	}
	SetActorLocation(FVector(PosXZ.X,12,PosXZ.Y));
	const bool Outside=((Kind=="ScatterKnife" || Kind=="Kunai") && PosXZ.Y<0) || (!Storm && FMath::Abs(PosXZ.X)>1350) || PosXZ.Y < -45 || PosXZ.Y>1000;
	bExpired=--RemainingFrames<=0 || Outside;
	bool Resolved=false;
	if(!Outside && OpponentFighter && OwnerFighter && Pulse && (!Storm || Frame>=NextContact))
	{
		if(OpponentFighter->BlocksShot(PosXZ,HalfExtents))
		{
			const int32 Side=OpponentFighter->FacingSign;
			const FVector2D Guard=OpponentFighter->PosXZ+FVector2D(Side*86.,121.);
			const float Offset=float(FMath::Clamp(Guard.Y-PosXZ.Y,-81.,81.));
			OpponentFighter->EmitImpact(AshImpact::Kind::Barrier,{Guard.X,Guard.Y-Offset},Side,1.04f,MoveData.AccentColor,Offset,true);
			AshAudio::Play(OpponentFighter, TEXT("sfx_armor_hit"), 0.72f);
			if(Storm) NextContact=AshAlt::Get(AltStyle).life;
			else bExpired=true;
			if(Kind=="Orbit") OwnerFighter->Orbit=0;
		}
		else if(Frame>=NextContact)
		{
			bool Parried=false;
			auto Contact=[&](const FDreamAshMoveDef& Strike)
			{
				OpponentFighter->DamageShadows(Strike,PosXZ,HalfExtents,OwnerFighter);
				return OpponentFighter->CheckAndResolveIncomingHitbox(OwnerFighter,Strike,PosXZ,HalfExtents,true,&Parried);
			};
			if(Storm)
			{
				// Keep the cast definition intact for the finisher and for HUD
				// frame data. Each live mark still has to hit a real hurtbox.
				FDreamAshMoveDef Strike=MoveData;
				Strike.Damage=Finisher?AshAlt::Storm::FinishDamage:AshAlt::Storm::LinkDamage;
				if(!Finisher)
				{
					Strike.bLaunches=Strike.bHardKnockdown=false;
					Strike.HitstunFrames=AshAlt::Storm::Gap+4;
					Strike.HitstopFrames=AshAlt::Storm::LinkStop;
					const double NextX=PosXZ.X+FacingSign*StormStride;
					const double Travel=FMath::Max(0.,(NextX-OpponentFighter->PosXZ.X)*FacingSign);
					// World velocity keeps the cast direction even on a side switch.
					Strike.HitPushback={FacingSign*Travel*60./AshAlt::Storm::Gap,0};
				}
				Resolved=Contact(Strike);
			}
			else Resolved=Contact(MoveData);
			if(Parried)
			{
				// Retire even lingering and multi-hit shots without giving the caster a hit confirm.
				bExpired=true;
				if(Kind=="Orbit")OwnerFighter->Orbit=0;
			}
			else if(Resolved)
			{
				OwnerFighter->RecordProjectileContact(MoveData);
				if(!Repeat) bExpired=true;
				// A guard absorbs the wave once. Only clean links carry forward.
				if(Storm) NextContact=OpponentFighter->StormCarryTicks>0 ? Frame+AshAlt::Storm::Gap : AshAlt::Get(AltStyle).life;
				else NextContact=Frame+(Rain?AshAlt::VolleyGap:30);
			}
		}
	}
	// A brief afterglow keeps one-frame pillars readable on immediate contact.
	if (bExpired && !Outside && OwnerFighter && MoveData.MoveId=="AltSuper" && (Resolved || Rain))
		OwnerFighter->Specials.Start(AshShow::Art::AltBreak,PosXZ,FacingSign,14,AltStyle,Resolved);
	if (bExpired) Destroy();
}

void ADreamAshProjectile::Intercept(ADreamAshProjectile* Incoming)
{
	if(bExpired || !IsScreen() || !IsValid(Incoming) || Incoming->bExpired ||
		Incoming->OwnerFighter==OwnerFighter) return;
	// Floor eruptions and ground marks are not traveling missiles.
	if(Incoming->MoveData.MoveId=="AltSuper" && Incoming->VelocityPerSec.IsNearlyZero()) return;
	const auto D=PosXZ-Incoming->PosXZ;
	const auto Bounds=HalfExtents+Incoming->HalfExtents;
	if(FMath::Abs(D.X)>Bounds.X || FMath::Abs(D.Y)>Bounds.Y) return;
	if(Incoming->MoveData.Pattern=="Orbit" && Incoming->OwnerFighter) Incoming->OwnerFighter->Orbit=0;
	const float Offset=float(FMath::Clamp(PosXZ.Y-Incoming->PosXZ.Y,-81.,81.));
	if(OwnerFighter)
	{
		OwnerFighter->EmitImpact(AshImpact::Kind::Barrier,{PosXZ.X,PosXZ.Y-Offset},FacingSign,1.14f,MoveData.AccentColor,Offset,true);
		AshAudio::Play(OwnerFighter, TEXT("sfx_armor_hit"), 0.76f);
	}
	Incoming->bExpired=true;
	if(Incoming->MoveData.Pattern=="Plate") bExpired=true;
	Incoming->Destroy();
	if(bExpired) Destroy();
}
