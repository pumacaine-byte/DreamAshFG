#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "PaperSprite.h"
#include "DreamAshSpriteCache.generated.h"

/** Runtime-built Paper2D sprite wrapping a transient PNG texture: box render geometry, no collision, explicit pixels-per-UU */
UCLASS()
class DREAMASH_API UDreamAshPaperSprite : public UPaperSprite
{
	GENERATED_BODY()

public:
	UDreamAshPaperSprite(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	void InitializeFromTexture(UTexture2D* Texture, float InPixelsPerUnrealUnit, bool bOpaqueUnlit = false);
};

UCLASS()
class DREAMASH_API UDreamAshSpriteCache : public UObject
{
	GENERATED_BODY()

public:
	static UDreamAshSpriteCache* Get(UObject* WorldContext);

	/** Loads stylized RGBA PNG from ArtPipeline/stylized_rgba/<char>/ if present, otherwise falls back to rough_rgba PNG */
	UTexture2D* GetCharacterFrameTexture(const FString& CharFolder, const FString& AnimKey, int32 FrameIndex);

	/** Cached Paper2D sprite wrapping GetCharacterFrameTexture (center pivot, per-character pixels-per-UU) */
	UPaperSprite* GetCharacterFrameSprite(const FString& CharFolder, const FString& AnimKey, int32 FrameIndex);

	/** Returns number of cached/available frames for an animation clip */
	int32 GetAnimFrameCount(const FString& CharFolder, const FString& AnimKey);

	/** Returns true if <AnimKey>_00.png exists directly in stylized_rgba or rough_rgba (without idle fallback) */
	bool HasAnimKey(const FString& CharFolder, const FString& AnimKey) const;

	/** Loads stylized or rough 1344x768 stage painting texture */
	UTexture2D* GetStageTexture();

	/** Cached Paper2D sprite for the stage backdrop painting */
	UPaperSprite* GetStageSprite();

	/** Loads (and caches) any PNG by a path relative to the project directory, e.g. "ArtPipeline/masters_stylized/x.png" */
	UTexture2D* GetProjectTexture(const FString& RelativePath);

	/** Loads (and caches) a front-end UI texture from ArtPipeline/ui */
	UTexture2D* GetUITexture(const FString& FileName);

	/** Loads (and caches) a repeat-tiling front-end UI texture (wrap addressing) from ArtPipeline/ui */
	UTexture2D* GetTiledUITexture(const FString& FileName);

	/** Decodes + caches one PNG by absolute path (loading screen preload queue). */
	UTexture2D* PreloadPngFile(const FString& AbsoluteFilePath);

	/** Collects the absolute paths of every PNG belonging to a character (stylized set first, then rough fallback). */
	void GetCharacterPngPaths(const FString& CharFolder, TArray<FString>& OutPaths) const;

	/** Opaque pixel bounding box for sprite-sized textures (alpha > 128); returns false when unknown. */
	bool GetOpaqueBoundsPx(const UTexture2D* Texture, int32& OutX0, int32& OutY0, int32& OutX1, int32& OutY1) const;

	/** Clears cache so newly generated sprites hot-reload immediately in-game (F5) */
	void ReloadAll();

	/** Returns true if character currently has stylized sprites loaded */
	bool IsCharacterStylized(const FString& CharFolder) const;

	/** Prepare each selected character texture, sprite and bank count up-front (round start) so
	 *  no disk read or texture upload can hitch mid-combo. */
	void PreloadCharacterFrames(const FString& CharFolder);

	/** Distance in pixels from the bottom edge of the canvas to the lowest opaque pixel of the texture
	 *  (0 when unknown). Used to plant sprite feet on the floor line. */
	static float GetCharacterPixelsPerUU(const FString& CharFolder, int32 TextureHeight);
	int32 GetFootOffsetPixels(const UTexture2D* Texture) const;

	UPaperSprite* StageLayer(UTexture2D* T) { return MakeSpriteFromTexture(T, 1.f); }
private:
	UTexture2D* LoadTextureFromPngFile(const FString& AbsoluteFilePath, bool bTiled = false);
	UPaperSprite* MakeSpriteFromTexture(UTexture2D* Texture, float PixelsPerUnrealUnit);

	/** One art source per (character, anim key): stylized set wins whole, rough only when stylized has no frames.
	 *  Prevents mid-animation style/size pops between the two art sets. */
	FString ResolveSourceDir(const FString& CharFolder, const FString& AnimKey);

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UTexture2D>> TextureMap;

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UPaperSprite>> SpriteMap;

	TMap<FString, int32> FrameCountMap;
	TSet<FString> WarmedCharacters;
	TMap<FString, FString> SourceDirMap;
	TMap<TWeakObjectPtr<UTexture2D>, int32> FootOffsetPxMap;
	TMap<TWeakObjectPtr<UTexture2D>, FIntRect> OpaqueBoundsPxMap;
};

/** True when the DreamAsh.VisTrace cvar is on (verbose sprite diagnostics + GPU readbacks). */
bool DreamAshVisTraceEnabled();
