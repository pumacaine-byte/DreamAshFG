#pragma once
#include "CoreMinimal.h"
#include "AshFighterArt.h"

namespace AshArena
{
	// Fixed vertical scale at every combat distance and altitude. A scrolling play
	// window limits separation. The two world walls remain at +/- 1020.
	constexpr double StageWidth=1080.;
	constexpr double MaxGap=740.;
	constexpr double ViewHeight=607.5;
	inline void Confine(double& X1,double& X2,double V1,double V2)
	{
		const double Dir=X1<=X2?1.:-1.;
		const double Excess=(X2-X1)*Dir-MaxGap;
		if(Excess<=0) return;
		const double OutA=FMath::Max(0.,-Dir*V1),OutB=FMath::Max(0.,Dir*V2);
		const double Adjust=Excess*(OutA+OutB>0?OutA/(OutA+OutB):.5);
		X1+=Dir*Adjust;
		X2-=Dir*(Excess-Adjust);
	}
	inline FVector Camera(FVector Previous,FVector2D A,FVector2D B,double Aspect,double Dt,bool)
	{
		const double Mid=(A.X+B.X)*.5,Gap=FMath::Abs(A.X-B.X);
		const double Width=FMath::Max(StageWidth,ViewHeight*Aspect);
		const double Room=FMath::Max(0.,(Width-Gap)*.5-165.*AshFighterArt::Scale);
		const double Alpha=1.-FMath::Exp(-11.*Dt);
		const double X=FMath::Clamp(FMath::Lerp(Previous.X,Mid,Alpha),Mid-Room,Mid+Room);
		const double HalfH=Width/Aspect*.5;
		const double Peak=FMath::Max(A.Y,B.Y);
		// Pan for the taller airborne silhouettes without zooming or losing the floor.
		const double Z=FMath::Clamp(Peak+295.*AshFighterArt::Scale-HalfH,HalfH*.672,HalfH-8.);
		return FVector(X,Width/(2.*FMath::Tan(FMath::DegreesToRadians(27.))),Z);
	}
	inline void Separate(double& A,double& B,double Sign,double Overlap)
	{
		const double MoveA=FMath::Min(Overlap*.5,1020.-Sign*A);
		const double MoveB=FMath::Min(Overlap-MoveA,1020.+Sign*B);
		A=FMath::Clamp(A+Sign*(Overlap-MoveB),-1020.,1020.);
		B=FMath::Clamp(B-Sign*MoveB,-1020.,1020.);
	}
}

