#pragma once
#include "CoreMinimal.h"
#include "AshCadence.h"
class ADreamAshFighter;
class UProceduralMeshComponent;

namespace ViardicRig
{
    // Authored in the original Low Guard drawing's coordinates. Y goes down.
    struct Pose
    {
        FVector2D Hip{756,457}, Back{568,1124}, Front{844,1115}, Hand{546,609}, Free{800,565};
        double Lean=0, Look=0, Turn=0, Roll=0, Blade=40, Toe=0, HeelAngle=0;
        double Wind=0, Lift=0, Fold=0;
    };
    struct Track
    {
        Pose Body;
        AshCadence::Follow Cape, Curl, Fringe, Silk, Pin;
        // Blade samples in the local fighting plane. Updated once per
        // simulation tick so a shared freeze also holds the highlight.
        FVector2D Spark{0,0}, Tip{0,0}, PreviousTip{0,0};
        TArray<FVector> Vertices;
        int Tick=-1, Face=0;
        bool Active=false;
        void Present(UProceduralMeshComponent& Cloth,const ADreamAshFighter& F,int Step);
    };
}
