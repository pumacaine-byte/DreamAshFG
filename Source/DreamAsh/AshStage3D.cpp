#include "AshStage3D.h"
#include "PaperSprite.h"
#include "PaperSpriteComponent.h"
#include "DreamAshFighter.h"
#include "DreamAshSpriteCache.h"
#include "AshFighterArt.h"
#include "DreamAshRoster.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PointLight.h"
#include "Engine/SkyLight.h"
#include "Engine/Texture2D.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant2Vector.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Modules/ModuleManager.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "TextureResource.h"

namespace
{
	static TMap<FString, TWeakObjectPtr<UTexture2D>> GStage3DTextureBank;
	static TWeakObjectPtr<UMaterial> GStageLitMat;
	static TWeakObjectPtr<UMaterial> GStageVistaMat;
	static TWeakObjectPtr<UMaterial> GCharShadowMat;
	static TWeakObjectPtr<UMaterial> GWeatherFXMat;
	static TWeakObjectPtr<UMaterial> GSoftGlowMat;
	static TWeakObjectPtr<UTexture2D> GFlatNormalTex;
	static TWeakObjectPtr<UTexture2D> GSoftGlowTex;

	UTexture2D* GetSoftRadialGlowTexture()
	{
		if (!FApp::CanEverRender())
		{
			return nullptr;
		}
		if (GSoftGlowTex.IsValid())
		{
			return GSoftGlowTex.Get();
		}
		constexpr int32 S = 64;
		UTexture2D* Tex = UTexture2D::CreateTransient(S, S, PF_B8G8R8A8);
		if (!Tex || !Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0)
		{
			return nullptr;
		}
		Tex->AddToRoot();
		Tex->SRGB = false;
		Tex->AddressX = TA_Clamp;
		Tex->AddressY = TA_Clamp;
		Tex->Filter = TF_Bilinear;

		uint8* Mip = static_cast<uint8*>(Tex->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
		for (int32 y = 0; y < S; ++y)
		{
			const float ny = (float(y) / float(S - 1)) * 2.f - 1.f;
			for (int32 x = 0; x < S; ++x)
			{
				const float nx = (float(x) / float(S - 1)) * 2.f - 1.f;
				const float r2 = nx * nx + ny * ny;
				float Halo = 0.f;
				float Core = 0.f;
				if (r2 < 1.f && x > 0 && x < S - 1 && y > 0 && y < S - 1)
				{
					const float Edge = 1.f - r2;
					Halo = FMath::Pow(Edge, 2.2f);
					Core = FMath::Exp(-r2 * 15.f) * Edge;
				}
				const int32 Idx = (y * S + x) * 4;
				Mip[Idx + 0] = 0;
				Mip[Idx + 1] = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Halo * 255.f), 0, 255)); // G = soft outer aura
				Mip[Idx + 2] = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Core * 255.f), 0, 255)); // R = incandescent core
				Mip[Idx + 3] = 255;
			}
		}
		Tex->GetPlatformData()->Mips[0].BulkData.Unlock();
		Tex->UpdateResource();
		GSoftGlowTex = Tex;
		return Tex;
	}

	UTexture2D* GetDefaultFlatNormalTexture()
	{
		if (!FApp::CanEverRender())
		{
			return nullptr;
		}
		if (GFlatNormalTex.IsValid())
		{
			return GFlatNormalTex.Get();
		}
		UTexture2D* Tex = UTexture2D::CreateTransient(4, 4, PF_B8G8R8A8);
		if (!Tex || !Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0)
		{
			return nullptr;
		}
		Tex->AddToRoot();
		Tex->SRGB = false;
		Tex->AddressX = TA_Wrap;
		Tex->AddressY = TA_Wrap;
		Tex->Filter = TF_Bilinear;
		uint8* Mip = static_cast<uint8*>(Tex->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
		for (int32 i = 0; i < 16; ++i)
		{
			Mip[i * 4 + 0] = 255; // B = +Z
			Mip[i * 4 + 1] = 128; // G = 0
			Mip[i * 4 + 2] = 128; // R = 0
			Mip[i * 4 + 3] = 255;
		}
		Tex->GetPlatformData()->Mips[0].BulkData.Unlock();
		Tex->UpdateResource();
		GFlatNormalTex = Tex;
		return Tex;
	}

	UTexture2D* LoadStage3DTextureEx(const FString& RelPathFromStages3D, TextureAddress AddrX, TextureAddress AddrY, bool bSRGB = true)
	{
		if (!FApp::CanEverRender())
		{
			return nullptr;
		}
		const FString CacheKey = FString::Printf(TEXT("%s@%d_%d_%d"), *RelPathFromStages3D, int32(AddrX), int32(AddrY), bSRGB ? 1 : 0);
		if (TWeakObjectPtr<UTexture2D>* Found = GStage3DTextureBank.Find(CacheKey))
		{
			if (Found->IsValid())
			{
				return Found->Get();
			}
		}

		const FString FullPath = FPaths::ProjectDir() / TEXT("ArtPipeline/stages3d") / RelPathFromStages3D;
		auto Fallback = [&]() -> UTexture2D*
		{
			return bSRGB
				? LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"))
				: GetDefaultFlatNormalTexture();
		};
		TArray<uint8> RawFile;
		if (!FFileHelper::LoadFileToArray(RawFile, *FullPath) || RawFile.Num() == 0)
		{
			return Fallback();
		}

		IImageWrapperModule& ImgMod = FModuleManager::LoadModuleChecked<IImageWrapperModule>(FName("ImageWrapper"));
		TSharedPtr<IImageWrapper> Wrapper = ImgMod.CreateImageWrapper(EImageFormat::PNG);
		if (!Wrapper.IsValid() || !Wrapper->SetCompressed(RawFile.GetData(), RawFile.Num()))
		{
			return Fallback();
		}

		TArray<uint8> UncompressedBGRA;
		if (!Wrapper->GetRaw(ERGBFormat::BGRA, 8, UncompressedBGRA))
		{
			return Fallback();
		}

		const int32 W = Wrapper->GetWidth();
		const int32 H = Wrapper->GetHeight();
		UTexture2D* Tex = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
		if (!Tex || !Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0)
		{
			return nullptr;
		}
		Tex->AddToRoot();
		Tex->SRGB = bSRGB;
		Tex->AddressX = AddrX;
		Tex->AddressY = AddrY;
		Tex->Filter = TF_Trilinear;

		void* MipData = Tex->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(MipData, UncompressedBGRA.GetData(), UncompressedBGRA.Num());
		Tex->GetPlatformData()->Mips[0].BulkData.Unlock();

		// Build full box-filtered mipmap pyramid on power-of-two 4K/2K stage textures for shimmer-free 1080p/1440p/4K clarity!
		if (FMath::IsPowerOfTwo(W) && FMath::IsPowerOfTwo(H) && W >= 8 && H >= 8)
		{
			TArray<uint8> PrevMip = MoveTemp(UncompressedBGRA);
			int32 PrevW = W;
			int32 PrevH = H;
			while (PrevW > 1 || PrevH > 1)
			{
				const int32 NextW = FMath::Max(1, PrevW >> 1);
				const int32 NextH = FMath::Max(1, PrevH >> 1);
				TArray<uint8> NextMip;
				NextMip.SetNumUninitialized(NextW * NextH * 4);

				for (int32 y = 0; y < NextH; ++y)
				{
					const int32 sy0 = FMath::Min(PrevH - 1, y * 2);
					const int32 sy1 = FMath::Min(PrevH - 1, y * 2 + 1);
					for (int32 x = 0; x < NextW; ++x)
					{
						const int32 sx0 = FMath::Min(PrevW - 1, x * 2);
						const int32 sx1 = FMath::Min(PrevW - 1, x * 2 + 1);
						const uint8* P00 = &PrevMip[(sy0 * PrevW + sx0) * 4];
						const uint8* P10 = &PrevMip[(sy0 * PrevW + sx1) * 4];
						const uint8* P01 = &PrevMip[(sy1 * PrevW + sx0) * 4];
						const uint8* P11 = &PrevMip[(sy1 * PrevW + sx1) * 4];
						uint8* Dst = &NextMip[(y * NextW + x) * 4];
						if (bSRGB)
						{
							for (int32 c = 0; c < 4; ++c)
							{
								Dst[c] = static_cast<uint8>((int32(P00[c]) + int32(P10[c]) + int32(P01[c]) + int32(P11[c]) + 2) >> 2);
							}
						}
						else
						{
							// Renormalize tangent-space normal vectors across mip levels so floor specular stays crisp!
							const float AvgB = (float(P00[0]) + float(P10[0]) + float(P01[0]) + float(P11[0])) * (0.25f / 255.f) * 2.f - 1.f;
							const float AvgG = (float(P00[1]) + float(P10[1]) + float(P01[1]) + float(P11[1])) * (0.25f / 255.f) * 2.f - 1.f;
							const float AvgR = (float(P00[2]) + float(P10[2]) + float(P01[2]) + float(P11[2])) * (0.25f / 255.f) * 2.f - 1.f;
							const FVector Nrm = FVector(AvgR, AvgG, AvgB).GetSafeNormal();
							Dst[0] = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((Nrm.Z * 0.5f + 0.5f) * 255.f), 0, 255));
							Dst[1] = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((Nrm.Y * 0.5f + 0.5f) * 255.f), 0, 255));
							Dst[2] = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((Nrm.X * 0.5f + 0.5f) * 255.f), 0, 255));
							Dst[3] = 255;
						}
					}
				}

				const int64 MipBytes = int64(NextW) * int64(NextH) * 4;
				FTexture2DMipMap* Mip = new FTexture2DMipMap(NextW, NextH, 1);
				Tex->GetPlatformData()->Mips.Add(Mip);
				Mip->BulkData.Lock(LOCK_READ_WRITE);
				void* DestPtr = Mip->BulkData.Realloc(MipBytes);
				FMemory::Memcpy(DestPtr, NextMip.GetData(), MipBytes);
				Mip->BulkData.Unlock();

				PrevMip = MoveTemp(NextMip);
				PrevW = NextW;
				PrevH = NextH;
			}
		}

		Tex->UpdateResource();

		GStage3DTextureBank.Add(CacheKey, Tex);
		return Tex;
	}

	UMaterial* GetStageLitMaterial()
	{
		if (!FApp::CanEverRender())
		{
			return nullptr;
		}
		if (GStageLitMat.IsValid())
		{
			return GStageLitMat.Get();
		}
		UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
		Mat->AddToRoot();
		Mat->MaterialDomain = MD_Surface;
		Mat->BlendMode = BLEND_Opaque;
		Mat->SetShadingModel(MSM_DefaultLit);
		Mat->TwoSided = true;
#if WITH_EDITORONLY_DATA
		UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
		UTexture2D* White = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));

		auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Mat);
		Mat->GetExpressionCollection().AddExpression(UV);

		auto* Tex = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
		Tex->ParameterName = FName("AlbedoTex");
		Tex->Texture = White;
		Tex->Coordinates.Expression = UV;
		Mat->GetExpressionCollection().AddExpression(Tex);

		auto* Tint = NewObject<UMaterialExpressionVectorParameter>(Mat);
		Tint->ParameterName = FName("ColorTint");
		Tint->DefaultValue = FLinearColor::White;
		Mat->GetExpressionCollection().AddExpression(Tint);

		auto* VCol = NewObject<UMaterialExpressionVertexColor>(Mat);
		Mat->GetExpressionCollection().AddExpression(VCol);

		auto* Mul1 = NewObject<UMaterialExpressionMultiply>(Mat);
		Mul1->A.Expression = Tex;
		Mul1->B.Expression = Tint;
		Mat->GetExpressionCollection().AddExpression(Mul1);

		auto* BaseCol = NewObject<UMaterialExpressionMultiply>(Mat);
		BaseCol->A.Expression = Mul1;
		BaseCol->B.Expression = VCol;
		Mat->GetExpressionCollection().AddExpression(BaseCol);
		Ed->BaseColor.Expression = BaseCol;

		auto* EmissiveBoost = NewObject<UMaterialExpressionScalarParameter>(Mat);
		EmissiveBoost->ParameterName = FName("EmissiveBoost");
		EmissiveBoost->DefaultValue = 0.35f;
		Mat->GetExpressionCollection().AddExpression(EmissiveBoost);

		auto* EmissiveMul = NewObject<UMaterialExpressionMultiply>(Mat);
		EmissiveMul->A.Expression = BaseCol;
		EmissiveMul->B.Expression = EmissiveBoost;
		Mat->GetExpressionCollection().AddExpression(EmissiveMul);
		Ed->EmissiveColor.Expression = EmissiveMul;

		auto* Rough = NewObject<UMaterialExpressionScalarParameter>(Mat);
		Rough->ParameterName = FName("Roughness");
		Rough->DefaultValue = 0.28f;
		Mat->GetExpressionCollection().AddExpression(Rough);
		Ed->Roughness.Expression = Rough;

		auto* Metal = NewObject<UMaterialExpressionScalarParameter>(Mat);
		Metal->ParameterName = FName("Metallic");
		Metal->DefaultValue = 0.08f;
		Mat->GetExpressionCollection().AddExpression(Metal);
		Ed->Metallic.Expression = Metal;

		auto* NormTex = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
		NormTex->ParameterName = FName("NormalTex");
		NormTex->Texture = GetDefaultFlatNormalTexture();
		NormTex->SamplerType = SAMPLERTYPE_LinearColor;
		NormTex->Coordinates.Expression = UV;
		Mat->GetExpressionCollection().AddExpression(NormTex);

		auto* ConstTwo = NewObject<UMaterialExpressionConstant>(Mat);
		ConstTwo->R = 2.0f;
		Mat->GetExpressionCollection().AddExpression(ConstTwo);

		auto* NormMul2 = NewObject<UMaterialExpressionMultiply>(Mat);
		NormMul2->A.Expression = NormTex;
		NormMul2->B.Expression = ConstTwo;
		Mat->GetExpressionCollection().AddExpression(NormMul2);

		auto* NegOne = NewObject<UMaterialExpressionConstant3Vector>(Mat);
		NegOne->Constant = FLinearColor(-1.f, -1.f, -1.f, 0.f);
		Mat->GetExpressionCollection().AddExpression(NegOne);

		auto* NormUnpack = NewObject<UMaterialExpressionAdd>(Mat);
		NormUnpack->A.Expression = NormMul2;
		NormUnpack->B.Expression = NegOne;
		Mat->GetExpressionCollection().AddExpression(NormUnpack);

		auto* FlatNormal = NewObject<UMaterialExpressionConstant3Vector>(Mat);
		FlatNormal->Constant = FLinearColor(0.f, 0.f, 1.f, 0.f);
		Mat->GetExpressionCollection().AddExpression(FlatNormal);

		auto* NormStrength = NewObject<UMaterialExpressionScalarParameter>(Mat);
		NormStrength->ParameterName = FName("NormalStrength");
		NormStrength->DefaultValue = 1.0f;
		Mat->GetExpressionCollection().AddExpression(NormStrength);

		auto* NormLerp = NewObject<UMaterialExpressionLinearInterpolate>(Mat);
		NormLerp->A.Expression = FlatNormal;
		NormLerp->B.Expression = NormUnpack;
		NormLerp->Alpha.Expression = NormStrength;
		Mat->GetExpressionCollection().AddExpression(NormLerp);
		Ed->Normal.Expression = NormLerp;

		Mat->PostEditChange();
#endif
		GStageLitMat = Mat;
		return Mat;
	}

	UMaterial* GetStageVistaMaterial()
	{
		if (!FApp::CanEverRender())
		{
			return nullptr;
		}
		if (GStageVistaMat.IsValid())
		{
			return GStageVistaMat.Get();
		}
		UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
		Mat->AddToRoot();
		Mat->MaterialDomain = MD_Surface;
		Mat->BlendMode = BLEND_Opaque;
		Mat->SetShadingModel(MSM_Unlit);
		Mat->TwoSided = true;
#if WITH_EDITORONLY_DATA
		UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
		UTexture2D* White = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));

		auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Mat);
		Mat->GetExpressionCollection().AddExpression(UV);

		auto* Tex = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
		Tex->ParameterName = FName("VistaTex");
		Tex->Texture = White;
		Tex->Coordinates.Expression = UV;
		Mat->GetExpressionCollection().AddExpression(Tex);

		auto* Tint = NewObject<UMaterialExpressionVectorParameter>(Mat);
		Tint->ParameterName = FName("VistaTint");
		Tint->DefaultValue = FLinearColor::White;
		Mat->GetExpressionCollection().AddExpression(Tint);

		auto* Mul = NewObject<UMaterialExpressionMultiply>(Mat);
		Mul->A.Expression = Tex;
		Mul->B.Expression = Tint;
		Mat->GetExpressionCollection().AddExpression(Mul);
		Ed->EmissiveColor.Expression = Mul;

		Mat->PostEditChange();
#endif
		GStageVistaMat = Mat;
		return Mat;
	}

	/** 5-tap distance-feathered soft-penumbra character shadow shader:
	 *  - Razor-sharp contact shadow right under the character's boots/sandals (VCol.R = 0 -> BlurRadius = 0)
	 *  - Smooth physical penumbra blur & falloff higher up along the body and when airborne (VCol.R -> 1). */
	UMaterial* GetCharacterShadowMaterial()
	{
		if (!FApp::CanEverRender())
		{
			return nullptr;
		}
		if (GCharShadowMat.IsValid())
		{
			return GCharShadowMat.Get();
		}
		UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
		Mat->AddToRoot();
		Mat->MaterialDomain = MD_Surface;
		Mat->BlendMode = BLEND_Translucent;
		Mat->SetShadingModel(MSM_Unlit);
		Mat->TwoSided = true;
#if WITH_EDITORONLY_DATA
		UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
		UTexture2D* White = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));

		auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Mat);
		Mat->GetExpressionCollection().AddExpression(UV);

		auto* VCol = NewObject<UMaterialExpressionVertexColor>(Mat);
		Mat->GetExpressionCollection().AddExpression(VCol);

		auto* MaxBlur = NewObject<UMaterialExpressionConstant>(Mat);
		MaxBlur->R = 0.013f;
		Mat->GetExpressionCollection().AddExpression(MaxBlur);

		auto* BlurRad = NewObject<UMaterialExpressionMultiply>(Mat);
		BlurRad->A.Connect(1, VCol); // VCol.R = [0 at boots .. 1 at top/air]
		BlurRad->B.Expression = MaxBlur;
		Mat->GetExpressionCollection().AddExpression(BlurRad);

		auto MakeTap = [&](float DirX, float DirY, float Weight) -> UMaterialExpression*
		{
			auto* Samp = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
			Samp->ParameterName = FName("ShadowTex");
			Samp->Texture = White;
			if (FMath::IsNearlyZero(DirX) && FMath::IsNearlyZero(DirY))
			{
				Samp->Coordinates.Expression = UV;
			}
			else
			{
				auto* DirVec = NewObject<UMaterialExpressionConstant2Vector>(Mat);
				DirVec->R = DirX;
				DirVec->G = DirY;
				Mat->GetExpressionCollection().AddExpression(DirVec);

				auto* Off = NewObject<UMaterialExpressionMultiply>(Mat);
				Off->A.Expression = DirVec;
				Off->B.Expression = BlurRad;
				Mat->GetExpressionCollection().AddExpression(Off);

				auto* ShiftedUV = NewObject<UMaterialExpressionAdd>(Mat);
				ShiftedUV->A.Expression = UV;
				ShiftedUV->B.Expression = Off;
				Mat->GetExpressionCollection().AddExpression(ShiftedUV);
				Samp->Coordinates.Expression = ShiftedUV;
			}
			Mat->GetExpressionCollection().AddExpression(Samp);

			auto* WConst = NewObject<UMaterialExpressionConstant>(Mat);
			WConst->R = Weight;
			Mat->GetExpressionCollection().AddExpression(WConst);

			auto* WMul = NewObject<UMaterialExpressionMultiply>(Mat);
			WMul->A.Connect(4, Samp); // Sprite Alpha
			WMul->B.Expression = WConst;
			Mat->GetExpressionCollection().AddExpression(WMul);
			return WMul;
		};

		UMaterialExpression* Acc = MakeTap(0.f, 0.f, 0.36f);
		const float OffDirs[4][2] = { { -1.f, -1.f }, { +1.f, -1.f }, { -1.f, +1.f }, { +1.f, +1.f } };
		for (int32 k = 0; k < 4; ++k)
		{
			UMaterialExpression* Tap = MakeTap(OffDirs[k][0], OffDirs[k][1], 0.16f);
			auto* Sum = NewObject<UMaterialExpressionAdd>(Mat);
			Sum->A.Expression = Acc;
			Sum->B.Expression = Tap;
			Mat->GetExpressionCollection().AddExpression(Sum);
			Acc = Sum;
		}

		auto* ShadowColor = NewObject<UMaterialExpressionVectorParameter>(Mat);
		ShadowColor->ParameterName = FName("ShadowColor");
		ShadowColor->DefaultValue = FLinearColor(0.010f, 0.008f, 0.022f, 1.f);
		Mat->GetExpressionCollection().AddExpression(ShadowColor);
		Ed->EmissiveColor.Expression = ShadowColor;

		auto* AlphaParam = NewObject<UMaterialExpressionScalarParameter>(Mat);
		AlphaParam->ParameterName = FName("ShadowOpacity");
		AlphaParam->DefaultValue = 0.78f;
		Mat->GetExpressionCollection().AddExpression(AlphaParam);

		auto* MulVertFade = NewObject<UMaterialExpressionMultiply>(Mat);
		MulVertFade->A.Expression = Acc;
		MulVertFade->B.Connect(4, VCol); // VCol.A = distance penumbra fade
		Mat->GetExpressionCollection().AddExpression(MulVertFade);

		auto* FinalAlpha = NewObject<UMaterialExpressionMultiply>(Mat);
		FinalAlpha->A.Expression = MulVertFade;
		FinalAlpha->B.Expression = AlphaParam;
		Mat->GetExpressionCollection().AddExpression(FinalAlpha);
		Ed->Opacity.Expression = FinalAlpha;

		Mat->PostEditChange();
#endif
		GCharShadowMat = Mat;
		return Mat;
	}

	/** Unlit translucent vertex-color material for live 3D rain streaks, puddle splash ripples, maple leaves, and rose/lily petals. */
	UMaterial* GetWeatherFXMaterial()
	{
		if (!FApp::CanEverRender())
		{
			return nullptr;
		}
		if (GWeatherFXMat.IsValid())
		{
			return GWeatherFXMat.Get();
		}
		UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
		Mat->AddToRoot();
		Mat->MaterialDomain = MD_Surface;
		Mat->BlendMode = BLEND_Translucent;
		Mat->SetShadingModel(MSM_Unlit);
		Mat->TwoSided = true;
#if WITH_EDITORONLY_DATA
		UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
		auto* VCol = NewObject<UMaterialExpressionVertexColor>(Mat);
		Mat->GetExpressionCollection().AddExpression(VCol);
		Ed->EmissiveColor.Expression = VCol;
		Ed->Opacity.Connect(4, VCol);
		Mat->PostEditChange();
#endif
		GWeatherFXMat = Mat;
		return Mat;
	}

	/** Additive radial-halo + incandescent-core glow material for floating candle embers, welding sparks, fireflies, and dawn sun motes! */
	UMaterial* GetSoftGlowParticleMaterial()
	{
		if (!FApp::CanEverRender())
		{
			return nullptr;
		}
		if (GSoftGlowMat.IsValid())
		{
			return GSoftGlowMat.Get();
		}
		UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
		Mat->AddToRoot();
		Mat->MaterialDomain = MD_Surface;
		Mat->BlendMode = BLEND_Additive;
		Mat->SetShadingModel(MSM_Unlit);
		Mat->TwoSided = true;
#if WITH_EDITORONLY_DATA
		UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();

		auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Mat);
		Mat->GetExpressionCollection().AddExpression(UV);

		auto* GlowTex = NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
		GlowTex->ParameterName = FName("GlowTex");
		GlowTex->Texture = GetSoftRadialGlowTexture();
		GlowTex->SamplerType = SAMPLERTYPE_LinearColor;
		GlowTex->Coordinates.Expression = UV;
		Mat->GetExpressionCollection().AddExpression(GlowTex);

		auto* VCol = NewObject<UMaterialExpressionVertexColor>(Mat);
		Mat->GetExpressionCollection().AddExpression(VCol);

		// Colored outer aura: VCol.RGB * GlowTex.G * 1.35
		auto* AuraGain = NewObject<UMaterialExpressionConstant>(Mat);
		AuraGain->R = 1.35f;
		Mat->GetExpressionCollection().AddExpression(AuraGain);

		auto* HaloScaled = NewObject<UMaterialExpressionMultiply>(Mat);
		HaloScaled->A.Connect(2, GlowTex); // G = Halo
		HaloScaled->B.Expression = AuraGain;
		Mat->GetExpressionCollection().AddExpression(HaloScaled);

		auto* AuraRGB = NewObject<UMaterialExpressionMultiply>(Mat);
		AuraRGB->A.Expression = VCol;
		AuraRGB->B.Expression = HaloScaled;
		Mat->GetExpressionCollection().AddExpression(AuraRGB);

		// Hot incandescent center core: WarmWhite(1.9, 1.75, 1.45) * GlowTex.R
		auto* HotCoreColor = NewObject<UMaterialExpressionConstant3Vector>(Mat);
		HotCoreColor->Constant = FLinearColor(1.90f, 1.75f, 1.45f, 1.f);
		Mat->GetExpressionCollection().AddExpression(HotCoreColor);

		auto* CoreRGB = NewObject<UMaterialExpressionMultiply>(Mat);
		CoreRGB->A.Expression = HotCoreColor;
		CoreRGB->B.Connect(1, GlowTex); // R = Core
		Mat->GetExpressionCollection().AddExpression(CoreRGB);

		auto* Combined = NewObject<UMaterialExpressionAdd>(Mat);
		Combined->A.Expression = AuraRGB;
		Combined->B.Expression = CoreRGB;
		Mat->GetExpressionCollection().AddExpression(Combined);

		auto* FinalEmissive = NewObject<UMaterialExpressionMultiply>(Mat);
		FinalEmissive->A.Expression = Combined;
		FinalEmissive->B.Connect(4, VCol); // VCol.A = flicker/intensity envelope
		Mat->GetExpressionCollection().AddExpression(FinalEmissive);
		Ed->EmissiveColor.Expression = FinalEmissive;

		Mat->PostEditChange();
#endif
		GSoftGlowMat = Mat;
		return Mat;
	}
}

namespace AshStage3DShared
{
	UTexture2D* LoadTexture(const FString& RelPathFromStages3D, TextureAddress AddrX, TextureAddress AddrY, bool bSRGB)
	{
		return LoadStage3DTextureEx(RelPathFromStages3D, AddrX, AddrY, bSRGB);
	}
	UMaterial* GetLitMaterial()     { return GetStageLitMaterial(); }
	UMaterial* GetVistaMaterial()   { return GetStageVistaMaterial(); }
	UMaterial* GetShadowMaterial()  { return GetCharacterShadowMaterial(); }
	UMaterial* GetWeatherMaterial() { return GetWeatherFXMaterial(); }
	UMaterial* GetGlowMaterial()    { return GetSoftGlowParticleMaterial(); }
}

ADreamAshStage3DActor::ADreamAshStage3DActor()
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
		return M;
	};

	FloorMesh     = MakeMesh(TEXT("FloorMesh"),     0);
	VistaMesh     = MakeMesh(TEXT("VistaMesh"),   -90);
	WeatherBgMesh = MakeMesh(TEXT("WeatherBgMesh"), -4);
	WeatherFgMesh = MakeMesh(TEXT("WeatherFgMesh"), 22);
	WeatherBgMesh->SetVisibility(false);
	WeatherFgMesh->SetVisibility(false);

	for (int32 i = 0; i < 2; ++i)
	{
		FighterShadowMesh[i] = MakeMesh(*FString::Printf(TEXT("FighterShadow_%d"), i), -8 + i);
		FighterShadowMesh[i]->SetVisibility(false);
	}
	for (int32 j = 0; j < 6; ++j)
	{
		SubShadowMesh[j] = MakeMesh(*FString::Printf(TEXT("SubShadow_%d"), j), -10);
		SubShadowMesh[j]->SetVisibility(false);
	}
}

void ADreamAshStage3DActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearSpawnedStage();
	Super::EndPlay(EndPlayReason);
}

FAshStageLightProfile ADreamAshStage3DActor::GetLightProfile(int32 StageId)
{
	FAshStageLightProfile P;
	switch (FMath::Clamp(StageId, 0, 6))
	{
	case 0: // Stage 0: Carmilla's Crimson Castle — High full moon centered in grand Gothic lancet window
		P.LightDirToSource  = FVector(0.08f, -0.74f, 0.67f).GetSafeNormal();
		P.SunColor          = FLinearColor(0.84f, 0.86f, 1.00f);
		P.SunIntensity      = 5.2f;
		P.SkyColor          = FLinearColor(0.58f, 0.46f, 0.78f);
		P.SkyIntensity      = 2.2f;
		P.ShadowColor       = FLinearColor(0.010f, 0.004f, 0.026f, 1.f);
		P.ShadowMaxOpacity  = 0.80f;
		P.ShadowLengthScale = 0.88f;
		P.FloorRoughness    = 0.16f;
		P.FloorMetallic     = 0.14f;
		break;

	case 1: // Stage 1: Reiju's Sunset Monastery Dojo — Golden setting sun in right-center sky
		P.LightDirToSource  = FVector(0.42f, -0.68f, 0.60f).GetSafeNormal();
		P.SunColor          = FLinearColor(1.00f, 0.72f, 0.38f);
		P.SunIntensity      = 5.6f;
		P.SkyColor          = FLinearColor(0.72f, 0.48f, 0.40f);
		P.SkyIntensity      = 2.1f;
		P.ShadowColor       = FLinearColor(0.022f, 0.008f, 0.006f, 1.f);
		P.ShadowMaxOpacity  = 0.78f;
		P.ShadowLengthScale = 0.90f;
		P.FloorRoughness    = 0.22f;
		P.FloorMetallic     = 0.06f;
		break;

	case 2: // Stage 2: Mule's Titan Foundry Factory — Clerestory sunbeams slanting from upper back-right windows
		P.LightDirToSource  = FVector(0.54f, -0.54f, 0.65f).GetSafeNormal();
		P.SunColor          = FLinearColor(1.00f, 0.88f, 0.66f);
		P.SunIntensity      = 5.6f;
		P.SkyColor          = FLinearColor(0.46f, 0.56f, 0.68f);
		P.SkyIntensity      = 2.0f;
		P.ShadowColor       = FLinearColor(0.008f, 0.012f, 0.018f, 1.f);
		P.ShadowMaxOpacity  = 0.80f;
		P.ShadowLengthScale = 0.90f;
		P.FloorRoughness    = 0.26f;
		P.FloorMetallic     = 0.52f;
		break;

	case 3: // Stage 3: Ludora's Moonlit Wisteria Forest — Full moon upper-right of the mossy ruin arch
		P.LightDirToSource  = FVector(0.24f, -0.70f, 0.67f).GetSafeNormal();
		P.SunColor          = FLinearColor(0.70f, 0.88f, 1.00f);
		P.SunIntensity      = 4.8f;
		P.SkyColor          = FLinearColor(0.28f, 0.56f, 0.68f);
		P.SkyIntensity      = 2.1f;
		P.ShadowColor       = FLinearColor(0.006f, 0.014f, 0.026f, 1.f);
		P.ShadowMaxOpacity  = 0.80f;
		P.ShadowLengthScale = 0.86f;
		P.FloorRoughness    = 0.36f;
		P.FloorMetallic     = 0.06f;
		break;

	case 4: // Stage 4: Priest David's Dawn Cathedral Courtyard — Radiant golden sunrise on left horizon
		P.LightDirToSource  = FVector(-0.48f, -0.64f, 0.60f).GetSafeNormal();
		P.SunColor          = FLinearColor(1.00f, 0.80f, 0.52f);
		P.SunIntensity      = 5.6f;
		P.SkyColor          = FLinearColor(0.72f, 0.54f, 0.62f);
		P.SkyIntensity      = 2.2f;
		P.ShadowColor       = FLinearColor(0.024f, 0.012f, 0.020f, 1.f);
		P.ShadowMaxOpacity  = 0.78f;
		P.ShadowLengthScale = 0.92f;
		P.FloorRoughness    = 0.28f;
		P.FloorMetallic     = 0.05f;
		break;

	case 6: // Stage 6: Viardic's Moonlit Court of Roses — Full moon upper-left of central palace spire
		P.LightDirToSource  = FVector(-0.34f, -0.56f, 0.75f).GetSafeNormal();
		P.SunColor          = FLinearColor(0.82f, 0.86f, 1.00f);
		P.SunIntensity      = 5.0f;
		P.SkyColor          = FLinearColor(0.48f, 0.50f, 0.76f);
		P.SkyIntensity      = 2.2f;
		P.ShadowColor       = FLinearColor(0.010f, 0.005f, 0.024f, 1.f);
		P.ShadowMaxOpacity  = 0.78f;
		P.ShadowLengthScale = 0.86f;
		P.FloorRoughness    = 0.18f;
		P.FloorMetallic     = 0.12f;
		break;

	case 5: // Stage 5: Yuriho's Rain-Slicked Neon Crossing — Red ramen shopfront lanterns on upper-left
	default:
		P.LightDirToSource  = FVector(-0.36f, -0.58f, 0.73f).GetSafeNormal();
		P.SunColor          = FLinearColor(0.78f, 0.86f, 1.00f);
		P.SunIntensity      = 4.6f;
		P.SkyColor          = FLinearColor(0.30f, 0.48f, 0.64f);
		P.SkyIntensity      = 2.0f;
		P.ShadowColor       = FLinearColor(0.004f, 0.008f, 0.016f, 1.f);
		P.ShadowMaxOpacity  = 0.84f;
		P.ShadowLengthScale = 0.88f;
		P.FloorRoughness    = 0.12f;
		P.FloorMetallic     = 0.16f;
		break;
	}
	return P;
}

FVector2D ADreamAshStage3DActor::ProjectPointToFloor(const FVector& WorldPoint, const FAshStageLightProfile& Profile)
{
	const float Lz = FMath::Max(0.25f, float(Profile.LightDirToSource.Z));
	const float ZAboveFloor = FMath::Max(0.f, float(WorldPoint.Z));
	const float Scale = Profile.ShadowLengthScale;
	const float SkewX = FMath::Clamp(float(Profile.LightDirToSource.X) / Lz, -1.35f, 1.35f) * Scale;
	const float SkewY = FMath::Clamp(float(Profile.LightDirToSource.Y) / Lz, -1.45f, 1.45f) * Scale;
	return FVector2D(WorldPoint.X - SkewX * ZAboveFloor, WorldPoint.Y - SkewY * ZAboveFloor);
}

void ADreamAshStage3DActor::ClearSpawnedStage()
{
	for (UPaperSpriteComponent* Bed : RoseBeds)
	{
		if (IsValid(Bed))
		{
			Bed->DestroyComponent();
		}
	}
	RoseBeds.Reset();
	RoseBedPlacements.Reset();

	FloorMesh->ClearAllMeshSections();
	VistaMesh->ClearAllMeshSections();
	WeatherBgMesh->ClearAllMeshSections();
	WeatherFgMesh->ClearAllMeshSections();
	WeatherBgMesh->SetVisibility(false);
	WeatherFgMesh->SetVisibility(false);

	for (int32 i = 0; i < 2; ++i)
	{
		FighterShadowMesh[i]->ClearAllMeshSections();
		FighterShadowMesh[i]->SetVisibility(false);
		LastShadowTex[i].Reset();
	}
	for (int32 j = 0; j < 6; ++j)
	{
		SubShadowMesh[j]->ClearAllMeshSections();
		SubShadowMesh[j]->SetVisibility(false);
		LastSubShadowTex[j].Reset();
	}

	LoadedTripoPropCount = 0;

	for (AActor* LightActor : SpawnedLightActors)
	{
		if (IsValid(LightActor))
		{
			LightActor->Destroy();
		}
	}
	SpawnedLightActors.Reset();
}

void ADreamAshStage3DActor::SpawnStageLighting(int32 StageId)
{
	UWorld* W = GetWorld();
	if (!W) return;

	const FRotator SunRot = (-ActiveProfile.LightDirToSource).Rotation();
	if (ADirectionalLight* Sun = W->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FVector(0.f, -300.f, 700.f), SunRot))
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

	if (ASkyLight* Sky = W->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FVector(0.f, 0.f, 500.f), FRotator::ZeroRotator))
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

	// Stage-matched 3D specular accent point lights so normal-mapped marble, wood, steel, puddles, and wet asphalt gleam!
	switch (StageId)
	{
	case 0: // Castle: warm crimson-gold candelabra reflections flanking cool moonlit center astrolabe
		AddPoint(FVector(-420.f, -180.f, 180.f), FLinearColor(1.0f, 0.36f, 0.52f), 3200.f, 760.f);
		AddPoint(FVector(+420.f, -180.f, 180.f), FLinearColor(1.0f, 0.36f, 0.52f), 3200.f, 760.f);
		AddPoint(FVector(   0.f, -120.f, 290.f), FLinearColor(0.74f, 0.80f, 1.00f), 3800.f, 920.f);
		break;
	case 1: // Dojo: warm golden setting-sun specular streak on polished keyaki wood planks
		AddPoint(FVector(+190.f, -180.f, 210.f), FLinearColor(1.0f, 0.66f, 0.28f), 4600.f, 880.f);
		break;
	case 2: // Factory: warm welding-arc & golden window speculars on riveted steel plates
		AddPoint(FVector(+420.f, -170.f, 195.f), FLinearColor(1.0f, 0.68f, 0.32f), 4400.f, 860.f);
		AddPoint(FVector(-460.f, -190.f, 195.f), FLinearColor(1.0f, 0.62f, 0.26f), 3600.f, 800.f);
		break;
	case 3: // Forest: glowing bioluminescent cyan spirit-lake reflection on damp mossy flagstones
		AddPoint(FVector(   0.f, -220.f, 145.f), FLinearColor(0.16f, 0.96f, 0.92f), 4800.f, 880.f);
		break;
	case 4: // Church: warm rose-gold dawn puddle reflection on left & right weathered limestone
		AddPoint(FVector(-320.f, -170.f, 210.f), FLinearColor(1.0f, 0.76f, 0.44f), 4400.f, 880.f);
		break;
	case 6: // Court of Roses: warm golden garden lanterns + shimmering moonlit fountain glow
		AddPoint(FVector(-520.f, -175.f, 185.f), FLinearColor(1.0f, 0.62f, 0.28f), 3400.f, 740.f);
		AddPoint(FVector(+520.f, -175.f, 185.f), FLinearColor(1.0f, 0.62f, 0.28f), 3400.f, 740.f);
		AddPoint(FVector(   0.f, -200.f, 240.f), FLinearColor(0.76f, 0.84f, 1.00f), 4200.f, 920.f);
		break;
	case 5: // Crossing: vivid crimson-amber ramen shop glow on left + electric neon-cyan vending glow on right!
	default:
		AddPoint(FVector(-540.f, -160.f, 185.f), FLinearColor(1.0f, 0.28f, 0.14f), 5400.f, 860.f);
		AddPoint(FVector(+480.f, -160.f, 175.f), FLinearColor(0.14f, 0.88f, 1.00f), 5200.f, 860.f);
		break;
	}
}

void ADreamAshStage3DActor::BuildFaithfulBackdrop(int32 StageId)
{
	// Exact pixel dimensions of backdrop_faithful_<StageId>.png (1:1 aspect ratio, zero stretching!):
	// Top 16% (ext_h / (y_seam + ext_h) = 0.16 / 1.16) is seamless high-jump sky/rafter headroom above Z = 626 UU;
	// Bottom 86.2% (1.0 / 1.16) is 100% untouched original stage art [0 .. y_seam] spanning Z = 0 .. 626 UU at Y = -410 UU!
	static constexpr int32 OrigW[7]  = { 1983, 1983, 1983, 1983, 1983, 1983, 1942 };
	static constexpr int32 SeamPx[7] = {  580,  588,  573,  584,  609,  588,  660 };
	static constexpr int32 ExtPx[7]  = {   93,   94,   92,   93,   97,   94,  106 };

	const int32 S = FMath::Clamp(StageId, 0, 6);
	SeamY = -410.f;
	const float OrigUpperWorldH = 626.f;
	const float UUPerPixel = OrigUpperWorldH / float(SeamPx[S]);
	const float TotalTexH = float(SeamPx[S] + ExtPx[S]);
	const float ZTop = TotalTexH * UUPerPixel;
	VistaWorldHeight = ZTop;
	VistaWorldWidth = float(OrigW[S]) * UUPerPixel;
	CurrentVistaCenterX = 0.f;
	CurrentVistaScale = 1.f;
	const float HalfW = VistaWorldWidth * 0.5f;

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

	if (UMaterial* Base = GetStageVistaMaterial())
	{
		if (UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this))
		{
			const FString File = FString::Printf(TEXT("backdrop_faithful_%d.png"), S);
			Mid->SetTextureParameterValue(FName("VistaTex"), LoadStage3DTextureEx(File, TA_Clamp, TA_Clamp, true));
			Mid->SetVectorParameterValue(FName("VistaTint"), FLinearColor::White);
			VistaMesh->SetMaterial(0, Mid);
		}
	}
	++LoadedTripoPropCount;
}

void ADreamAshStage3DActor::BuildFaithful3DFloorAndDecor(int32 StageId)
{
	const int32 S = FMath::Clamp(StageId, 0, 6);

	// Subdivided 3D perspective floor mesh at Z = 0, welded along Y = SeamY (-410 UU) forward to Y = +460 UU.
	// UV.u = 0..1 spans X = -1120..+1120 with TA_Mirror out to X = -2600..+2600 so corner camera views never clip or seam!
	const float XMin = -2600.f, XMax = 2600.f;
	const float YMin = SeamY,   YMax = 460.f;
	const float UHalfSpan = 1120.f;
	const int32 DivX = 40, DivY = 16;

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
			I.Add(Base + 0); I.Add(Base + 2); I.Add(Base + 1);
			I.Add(Base + 0); I.Add(Base + 3); I.Add(Base + 2);
		}
	}
	FloorMesh->CreateMeshSection(0, V, I, N, UV, C, Tangents, false);
	FloorMesh->SetVisibility(true);

	if (UMaterial* Base = GetStageLitMaterial())
	{
		if (UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this))
		{
			const FString AlbedoFile = FString::Printf(TEXT("floor_faithful_%d.png"), S);
			const FString NormalFile = FString::Printf(TEXT("floor_faithful_%d_n.png"), S);
			Mid->SetTextureParameterValue(FName("AlbedoTex"), LoadStage3DTextureEx(AlbedoFile, TA_Mirror, TA_Clamp, true));
			Mid->SetTextureParameterValue(FName("NormalTex"), LoadStage3DTextureEx(NormalFile, TA_Mirror, TA_Clamp, false));
			Mid->SetVectorParameterValue(FName("ColorTint"), FLinearColor(0.88f, 0.88f, 0.90f, 1.f));
			Mid->SetScalarParameterValue(FName("Roughness"), ActiveProfile.FloorRoughness);
			Mid->SetScalarParameterValue(FName("Metallic"), ActiveProfile.FloorMetallic);
			// Balanced unlit floor preservation + real 3D normal-mapped lighting so seam matches the 2D painting 1:1!
			Mid->SetScalarParameterValue(FName("EmissiveBoost"), 0.52f);
			Mid->SetScalarParameterValue(FName("NormalStrength"), 1.0f);
			FloorMesh->SetMaterial(0, Mid);
		}
	}
	++LoadedTripoPropCount;

	// All 7 stages bind Section 0 (translucent leaves/petals/rain) & Section 1 (additive radial-glow candle embers/sparks/fireflies/motes)!
	if (UMaterial* WMat = GetWeatherFXMaterial())
	{
		WeatherBgMesh->SetMaterial(0, WMat);
		WeatherFgMesh->SetMaterial(0, WMat);
	}
	if (UMaterial* GMat = GetSoftGlowParticleMaterial())
	{
		WeatherBgMesh->SetMaterial(1, GMat);
		WeatherFgMesh->SetMaterial(1, GMat);
	}
	++LoadedTripoPropCount;

	if (S == 6 && FApp::CanEverRender())
	{
		UDreamAshSpriteCache* Cache = UDreamAshSpriteCache::Get(this);
		UTexture2D* RosesCrimson = Cache ? Cache->GetUITexture(TEXT("garden_roses.png")) : nullptr;
		UTexture2D* RosesBlush   = Cache ? Cache->GetUITexture(TEXT("garden_roses_blush.png")) : nullptr;
		UTexture2D* RosesGarland = Cache ? Cache->GetUITexture(TEXT("garden_roses_garland.png")) : nullptr;
		if (!RosesBlush)   RosesBlush   = RosesCrimson;
		if (!RosesGarland) RosesGarland = RosesBlush;

		if (RosesCrimson)
		{
			// Strict 1:1 native aspect ratio scaling (|SX| == SZ ALWAYS!):
			// HeightUU is computed directly from Tex->GetSizeY() / Tex->GetSizeX() so roses can NEVER stretch or smush!
			auto AddFgRoseCluster = [&](UTexture2D* Tex, float WorldX, float WorldY, float ZBottom, float WidthUU, bool bFlipX, int32 SortPrio, FLinearColor ColorTint, float SwayPhase)
			{
				if (!Tex) return;
				UPaperSpriteComponent* Bed = NewObject<UPaperSpriteComponent>(this);
				Bed->SetupAttachment(RootScene);
				Bed->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Bed->SetCastShadow(false);
				Bed->SetSprite(Cache->StageLayer(Tex));
				Bed->SetSpriteColor(ColorTint);

				const float UniformScale = WidthUU / FMath::Max(1.f, float(Tex->GetSizeX()));
				const float HeightUU = float(Tex->GetSizeY()) * UniformScale;
				const FVector BaseLoc(WorldX, WorldY, ZBottom + HeightUU * 0.5f);
				Bed->SetRelativeLocation(BaseLoc);
				Bed->SetRelativeScale3D(FVector((bFlipX ? -1.f : 1.f) * UniformScale, 1.f, UniformScale));
				Bed->SetTranslucentSortPriority(SortPrio);
				Bed->RegisterComponent();
				RoseBeds.Add(Bed);
				RoseBedPlacements.Add({ BaseLoc, HeightUU, SwayPhase });
			};

			// Art-directed 3D foreground flower border (Y = +294 .. +322, ZBottom = -16 so foliage sits flush at viewport bottom):
			// 1. Asymmetric 1:1 center garland (garden_roses_garland.png, 2560x640 = 4:1 native) across bottom-middle:
			//    round crimson, blush-pink & ivory blooms with zero stretching and zero Rorschach center mirror seam!
			AddFgRoseCluster(RosesGarland,  +14.f, 314.f, -16.f, 368.f, false, 25, FLinearColor(1.25f, 1.19f, 1.29f, 1.f), 0.2f);
			AddFgRoseCluster(RosesGarland, -165.f, 296.f, -17.f, 336.f, false, 24, FLinearColor(1.18f, 1.13f, 1.24f, 1.f), 1.5f);
			AddFgRoseCluster(RosesGarland, +182.f, 298.f, -17.f, 336.f, true,  24, FLinearColor(1.18f, 1.13f, 1.24f, 1.f), 2.7f);

			// 2. Left & right climbing corner bouquets (garden_roses.png / blush, 2560x853 = 3:1 native):
			//    Flipped on left (Side < 0 -> bFlipX = true) and unflipped on right (Side > 0 -> bFlipX = false)
			//    so the tall climbing trellis mound sweeps gracefully UP the outer screen edges just like courtyard.png!
			for (int32 Side : { -1, 1 })
			{
				const float Sgn = float(Side);
				const bool bOuterClimbFlip = (Side < 0);
				AddFgRoseCluster(Side < 0 ? RosesCrimson : RosesBlush,   Sgn * 338.f,  320.f, -16.f, 372.f, bOuterClimbFlip,  26, FLinearColor(1.26f, 1.19f, 1.29f, 1.f), Side < 0 ? 0.8f : 2.1f);
				AddFgRoseCluster(RosesGarland,                           Sgn * 625.f,  312.f, -16.f, 364.f, !bOuterClimbFlip, 25, FLinearColor(1.24f, 1.18f, 1.28f, 1.f), Side < 0 ? 3.4f : 4.2f);
				AddFgRoseCluster(Side < 0 ? RosesBlush   : RosesCrimson, Sgn * 910.f,  320.f, -16.f, 384.f, bOuterClimbFlip,  26, FLinearColor(1.24f, 1.18f, 1.28f, 1.f), Side < 0 ? 1.9f : 5.0f);
				AddFgRoseCluster(RosesCrimson,                           Sgn * 1215.f, 318.f, -16.f, 390.f, bOuterClimbFlip,  26, FLinearColor(1.22f, 1.16f, 1.26f, 1.f), Side < 0 ? 2.6f : 0.5f);
			}
			++LoadedTripoPropCount;
		}
	}
}

bool ADreamAshStage3DActor::AreForegroundRosesUniformlyScaled() const
{
	for (const UPaperSpriteComponent* Bed : RoseBeds)
	{
		if (!IsValid(Bed)) continue;
		const FVector Scl = Bed->GetRelativeScale3D();
		if (!FMath::IsNearlyEqual(FMath::Abs(float(Scl.X)), float(Scl.Z), 1e-4f))
		{
			return false;
		}
	}
	return true;
}

FVector ADreamAshStage3DActor::VistaUVToWorld(float U, float V, float YOffset) const
{
	return FVector(
		CurrentVistaCenterX + (U - 0.5f) * VistaWorldWidth * CurrentVistaScale,
		SeamY + YOffset,
		(1.0f - V) * VistaWorldHeight * CurrentVistaScale);
}

void ADreamAshStage3DActor::BuildStage(int32 InStageId)
{
	ClearSpawnedStage();
	BuiltStageId = FMath::Clamp(InStageId, 0, 6);
	ActiveProfile = GetLightProfile(BuiltStageId);
	StageAnimTime = 1.35f;

	SpawnStageLighting(BuiltStageId);
	BuildFaithfulBackdrop(BuiltStageId);
	BuildFaithful3DFloorAndDecor(BuiltStageId);
	UpdateStageWeatherAndPetals(FVector(0.f, 1059.8f, 204.1f));
}

void ADreamAshStage3DActor::UpdateStageWeatherAndPetals(const FVector& CameraLoc)
{
	if (BuiltStageId < 0 || BuiltStageId > 6)
	{
		WeatherBgMesh->SetVisibility(false);
		WeatherFgMesh->SetVisibility(false);
		return;
	}

	auto Hash01 = [](int32 Seed) -> float
	{
		uint32 H = uint32(Seed) * 747796405u + 2891336453u;
		H = ((H >> ((H >> 28u) + 4u)) ^ H) * 277803737u;
		H = (H >> 22u) ^ H;
		return float(H & 0x00FFFFFFu) / float(0x01000000u);
	};

	// Section 0 = Translucent physical weather (rain streaks, puddle ripples, starred maple leaves, rose & lily petals)
	TArray<FVector> BgV, FgV;
	TArray<FVector> BgN, FgN;
	TArray<FVector2D> BgUV, FgUV;
	TArray<FColor> BgC, FgC;
	TArray<int32> BgI, FgI;

	// Section 1 = Additive radial-halo + incandescent-core light FX (candle embers, welding sparks, spirit fireflies, dawn motes)
	TArray<FVector> BgGV, FgGV;
	TArray<FVector> BgGN, FgGN;
	TArray<FVector2D> BgGUV, FgGUV;
	TArray<FColor> BgGC, FgGC;
	TArray<int32> BgGI, FgGI;

	auto PushQuad = [](TArray<FVector>& V, TArray<FVector>& N, TArray<FVector2D>& UV, TArray<FColor>& C, TArray<int32>& I,
		const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, FColor ColBottom, FColor ColTop)
	{
		const int32 B = V.Num();
		V.Add(P0); V.Add(P1); V.Add(P2); V.Add(P3);
		for (int32 k = 0; k < 4; ++k) N.Add(FVector(0.f, 1.f, 0.f));
		UV.Add(FVector2D(0.f, 1.f)); UV.Add(FVector2D(1.f, 1.f));
		UV.Add(FVector2D(1.f, 0.f)); UV.Add(FVector2D(0.f, 0.f));
		C.Add(ColBottom); C.Add(ColBottom); C.Add(ColTop); C.Add(ColTop);
		I.Add(B + 0); I.Add(B + 2); I.Add(B + 1);
		I.Add(B + 0); I.Add(B + 3); I.Add(B + 2);
	};

	auto PushGlowSprite = [&](bool bForeground, const FVector& Center, float RadiusX, float RadiusZ, float AngleRad, FColor GlowCol)
	{
		auto& TV  = bForeground ? FgGV  : BgGV;
		auto& TN  = bForeground ? FgGN  : BgGN;
		auto& TUV = bForeground ? FgGUV : BgGUV;
		auto& TC  = bForeground ? FgGC  : BgGC;
		auto& TI  = bForeground ? FgGI  : BgGI;
		const float CA = FMath::Cos(AngleRad);
		const float SA = FMath::Sin(AngleRad);
		const FVector AxX(CA * RadiusX, 0.f, SA * RadiusX);
		const FVector AxZ(-SA * RadiusZ, 0.f, CA * RadiusZ);
		PushQuad(TV, TN, TUV, TC, TI,
			Center - AxX - AxZ, Center + AxX - AxZ,
			Center + AxX + AxZ, Center - AxX + AxZ,
			GlowCol, GlowCol);
	};

	auto WrapCameraX = [&](float RawX, float HalfSpanX) -> float
	{
		const float RelX = FMath::Fmod(RawX - float(CameraLoc.X) + HalfSpanX * 7.f, 2.f * HalfSpanX) - HalfSpanX;
		return float(CameraLoc.X) + RelX;
	};

	switch (BuiltStageId)
	{
	case 0: // ==================== STAGE 0: CARMILLA'S CRIMSON CASTLE — FLOATING CANDLE EMBERS & CANDELABRA SPARKS ====================
	{
		// 1. 72 Candelabra-plume embers rising from the glowing red candle clusters & ruby wall sconces!
		static constexpr float CandlePlumeXs[6] = { -690.f, -535.f, -265.f, +265.f, +535.f, +690.f };
		static constexpr float CandleBaseZs[6]  = {  138.f,  198.f,  156.f,  156.f,  198.f,  138.f };
		for (int32 e = 0; e < 72; ++e)
		{
			const int32 Src = e % 6;
			const float LifePeriod = FMath::Lerp(3.2f, 5.8f, Hash01(e * 19 + 1));
			const float Age01 = FMath::Fmod(Hash01(e * 19 + 3) + StageAnimTime / LifePeriod, 1.f);
			const float RiseZ = Age01 * FMath::Lerp(175.f, 330.f, Hash01(e * 19 + 5));

			// Warm thermal convection curl + gentle inward ballroom draft
			const float Swirl = FMath::Sin(StageAnimTime * 2.1f + e * 1.37f + Age01 * 5.2f) * (14.f + 36.f * Age01);
			const float SpreadX = (Hash01(e * 19 + 7) - 0.5f) * 58.f;
			const float DriftInward = -FMath::Sign(CandlePlumeXs[Src]) * Age01 * 48.f;
			const float X = CandlePlumeXs[Src] + SpreadX + Swirl + DriftInward;
			const float Y = FMath::Lerp(-365.f, -75.f, Hash01(e * 19 + 11));
			const float Z = CandleBaseZs[Src] + RiseZ;

			// Smooth fade-in at candle wick, organic thermal flicker, and gentle ember burnout near ceiling
			const float Env = FMath::Sin(Age01 * PI);
			const float Flicker = 0.72f + 0.28f * FMath::Sin(StageAnimTime * (7.5f + 4.f * Hash01(e * 19 + 13)) + e * 2.3f);
			const uint8 Alpha = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Env * Flicker * 235.f), 0, 255));
			if (Alpha < 10) continue;

			const bool bRubyTint = (e % 3 != 0);
			const FColor EmberCol = bRubyTint ? FColor(255, 74, 34, Alpha) : FColor(255, 148, 46, Alpha);
			const float Rad = FMath::Lerp(4.8f, 8.6f, Hash01(e * 19 + 17)) * (1.05f - 0.35f * Age01);
			PushGlowSprite(false, FVector(X, Y, Z), Rad * 0.88f, Rad * 1.18f, Swirl * 0.015f, EmberCol);
		}

		// 2. 36 Ambient ballroom & soft foreground bokeh candle embers drifting lazily across 3D depth!
		for (int32 b = 0; b < 36; ++b)
		{
			const bool bFg = (b % 2 == 0);
			const float Y = bFg ? FMath::Lerp(85.f, 275.f, Hash01(b * 29 + 2)) : FMath::Lerp(-310.f, -25.f, Hash01(b * 29 + 2));
			const float ZSpan = 380.f;
			const float Rise = FMath::Lerp(24.f, 46.f, Hash01(b * 29 + 5));
			const float Z = 16.f + FMath::Fmod(Hash01(b * 29 + 7) * ZSpan + StageAnimTime * Rise, ZSpan);
			const float WaveX = FMath::Sin(StageAnimTime * 1.4f + b * 2.1f) * 34.f;
			const float X = WrapCameraX((Hash01(b * 29 + 11) - 0.5f) * 1680.f + WaveX, 840.f);

			const float Pulse = 0.65f + 0.35f * FMath::Sin(StageAnimTime * 5.2f + b * 1.9f);
			const uint8 Alpha = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((bFg ? 155.f : 195.f) * Pulse), 0, 255));
			const float Rad = bFg ? FMath::Lerp(8.5f, 13.5f, Hash01(b * 29 + 13)) : FMath::Lerp(4.5f, 7.2f, Hash01(b * 29 + 13));
			const FColor Col = (b % 3 == 0) ? FColor(255, 162, 58, Alpha) : FColor(255, 62, 42, Alpha);
			PushGlowSprite(bFg, FVector(X, Y, Z), Rad, Rad, 0.f, Col);
		}
		break;
	}

	case 1: // ==================== STAGE 1: REIJU'S SUNSET MONASTERY DOJO — AUTUMN MOMIJI MAPLE LEAVES & SUNSET MOTES ====================
	{
		// 1. 36 Tumbling 3D Japanese starred autumn maple leaves (3 intersecting crimson/amber lobes per leaf!)
		for (int32 l = 0; l < 36; ++l)
		{
			const bool bFg = (l % 3 == 0);
			const float Y = bFg ? FMath::Lerp(55.f, 255.f, Hash01(l * 23 + 1)) : FMath::Lerp(-345.f, -25.f, Hash01(l * 23 + 1));
			const float ZSpan = 430.f;
			const float Fall = FMath::Lerp(42.f, 76.f, Hash01(l * 23 + 3));
			const float Z = ZSpan - FMath::Fmod(Hash01(l * 23 + 5) * ZSpan + StageAnimTime * Fall, ZSpan) + 12.f;

			const float Flutter = FMath::Sin(StageAnimTime * 2.3f + l * 1.6f) * 36.f;
			const float X = WrapCameraX((Hash01(l * 23 + 7) - 0.5f) * 1760.f - StageAnimTime * 48.f + Flutter, 880.f);

			const float BaseAng = StageAnimTime * 2.8f + l * 1.45f;
			const float Tilt3D  = 0.45f + 0.55f * FMath::Abs(FMath::Cos(StageAnimTime * 3.1f + l));
			const float Scale   = bFg ? 5.6f : 4.2f;
			const bool bOrange  = (l % 3 == 1);
			const FColor CoreC  = bOrange ? FColor(246, 116, 28, 225) : FColor(214, 34, 28, 230);
			const FColor TipC   = bOrange ? FColor(255, 168, 52, 165) : FColor(242, 72, 36, 170);

			auto& TV = bFg ? FgV : BgV;
			auto& TN = bFg ? FgN : BgN;
			auto& TUV = bFg ? FgUV : BgUV;
			auto& TC = bFg ? FgC : BgC;
			auto& TI = bFg ? FgI : BgI;

			const FVector CPos(X, Y, Z);
			// 3 fanned momiji lobes (-0.55, 0, +0.55 rad) create an unmistakable starred Japanese maple leaf silhouette!
			for (int32 lobe = -1; lobe <= 1; ++lobe)
			{
				const float A = BaseAng + lobe * 0.58f;
				const float LLen = Scale * (lobe == 0 ? 1.15f : 0.90f);
				const float LWid = Scale * 0.34f * Tilt3D;
				const FVector Maj(FMath::Cos(A) * LLen, 0.f, FMath::Sin(A) * LLen);
				const FVector Min(-FMath::Sin(A) * LWid, 0.f, FMath::Cos(A) * LWid);
				PushQuad(TV, TN, TUV, TC, TI, CPos - Maj * 0.35f, CPos - Min, CPos + Maj, CPos + Min, CoreC, TipC);
			}
		}

		// 2. 44 Warm golden sunset dust motes floating in the evening sunbeams!
		for (int32 m = 0; m < 44; ++m)
		{
			const bool bFg = (m % 3 == 0);
			const float Y = bFg ? FMath::Lerp(60.f, 260.f, Hash01(m * 31 + 2)) : FMath::Lerp(-350.f, -20.f, Hash01(m * 31 + 2));
			const float Z = 22.f + FMath::Fmod(Hash01(m * 31 + 5) * 380.f + StageAnimTime * 16.f, 380.f);
			const float X = WrapCameraX((Hash01(m * 31 + 9) - 0.5f) * 1720.f - StageAnimTime * 18.f + FMath::Sin(StageAnimTime + m) * 20.f, 860.f);
			const float Pulse = 0.60f + 0.40f * FMath::Sin(StageAnimTime * 3.4f + m * 1.7f);
			const uint8 A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(175.f * Pulse), 0, 255));
			const float Rad = bFg ? 7.8f : 4.8f;
			PushGlowSprite(bFg, FVector(X, Y, Z), Rad, Rad, 0.f, FColor(255, 178, 72, A));
		}
		break;
	}

	case 2: // ==================== STAGE 2: MULE'S TITAN FOUNDRY FACTORY — BOUNCING WELDING SPARKS & FORGE CINDERS ====================
	{
		// 1. 72 Ballistic parabolic welding sparks spraying & bouncing off Z=0 from the colossus & right robotic welding jigs!
		static constexpr float WelderXs[3] = { -560.f, -280.f, +595.f };
		static constexpr float WelderZs[3] = {  135.f,  235.f,  158.f };
		for (int32 s = 0; s < 72; ++s)
		{
			const int32 WIdx = s % 3;
			const float Period = FMath::Lerp(0.85f, 1.55f, Hash01(s * 17 + 1));
			const float TNorm = FMath::Fmod(Hash01(s * 17 + 3) + StageAnimTime / Period, 1.f);
			const float TSec = TNorm * Period;

			const float DirSign = (WIdx == 2) ? -1.f : 1.f;
			const float Vx = DirSign * FMath::Lerp(55.f, 240.f, Hash01(s * 17 + 5)) + (Hash01(s * 17 + 7) - 0.5f) * 140.f;
			const float Vz0 = FMath::Lerp(40.f, 210.f, Hash01(s * 17 + 9));
			const float Grav = 620.f;

			const float X = WelderXs[WIdx] + Vx * TSec;
			const float Y = FMath::Lerp(-360.f, -90.f, Hash01(s * 17 + 11));
			float Z = WelderZs[WIdx] + Vz0 * TSec - 0.5f * Grav * TSec * TSec;
			float VzNow = Vz0 - Grav * TSec;
			if (Z < 2.f)
			{
				// Elastic spark bounce off the 3D steel floor!
				Z = 2.f + FMath::Abs(Z - 2.f) * 0.42f;
				VzNow = FMath::Abs(VzNow) * 0.42f;
			}

			const float Fade = FMath::Clamp(1.f - TNorm * TNorm, 0.f, 1.f);
			const uint8 A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Fade * 245.f), 0, 255));
			if (A < 12) continue;

			// Cool from white-gold -> bright orange -> deep forge red!
			const uint8 G = static_cast<uint8>(FMath::Lerp(205.f, 78.f, TNorm));
			const uint8 B = static_cast<uint8>(FMath::Lerp(120.f, 18.f, TNorm));
			const float VelAng = FMath::Atan2(VzNow, Vx);
			PushGlowSprite(false, FVector(X, Y, Z), 7.8f, 2.8f, VelAng, FColor(255, G, B, A));
		}

		// 2. 34 Rising industrial forge cinders drifting upward across the foundry bay!
		for (int32 c = 0; c < 34; ++c)
		{
			const bool bFg = (c % 3 == 0);
			const float Y = bFg ? FMath::Lerp(65.f, 255.f, Hash01(c * 29 + 3)) : FMath::Lerp(-350.f, -30.f, Hash01(c * 29 + 3));
			const float Z = 14.f + FMath::Fmod(Hash01(c * 29 + 7) * 410.f + StageAnimTime * 48.f, 410.f);
			const float X = WrapCameraX((Hash01(c * 29 + 11) - 0.5f) * 1720.f + FMath::Sin(StageAnimTime * 1.8f + c) * 26.f, 860.f);
			const uint8 A = static_cast<uint8>(135 + FMath::RoundToInt(65.f * FMath::Sin(StageAnimTime * 6.f + c)));
			const float Rad = bFg ? 7.2f : 4.6f;
			PushGlowSprite(bFg, FVector(X, Y, Z), Rad, Rad, 0.f, FColor(255, 132, 36, A));
		}
		break;
	}

	case 3: // ==================== STAGE 3: LUDORA'S MOONLIT WISTERIA FOREST — SPIRIT FIREFLIES & WISTERIA PETALS ====================
	{
		// 1. 64 Bioluminescent aqua-cyan spirit fireflies & glowing violet mushroom spores!
		for (int32 f = 0; f < 64; ++f)
		{
			const bool bFg = (f % 3 == 0);
			const float Y = bFg ? FMath::Lerp(60.f, 265.f, Hash01(f * 19 + 2)) : FMath::Lerp(-365.f, -20.f, Hash01(f * 19 + 2));
			const float BaseZ = FMath::Lerp(22.f, 340.f, Hash01(f * 19 + 5));
			const float Z = BaseZ + FMath::Sin(StageAnimTime * 1.6f + f * 1.3f) * 26.f;
			const float X = WrapCameraX((Hash01(f * 19 + 9) - 0.5f) * 1740.f + FMath::Cos(StageAnimTime * 1.2f + f * 2.1f) * 38.f, 870.f);

			// Slow organic firefly lantern blink
			const float RawBlink = 0.5f + 0.5f * FMath::Sin(StageAnimTime * FMath::Lerp(2.0f, 3.8f, Hash01(f * 19 + 13)) + f * 1.9f);
			const float Blink = 0.25f + 0.75f * (RawBlink * RawBlink);
			const uint8 A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Blink * (bFg ? 185.f : 225.f)), 0, 255));

			const bool bVioletSpore = (FMath::Abs(X - float(CameraLoc.X)) > 360.f) && (f % 2 == 0);
			const FColor Col = bVioletSpore ? FColor(196, 86, 255, A) : FColor(46, 252, 234, A);
			const float Rad = bFg ? FMath::Lerp(8.0f, 12.0f, Hash01(f * 19 + 17)) : FMath::Lerp(4.6f, 7.6f, Hash01(f * 19 + 17));
			PushGlowSprite(bFg, FVector(X, Y, Z), Rad, Rad, 0.f, Col);
		}

		// 2. 34 Drifting lavender-violet wisteria blossom petals!
		for (int32 p = 0; p < 34; ++p)
		{
			const bool bFg = (p % 3 == 0);
			const float Y = bFg ? FMath::Lerp(55.f, 250.f, Hash01(p * 23 + 3)) : FMath::Lerp(-340.f, -25.f, Hash01(p * 23 + 3));
			const float Z = 410.f - FMath::Fmod(Hash01(p * 23 + 7) * 410.f + StageAnimTime * FMath::Lerp(34.f, 58.f, Hash01(p * 23 + 9)), 410.f) + 10.f;
			const float X = WrapCameraX((Hash01(p * 23 + 11) - 0.5f) * 1700.f + FMath::Sin(StageAnimTime * 1.7f + p) * 26.f, 850.f);

			const float Ang = StageAnimTime * 2.1f + p * 1.4f;
			const float Len = bFg ? 3.2f : 2.4f;
			const FVector Maj(FMath::Cos(Ang) * Len, 0.f, FMath::Sin(Ang) * Len);
			const FVector Min(-FMath::Sin(Ang) * Len * 0.48f, 0.f, FMath::Cos(Ang) * Len * 0.48f);
			const FColor C0(208, 148, 255, 205);
			const FColor C1(168,  96, 246,  95);

			auto& TV = bFg ? FgV : BgV;
			auto& TN = bFg ? FgN : BgN;
			auto& TUV = bFg ? FgUV : BgUV;
			auto& TC = bFg ? FgC : BgC;
			auto& TI = bFg ? FgI : BgI;
			const FVector CPos(X, Y, Z);
			PushQuad(TV, TN, TUV, TC, TI, CPos - Maj, CPos - Min, CPos + Maj, CPos + Min, C0, C1);
		}
		break;
	}

	case 4: // ==================== STAGE 4: PRIEST DAVID'S DAWN CATHEDRAL — GOLDEN SUNRISE MOTES & WHITE LILY PETALS ====================
	{
		// 1. 60 Radiant rose-gold & apricot morning sun motes drifting along the left-to-right dawn sunbeams!
		for (int32 m = 0; m < 60; ++m)
		{
			const bool bFg = (m % 3 == 0);
			const float Y = bFg ? FMath::Lerp(60.f, 265.f, Hash01(m * 17 + 2)) : FMath::Lerp(-355.f, -25.f, Hash01(m * 17 + 2));
			const float Z = 18.f + FMath::Fmod(Hash01(m * 17 + 5) * 390.f - StageAnimTime * 12.f + 3900.f, 390.f);
			const float X = WrapCameraX((Hash01(m * 17 + 9) - 0.5f) * 1740.f + StageAnimTime * 24.f + FMath::Sin(StageAnimTime * 1.3f + m) * 22.f, 870.f);

			const float Pulse = 0.62f + 0.38f * FMath::Sin(StageAnimTime * 3.0f + m * 1.6f);
			const uint8 A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((bFg ? 155.f : 190.f) * Pulse), 0, 255));
			const float Rad = bFg ? FMath::Lerp(8.0f, 12.5f, Hash01(m * 17 + 13)) : FMath::Lerp(4.4f, 7.0f, Hash01(m * 17 + 13));
			const FColor Col = (m % 2 == 0) ? FColor(255, 206, 118, A) : FColor(255, 166, 138, A);
			PushGlowSprite(bFg, FVector(X, Y, Z), Rad, Rad, 0.f, Col);
		}

		// 2. 26 Ivory-white & dawn-kissed lily petals drifting from the angel pedestals!
		for (int32 p = 0; p < 26; ++p)
		{
			const bool bFg = (p % 3 == 0);
			const float Y = bFg ? FMath::Lerp(55.f, 245.f, Hash01(p * 29 + 3)) : FMath::Lerp(-330.f, -25.f, Hash01(p * 29 + 3));
			const float Z = 360.f - FMath::Fmod(Hash01(p * 29 + 7) * 360.f + StageAnimTime * 36.f, 360.f) + 14.f;
			const float X = WrapCameraX((Hash01(p * 29 + 11) - 0.5f) * 1680.f + StageAnimTime * 38.f + FMath::Sin(StageAnimTime * 2.0f + p) * 24.f, 840.f);

			const float Ang = StageAnimTime * 2.2f + p * 1.5f;
			const float Len = bFg ? 3.3f : 2.5f;
			const FVector Maj(FMath::Cos(Ang) * Len, 0.f, FMath::Sin(Ang) * Len);
			const FVector Min(-FMath::Sin(Ang) * Len * 0.46f, 0.f, FMath::Cos(Ang) * Len * 0.46f);
			const FColor C0(255, 246, 228, 210);
			const FColor C1(255, 216, 184,  95);

			auto& TV = bFg ? FgV : BgV;
			auto& TN = bFg ? FgN : BgN;
			auto& TUV = bFg ? FgUV : BgUV;
			auto& TC = bFg ? FgC : BgC;
			auto& TI = bFg ? FgI : BgI;
			const FVector CPos(X, Y, Z);
			PushQuad(TV, TN, TUV, TC, TI, CPos - Maj, CPos - Min, CPos + Maj, CPos + Min, C0, C1);
		}
		break;
	}

	case 5: // ==================== STAGE 5: YURIHO'S CROSSING — LIVE 3D FALLING RAIN + WET ASPHALT SPLASH RIPPLES ====================
	{
		static constexpr int32 NumDrops = 220;
		for (int32 d = 0; d < NumDrops; ++d)
		{
			const bool bForeground = (d % 3 == 0);
			const float Y = bForeground
				? FMath::Lerp(35.f, 285.f, Hash01(d * 17 + 3))
				: FMath::Lerp(-385.f, -20.f, Hash01(d * 17 + 3));

			const float Speed = FMath::Lerp(820.f, 1240.f, Hash01(d * 17 + 5));
			const float ZSpan = 580.f;
			const float ZPhase = FMath::Fmod(Hash01(d * 17 + 7) * ZSpan + StageAnimTime * Speed, ZSpan);
			const float ZBot = ZSpan - ZPhase - 20.f;
			const float StreakLen = bForeground ? FMath::Lerp(44.f, 68.f, Hash01(d * 17 + 11)) : FMath::Lerp(30.f, 48.f, Hash01(d * 17 + 11));
			const float ZTop = ZBot + StreakLen;

			const float XBot = WrapCameraX((Hash01(d * 17 + 13) - 0.5f) * 1920.f + StageAnimTime * 95.f, 960.f);
			const float SlantX = StreakLen * 0.11f;
			const float HalfThick = bForeground ? 0.95f : 0.72f;

			const float WarmWeight = FMath::Clamp((-XBot - 80.f) / 520.f, 0.f, 1.f);
			const uint8 R = static_cast<uint8>(FMath::Lerp(175.f, 255.f, WarmWeight));
			const uint8 G = static_cast<uint8>(FMath::Lerp(228.f, 196.f, WarmWeight));
			const uint8 B = static_cast<uint8>(FMath::Lerp(255.f, 178.f, WarmWeight));
			const uint8 AlphaBot = static_cast<uint8>(bForeground ? 148 : 112);
			const uint8 AlphaTop = 14;

			auto& TV = bForeground ? FgV : BgV;
			auto& TN = bForeground ? FgN : BgN;
			auto& TUV = bForeground ? FgUV : BgUV;
			auto& TC = bForeground ? FgC : BgC;
			auto& TI = bForeground ? FgI : BgI;

			PushQuad(TV, TN, TUV, TC, TI,
				FVector(XBot - HalfThick, Y, ZBot),
				FVector(XBot + HalfThick, Y, ZBot),
				FVector(XBot - SlantX + HalfThick, Y, ZTop),
				FVector(XBot - SlantX - HalfThick, Y, ZTop),
				FColor(R, G, B, AlphaBot), FColor(R, G, B, AlphaTop));
		}

		static constexpr int32 NumRipples = 42;
		static constexpr int32 RingSegs = 10;
		for (int32 r = 0; r < NumRipples; ++r)
		{
			const float Period = FMath::Lerp(0.65f, 1.15f, Hash01(r * 31 + 2));
			const float Prog = FMath::Fmod(Hash01(r * 31 + 5) + StageAnimTime / Period, 1.f);
			const float Radius = FMath::Lerp(3.5f, 26.f, Prog);
			const float RingThick = FMath::Lerp(2.1f, 0.9f, Prog);

			const float CX = WrapCameraX((Hash01(r * 31 + 9) - 0.5f) * 1880.f, 940.f);
			const float CY = FMath::Lerp(-345.f, 255.f, Hash01(r * 31 + 13));

			const float Warm = FMath::Clamp((-CX - 80.f) / 520.f, 0.f, 1.f);
			const uint8 RR = static_cast<uint8>(FMath::Lerp(135.f, 255.f, Warm));
			const uint8 RG = static_cast<uint8>(FMath::Lerp(232.f, 148.f, Warm));
			const uint8 RB = static_cast<uint8>(FMath::Lerp(255.f, 118.f, Warm));
			const uint8 RA = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((1.f - Prog) * (1.f - Prog) * 145.f), 0, 160));
			if (RA < 6) continue;
			const FColor RingCol(RR, RG, RB, RA);

			for (int32 s = 0; s < RingSegs; ++s)
			{
				const float A0 = (float(s) / float(RingSegs)) * UE_TWO_PI;
				const float A1 = (float(s + 1) / float(RingSegs)) * UE_TWO_PI;
				const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0));
				const FVector2D D1(FMath::Cos(A1), FMath::Sin(A1));
				PushQuad(BgV, BgN, BgUV, BgC, BgI,
					FVector(CX + D0.X * Radius, CY + D0.Y * Radius, 0.85f),
					FVector(CX + D1.X * Radius, CY + D1.Y * Radius, 0.85f),
					FVector(CX + D1.X * (Radius + RingThick), CY + D1.Y * (Radius + RingThick), 0.85f),
					FVector(CX + D0.X * (Radius + RingThick), CY + D0.Y * (Radius + RingThick), 0.85f),
					RingCol, RingCol);
			}
		}
		break;
	}

	case 6: // ==================== STAGE 6: VIARDIC'S COURT OF ROSES — LIVE 3-TIER FOUNTAIN, PETALS & GARDEN GLOW ====================
	default:
	{
		// 1. Live 60-FPS Animated 3-Tier Marble Fountain (UV-locked to VistaMesh so camera pan & Ken Burns stay sub-pixel exact!):
		auto EmitWaterfallStream = [&](float U0, float V0, float OutArcDU, float V1, float HalfWidthUU, float FlowRate, float SeedPhase)
		{
			static constexpr int32 Segs = 6;
			for (int32 s = 0; s < Segs; ++s)
			{
				const float F0 = float(s) / float(Segs);
				const float F1 = float(s + 1) / float(Segs);
				// Parabolic gravity curve: outward horizontal lip velocity + accelerating vertical drop
				const float UTop = U0 + OutArcDU * FMath::Sqrt(F0);
				const float UBot = U0 + OutArcDU * FMath::Sqrt(F1);
				const float VTop = FMath::Lerp(V0, V1, F0 * F0 * 0.35f + F0 * 0.65f);
				const float VBot = FMath::Lerp(V0, V1, F1 * F1 * 0.35f + F1 * 0.65f);

				const FVector PTop = VistaUVToWorld(UTop, VTop, 1.8f);
				const FVector PBot = VistaUVToWorld(UBot, VBot, 1.8f);

				// Downward-traveling liquid wave crests & foamy moonlit shimmer
				const float Wave0 = 0.5f + 0.5f * FMath::Sin(F0 * 9.2f - StageAnimTime * FlowRate + SeedPhase);
				const float Wave1 = 0.5f + 0.5f * FMath::Sin(F1 * 9.2f - StageAnimTime * FlowRate + SeedPhase);
				const float RimFadeTop = FMath::SmoothStep(0.f, 0.14f, F0) * 0.72f + 0.28f;
				const float SplashBoostBot = 1.f + 0.25f * FMath::SmoothStep(0.75f, 1.f, F1);

				const float WTop = HalfWidthUU * CurrentVistaScale * (1.05f - 0.22f * F0) * (0.85f + 0.30f * Wave0);
				const float WBot = HalfWidthUU * CurrentVistaScale * (1.05f - 0.22f * F1) * (0.85f + 0.30f * Wave1);

				const uint8 ATop = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((46.f + 132.f * Wave0 * Wave0) * RimFadeTop), 0, 220));
				const uint8 ABot = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((46.f + 132.f * Wave1 * Wave1) * SplashBoostBot), 0, 235));
				const FColor ColTop(214, 236, 255, ATop);
				const FColor ColBot(236, 247, 255, ABot);

				PushQuad(BgV, BgN, BgUV, BgC, BgI,
					PBot - FVector(WBot, 0.f, 0.f), PBot + FVector(WBot, 0.f, 0.f),
					PTop + FVector(WTop, 0.f, 0.f), PTop - FVector(WTop, 0.f, 0.f),
					ColBot, ColTop);
			}
		};

		// (a) Apex Finial Crown Spout (u = 0.5025, erupting from v = 0.705 up to pulsing crest ~0.670 and arching into Tier 1 at v = 0.713)
		const float JetPulse = 0.0045f * FMath::Sin(StageAnimTime * 4.4f) + 0.0022f * FMath::Cos(StageAnimTime * 7.1f);
		const float ApexCrestV = 0.671f - JetPulse;
		for (int32 j = -3; j <= 3; ++j)
		{
			const float Spread = float(j) / 3.f;
			const float UPeak = 0.5025f + Spread * 0.0038f;
			const float ULand = 0.5025f + Spread * 0.0092f;
			const float VPeak = ApexCrestV + FMath::Abs(Spread) * 0.007f;
			// Rising core column
			EmitWaterfallStream(0.5025f + Spread * 0.0012f, 0.704f, UPeak - (0.5025f + Spread * 0.0012f), VPeak, 0.95f, -13.5f, j * 1.1f);
			// Falling outer crown arc into Tier 1 bowl
			EmitWaterfallStream(UPeak, VPeak, ULand - UPeak, 0.713f, 0.85f, 12.5f, j * 1.7f + 0.8f);
		}

		// (b) Tier 1 Upper Bowl Overflow Curtain (v = 0.718 -> 0.768)
		for (int32 s = 0; s < 5; ++s)
		{
			const float Frac = float(s) / 4.f;
			EmitWaterfallStream(FMath::Lerp(0.4810f, 0.4925f, Frac), 0.7185f, -0.0022f * (1.f - Frac * 0.5f), 0.7680f, 1.05f, 10.8f + (s % 2) * 1.4f, s * 1.37f);
			EmitWaterfallStream(FMath::Lerp(0.5125f, 0.5240f, Frac), 0.7185f, +0.0022f * (0.5f + Frac * 0.5f), 0.7680f, 1.05f, 11.2f + (s % 2) * 1.3f, s * 1.91f + 0.6f);
		}
		EmitWaterfallStream(0.5002f, 0.724f, -0.0004f, 0.768f, 0.90f, 10.4f, 2.2f);
		EmitWaterfallStream(0.5056f, 0.724f, +0.0004f, 0.768f, 0.90f, 10.9f, 4.1f);

		// (c) Tier 2 Middle Bowl Waterfall Curtain (v = 0.773 -> 0.844)
		for (int32 s = 0; s < 7; ++s)
		{
			const float Frac = float(s) / 6.f;
			EmitWaterfallStream(FMath::Lerp(0.4640f, 0.4855f, Frac), 0.7730f, -0.0036f * (1.f - Frac * 0.45f), 0.8440f, 1.20f, 10.2f + (s % 3) * 0.9f, s * 1.53f);
			EmitWaterfallStream(FMath::Lerp(0.5195f, 0.5410f, Frac), 0.7730f, +0.0036f * (0.55f + Frac * 0.45f), 0.8440f, 1.20f, 10.5f + (s % 3) * 0.9f, s * 1.79f + 1.1f);
		}
		EmitWaterfallStream(0.4982f, 0.782f, -0.0005f, 0.845f, 1.00f, 9.8f, 0.9f);
		EmitWaterfallStream(0.5074f, 0.782f, +0.0005f, 0.845f, 1.00f, 10.3f, 3.4f);

		// (d) Tier 3 Grand Wide Bowl Waterfall Cascades -> Circular Marble Pool Basin (v = 0.855..0.865 -> 0.967)
		for (int32 s = 0; s < 11; ++s)
		{
			const float Frac = float(s) / 10.f;
			const float VLipL = FMath::Lerp(0.8555f, 0.8645f, Frac);
			const float VLipR = FMath::Lerp(0.8645f, 0.8555f, Frac);
			EmitWaterfallStream(FMath::Lerp(0.4330f, 0.4660f, Frac), VLipL, FMath::Lerp(-0.0046f, -0.0014f, Frac), 0.9670f, 1.38f, 9.4f + (s % 3) * 0.85f, s * 1.29f);
			EmitWaterfallStream(FMath::Lerp(0.5390f, 0.5720f, Frac), VLipR, FMath::Lerp(+0.0014f, +0.0046f, Frac), 0.9670f, 1.38f, 9.6f + (s % 3) * 0.85f, s * 1.61f + 0.7f);
		}
		EmitWaterfallStream(0.4892f, 0.868f, -0.0006f, 0.967f, 1.15f, 9.2f, 1.7f);
		EmitWaterfallStream(0.5078f, 0.868f,  0.0000f, 0.967f, 1.15f, 9.7f, 3.9f);
		EmitWaterfallStream(0.5192f, 0.868f, +0.0006f, 0.967f, 1.15f, 9.5f, 5.2f);

		// (e) Falling Glistening Moonlit Water Beads sliding down the 3 waterfall tiers under gravity
		for (int32 b = 0; b < 52; ++b)
		{
			const float Period = FMath::Lerp(0.48f, 0.82f, Hash01(b * 19 + 1));
			const float Age = FMath::Fmod(Hash01(b * 19 + 3) + StageAnimTime / Period, 1.f);
			const float GravFrac = FMath::Pow(Age, 1.48f);
			const float Pick = Hash01(b * 19 + 5);
			float U = 0.5025f, V = 0.70f;
			if (Pick < 0.14f) // Apex crown spray beads
			{
				const float Side = (Hash01(b * 19 + 7) - 0.5f) * 2.f;
				U = 0.5025f + Side * 0.009f * Age;
				V = (ApexCrestV - 0.003f) + (0.713f - ApexCrestV) * (Age * Age);
			}
			else if (Pick < 0.34f) // Tier 1 beads
			{
				const bool bLeft = (b % 2 == 0);
				const float UBase = bLeft ? FMath::Lerp(0.481f, 0.493f, Hash01(b * 19 + 9)) : FMath::Lerp(0.512f, 0.524f, Hash01(b * 19 + 9));
				U = UBase + (bLeft ? -0.002f : +0.002f) * FMath::Sqrt(Age);
				V = FMath::Lerp(0.7185f, 0.768f, GravFrac);
			}
			else if (Pick < 0.60f) // Tier 2 beads
			{
				const bool bLeft = (b % 2 == 0);
				const float UBase = bLeft ? FMath::Lerp(0.464f, 0.486f, Hash01(b * 19 + 9)) : FMath::Lerp(0.519f, 0.541f, Hash01(b * 19 + 9));
				U = UBase + (bLeft ? -0.0035f : +0.0035f) * FMath::Sqrt(Age);
				V = FMath::Lerp(0.773f, 0.844f, GravFrac);
			}
			else // Tier 3 grand cascade beads
			{
				const bool bLeft = (b % 2 == 0);
				const float UBase = bLeft ? FMath::Lerp(0.431f, 0.466f, Hash01(b * 19 + 9)) : FMath::Lerp(0.539f, 0.574f, Hash01(b * 19 + 9));
				U = UBase + (bLeft ? -0.0038f : +0.0038f) * FMath::Sqrt(Age);
				V = FMath::Lerp(0.858f, 0.967f, GravFrac);
			}
			const uint8 A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(FMath::Sin(Age * PI) * 205.f), 0, 230));
			if (A < 10) continue;
			PushGlowSprite(false, VistaUVToWorld(U, V, 2.2f), 2.0f * CurrentVistaScale, 4.4f * CurrentVistaScale, 0.f, FColor(178, 224, 255, A));
		}

		// (f) Impact Splash Droplets, Breathing Moonlit Cascade Mist & Expanding Basin Shimmer Ripples
		for (int32 sp = 0; sp < 44; ++sp)
		{
			const float Period = FMath::Lerp(0.40f, 0.72f, Hash01(sp * 29 + 1));
			const float T01 = FMath::Fmod(Hash01(sp * 29 + 3) + StageAnimTime / Period, 1.f);
			const bool bLeft = (sp % 2 == 0);
			float BaseU = 0.5f, BaseV = 0.967f, HopV = 0.015f;
			if (sp < 10) // Tier 2 splash line
			{
				BaseU = bLeft ? FMath::Lerp(0.478f, 0.493f, Hash01(sp * 29 + 7)) : FMath::Lerp(0.512f, 0.527f, Hash01(sp * 29 + 7));
				BaseV = 0.768f;
				HopV  = 0.009f;
			}
			else if (sp < 22) // Tier 3 splash line
			{
				BaseU = bLeft ? FMath::Lerp(0.460f, 0.486f, Hash01(sp * 29 + 7)) : FMath::Lerp(0.519f, 0.545f, Hash01(sp * 29 + 7));
				BaseV = 0.844f;
				HopV  = 0.011f;
			}
			else // Grand pool basin splash ring
			{
				BaseU = bLeft ? FMath::Lerp(0.424f, 0.468f, Hash01(sp * 29 + 7)) : FMath::Lerp(0.537f, 0.581f, Hash01(sp * 29 + 7));
				BaseV = 0.967f;
				HopV  = 0.015f;
			}
			const float DriftU = (Hash01(sp * 29 + 11) - 0.5f) * 0.014f * T01;
			const float ArcV = BaseV - 4.f * T01 * (1.f - T01) * HopV * FMath::Lerp(0.6f, 1.25f, Hash01(sp * 29 + 13));
			const uint8 A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((1.f - T01) * 190.f), 0, 210));
			if (A >= 12)
			{
				PushGlowSprite(false, VistaUVToWorld(BaseU + DriftU, ArcV, 2.4f), 2.3f * CurrentVistaScale, 2.3f * CurrentVistaScale, 0.f, FColor(205, 238, 255, A));
			}
		}

		// Soft breathing moonlit fountain mist clouds at the foot of the cascades
		for (int32 m = 0; m < 12; ++m)
		{
			const bool bLeft = (m % 2 == 0);
			const float Frac = float(m / 2) / 5.f;
			const float BaseU = bLeft ? FMath::Lerp(0.426f, 0.466f, Frac) : FMath::Lerp(0.539f, 0.579f, Frac);
			const float DriftU = FMath::Sin(StageAnimTime * 1.15f + m * 1.4f) * 0.004f;
			const float Pulse = 0.65f + 0.35f * FMath::Sin(StageAnimTime * 2.1f + m * 1.7f);
			const uint8 A = static_cast<uint8>(FMath::RoundToInt(46.f * Pulse));
			PushGlowSprite(false, VistaUVToWorld(BaseU + DriftU, 0.964f, 2.5f), 19.f * CurrentVistaScale, 8.5f * CurrentVistaScale, 0.f, FColor(156, 208, 255, A));
		}

		// Expanding horizontal shimmer ripples inside the circular marble fountain basin (v = 0.967 .. 0.976)
		for (int32 rp = 0; rp < 16; ++rp)
		{
			const bool bLeft = (rp % 2 == 0);
			const float Prog = FMath::Fmod(Hash01(rp * 31 + 3) + StageAnimTime * 0.62f, 1.f);
			const float CenterU = bLeft ? FMath::Lerp(0.448f, 0.412f, Prog) : FMath::Lerp(0.557f, 0.593f, Prog);
			const float V = FMath::Lerp(0.9675f, 0.9755f, Hash01(rp * 31 + 7));
			const float HalfW = FMath::Lerp(5.f, 17.f, Prog) * CurrentVistaScale;
			const float HalfH = 0.85f * CurrentVistaScale;
			const uint8 A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(FMath::Sin(Prog * PI) * 165.f), 0, 185));
			if (A < 8) continue;
			const FVector CPos = VistaUVToWorld(CenterU, V, 2.1f);
			const FColor RipCol(215, 240, 255, A);
			PushQuad(BgV, BgN, BgUV, BgC, BgI,
				CPos + FVector(-HalfW, 0.f, -HalfH), CPos + FVector(+HalfW, 0.f, -HalfH),
				CPos + FVector(+HalfW, 0.f, +HalfH), CPos + FVector(-HalfW, 0.f, +HalfH),
				RipCol, RipCol);
		}

		// Gentle moonlit water-ripple rings expanding on the 3D reflecting-pool floor around the fountain base
		for (int32 fr = 0; fr < 18; ++fr)
		{
			const float Period = FMath::Lerp(1.6f, 2.6f, Hash01(fr * 41 + 1));
			const float Prog = FMath::Fmod(Hash01(fr * 41 + 5) + StageAnimTime / Period, 1.f);
			const float Rad = FMath::Lerp(8.f, 44.f, Prog);
			const float Thick = FMath::Lerp(1.8f, 0.8f, Prog);
			const float CX = CurrentVistaCenterX + (Hash01(fr * 41 + 9) - 0.5f) * 620.f;
			const float CY = FMath::Lerp(-396.f, -185.f, Hash01(fr * 41 + 13));
			const uint8 RA = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(FMath::Sin(Prog * PI) * 88.f), 0, 110));
			if (RA < 6) continue;
			const FColor RingCol(178, 218, 255, RA);
			static constexpr int32 Segs = 10;
			for (int32 s = 0; s < Segs; ++s)
			{
				const float A0 = (float(s) / float(Segs)) * UE_TWO_PI;
				const float A1 = (float(s + 1) / float(Segs)) * UE_TWO_PI;
				const FVector2D D0(FMath::Cos(A0), FMath::Sin(A0) * 0.65f);
				const FVector2D D1(FMath::Cos(A1), FMath::Sin(A1) * 0.65f);
				PushQuad(BgV, BgN, BgUV, BgC, BgI,
					FVector(CX + D0.X * Rad, CY + D0.Y * Rad, 0.85f),
					FVector(CX + D1.X * Rad, CY + D1.Y * Rad, 0.85f),
					FVector(CX + D1.X * (Rad + Thick), CY + D1.Y * (Rad + Thick), 0.85f),
					FVector(CX + D0.X * (Rad + Thick), CY + D0.Y * (Rad + Thick), 0.85f),
					RingCol, RingCol);
			}
		}

		// 2. Drifting 3D crimson & blush-pink rose petals across the courtyard
		static constexpr int32 NumPetals = 36;
		for (int32 p = 0; p < NumPetals; ++p)
		{
			const bool bForeground = (p % 3 == 0);
			const float Y = bForeground
				? FMath::Lerp(60.f, 270.f, Hash01(p * 23 + 1))
				: FMath::Lerp(-320.f, -30.f, Hash01(p * 23 + 1));

			const float FallSpeed = FMath::Lerp(38.f, 68.f, Hash01(p * 23 + 3));
			const float ZSpan = 420.f;
			const float ZPhase = FMath::Fmod(Hash01(p * 23 + 7) * ZSpan + StageAnimTime * FallSpeed, ZSpan);
			const float Z = ZSpan - ZPhase + 18.f;

			const float Sway = FMath::Sin(StageAnimTime * 1.9f + p * 1.7f) * 28.f;
			const float CX = WrapCameraX((Hash01(p * 23 + 11) - 0.5f) * 1760.f + StageAnimTime * 26.f + Sway, 880.f);

			const float Ang = StageAnimTime * 2.4f + p * 1.3f;
			const float Len = bForeground ? 3.4f : 2.6f;
			const float Wid = Len * 0.52f;
			const FVector Major(FMath::Cos(Ang) * Len, 0.f, FMath::Sin(Ang) * Len);
			const FVector Minor(-FMath::Sin(Ang) * Wid, 0.f, FMath::Cos(Ang) * Wid);

			const bool bPink = (p % 2 == 0);
			const FColor ColCore = bPink ? FColor(246, 152, 182, 195) : FColor(212, 38, 76, 200);
			const FColor ColTip  = bPink ? FColor(246, 152, 182,  85) : FColor(212, 38, 76,  90);

			auto& TV = bForeground ? FgV : BgV;
			auto& TN = bForeground ? FgN : BgN;
			auto& TUV = bForeground ? FgUV : BgUV;
			auto& TC = bForeground ? FgC : BgC;
			auto& TI = bForeground ? FgI : BgI;

			const FVector CPos(CX, Y, Z);
			PushQuad(TV, TN, TUV, TC, TI,
				CPos - Major, CPos - Minor,
				CPos + Major, CPos + Minor,
				ColCore, ColTip);
		}
		// 3. Subtle warm golden lantern glow motes floating near the palace rose trellises!
		for (int32 g = 0; g < 26; ++g)
		{
			const float Y = FMath::Lerp(-320.f, 180.f, Hash01(g * 37 + 1));
			const float Z = 30.f + FMath::Fmod(Hash01(g * 37 + 3) * 340.f + StageAnimTime * 18.f, 340.f);
			const float X = WrapCameraX((Hash01(g * 37 + 7) - 0.5f) * 1680.f + FMath::Sin(StageAnimTime * 1.5f + g) * 20.f, 840.f);
			const uint8 A = static_cast<uint8>(120 + FMath::RoundToInt(60.f * FMath::Sin(StageAnimTime * 3.2f + g)));
			PushGlowSprite(g % 4 == 0, FVector(X, Y, Z), 5.2f, 5.2f, 0.f, FColor(235, 198, 128, A));
		}
		break;
	}
	}

	auto CommitDualSections = [](UProceduralMeshComponent* Comp,
		const TArray<FVector>& V0, const TArray<int32>& I0, const TArray<FVector>& N0, const TArray<FVector2D>& UV0, const TArray<FColor>& C0,
		const TArray<FVector>& V1, const TArray<int32>& I1, const TArray<FVector>& N1, const TArray<FVector2D>& UV1, const TArray<FColor>& C1)
	{
		if (V0.Num() > 0)
		{
			Comp->CreateMeshSection(0, V0, I0, N0, UV0, C0, TArray<FProcMeshTangent>(), false);
		}
		else
		{
			Comp->ClearMeshSection(0);
		}
		if (V1.Num() > 0)
		{
			Comp->CreateMeshSection(1, V1, I1, N1, UV1, C1, TArray<FProcMeshTangent>(), false);
		}
		else
		{
			Comp->ClearMeshSection(1);
		}
		Comp->SetVisibility(V0.Num() > 0 || V1.Num() > 0);
	};

	CommitDualSections(WeatherBgMesh, BgV, BgI, BgN, BgUV, BgC, BgGV, BgGI, BgGN, BgGUV, BgGC);
	CommitDualSections(WeatherFgMesh, FgV, FgI, FgN, FgUV, FgC, FgGV, FgGI, FgGN, FgGUV, FgGC);
}

void ADreamAshStage3DActor::UpdateSingleCharacterShadow(int32 SlotIdx, ADreamAshFighter* Fighter)
{
	UProceduralMeshComponent* Comp = FighterShadowMesh[SlotIdx];
	if (!Comp) return;

	if (!Fighter)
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
		if (UMaterial* Base = GetCharacterShadowMaterial())
		{
			FighterShadowMID[SlotIdx] = UMaterialInstanceDynamic::Create(Base, this);
			Comp->SetMaterial(0, FighterShadowMID[SlotIdx]);
		}
	}
	const float Altitude = FMath::Max(0.f, float(Fighter->PosXZ.Y));
	const float AltitudeFade = FMath::Clamp(1.f - Altitude / 760.f, 0.26f, 1.f);
	if (UMaterialInstanceDynamic* Mid = FighterShadowMID[SlotIdx])
	{
		if (LastShadowTex[SlotIdx].Get() != SpriteTex)
		{
			Mid->SetTextureParameterValue(FName("ShadowTex"), SpriteTex);
		}
		Mid->SetVectorParameterValue(FName("ShadowColor"), ActiveProfile.ShadowColor);
		Mid->SetScalarParameterValue(FName("ShadowOpacity"), ActiveProfile.ShadowMaxOpacity * AltitudeFade);
	}
	else if (FApp::CanEverRender())
	{
		Comp->SetVisibility(false);
		return;
	}
	LastShadowTex[SlotIdx] = SpriteTex;

	// Transform 12 vertical strips directly through Fighter->SpriteComp->GetComponentTransform()
	// so boot soles (TexV = FloorFraction), facing, divekick/throw rotations, and jump altitude are 100% sub-pixel exact!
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
	const float ProneScale = Fighter->IsFloorPinned() ? 0.26f : 1.0f;

	for (int32 r = 0; r <= Strips; ++r)
	{
		const float Frac = float(r) / float(Strips); // 0 = soles, 1 = top of sprite canvas
		const float TexV = FMath::Lerp(FloorV, 0.015f, Frac);

		// BlurAmount (VCol.R): 0 right at grounded boots -> 1 at upper body / high jump for smooth physical penumbra!
		const float BlurAmt = FMath::Clamp(Frac * 0.82f + (Altitude / 340.f) * 0.45f, 0.f, 1.f);
		const float PenumbraFade = FMath::Lerp(1.0f, 0.46f, Frac);
		const uint8 BlurByte  = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(BlurAmt * 255.f), 0, 255));
		const uint8 AlphaByte = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(PenumbraFade * 255.f), 0, 255));
		const FColor VColor(BlurByte, 255, 255, AlphaByte);

		const float Spread = 1.f + 0.05f * Frac;
		for (int32 side = 0; side < 2; ++side)
		{
			const float TexU = (side == 0) ? 0.f : 1.f;
			FVector WorldPt;
			if (bHasComp)
			{
				const FVector LocalPt((TexU - 0.5f) * W * Spread, 0.f, (0.5f - TexV) * H);
				WorldPt = SprXf.TransformPosition(LocalPt);
				WorldPt.Z = Altitude + FMath::Max(0.f, float(WorldPt.Z) - Altitude) * ProneScale;
			}
			else
			{
				const float Facing = (Fighter->FacingSign >= 0) ? 1.f : -1.f;
				const float LocalU = (Facing > 0.f) ? (TexU - 0.5f) : (0.5f - TexU);
				WorldPt = FVector(float(Fighter->PosXZ.X) + LocalU * W * Spread, 0.f, Altitude + (FloorV - TexV) * H * ProneScale);
			}
			WorldPt.Z = FMath::Max(0.f, float(WorldPt.Z));

			const FVector2D Projected = ProjectPointToFloor(FVector(WorldPt.X, 0.f, WorldPt.Z), ActiveProfile);
			Verts.Add(FVector(Projected.X, Projected.Y, ShadowPlaneZ));
			Norms.Add(FVector(0.f, 0.f, 1.f));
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

void ADreamAshStage3DActor::UpdatePuppetAndDoubleShadows(ADreamAshFighter* P1, ADreamAshFighter* P2)
{
	UDreamAshSpriteCache* Cache = UDreamAshSpriteCache::Get(this);
	if (!Cache) return;

	static const TCHAR* Names[] = { TEXT("doll"), TEXT("man"), TEXT("blob") };
	constexpr auto Heights = AshPuppet::Canvas;

	for (int32 side = 0; side < 2; ++side)
	{
		ADreamAshFighter* F = (side == 0) ? P1 : P2;
		for (int32 j = 0; j < 3; ++j)
		{
			const int32 Idx = side * 3 + j;
			UProceduralMeshComponent* Comp = SubShadowMesh[Idx];
			if (!Comp || !F)
			{
				if (Comp) Comp->SetVisibility(false);
				continue;
			}

			UTexture2D* SubTex = nullptr;
			FVector2D RootXZ = FVector2D::ZeroVector;
			float SpanW = 0.f, SpanH = 0.f;
			int32 FaceSign = 1;
			float OpacityScale = 0.f;

			if (j == 0 && F->Spec.Id == EDreamAshCharacterId::Yuriho && (F->ShadowLive || F->ShadowCharge) && F->State != EFighterState::KO)
			{
				const bool Aiming = F->ShadowCharge > 0;
				RootXZ = Aiming ? F->ShadowAim : F->ShadowPos;
				if (UPaperSprite* Spr = Cache->GetCharacterFrameSprite(TEXT("yuriho"), RootXZ.Y > 0 ? TEXT("jump") : TEXT("idle"), 0))
				{
					SubTex = Spr->GetBakedTexture();
					if (SubTex)
					{
						const float PPU = FMath::Max(1.f, Spr->GetPixelsPerUnrealUnit());
						SpanW = float(SubTex->GetSizeX()) / PPU;
						SpanH = float(SubTex->GetSizeY()) / PPU;
					}
				}
				const ADreamAshFighter* Rival = side ? P1 : P2;
				FaceSign = (Rival && Rival->PosXZ.X < RootXZ.X) ? -1 : 1;
				OpacityScale = Aiming ? 0.30f : 0.62f;
			}
			else if (F->Spec.Id == EDreamAshCharacterId::Ludora && F->State != EFighterState::KO)
			{
				const auto& D = F->Dolls[j];
				if (D.HP > 0 || D.Fade > 0)
				{
					const int32 Frame = (D.Pos.Y > 0 && D.HP > 0) ? 3 : D.Form();
					SubTex = Cache->GetUITexture(FString::Printf(TEXT("%s%d.png"), Names[j], Frame));
					RootXZ = D.Pos;
					const float Span = float(Heights[j]) * AshFighterArt::Scale;
					SpanW = Span;
					SpanH = Span;
					FaceSign = D.Face;
					OpacityScale = 0.72f * D.Opacity();
				}
			}

			if (!SubTex || OpacityScale <= 0.02f || SpanW < 4.f)
			{
				Comp->SetVisibility(false);
				continue;
			}

			if (!SubShadowMID[Idx])
			{
				if (UMaterial* Base = GetCharacterShadowMaterial())
				{
					SubShadowMID[Idx] = UMaterialInstanceDynamic::Create(Base, this);
					Comp->SetMaterial(0, SubShadowMID[Idx]);
				}
			}
			UMaterialInstanceDynamic* Mid = SubShadowMID[Idx];
			if (!Mid) { Comp->SetVisibility(false); continue; }

			if (LastSubShadowTex[Idx].Get() != SubTex)
			{
				Mid->SetTextureParameterValue(FName("ShadowTex"), SubTex);
				LastSubShadowTex[Idx] = SubTex;
			}
			const float AltFade = FMath::Clamp(1.f - float(RootXZ.Y) / 680.f, 0.2f, 1.f);
			Mid->SetVectorParameterValue(FName("ShadowColor"), ActiveProfile.ShadowColor);
			Mid->SetScalarParameterValue(FName("ShadowOpacity"), ActiveProfile.ShadowMaxOpacity * OpacityScale * AltFade);

			const float ZPlane = 1.05f + Idx * 0.03f;
			const float ULeft  = (FaceSign >= 0) ? 0.f : 1.f;
			const float URight = (FaceSign >= 0) ? 1.f : 0.f;
			const FVector2D B0 = ProjectPointToFloor(FVector(RootXZ.X - SpanW * 0.5f, -6.f, FMath::Max(0.f, float(RootXZ.Y))), ActiveProfile);
			const FVector2D B1 = ProjectPointToFloor(FVector(RootXZ.X + SpanW * 0.5f, -6.f, FMath::Max(0.f, float(RootXZ.Y))), ActiveProfile);
			const FVector2D T0 = ProjectPointToFloor(FVector(RootXZ.X - SpanW * 0.52f, -6.f, FMath::Max(0.f, float(RootXZ.Y)) + SpanH * 0.88f), ActiveProfile);
			const FVector2D T1 = ProjectPointToFloor(FVector(RootXZ.X + SpanW * 0.52f, -6.f, FMath::Max(0.f, float(RootXZ.Y)) + SpanH * 0.88f), ActiveProfile);

			TArray<FVector> Verts = {
				FVector(B0.X, B0.Y, ZPlane), FVector(B1.X, B1.Y, ZPlane),
				FVector(T0.X, T0.Y, ZPlane), FVector(T1.X, T1.Y, ZPlane),
			};
			TArray<FVector> Norms = { FVector::UpVector, FVector::UpVector, FVector::UpVector, FVector::UpVector };
			TArray<FVector2D> UVs = { FVector2D(ULeft, 0.96f), FVector2D(URight, 0.96f), FVector2D(ULeft, 0.04f), FVector2D(URight, 0.04f) };
			TArray<FColor> Cols = { FColor(0,255,255,255), FColor(0,255,255,255), FColor(190,255,255,120), FColor(190,255,255,120) };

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
	}
}

void ADreamAshStage3DActor::UpdateFrame(const FVector& CameraLoc, ADreamAshFighter* P1, ADreamAshFighter* P2)
{
	if (BuiltStageId < 0) return;

	StageAnimTime += 1.f / 60.f;

	// Panoramic horizontal tracking + smooth cinematic Ken Burns zoom & pan on the 1:1 original backdrop:
	// Bottom vertices sit at Z = 0, Y = SeamY (-410 UU), so scaling (S, 1, S) keeps the floor seam 100% welded!
	if (VistaMesh)
	{
		CurrentVistaScale = 1.008f + 0.032f * (0.5f + 0.5f * FMath::Sin(StageAnimTime * 0.27f + 0.35f));
		const float DepthDist = FMath::Max(200.f, float(CameraLoc.Y) - SeamY);
		const float VisHalfWidthAtSeam = DepthDist * FMath::Tan(FMath::DegreesToRadians(27.f));
		const float ScaledVistaHalfW = VistaWorldWidth * 0.5f * CurrentVistaScale;
		const float SafeMargin = FMath::Max(0.f, ScaledVistaHalfW - VisHalfWidthAtSeam - 20.f);

		const float TrackPan = FMath::Clamp(float(CameraLoc.X) / 1020.f, -1.f, 1.f) * (SafeMargin * 0.70f);
		const float KenBurnsPan = FMath::Sin(StageAnimTime * 0.21f + 1.1f) * (SafeMargin * 0.28f);
		const float TotalPan = FMath::Clamp(TrackPan + KenBurnsPan, -SafeMargin, SafeMargin);

		CurrentVistaCenterX = float(CameraLoc.X) - TotalPan;
		VistaMesh->SetRelativeScale3D(FVector(CurrentVistaScale, 1.f, CurrentVistaScale));
		VistaMesh->SetRelativeLocation(FVector(CurrentVistaCenterX, 0.f, 0.f));
	}

	// Subtle midnight-breeze sway on foreground rose beds (pivoting from base so uniform 1:1 scale stays untouched!)
	if (BuiltStageId == 6 && RoseBeds.Num() == RoseBedPlacements.Num())
	{
		for (int32 i = 0; i < RoseBeds.Num(); ++i)
		{
			UPaperSpriteComponent* Bed = RoseBeds[i].Get();
			if (!IsValid(Bed)) continue;
			const FRoseBedPlacement& P = RoseBedPlacements[i];
			const float BreezeDeg = 0.45f * FMath::Sin(StageAnimTime * 1.35f + P.SwayPhase);
			const float HalfH = P.HeightUU * 0.5f;
			const float Rad = FMath::DegreesToRadians(BreezeDeg);
			Bed->SetRelativeRotation(FRotator(BreezeDeg, 0.f, 0.f));
			Bed->SetRelativeLocation(FVector(P.BaseLoc.X + FMath::Sin(Rad) * HalfH, P.BaseLoc.Y, P.BaseLoc.Z));
		}
	}

	UpdateStageWeatherAndPetals(CameraLoc);
	UpdateSingleCharacterShadow(0, P1);
	UpdateSingleCharacterShadow(1, P2);
	UpdatePuppetAndDoubleShadows(P1, P2);
}
