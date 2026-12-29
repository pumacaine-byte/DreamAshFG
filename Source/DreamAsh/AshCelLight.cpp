#include "AshCelLight.h"
#include "AshLightCurve.h"
#include "AshStage3D.h"
#include "DreamAshFighter.h"
#include "DreamAshGameMode.h"
#include "DreamAshProjectile.h"
#include "DreamAshFX.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#if WITH_EDITOR
#include "MaterialShared.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionCustom.h"
#endif

namespace AshCel
{
    static TWeakObjectPtr<UMaterial> SharedInk;

    void Warm()
    {
#if WITH_EDITOR
        if(SharedInk.IsValid() || !FApp::CanEverRender())return;
        auto* Sheet=LoadObject<UTexture2D>(nullptr,TEXT("/Engine/EngineResources/DefaultTexture.DefaultTexture"));
        if(!Sheet)return;
        UMaterial* M=NewObject<UMaterial>(GetTransientPackage(),NAME_None,RF_Transient);
        M->AddToRoot();
        M->MaterialDomain=MD_Surface;
        M->BlendMode=BLEND_Translucent;
        M->SetShadingModel(MSM_Unlit);
        M->TwoSided=true;
        auto* UV=NewObject<UMaterialExpressionTextureCoordinate>(M);
        DreamAshAddGraphExpression(M,UV);
        auto* Plate=NewObject<UMaterialExpressionTextureObjectParameter>(M);
        Plate->ParameterName=TEXT("AshPlate");
        Plate->Texture=Sheet;
        Plate->SamplerType=SAMPLERTYPE_Color;
        DreamAshAddGraphExpression(M,Plate);
        auto* Alpha=NewObject<UMaterialExpressionTextureSampleParameter2D>(M);
        Alpha->ParameterName=TEXT("AshCoverage");
        Alpha->Texture=Sheet;
        Alpha->SamplerType=SAMPLERTYPE_Color;
        Alpha->Coordinates.Expression=UV;
        DreamAshAddGraphExpression(M,Alpha);
        auto* Light=NewObject<UMaterialExpressionCustom>(M);
        Light->Description=TEXT("Dream Ash cel lighting");
        Light->OutputType=CMOT_Float3;
        Light->Inputs.Reset();
        auto connect=[&](const TCHAR* Label,UMaterialExpression* Value)
        {
            auto& In=Light->Inputs.AddDefaulted_GetRef();
            In.InputName=Label;
            In.Input.Connect(0,Value);
        };
        connect(TEXT("AshUV"),UV);
        connect(TEXT("AshSource"),Plate);
        for(const TCHAR* Label:{TEXT("AshPixel"),TEXT("AshRim"),TEXT("AshSpell"),TEXT("AshTint"),TEXT("AshEnergy")})
        {
            auto* Vector=NewObject<UMaterialExpressionVectorParameter>(M);
            Vector->ParameterName=Label;
            Vector->DefaultValue=FLinearColor::White;
            DreamAshAddGraphExpression(M,Vector);
            connect(Label,Vector);
        }
        // One straight-alpha cel. Do not blur the eyes or draw an outline
        // outside the source. Sample distance is expressed in source texels.
        static constexpr char Body[]=R"SHADER(
            float2 dx=float2(AshPixel.x,0);
            float2 dy=float2(0,AshPixel.y);
            float2 L=dx+.52*dy;
            float2 R=dx-.25*dy;
            float4 plate=Texture2DSampleLevel(AshSource,AshSourceSampler,AshUV,0);
            float alpha=plate.a;
            float u=AshUV.x, v=AshUV.y;
            float wave=AshPixel.z, sourceY=AshEnergy.x, power=AshEnergy.y;
            float value=max(plate.r,max(plate.g,plate.b));
            float nearBack=Texture2DSampleLevel(AshSource,AshSourceSampler,AshUV-L*1.8,0).a;
            float farBack=Texture2DSampleLevel(AshSource,AshSourceSampler,AshUV-L*6.3,0).a;
            float nearFace=Texture2DSampleLevel(AshSource,AshSourceSampler,AshUV+R*1.9,0).a;
            float farFace=Texture2DSampleLevel(AshSource,AshSourceSampler,AshUV+R*5.6,0).a;
            float nearTop=Texture2DSampleLevel(AshSource,AshSourceSampler,AshUV-dy*1.5,0).a;
            float farTop=Texture2DSampleLevel(AshSource,AshSourceSampler,AshUV-dy*5.5,0).a;
        )SHADER"
        DREAMASH_TOSTR(DREAMASH_INK_RULES)
        R"SHADER(
            float3 light=AshRim*(backLight+gloss)+AshSpell*flare;
            return plate.rgb*AshTint+light*(1-saturate(plate.rgb)*.91);
        )SHADER";
        Light->Code=UTF8_TO_TCHAR(Body);
        DreamAshAddGraphExpression(M,Light);
        auto* Data=M->GetEditorOnlyData();
        Data->EmissiveColor.Connect(0,Light);
        Data->Opacity.Connect(4,Alpha);
        M->PostEditChange();
        SharedInk=M;
#endif
    }

    UMaterialInstanceDynamic* Create(UObject* Owner)
    {
#if WITH_EDITOR
        UMaterial* M=SharedInk.Get();
        if(!M || !M->IsComplete())return nullptr;
        const FMaterialResource* Resource=M->GetMaterialResource(GMaxRHIShaderPlatform);
        if(!Resource || !Resource->GetGameThreadShaderMap() || !Resource->IsGameThreadShaderMapComplete())return nullptr;
        return UMaterialInstanceDynamic::Create(M,Owner);
#else
        return nullptr;
#endif
    }

    void Illuminate(UMaterialInstanceDynamic* Ink,ADreamAshFighter& F,ADreamAshGameMode* Match,
                    UTexture2D* Texture,int Tick,FLinearColor Tint,bool Changed)
    {
        if(Changed)
        {
            Ink->SetTextureParameterValue(TEXT("AshPlate"),Texture);
            Ink->SetTextureParameterValue(TEXT("AshCoverage"),Texture);
        }
        const int Who=int(F.Spec.Id);
        const auto Fill=AshLight::Keys[Match?FMath::Clamp(Match->HomeStage,0,DreamAshRosterSize-1):1];
        const auto Color=AshLight::Accents[Who];
        FLinearColor Key(Fill.r,Fill.g,Fill.b),Rim(Color.r,Color.g,Color.b);
        const float Wave=AshLight::Pulse(Tick,Who);
        float Brightness=0,Source=.48f;
        if(F.InEclipse())
        {
            const float Mix=.87f*FMath::SmoothStep(0.f,12.f,float(F.EclipseFrames))*
                FMath::SmoothStep(0.f,8.f,float(F.EclipseDuration-F.EclipseFrames));
            Key=FMath::Lerp(Key,FLinearColor(1,.06f,.14f),Mix);
            Brightness=.34f*Mix;
        }
        if(F.State==EFighterState::Attack && F.ActiveMove.Pattern!="Parry")
        {
            const float Distance=FMath::Abs(float(F.StateFrame-F.ActiveMove.StartupFrames));
            const bool Super=F.CurrentMoveId=="Super";
            const bool Powered=F.ActiveMove.bSpawnsProjectile || F.ActiveMove.MeterCost>0;
            const float Pulse=(Super?1.05f:Powered?.71f:.17f)*FMath::Square(1-FMath::Clamp(Distance/(Super?24.f:14.f),0.f,1.f));
            Brightness=FMath::Max(Brightness,Pulse);
        }
        if(F.bShield)Brightness=.45f;
        if(Match)
        {
            for(ADreamAshProjectile* Shot:Match->Shots())
            {
                if(!IsValid(Shot) || Shot->IsExpired() || !Shot->GetOwnerFighter())continue;
                const FVector2D Delta=Shot->GetPosXZ()-F.PosXZ;
                if(Delta.X*F.FacingSign<0)continue;
                const float Power=.75f*(1-FMath::SmoothStep(36.f,289.f,float((Delta-FVector2D(0,116)).Size())));
                if(Power<=Brightness)continue;
                const auto C=AshLight::Accents[int(Shot->GetOwnerFighter()->Spec.Id)];
                Rim=FLinearColor(C.r,C.g,C.b);
                Brightness=Power;
                Source=.96875f-float(Delta.Y/FMath::Max(1.,F.LastShownSizeUU.Y));
            }
        }
        if(F.State==EFighterState::StandBlockstun || F.State==EFighterState::CrouchBlockstun ||
            F.State==EFighterState::AirBlockstun)
        {
            Rim=FLinearColor(.18f,.81f,1);
            Brightness=.78f*(1-FMath::SmoothStep(0.f,13.f,float(F.StateFrame)));
        }
        const float Step=Who==3 && Texture->GetSizeY()==1024?1.53f:AshLight::Stroke(Who);
        const float StageLightX=Match?float(ADreamAshStage3DActor::GetLightProfile(Match->HomeStage).LightDirToSource.X):0.f;
        const float LightAlongSpriteU=StageLightX*float(F.FacingSign>=0?1:-1);
        const float StepX=(LightAlongSpriteU>0.14f)?-Step:Step;
        Ink->SetVectorParameterValue(TEXT("AshPixel"),FLinearColor(StepX/Texture->GetSizeX(),Step/Texture->GetSizeY(),Wave));
        Ink->SetVectorParameterValue(TEXT("AshRim"),Key);
        Ink->SetVectorParameterValue(TEXT("AshSpell"),Rim);
        Ink->SetVectorParameterValue(TEXT("AshTint"),Tint);
        Ink->SetVectorParameterValue(TEXT("AshEnergy"),FLinearColor(Source,Brightness,0));
    }
}

