#pragma once
#include "CoreMinimal.h"
class UMaterialInstanceDynamic;
class ADreamAshGameMode;
class ADreamAshFighter;
class UTexture2D;

namespace AshCel
{
    void Warm();
    UMaterialInstanceDynamic* Create(UObject* Owner);
    void Illuminate(UMaterialInstanceDynamic* Ink,ADreamAshFighter& Fighter,ADreamAshGameMode* Match,
                    UTexture2D* Texture,int Tick,FLinearColor Tint,bool Changed);
}
