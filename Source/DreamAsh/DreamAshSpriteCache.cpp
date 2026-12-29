#include "DreamAshSpriteCache.h"
#include "AshFighterArt.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Crc.h"
#include "HAL/FileManager.h"
#include "Modules/ModuleManager.h"
#include "TextureResource.h"
#include "HAL/IConsoleManager.h"

static TWeakObjectPtr<UDreamAshSpriteCache> GSpriteCacheSingleton;

static TAutoConsoleVariable<int32> GCVarVisTrace(TEXT("DreamAsh.VisTrace"), 0,
	TEXT("1: append verbose sprite/texture trace to Saved/vis_trace.log. Off by default: per-frame file I/O hitches the game."), ECVF_Default);
bool DreamAshVisTraceEnabled()
{
	return GCVarVisTrace.GetValueOnGameThread() > 0;
}

// Original pixel density of each drawing bank, before the presentation scale.
static float AuthoredCharacterDensity(const FString& CharFolder, int32 TextureHeight)
{
	if (CharFolder == TEXT("viardic")) return 2.5f; // 668px idle yields 294 world units.
	if (CharFolder == TEXT("carmilla"))
	{
		// Stylized 512x768 set: 691px idle -> ~206 UU tall. Rough 1024x1024 fallback needs 3.647 so the
		// silhouette keeps the same on-screen height and a fallback frame can never pop in size.
		return (TextureHeight >= 1000) ? 3.647f : 3.351f;
	}
	if (CharFolder == TEXT("reiju"))
	{
		return TextureHeight>=768 ? 360.f/136.f : 240.f/136.f; // rough 1024 fallback vs V2 768x768 (682px idle -> 228 UU tall brawler)
	}
	if (TextureHeight==768 && (CharFolder==TEXT("david") || CharFolder==TEXT("ludora"))) return 3.f;
	if (TextureHeight==768 && CharFolder==TEXT("mule")) return 2.5f;
	if (CharFolder==TEXT("ludora") && (TextureHeight==1024 || TextureHeight==1280)) return 4.4f;
	if (CharFolder == TEXT("david") || CharFolder == TEXT("ludora")) return 1.5f;
	if (CharFolder == TEXT("mule"))
	{
		return 1.25f;
	}
	return 3.f;
}

float UDreamAshSpriteCache::GetCharacterPixelsPerUU(const FString& CharFolder, int32 TextureHeight)
{
	// Less pixels per world unit gives larger sprites. This also covers the
	// select screen, the glove overlay, held reactions and high-resolution idles.
	return AuthoredCharacterDensity(CharFolder, TextureHeight) / AshFighterArt::Scale;
}

static constexpr float StageBackdropPPU = 1.05f; // 1344x768 panel -> 1280x731 UU (tiled 3x horizontally = 3840 UU wide at full vertical crispness!)

UDreamAshPaperSprite::UDreamAshPaperSprite(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UDreamAshPaperSprite::InitializeFromTexture(UTexture2D* Texture, float InPixelsPerUnrealUnit, bool bOpaqueUnlit)
{
	if (!Texture)
	{
		return;
	}

	SpriteCollisionDomain = ESpriteCollisionMode::None;
	PixelsPerUnrealUnit = InPixelsPerUnrealUnit;
#if WITH_EDITORONLY_DATA
	PivotMode = ESpritePivotMode::Center_Center;
	RenderGeometry.GeometryType = ESpritePolygonMode::SourceBoundingBox;
#endif

	FSpriteAssetInitParameters Params;
	Params.SetTextureAndFill(Texture);
	Params.SetPixelsPerUnrealUnit(InPixelsPerUnrealUnit);
	const TCHAR* MatPath = bOpaqueUnlit
		? TEXT("/Paper2D/OpaqueUnlitSpriteMaterial.OpaqueUnlitSpriteMaterial")
		: TEXT("/Paper2D/TranslucentUnlitSpriteMaterial.TranslucentUnlitSpriteMaterial");
	if (UMaterialInterface* BuiltinMat = LoadObject<UMaterialInterface>(nullptr, MatPath))
	{
		Params.DefaultMaterialOverride = BuiltinMat;
	}
	InitializeSprite(Params, true);
}

UDreamAshSpriteCache* UDreamAshSpriteCache::Get(UObject* WorldContext)
{
	if (!GSpriteCacheSingleton.IsValid())
	{
		UDreamAshSpriteCache* NewCache = NewObject<UDreamAshSpriteCache>(GetTransientPackage());
		NewCache->AddToRoot();
		GSpriteCacheSingleton = NewCache;
	}
	return GSpriteCacheSingleton.Get();
}

void UDreamAshSpriteCache::ReloadAll()
{
	SpriteMap.Empty();
	TextureMap.Empty();
	FrameCountMap.Empty();
	SourceDirMap.Empty();
	WarmedCharacters.Empty();
	FootOffsetPxMap.Empty();
	OpaqueBoundsPxMap.Empty();
}

bool UDreamAshSpriteCache::IsCharacterStylized(const FString& CharFolder) const
{
	const FString StylizedIdle = FPaths::Combine(FPaths::ProjectDir(), TEXT("ArtPipeline/stylized_rgba"), CharFolder, TEXT("idle_00.png"));
	const FString MasterAnchor = FPaths::Combine(FPaths::ProjectDir(), TEXT("ArtPipeline/masters_stylized"), CharFolder + TEXT("_master_anchor_rgba.png"));
	return FPaths::FileExists(StylizedIdle) || FPaths::FileExists(MasterAnchor);
}

bool UDreamAshSpriteCache::HasAnimKey(const FString& CharFolder, const FString& AnimKey) const
{
	const FString FirstFile = FString::Printf(TEXT("%s_00.png"), *AnimKey);
	const FString StylizedPath = FPaths::Combine(FPaths::ProjectDir(), TEXT("ArtPipeline/stylized_rgba"), CharFolder, FirstFile);
	const FString RoughPath = FPaths::Combine(FPaths::ProjectDir(), TEXT("ArtPipeline/rough_rgba"), CharFolder, FirstFile);
	return FPaths::FileExists(StylizedPath) || FPaths::FileExists(RoughPath);
}

int32 UDreamAshSpriteCache::GetAnimFrameCount(const FString& CharFolder, const FString& AnimKey)
{
	const FString Key = CharFolder + TEXT("/") + AnimKey;
	if (const int32* Found = FrameCountMap.Find(Key))
	{
		return *Found;
	}

	// Count only inside the single resolved art source for this key, so frame counts can never mix
	// the 512x768 stylized set with the 1024x1024 rough set mid-animation.
	const FString SourceDir = ResolveSourceDir(CharFolder, AnimKey);
	int32 Count = 0;
	const int32 MaxFrames=(CharFolder==TEXT("viardic") && AnimKey==TEXT("accent"))?138:
		(CharFolder==TEXT("yuriho") && AnimKey==TEXT("idle"))?120:64;
	for (int32 Idx = 0; Idx < MaxFrames; ++Idx)
	{
		const FString FileName = FString::Printf(TEXT("%s_%02d.png"), *AnimKey, Idx);
		if (FPaths::FileExists(FPaths::Combine(SourceDir, FileName)))
		{
			++Count;
		}
		else
		{
			break;
		}
	}
	Count = FMath::Max(1, Count);
	FrameCountMap.Add(Key, Count);
	return Count;
}

UTexture2D* UDreamAshSpriteCache::GetCharacterFrameTexture(const FString& CharFolder, const FString& AnimKey, int32 FrameIndex)
{
	const int32 TotalFrames = GetAnimFrameCount(CharFolder, AnimKey);
	const int32 ClampedIdx = FMath::Clamp(FrameIndex, 0, TotalFrames - 1);

	const FString FileName = FString::Printf(TEXT("%s_%02d.png"), *AnimKey, ClampedIdx);
	const FString SourceDir = ResolveSourceDir(CharFolder, AnimKey);
	const FString TargetPath = FPaths::Combine(SourceDir, FileName);
	// The source directory and count have already been resolved. A hot
	// texture lookup should not issue a filesystem query for each fighter.
	if(UTexture2D* Frame=LoadTextureFromPngFile(TargetPath))return Frame;
	if(!ClampedIdx)return nullptr;
	return LoadTextureFromPngFile(FPaths::Combine(SourceDir,AnimKey+TEXT("_00.png")));
}

FString UDreamAshSpriteCache::ResolveSourceDir(const FString& CharFolder, const FString& AnimKey)
{
	const FString Key = CharFolder + TEXT("/") + AnimKey;
	if (const FString* Found = SourceDirMap.Find(Key))
	{
		return *Found;
	}

	const FString StylizedDir = FPaths::Combine(FPaths::ProjectDir(), TEXT("ArtPipeline/stylized_rgba"), CharFolder);
	const FString StylizedFirst = FPaths::Combine(StylizedDir, AnimKey + TEXT("_00.png"));
	const FString Result = FPaths::FileExists(StylizedFirst)
		? StylizedDir
		: FPaths::Combine(FPaths::ProjectDir(), TEXT("ArtPipeline/rough_rgba"), CharFolder);
	SourceDirMap.Add(Key, Result);
	return Result;
}

void UDreamAshSpriteCache::PreloadCharacterFrames(const FString& CharFolder)
{
	if(WarmedCharacters.Contains(CharFolder))return;
	TArray<FString> Files;
	GetCharacterPngPaths(CharFolder,Files);
	int32 Loaded=0;
	for(const FString& File:Files)
		if(PreloadPngFile(File))++Loaded;
	if(Loaded>0 && Loaded==Files.Num())WarmedCharacters.Add(CharFolder);
	UE_LOG(LogTemp,Log,TEXT("DreamAsh: prepared %d sprite frames for %s"),Loaded,*CharFolder);
}

int32 UDreamAshSpriteCache::GetFootOffsetPixels(const UTexture2D* Texture) const
{
	if (const int32* Found = FootOffsetPxMap.Find(const_cast<UTexture2D*>(Texture)))
	{
		return *Found;
	}
	return 0;
}

UPaperSprite* UDreamAshSpriteCache::GetCharacterFrameSprite(const FString& CharFolder, const FString& AnimKey, int32 FrameIndex)
{
	UTexture2D* Texture = GetCharacterFrameTexture(CharFolder, AnimKey, FrameIndex);
	if (!Texture)
	{
		return nullptr;
	}
	const int32 TexHeight = Texture->GetPlatformData() ? Texture->GetPlatformData()->SizeY : 0;
	return MakeSpriteFromTexture(Texture, GetCharacterPixelsPerUU(CharFolder, TexHeight));
}

UTexture2D* UDreamAshSpriteCache::GetProjectTexture(const FString& RelativePath)
{
	const FString Path = FPaths::Combine(FPaths::ProjectDir(), RelativePath);
	return LoadTextureFromPngFile(Path);
}

UTexture2D* UDreamAshSpriteCache::GetUITexture(const FString& FileName)
{
	return GetProjectTexture(FString(TEXT("ArtPipeline/ui/")) + FileName);
}

UTexture2D* UDreamAshSpriteCache::GetTiledUITexture(const FString& FileName)
{
	const FString Path = FPaths::Combine(FPaths::ProjectDir(), FString(TEXT("ArtPipeline/ui/")) + FileName);
	return LoadTextureFromPngFile(Path, true);
}

UTexture2D* UDreamAshSpriteCache::PreloadPngFile(const FString& AbsoluteFilePath)
{
	UTexture2D* Texture=LoadTextureFromPngFile(AbsoluteFilePath);
	if(!Texture)return nullptr;
	const FString Dir=FPaths::GetPath(AbsoluteFilePath);
	const FString Set=FPaths::GetCleanFilename(FPaths::GetPath(Dir));
	if(Set==TEXT("stylized_rgba") || Set==TEXT("rough_rgba"))
	{
		const FString Folder=FPaths::GetCleanFilename(Dir);
		const FString Name=FPaths::GetBaseFilename(AbsoluteFilePath);
		int32 Suffix;
		if(Name.FindLastChar(TEXT('_'),Suffix))
		{
			const FString Bank=Name.Left(Suffix);
			GetAnimFrameCount(Folder,Bank);
			MakeSpriteFromTexture(Texture,GetCharacterPixelsPerUU(Folder,Texture->GetSizeY()));
		}
	}
	return Texture;
}

void UDreamAshSpriteCache::GetCharacterPngPaths(const FString& CharFolder, TArray<FString>& OutPaths) const
{
	const TArray<FString> RelDirs = {
		FString::Printf(TEXT("ArtPipeline/stylized_rgba/%s"), *CharFolder),
		FString::Printf(TEXT("ArtPipeline/rough_rgba/%s"), *CharFolder)
	};
	TSet<FString> Selected;
	for (const FString& RelDir : RelDirs)
	{
		const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), RelDir));
		TArray<FString> Found;
		IFileManager::Get().FindFiles(Found, *(Dir / TEXT("*.png")), true, false);
		Found.Sort();
		TSet<FString> Here;
		for(const FString& File:Found)
		{
			if(!File.EndsWith(TEXT("_00.png")))continue;
			const FString Bank=File.LeftChop(7);
			if(CharFolder=="ludora" && Bank=="dance")continue;
			if(CharFolder=="yuriho" && (Bank.StartsWith(TEXT("stride")) || Bank.StartsWith(TEXT("withdraw")) || Bank.StartsWith(TEXT("gather"))))continue;
			if(CharFolder=="viardic" && (Bank=="walk" || Bank=="accent" || Bank=="form" || Bank=="plant"))continue;
			if(!Selected.Contains(Bank))Here.Add(Bank);
		}
		for(const FString& File:Found)
		{
			int32 Suffix;
			if(File.FindLastChar(TEXT('_'),Suffix) && Here.Contains(File.Left(Suffix)))OutPaths.Add(Dir / File);
		}
		Selected.Append(Here);
	}
}

bool UDreamAshSpriteCache::GetOpaqueBoundsPx(const UTexture2D* Texture, int32& OutX0, int32& OutY0, int32& OutX1, int32& OutY1) const
{
	if (const FIntRect* Found = OpaqueBoundsPxMap.Find(const_cast<UTexture2D*>(Texture)))
	{
		OutX0 = Found->Min.X;
		OutY0 = Found->Min.Y;
		OutX1 = Found->Max.X;
		OutY1 = Found->Max.Y;
		return true;
	}
	return false;
}

UTexture2D* UDreamAshSpriteCache::GetStageTexture()
{
	FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("ArtPipeline/masters_stylized/stage_sanctum_of_drifting_ash.png"));
	if (!FPaths::FileExists(Path))
	{
		Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("ArtPipeline/concepts_rough/stage_sanctum_of_drifting_ash_rough.png"));
	}
	return LoadTextureFromPngFile(Path);
}

UPaperSprite* UDreamAshSpriteCache::GetStageSprite()
{
	UTexture2D* Texture = GetStageTexture();
	if (!Texture)
	{
		return nullptr;
	}
	const FString SpriteKey = FString::Printf(TEXT("STAGE_OPAQUE_%s@%.3f"), *Texture->GetPathName(), StageBackdropPPU);
	if (TObjectPtr<UPaperSprite>* Cached = SpriteMap.Find(SpriteKey))
	{
		if (Cached->Get())
		{
			return Cached->Get();
		}
	}
	UDreamAshPaperSprite* NewSprite = NewObject<UDreamAshPaperSprite>(GetTransientPackage(), NAME_None, RF_Transient);
	NewSprite->InitializeFromTexture(Texture, StageBackdropPPU, true);
	SpriteMap.Add(SpriteKey, NewSprite);
	return NewSprite;
}

UPaperSprite* UDreamAshSpriteCache::MakeSpriteFromTexture(UTexture2D* Texture, float PixelsPerUnrealUnit)
{
	if (!Texture)
	{
		return nullptr;
	}
	const FString SpriteKey = FString::Printf(TEXT("%s@%.3f"), *Texture->GetPathName(), PixelsPerUnrealUnit);
	if (TObjectPtr<UPaperSprite>* Cached = SpriteMap.Find(SpriteKey))
	{
		if (Cached->Get())
		{
			return Cached->Get();
		}
	}

	UDreamAshPaperSprite* NewSprite = NewObject<UDreamAshPaperSprite>(GetTransientPackage(), NAME_None, RF_Transient);
	NewSprite->InitializeFromTexture(Texture, PixelsPerUnrealUnit);
	SpriteMap.Add(SpriteKey, NewSprite);
	return NewSprite;
}

UTexture2D* UDreamAshSpriteCache::LoadTextureFromPngFile(const FString& AbsoluteFilePath, bool bTiled)
{
	const FString KeyPath = FPaths::ConvertRelativePathToFull(AbsoluteFilePath) + (bTiled ? TEXT(":tile") : TEXT(""));
	if (TObjectPtr<UTexture2D>* Cached = TextureMap.Find(KeyPath))
	{
		if (Cached->Get())
		{
			return Cached->Get();
		}
	}

	TArray<uint8> CompressedBytes;
	if (!FFileHelper::LoadFileToArray(CompressedBytes, *AbsoluteFilePath))
	{
		return nullptr;
	}

	IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(FName("ImageWrapper"));
	TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);
	if (!ImageWrapper.IsValid() || !ImageWrapper->SetCompressed(CompressedBytes.GetData(), CompressedBytes.Num()))
	{
		return nullptr;
	}

	TArray64<uint8> RawBGRA;
	if (!ImageWrapper->GetRaw(ERGBFormat::BGRA, 8, RawBGRA))
	{
		return nullptr;
	}

	const int32 Width = ImageWrapper->GetWidth();
	const int32 Height = ImageWrapper->GetHeight();
	// Remove white matte from the partially transparent perimeter only. This runs
	// once when art is decoded. Dark ink protects white hair and coated armor.
	if(AbsoluteFilePath.Contains(TEXT("stylized_rgba")))
	{
		const bool Pale=AbsoluteFilePath.Contains(TEXT("carmilla"));
		auto* P=reinterpret_cast<FColor*>(RawBGRA.GetData());
		for(int32 I=Width+1; I<Width*(Height-1)-1; ++I)
		{
			auto& C=P[I];
			if(C.A<10) { C=FColor(22,15,30,0); continue; }
			if(!Pale && C.A>=232) continue;
			if(C.R<155 || C.G<147 || C.B<149) continue;
			const auto& A=P[I-1]; const auto& B=P[I+1];
			const auto& D=P[I-Width]; const auto& E=P[I+Width];
			if(FMath::Min(FMath::Min(A.A,B.A),FMath::Min(D.A,E.A))>50) continue;
			const FColor* Ink=nullptr;
			for(int J:{-1,1,-Width,Width,1-Width,1+Width,-1-Width,Width-1})
			{
				const auto& V=P[I+J];
				if(V.A>160 && V.R<125 && V.G<116 && V.B<135) { Ink=&V; break; }
			}
			if(Ink)
			{
				const uint8 Opacity=C.A;
				C=*Ink; C.A=Opacity;
			}
			else if(C.A<120) C=FColor(34,23,42,C.A);
			else if(Pale && C.R>232 && C.G>232 && C.B>232 && C.A<237) C.A/=3;
		}
	}
	UTexture2D* NewTex = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
	if (!NewTex)
	{
		return nullptr;
	}

	NewTex->SRGB = true;
	NewTex->Filter = TF_Bilinear;
	NewTex->AddressX = bTiled ? TA_Wrap : TA_Clamp;
	NewTex->AddressY = bTiled ? TA_Wrap : TA_Clamp;
	NewTex->NeverStream = true;
	// Transient sprites are sampled 1:1 by a fixed camera; undefined mip levels would shimmer/flicker.
	NewTex->MipGenSettings = TMGS_NoMipmaps;

	FTexturePlatformData* PlatformData = NewTex->GetPlatformData();
	if (PlatformData && PlatformData->Mips.Num() > 0)
	{
		void* MipData = PlatformData->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(MipData, RawBGRA.GetData(), RawBGRA.Num());
		PlatformData->Mips[0].BulkData.Unlock();
		NewTex->UpdateResource();
	}

#if WITH_EDITORONLY_DATA
	// Filled only after UpdateResource: Paper2D reads GetImportedSize() from Source for sprite UVs, but a
	// valid Source during UpdateResource() would route this transient texture through the slow async
	// DXT texture builder (100-300ms stalls and half-built textures on screen) instead of a direct upload.
	NewTex->Source.Init(Width, Height, 1, 1, TSF_BGRA8, RawBGRA.GetData());
#endif

	TextureMap.Add(KeyPath, NewTex);

	// Foot anchor + opaque bounding box (sprites & portraits only; full-screen paintings skip the expensive scan).
	{
		const uint8* Px = RawBGRA.GetData();
		if ((int64)Width * (int64)Height <= 1200000)
		{
			int32 MinX = Width, MinY = Height, MaxX = -1, MaxY = -1;
			for (int32 Y = 0; Y < Height; ++Y)
			{
				const uint8* Row = Px + (int64)Y * Width * 4;
				for (int32 X = 0; X < Width; ++X)
				{
					if (Row[X * 4 + 3] > 128)
					{
						if (X < MinX) MinX = X;
						if (X > MaxX) MaxX = X;
						if (Y < MinY) MinY = Y;
						if (Y > MaxY) MaxY = Y;
					}
				}
			}
			FootOffsetPxMap.Add(NewTex, MaxY >= 0 ? (Height - 1 - MaxY) : 0);
			if (MaxX >= 0)
			{
				OpaqueBoundsPxMap.Add(NewTex, FIntRect(MinX, MinY, MaxX, MaxY));
			}
		}
		else
		{
			int32 MaxY = -1;
			for (int32 Y = Height - 1; Y >= 0 && MaxY < 0; --Y)
			{
				for (int32 X = 0; X < Width; ++X)
				{
					if (Px[(Y * Width + X) * 4 + 3] > 128)
					{
						MaxY = Y;
						break;
					}
				}
			}
			FootOffsetPxMap.Add(NewTex, MaxY >= 0 ? (Height - 1 - MaxY) : 0);
		}
	}

	// TEMP DIAGNOSTIC (black-silhouette artifact investigation): record what was decoded and handed to the GPU.
	if (DreamAshVisTraceEnabled())
	{
		const uint8* Px = RawBGRA.GetData();
		int64 OpaquePx = 0;
		int64 DarkOpaquePx = 0;
		const int32 NumPx = Width * Height;
		for (int32 i = 0; i < NumPx; ++i)
		{
			if (Px[i * 4 + 3] > 128)
			{
				++OpaquePx;
				const int32 Sum = (int32)Px[i * 4 + 0] + (int32)Px[i * 4 + 1] + (int32)Px[i * 4 + 2];
				if (Sum < 30)
				{
					++DarkOpaquePx;
				}
			}
		}
		const uint32 Hash = FCrc::MemCrc32(Px, RawBGRA.Num());
		const FString Line = FString::Printf(TEXT("%.3f f=%llu LOAD %s %dx%d hash=%08x opaque=%lld darkOpaque=%lld tex=%s res=%p\n"),
			FPlatformTime::Seconds(), (unsigned long long)GFrameCounter, *FPaths::GetCleanFilename(AbsoluteFilePath), Width, Height, Hash, OpaquePx, DarkOpaquePx,
			*NewTex->GetName(), (void*)NewTex->GetResource());
		FFileHelper::SaveStringToFile(Line, *(FPaths::ProjectSavedDir() / TEXT("vis_trace.log")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
	}

	return NewTex;
}
