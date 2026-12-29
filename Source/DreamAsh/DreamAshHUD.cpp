#include "DreamAshHUD.h"
#include "ScarletCels.h"
#include "AshFighterArt.h"
#include "AshImpactArt.h"
#include "AshSpecialCanvas.h"
#include "AshMenuDiorama.h"
#include "DreamAshProjectile.h"
#include "DreamAshGameMode.h"
#include "DreamAshFighter.h"
#include "DreamAshSpriteCache.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"
#include "TextureResource.h"
#include "GameFramework/PlayerController.h"

namespace
{
	const FLinearColor ColCyan(0.20f, 0.88f, 1.00f, 1.f);
	const FLinearColor ColRed(1.00f, 0.24f, 0.34f, 1.f);
	const FLinearColor ColGold(1.00f, 0.82f, 0.38f, 1.f);
	const FLinearColor ColBrass(0.82f, 0.56f, 0.22f, 1.f);
	const FLinearColor ColEmber(1.00f, 0.48f, 0.18f, 1.f);
	const FLinearColor ColInk(0.018f, 0.018f, 0.036f, 1.f);
	const FLinearColor ColText(0.95f, 0.96f, 0.99f, 1.f);
	const FLinearColor ColDim(0.58f, 0.63f, 0.74f, 1.f);
	const FLinearColor ColGreen(0.30f, 0.96f, 0.58f, 1.f);

	const TCHAR* const DigitFiles[10] = {
		TEXT("digit_0.png"), TEXT("digit_1.png"), TEXT("digit_2.png"), TEXT("digit_3.png"), TEXT("digit_4.png"),
		TEXT("digit_5.png"), TEXT("digit_6.png"), TEXT("digit_7.png"), TEXT("digit_8.png"), TEXT("digit_9.png")
	};

	const TCHAR* ShortRosterName(int32 Index)
	{
		static const TCHAR* Names[DreamAshRosterSize] = { TEXT("CARMILLA"), TEXT("REIJU"), TEXT("MULE"), TEXT("LUDORA"), TEXT("DAVID"), TEXT("YURIHO"), TEXT("VIARDIC") };
		return Names[FMath::Clamp(Index, 0, DreamAshRosterSize-1)];
	}

	const TCHAR* CutInFile(int32 Index)
	{
		static const TCHAR* Files[DreamAshRosterSize] = {
			TEXT("carmilla_cut.png"), TEXT("reiju_cut.png"), TEXT("mule_cut.png"),
			TEXT("ludora_cut.png"), TEXT("david_cut.png"), TEXT("yuriho_cut.png"), TEXT("viardic_cut.png")
		};
		return Files[FMath::Clamp(Index, 0, DreamAshRosterSize-1)];
	}

	const TCHAR* StageBackdropPath(int32 Index)
	{
		static const TCHAR* Paths[DreamAshRosterSize] = {
			TEXT("ArtPipeline/stages/castle.png"), TEXT("ArtPipeline/stages/dojo.png"),
			TEXT("ArtPipeline/stages/factory.png"), TEXT("ArtPipeline/stages/forest.png"),
			TEXT("ArtPipeline/stages/church.png"), TEXT("ArtPipeline/stages/crossing.png"), TEXT("ArtPipeline/stages/courtyard.png")
		};
		return Paths[FMath::Clamp(Index, 0, DreamAshRosterSize-1)];
	}

	const TCHAR* StageDisplayName(int32 Index)
	{
		static const TCHAR* Names[DreamAshRosterSize] = {
			TEXT("CRIMSON COURT CITADEL"),
			TEXT("MONASTERY OF THE LAST SUN"),
			TEXT("IRON FOUNDRY SECTOR 09"),
			TEXT("WHISPERING MARIONETTE WOODS"),
			TEXT("SANCTUM OF DAWN CATHEDRAL"), TEXT("LAST TRAIN CROSSING"), TEXT("COURT OF ROSES")
		};
		return Names[FMath::Clamp(Index, 0, DreamAshRosterSize-1)];
	}

	FLinearColor CharacterThemeColor(int32 Index)
	{
		static const FLinearColor Colors[DreamAshRosterSize] = {
			FLinearColor(0.96f, 0.14f, 0.34f, 1.f), // Carmilla
			FLinearColor(1.00f, 0.56f, 0.16f, 1.f), // Reiju
			FLinearColor(0.22f, 0.80f, 1.00f, 1.f), // Mule
			FLinearColor(0.68f, 0.28f, 1.00f, 1.f), // Ludora
			FLinearColor(1.00f, 0.80f, 0.36f, 1.f), // David
			FLinearColor(0.16f, 0.87f, 1.f, 1.f), // Yuriho
			FLinearColor(1.f, .68f, .36f, 1.f), // Viardic
		};
		return Colors[FMath::Clamp(Index, 0, DreamAshRosterSize-1)];
	}
}

/** Drawing context for the virtual-resolution (1920x1080) front-end. All coordinates are virtual pixels. */
struct ADreamAshHUD::FDrawCtx
{
	ADreamAshHUD* HUD = nullptr;
	ADreamAshGameMode* GM = nullptr;
	UCanvas* Canvas = nullptr;
	UFont* Font = nullptr;
	UDreamAshSpriteCache* Cache = nullptr;
	APlayerController* PC = nullptr;
	DreamAshUI::FVirtualTransform T;
	float U = 1.f;
	float FontH = 1.f;
	float Time = 0.f;
	float Dt = 0.f;

	const FTexture* TexOf(const UTexture2D* T2D) const
	{
		if (T2D)
		{
			if (const FTextureResource* Res = T2D->GetResource())
			{
				return static_cast<const FTexture*>(Res);
			}
		}
		return GWhiteTexture;
	}

	UTexture2D* Ui(const FString& FileName) const
	{
		return Cache ? Cache->GetUITexture(FileName) : nullptr;
	}

	// ---------------- Primitives (virtual coords) ----------------

	void Fill(float X, float Y, float Wd, float Ht, const FLinearColor& Col, ESimpleElementBlendMode Blend = SE_BLEND_Translucent)
	{
		if (!Canvas || Wd <= 0.f || Ht <= 0.f || Col.A <= 0.001f) return;
		FCanvasTileItem Item(T.ToScreen(X, Y), GWhiteTexture, FVector2D(Wd * U, Ht * U), Col);
		Item.BlendMode = Blend;
		Canvas->DrawItem(Item);
	}

	void Tile(const UTexture2D* T2D, float X, float Y, float Wd, float Ht, const FLinearColor& Col = FLinearColor::White,
		ESimpleElementBlendMode Blend = SE_BLEND_Translucent, FVector2D UV0 = FVector2D(0.f, 0.f), FVector2D UV1 = FVector2D(1.f, 1.f),
		float RotDeg = 0.f, FVector2D Pivot = FVector2D(0.f, 0.f))
	{
		if (!Canvas || !T2D || Wd <= 0.f || Ht <= 0.f) return;
		FCanvasTileItem Item(T.ToScreen(X, Y), TexOf(T2D), FVector2D(Wd * U, Ht * U), UV0, UV1, Col);
		Item.BlendMode = Blend;
		if (RotDeg != 0.f)
		{
			Item.Rotation = FRotator(0.f, RotDeg, 0.f);
			Item.PivotPoint = Pivot;
		}
		Canvas->DrawItem(Item);
	}

	void Glow(float CX, float CY, float RX, float RY, const FLinearColor& Col)
	{
		if (Col.A <= 0.001f) return;
		// Canvas additive blend is One/One and ignores alpha, so falloff lives in the texture RGB and intensity in the vertex RGB.
		UTexture2D* G = Ui(TEXT("glow_add.png"));
		if (G) Tile(G, CX - RX, CY - RY, RX * 2.f, RY * 2.f, FLinearColor(Col.R * Col.A, Col.G * Col.A, Col.B * Col.A, 1.f), SE_BLEND_Additive);
	}

	/** Four-corner vertex gradient. C00 = top-left, C10 = top-right, C11 = bottom-right, C01 = bottom-left. */
	void Grad(float X, float Y, float Wd, float Ht, const FLinearColor& C00, const FLinearColor& C10, const FLinearColor& C11, const FLinearColor& C01)
	{
		if (!Canvas || Wd <= 0.f || Ht <= 0.f) return;
		const FVector2D P00 = T.ToScreen(X, Y);
		const FVector2D P10 = T.ToScreen(X + Wd, Y);
		const FVector2D P11 = T.ToScreen(X + Wd, Y + Ht);
		const FVector2D P01 = T.ToScreen(X, Y + Ht);
		FCanvasUVTri A, B;
		A.V0_Pos = P00; A.V0_UV = FVector2D::ZeroVector; A.V0_Color = C00;
		A.V1_Pos = P10; A.V1_UV = FVector2D::ZeroVector; A.V1_Color = C10;
		A.V2_Pos = P11; A.V2_UV = FVector2D::ZeroVector; A.V2_Color = C11;
		B.V0_Pos = P00; B.V0_UV = FVector2D::ZeroVector; B.V0_Color = C00;
		B.V1_Pos = P11; B.V1_UV = FVector2D::ZeroVector; B.V1_Color = C11;
		B.V2_Pos = P01; B.V2_UV = FVector2D::ZeroVector; B.V2_Color = C01;
		FCanvasTriangleItem Item(A, GWhiteTexture);
		Item.TriangleList.Add(B);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}

	void Tri(float X0, float Y0, float X1, float Y1, float X2, float Y2, const FLinearColor& Col, ESimpleElementBlendMode Blend = SE_BLEND_Translucent)
	{
		if (!Canvas) return;
		FCanvasUVTri T3;
		T3.V0_Pos = T.ToScreen(X0, Y0); T3.V0_UV = FVector2D::ZeroVector; T3.V0_Color = Col;
		T3.V1_Pos = T.ToScreen(X1, Y1); T3.V1_UV = FVector2D::ZeroVector; T3.V1_Color = Col;
		T3.V2_Pos = T.ToScreen(X2, Y2); T3.V2_UV = FVector2D::ZeroVector; T3.V2_Color = Col;
		FCanvasTriangleItem Item(T3, GWhiteTexture);
		Item.BlendMode = Blend;
		Canvas->DrawItem(Item);
	}

	/** 9-slice a 64x64 rounded-corner texture (14px source corner) to an arbitrary virtual rect. */
	void Nine(float X, float Y, float Wd, float Ht, float Radius, UTexture2D* T2D, const FLinearColor& Tint, ESimpleElementBlendMode Blend = SE_BLEND_Translucent)
	{
		if (Tint.A <= 0.001f || Wd <= 0.f || Ht <= 0.f) return;
		if (!Canvas) return;
		if (!T2D) { Fill(X, Y, Wd, Ht, Tint, Blend); return; }
		const FVector2D P = T.ToScreen(X, Y);
		const float R = FMath::Clamp(Radius, 0.f, FMath::Min(Wd, Ht) * 0.5f) * U;
		const float WdS = Wd * U;
		const float HtS = Ht * U;
		const float Inset = 14.f / 64.f;
		const float Us[4] = { 0.f, Inset, 1.f - Inset, 1.f };
		const float DstX[4] = { P.X, P.X + R, P.X + WdS - R, P.X + WdS };
		const float DstY[4] = { P.Y, P.Y + R, P.Y + HtS - R, P.Y + HtS };
		const FTexture* FT = TexOf(T2D);
		for (int32 iy = 0; iy < 3; ++iy)
		{
			for (int32 ix = 0; ix < 3; ++ix)
			{
				const float DX0 = DstX[ix], DX1 = DstX[ix + 1], DY0 = DstY[iy], DY1 = DstY[iy + 1];
				if (DX1 - DX0 <= 0.05f || DY1 - DY0 <= 0.05f) continue;
				FCanvasTileItem Item(FVector2D(DX0, DY0), FT, FVector2D(DX1 - DX0, DY1 - DY0), FVector2D(Us[ix], Us[iy]), FVector2D(Us[ix + 1], Us[iy + 1]), Tint);
				Item.BlendMode = Blend;
				Canvas->DrawItem(Item);
			}
		}
	}

	void Panel(float X, float Y, float Wd, float Ht, float Radius, const FLinearColor& FillCol, const FLinearColor& OutlineCol,
		const FLinearColor& GlowCol = FLinearColor(0, 0, 0, 0), float GlowPad = 0.f)
	{
		if (GlowCol.A > 0.001f) Glow(X + Wd * 0.5f, Y + Ht * 0.5f, Wd * 0.5f + GlowPad, Ht * 0.5f + GlowPad, GlowCol);
		if (FillCol.A > 0.001f) Nine(X, Y, Wd, Ht, Radius, Ui(TEXT("rounded.png")), FillCol);
		if (OutlineCol.A > 0.001f) Nine(X, Y, Wd, Ht, Radius, Ui(TEXT("rounded_outline.png")), OutlineCol);
	}

	void Text(const FString& Str, float X, float Y, float Hpx, const FLinearColor& Col, int32 HAlign = 0, int32 VAlign = 0,
		float ShadowAlpha = 0.6f, bool bOutline = false, const FLinearColor& OutlineCol = FLinearColor(0, 0, 0, 1))
	{
		if (!Canvas || !Font || Str.IsEmpty() || Col.A <= 0.004f) return;
		const float Scale = (Hpx * U) / FMath::Max(1.f, FontH);
		float XL = 0.f, YL = 0.f;
		Canvas->TextSize(Font, Str, XL, YL, Scale, Scale);
		const FVector2D P = T.ToScreen(X, Y);
		const float PX = P.X - (HAlign == 1 ? XL * 0.5f : (HAlign == 2 ? XL : 0.f));
		const float PY = P.Y - (VAlign == 1 ? YL * 0.5f : (VAlign == 2 ? YL : 0.f));
		FCanvasTextItem Item(FVector2D(PX, PY), FText::FromString(Str), Font, Col);
		Item.Scale = FVector2D(Scale, Scale);
		if (bOutline)
		{
			Item.bOutlined = true;
			Item.OutlineColor = OutlineCol;
		}
		else if (ShadowAlpha > 0.001f && !bOutline)
		{
			const float Off = FMath::Max(1.f, 2.f * U);
			Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, ShadowAlpha), FVector2D(Off, Off));
		}
		Canvas->DrawItem(Item);
	}

	float TextW(const FString& Str, float Hpx)
	{
		if (!Canvas || !Font || Str.IsEmpty()) return 0.f;
		const float Scale = (Hpx * U) / FMath::Max(1.f, FontH);
		float XL = 0.f, YL = 0.f;
		Canvas->TextSize(Font, Str, XL, YL, Scale, Scale);
		return XL / U;
	}

	/** Draws digits from ArtPipeline/ui/digit_N.png. X is the left edge (HAlign 0), center (1) or right edge (2). Returns total width. */
	float Digits(const FString& Str, float X, float Y, float Hpx, float Spacing, const FLinearColor& Tint, int32 HAlign)
	{
		const float DW = Hpx * (56.f / 72.f);
		const float TotalW = Str.Len() * DW + FMath::Max(0, Str.Len() - 1) * Spacing;
		float CX = X - (HAlign == 1 ? TotalW * 0.5f : (HAlign == 2 ? TotalW : 0.f));
		for (int32 i = 0; i < Str.Len(); ++i)
		{
			const TCHAR Ch = Str[i];
			if (Ch >= '0' && Ch <= '9')
			{
				Tile(Ui(DigitFiles[Ch - '0']), CX, Y, DW, Hpx, Tint);
			}
			CX += DW + Spacing;
		}
		return TotalW;
	}

	void Scanlines(float Alpha)
	{
		if (Alpha <= 0.001f) return;
		Tile(GetTiled(TEXT("scanlines.png")), 0.f, 0.f, DreamAshUI::VW, DreamAshUI::VH, FLinearColor(1.f, 1.f, 1.f, Alpha), SE_BLEND_Translucent, FVector2D(0.f, 0.f), FVector2D(480.f, 270.f));
	}

	UTexture2D* GetTiled(const FString& FileName) const
	{
		return Cache ? Cache->GetTiledUITexture(FileName) : nullptr;
	}

	void Embers(int32 Count, float Alpha, float TopY)
	{
		UTexture2D* G = Ui(TEXT("glow_add.png"));
		if (!G) return;
		const float SpanY = DreamAshUI::VH - TopY + 100.f;
		for (int32 i = 0; i < Count; ++i)
		{
			const float S1 = FMath::Frac(FMath::Sin(float(i) * 12.9898f + 1.3f) * 43758.5453f);
			const float S2 = FMath::Frac(FMath::Sin(float(i) * 7.233f + 4.1f) * 24634.6345f);
			const float S3 = FMath::Frac(FMath::Sin(float(i) * 3.137f + 9.7f) * 13758.234f);
			const float Speed = 26.f + 46.f * S2;
			const float Y = DreamAshUI::VH + 50.f - FMath::Fmod(Time * Speed + S1 * SpanY, SpanY);
			const float X = S3 * DreamAshUI::VW + FMath::Sin(Time * (0.5f + S2) + S1 * 6.28f) * 46.f;
			const float Size = 9.f + 24.f * S2;
			const float Tw = 0.5f + 0.5f * FMath::Sin(Time * (1.2f + 2.2f * S3) + S1 * 12.f);
			const float FadeTop = FMath::Clamp((Y - (TopY - 60.f)) / 200.f, 0.f, 1.f);
			const float A = Alpha * (0.05f + 0.20f * Tw) * (1.f - FadeTop * 0.85f);
			Tile(G, X - Size, Y - Size, Size * 2.f, Size * 2.f, FLinearColor(1.f * A, (0.45f + 0.2f * S1) * A, 0.14f * A, 1.f), SE_BLEND_Additive);
		}
	}

	void Key(float X, float Y, float Wd, float Ht, const FString& Label, bool bLit, const FLinearColor& Accent, float LabelH = 14.f)
	{
		const FLinearColor FillCol = bLit ? FLinearColor(Accent.R, Accent.G, Accent.B, 0.97f) : FLinearColor(0.105f, 0.115f, 0.165f, 0.96f);
		const FLinearColor LineCol = bLit ? FLinearColor(1.f, 1.f, 1.f, 0.9f) : FLinearColor(0.30f, 0.34f, 0.45f, 0.85f);
		if (bLit) Glow(X + Wd * 0.5f, Y + Ht * 0.5f, Wd * 1.1f, Ht * 1.2f, FLinearColor(Accent.R, Accent.G, Accent.B, 0.38f));
		Nine(X, Y, Wd, Ht, FMath::Min(6.f, Ht * 0.3f), Ui(TEXT("rounded.png")), FillCol);
		Nine(X, Y, Wd, Ht, FMath::Min(6.f, Ht * 0.3f), Ui(TEXT("rounded_outline.png")), LineCol);
		Text(Label, X + Wd * 0.5f, Y + Ht * 0.5f, LabelH, bLit ? FLinearColor(0.03f, 0.03f, 0.05f, 1.f) : FLinearColor(0.82f, 0.86f, 0.94f, 1.f), 1, 1, 0.f);
	}

	void Chip(float X, float Y, float Wd, float Ht, const FString& Label, const FLinearColor& FillCol, const FLinearColor& TextCol, float LabelH = 13.f, float Radius = 7.f)
	{
		Nine(X, Y, Wd, Ht, Radius, Ui(TEXT("rounded.png")), FillCol);
		Text(Label, X + Wd * 0.5f, Y + Ht * 0.5f, LabelH, TextCol, 1, 1, 0.f);
	}

	void Wrap(const FString& Str, float MaxW, float Hpx, TArray<FString>& Out)
	{
		TArray<FString> Words;
		Str.ParseIntoArray(Words, TEXT(" "), true);
		FString Cur;
		for (const FString& Wd : Words)
		{
			const FString Try = Cur.IsEmpty() ? Wd : Cur + TEXT(" ") + Wd;
			if (!Cur.IsEmpty() && TextW(Try, Hpx) > MaxW)
			{
				Out.Add(Cur);
				Cur = Wd;
			}
			else
			{
				Cur = Try;
			}
		}
		if (!Cur.IsEmpty()) Out.Add(Cur);
	}

	void BackButtonTopLeft(float Hv)
	{
		const DreamAshUI::FRect R = DreamAshUI::BackButtonTopLeft();
		const float Sk = 12.f;
		SlashBox(R.X, R.Y, R.W, R.H, Sk,
			FLinearColor(0.045f + 0.04f * Hv, 0.05f + 0.045f * Hv, 0.09f + 0.05f * Hv, 0.94f),
			FLinearColor(0.018f + 0.02f * Hv, 0.02f + 0.025f * Hv, 0.042f + 0.03f * Hv, 0.96f));
		SlashFrame(R.X, R.Y, R.W, R.H, Sk, 2.f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.42f + 0.55f * Hv));
		// Left chevron
		const float CX = R.X + 26.f - 4.f * Hv;
		Tri(CX + 10.f, R.CY() - 7.f, CX, R.CY(), CX + 10.f, R.CY() + 7.f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.75f + 0.25f * Hv));
		Text(TEXT("BACK"), R.X + R.W * 0.5f + 8.f, R.CY(), 18.f, FLinearColor(0.92f + 0.08f * Hv, 0.93f, 0.98f, 1.f), 1, 1, 0.5f);
	}

	// ---------------- AAA Fighting-Game Slashed Obsidian & Brass Primitives ----------------

	void QuadGrad(FVector2D P00, FVector2D P10, FVector2D P11, FVector2D P01,
		const FLinearColor& C00, const FLinearColor& C10, const FLinearColor& C11, const FLinearColor& C01,
		ESimpleElementBlendMode Blend = SE_BLEND_Translucent)
	{
		if (!Canvas) return;
		FCanvasUVTri A, B;
		A.V0_Pos = T.ToScreen(P00.X, P00.Y); A.V0_UV = FVector2D::ZeroVector; A.V0_Color = C00;
		A.V1_Pos = T.ToScreen(P10.X, P10.Y); A.V1_UV = FVector2D::ZeroVector; A.V1_Color = C10;
		A.V2_Pos = T.ToScreen(P11.X, P11.Y); A.V2_UV = FVector2D::ZeroVector; A.V2_Color = C11;
		B.V0_Pos = T.ToScreen(P00.X, P00.Y); B.V0_UV = FVector2D::ZeroVector; B.V0_Color = C00;
		B.V1_Pos = T.ToScreen(P11.X, P11.Y); B.V1_UV = FVector2D::ZeroVector; B.V1_Color = C11;
		B.V2_Pos = T.ToScreen(P01.X, P01.Y); B.V2_UV = FVector2D::ZeroVector; B.V2_Color = C01;
		FCanvasTriangleItem Item(A, GWhiteTexture);
		Item.TriangleList.Add(B);
		Item.BlendMode = Blend;
		Canvas->DrawItem(Item);
	}

	/** Sharp skewed parallelogram filled with vertical gradient (top edge shifted +Skew right). */
	void SlashBox(float X, float Y, float Wd, float Ht, float Skew, const FLinearColor& TopCol, const FLinearColor& BotCol,
		ESimpleElementBlendMode Blend = SE_BLEND_Translucent)
	{
		if (Wd <= 0.f || Ht <= 0.f) return;
		QuadGrad(
			FVector2D(X + Skew, Y), FVector2D(X + Wd + Skew, Y),
			FVector2D(X + Wd, Y + Ht), FVector2D(X, Y + Ht),
			TopCol, TopCol, BotCol, BotCol, Blend);
	}

	/** Razor parallelogram border outline. */
	void SlashFrame(float X, float Y, float Wd, float Ht, float Skew, float Thick, const FLinearColor& Col)
	{
		if (Wd <= 0.f || Ht <= 0.f || Col.A <= 0.002f) return;
		const FVector2D TL(X + Skew, Y), TR(X + Wd + Skew, Y), BR(X + Wd, Y + Ht), BL(X, Y + Ht);
		const float Sx = Skew * (Thick / FMath::Max(1.f, Ht));
		QuadGrad(TL, TR, FVector2D(TR.X - Sx, TR.Y + Thick), FVector2D(TL.X - Sx, TL.Y + Thick), Col, Col, Col, Col);
		QuadGrad(FVector2D(BL.X + Sx, BL.Y - Thick), FVector2D(BR.X + Sx, BR.Y - Thick), BR, BL, Col, Col, Col, Col);
		QuadGrad(TL, FVector2D(TL.X + Thick, TL.Y), FVector2D(BL.X + Thick, BL.Y), BL, Col, Col, Col, Col);
		QuadGrad(FVector2D(TR.X - Thick, TR.Y), TR, BR, FVector2D(BR.X - Thick, BR.Y), Col, Col, Col, Col);
	}

	void Diamond(float CX, float CY, float R, const FLinearColor& Col, ESimpleElementBlendMode Blend = SE_BLEND_Translucent)
	{
		Tri(CX - R, CY, CX, CY - R, CX + R, CY, Col, Blend);
		Tri(CX - R, CY, CX, CY + R, CX + R, CY, Col, Blend);
	}

	void HexMesh(float X, float Y, float Wd, float Ht, float Alpha, const FLinearColor& Tint = FLinearColor(0.75f, 0.82f, 1.f, 1.f))
	{
		if (Alpha <= 0.002f) return;
		if (UTexture2D* Tex = GetTiled(TEXT("mesh_hex.png")))
		{
			Tile(Tex, X, Y, Wd, Ht, FLinearColor(Tint.R, Tint.G, Tint.B, Alpha), SE_BLEND_Translucent,
				FVector2D(0.f, 0.f), FVector2D(Wd / 48.f, Ht / 48.f));
		}
	}

	void Stripes(float X, float Y, float Wd, float Ht, float Speed, float Alpha, const FLinearColor& Tint)
	{
		if (Alpha <= 0.002f) return;
		if (UTexture2D* Tex = GetTiled(TEXT("stripes_diag.png")))
		{
			const float Off = FMath::Fmod(Time * Speed, 1.f);
			Tile(Tex, X, Y, Wd, Ht, FLinearColor(Tint.R, Tint.G, Tint.B, Alpha), SE_BLEND_Translucent,
				FVector2D(Off, 0.f), FVector2D(Off + Wd / 28.f, Ht / 28.f));
		}
	}

	void FiligreeCorners(float X, float Y, float Wd, float Ht, float Size, const FLinearColor& Col)
	{
		UTexture2D* F = Ui(TEXT("filigree_corner.png"));
		if (!F || Col.A <= 0.002f) return;
		Tile(F, X, Y, Size, Size, Col, SE_BLEND_Translucent, FVector2D(0.f, 0.f), FVector2D(1.f, 1.f));
		Tile(F, X + Wd - Size, Y, Size, Size, Col, SE_BLEND_Translucent, FVector2D(1.f, 0.f), FVector2D(0.f, 1.f));
		Tile(F, X, Y + Ht - Size, Size, Size, Col, SE_BLEND_Translucent, FVector2D(0.f, 1.f), FVector2D(1.f, 0.f));
		Tile(F, X + Wd - Size, Y + Ht - Size, Size, Size, Col, SE_BLEND_Translucent, FVector2D(1.f, 1.f), FVector2D(0.f, 0.f));
	}

	/** Octagonal chamfered dark-obsidian plate with gradient glass, hex lattice weave, bevel rim, and corner filigree. */
	void BevelPanel(float X, float Y, float Wd, float Ht, float Cut,
		const FLinearColor& TopCol, const FLinearColor& BotCol, const FLinearColor& BorderCol,
		const FLinearColor& AccentCol = FLinearColor(0, 0, 0, 0), bool bFiligree = true)
	{
		if (Wd <= 0.f || Ht <= 0.f) return;
		const float C = FMath::Clamp(Cut, 2.f, FMath::Min(Wd, Ht) * 0.25f);
		// 3-band chamfered octagon fill (top chamfer band, middle body, bottom chamfer band)
		const FLinearColor MidTop = FMath::Lerp(TopCol, BotCol, C / Ht);
		const FLinearColor MidBot = FMath::Lerp(TopCol, BotCol, (Ht - C) / Ht);
		QuadGrad(FVector2D(X + C, Y), FVector2D(X + Wd - C, Y), FVector2D(X + Wd, Y + C), FVector2D(X, Y + C), TopCol, TopCol, MidTop, MidTop);
		Grad(X, Y + C, Wd, Ht - 2.f * C, MidTop, MidTop, MidBot, MidBot);
		QuadGrad(FVector2D(X, Y + Ht - C), FVector2D(X + Wd, Y + Ht - C), FVector2D(X + Wd - C, Y + Ht), FVector2D(X + C, Y + Ht), MidBot, MidBot, BotCol, BotCol);

		// Subtle geometric weave + top glass sheen highlight
		HexMesh(X + C * 0.5f, Y + C * 0.5f, Wd - C, Ht - C, 0.24f);
		Fill(X + C + 4.f, Y + 2.f, Wd - 2.f * C - 8.f, 2.f, FLinearColor(1.f, 1.f, 1.f, 0.14f));

		// Crisp 8-edge metallic border
		const float T2 = 2.f;
		Fill(X + C, Y, Wd - 2.f * C, T2, BorderCol);
		Fill(X + C, Y + Ht - T2, Wd - 2.f * C, T2, BorderCol);
		Fill(X, Y + C, T2, Ht - 2.f * C, BorderCol);
		Fill(X + Wd - T2, Y + C, T2, Ht - 2.f * C, BorderCol);
		// 4 chamfered corner strokes
		QuadGrad(FVector2D(X + C, Y), FVector2D(X + C + T2, Y + T2), FVector2D(X + T2, Y + C + T2), FVector2D(X, Y + C), BorderCol, BorderCol, BorderCol, BorderCol);
		QuadGrad(FVector2D(X + Wd - C, Y), FVector2D(X + Wd, Y + C), FVector2D(X + Wd - T2, Y + C + T2), FVector2D(X + Wd - C - T2, Y + T2), BorderCol, BorderCol, BorderCol, BorderCol);
		QuadGrad(FVector2D(X, Y + Ht - C), FVector2D(X + T2, Y + Ht - C - T2), FVector2D(X + C + T2, Y + Ht - T2), FVector2D(X + C, Y + Ht), BorderCol, BorderCol, BorderCol, BorderCol);
		QuadGrad(FVector2D(X + Wd - T2, Y + Ht - C - T2), FVector2D(X + Wd, Y + Ht - C), FVector2D(X + Wd - C, Y + Ht), FVector2D(X + Wd - C - T2, Y + Ht - T2), BorderCol, BorderCol, BorderCol, BorderCol);

		if (AccentCol.A > 0.01f)
		{
			Fill(X + C + 10.f, Y, Wd - 2.f * C - 20.f, 3.5f, AccentCol);
		}
		if (bFiligree)
		{
			const float FSz = FMath::Clamp(FMath::Min(Wd, Ht) * 0.15f, 22.f, 44.f);
			const FLinearColor FCol = (AccentCol.A > 0.01f) ? FLinearColor(AccentCol.R, AccentCol.G, AccentCol.B, 0.72f) : FLinearColor(BorderCol.R, BorderCol.G, BorderCol.B, 0.72f);
			FiligreeCorners(X + 3.f, Y + 3.f, Wd - 6.f, Ht - 6.f, FSz, FCol);
		}
	}

	/** Draws a pre-authored display typography PNG with crisp aspect clamping. HAlign: 0=left, 1=center, 2=right. */
	void DrawLabelTex(const TCHAR* File, float X, float CY, float TargetH, float MaxW, int32 HAlign = 0, const FLinearColor& Tint = FLinearColor::White)
	{
		UTexture2D* Tex = Ui(File);
		if (!Tex || Tint.A <= 0.004f) return;
		const float Aspect = float(Tex->GetSizeX()) / FMath::Max(1.f, float(Tex->GetSizeY()));
		float Ht = TargetH;
		float Wd = Ht * Aspect;
		if (MaxW > 0.f && Wd > MaxW)
		{
			Wd = MaxW;
			Ht = Wd / FMath::Max(0.01f, Aspect);
		}
		const float DrawX = X - (HAlign == 1 ? Wd * 0.5f : (HAlign == 2 ? Wd : 0.f));
		Tile(Tex, DrawX, CY - Ht * 0.5f, Wd, Ht, Tint);
	}

	/** Ornate horizontal rule with central diamond crest and tapered ember fade. */
	void OrnateRule(float CX, float Y, float HalfW, const FLinearColor& Col)
	{
		Grad(CX - HalfW, Y - 1.f, HalfW - 14.f, 2.f,
			FLinearColor(Col.R, Col.G, Col.B, 0.f), Col, Col, FLinearColor(Col.R, Col.G, Col.B, 0.f));
		Grad(CX + 14.f, Y - 1.f, HalfW - 14.f, 2.f,
			Col, FLinearColor(Col.R, Col.G, Col.B, 0.f), FLinearColor(Col.R, Col.G, Col.B, 0.f), Col);
		Diamond(CX, Y, 7.f, Col);
		Diamond(CX, Y, 3.5f, FLinearColor(1.f, 0.96f, 0.85f, Col.A));
	}

	/** Signature DreamAsh slashed anime command blade button. */
	void BladeButton(const DreamAshUI::FRect& R, float Skew, float Hv, bool bSelected, bool bDisabled,
		const FLinearColor& Accent, const TCHAR* LabelPng, const FString& FallbackLabel, const FString& SubText,
		bool bSlideLeft = false, bool bLockedIcon = false, bool bAllowSlide = true)
	{
		const float Shift = (bDisabled || !bAllowSlide) ? 0.f : (bSlideLeft ? -16.f * Hv : 18.f * Hv);
		const float X = R.X + Shift;
		const float Y = R.Y;
		const float Wd = R.W + ((bDisabled || !bAllowSlide) ? 0.f : 10.f * Hv);
		const float Ht = R.H;

		// Backlight aura + horizontal katana flare on selection
		if (!bDisabled && Hv > 0.02f)
		{
			Glow(X + Wd * 0.45f, Y + Ht * 0.5f, Wd * 0.64f, Ht * 0.95f, FLinearColor(Accent.R, Accent.G, Accent.B, 0.22f * Hv));
			if (UTexture2D* Flare = Ui(TEXT("slash_streak.png")))
			{
				const float FA = 0.52f * Hv;
				Tile(Flare, X - 44.f, Y + Ht - 18.f, Wd + 110.f, 34.f, FLinearColor(Accent.R * FA, Accent.G * FA, Accent.B * FA, 1.f), SE_BLEND_Additive);
			}
		}

		// Deep drop shadow offset
		SlashBox(X + 6.f, Y + 7.f, Wd, Ht, Skew, FLinearColor(0.f, 0.f, 0.f, 0.52f), FLinearColor(0.f, 0.f, 0.f, 0.65f));

		// Slashed obsidian body with vertical glass gradient
		const FLinearColor TopCol = bDisabled
			? FLinearColor(0.045f, 0.046f, 0.062f, 0.72f)
			: FLinearColor(
				FMath::Lerp(0.042f, 0.075f + Accent.R * 0.14f, Hv),
				FMath::Lerp(0.046f, 0.080f + Accent.G * 0.14f, Hv),
				FMath::Lerp(0.082f, 0.125f + Accent.B * 0.14f, Hv),
				0.92f + 0.06f * Hv);
		const FLinearColor BotCol = bDisabled
			? FLinearColor(0.022f, 0.023f, 0.032f, 0.78f)
			: FLinearColor(
				FMath::Lerp(0.016f, 0.028f + Accent.R * 0.05f, Hv),
				FMath::Lerp(0.018f, 0.030f + Accent.G * 0.05f, Hv),
				FMath::Lerp(0.038f, 0.058f + Accent.B * 0.05f, Hv),
				0.96f);
		SlashBox(X, Y, Wd, Ht, Skew, TopCol, BotCol);
		HexMesh(X + Skew * 0.5f, Y + 4.f, Wd - Skew * 0.5f, Ht - 8.f, bDisabled ? 0.10f : (0.20f + 0.14f * Hv), Accent);

		// Scrolling kinetic speed stripes + sweeping glass sheen when hovered/selected
		if (!bDisabled && Hv > 0.02f)
		{
			Stripes(X + Skew * 0.5f, Y + 4.f, Wd - Skew * 0.5f, Ht - 8.f, 0.75f, 0.16f * Hv, Accent);
			if (UTexture2D* Sheen = Ui(TEXT("sheen_diag.png")))
			{
				const float Sweep = FMath::Fmod(Time * 0.62f + Y * 0.001f, 1.55f);
				if (Sweep < 1.0f)
				{
					const float SX = X + Sweep * (Wd - 90.f);
					const float SA = 0.28f * Hv * FMath::Sin(PI * Sweep);
					Tile(Sheen, SX, Y + 2.f, 120.f, Ht - 4.f, FLinearColor(1.f * SA, 0.96f * SA, 0.88f * SA, 1.f), SE_BLEND_Additive);
				}
			}
		}

		// Top specular edge & sharp parallelogram outline
		SlashBox(X + 14.f, Y + 2.f, Wd - 22.f, 2.5f, Skew * (2.5f / FMath::Max(1.f, Ht)),
			FLinearColor(1.f, 1.f, 1.f, bDisabled ? 0.06f : (0.14f + 0.24f * Hv)),
			FLinearColor(1.f, 1.f, 1.f, 0.f));
		const FLinearColor LineCol = bDisabled
			? FLinearColor(0.32f, 0.34f, 0.42f, 0.42f)
			: FLinearColor(
				FMath::Lerp(Accent.R * 0.75f, 1.f, Hv * 0.45f),
				FMath::Lerp(Accent.G * 0.75f, 0.97f, Hv * 0.45f),
				FMath::Lerp(Accent.B * 0.75f, 0.90f, Hv * 0.45f),
				0.38f + 0.60f * Hv);
		SlashFrame(X, Y, Wd, Ht, Skew, bSelected ? 2.6f : 1.8f, LineCol);

		// Left angled spearhead accent blade
		const FLinearColor BarCol = bDisabled
			? FLinearColor(0.36f, 0.38f, 0.46f, 0.50f)
			: FLinearColor(Accent.R, Accent.G, Accent.B, 0.62f + 0.38f * Hv);
		SlashBox(X + 8.f, Y + 8.f, 9.f + 3.f * Hv, Ht - 16.f, Skew * ((Ht - 16.f) / FMath::Max(1.f, Ht)), BarCol, FLinearColor(BarCol.R * 0.7f, BarCol.G * 0.7f, BarCol.B * 0.7f, BarCol.A));

		// High-res beveled display label PNG (falls back to Text if missing)
		const float LabelX = X + Skew + 32.f;
		const float LabelCY = SubText.IsEmpty() ? (Y + Ht * 0.50f) : (Y + Ht * 0.41f);
		const float MaxLabelW = Wd - Skew - 108.f;
		if (LabelPng && Ui(LabelPng))
		{
			const float Bright = bDisabled ? 0.62f : (0.88f + 0.12f * Hv);
			DrawLabelTex(LabelPng, LabelX, LabelCY, Ht * (SubText.IsEmpty() ? 0.56f : 0.48f), MaxLabelW, 0, FLinearColor(Bright, Bright, Bright, bDisabled ? 0.78f : 1.f));
		}
		else
		{
			Text(FallbackLabel, LabelX, LabelCY, 34.f, bDisabled ? ColDim : ColText, 0, 1, 0.8f);
		}

		// Sub-caption
		if (!SubText.IsEmpty())
		{
			float SubX = LabelX + 2.f;
			const float SubY = Y + Ht - 20.f;
			if (bLockedIcon)
			{
				if (UTexture2D* Lock = Ui(TEXT("icon_lock.png")))
				{
					Tile(Lock, SubX, SubY - 9.f, 14.f, 17.f, FLinearColor(0.84f, 0.70f, 0.46f, 0.92f));
					SubX += 20.f;
				}
			}
			const FLinearColor SubCol = bDisabled
				? FLinearColor(0.76f, 0.64f, 0.45f, 0.88f)
				: FLinearColor(FMath::Lerp(0.60f, 0.88f, Hv), FMath::Lerp(0.66f, 0.92f, Hv), FMath::Lerp(0.78f, 1.f, Hv), 0.92f);
			Text(SubText, SubX, SubY, 13.5f, SubCol, 0, 1, 0.45f);
		}

		// Pulsing double-chevron indicator on right when selected
		if (!bDisabled && bSelected && Hv > 0.02f)
		{
			const float Pulse = 5.f * FMath::Sin(Time * 7.f);
			const float AX = X + Wd - 52.f + Pulse;
			const float AY = Y + Ht * 0.5f;
			const FLinearColor C1(Accent.R, Accent.G, Accent.B, 0.96f * Hv);
			const FLinearColor C2(1.f, 0.95f, 0.80f, 0.62f * Hv);
			Tri(AX, AY - 11.f, AX + 17.f, AY, AX, AY + 11.f, C1);
			Tri(AX - 14.f, AY - 8.f, AX - 1.f, AY, AX - 14.f, AY + 8.f, C2);
		}
	}

	/** Sleek full-width cinema control footer bar with styled physical keycap hints. */
	void ControlBar(const TArray<TPair<FString, FString>>& Pairs, const FString& RightTag = FString())
	{
		const float BarH = 54.f;
		const float BarY = 1080.f - BarH;
		Grad(0.f, BarY - 12.f, 1920.f, 12.f,
			FLinearColor(0.01f, 0.01f, 0.025f, 0.f), FLinearColor(0.01f, 0.01f, 0.025f, 0.f),
			FLinearColor(0.01f, 0.01f, 0.025f, 0.90f), FLinearColor(0.01f, 0.01f, 0.025f, 0.90f));
		Fill(0.f, BarY, 1920.f, BarH, FLinearColor(0.014f, 0.014f, 0.030f, 0.94f));
		Fill(0.f, BarY, 1920.f, 1.5f, FLinearColor(ColBrass.R, ColBrass.G, ColBrass.B, 0.45f));

		float CX = 44.f;
		const float CY = BarY + BarH * 0.5f;
		for (const auto& P : Pairs)
		{
			const float KW = FMath::Max(44.f, TextW(P.Key, 13.f) + 22.f);
			SlashBox(CX, CY - 13.f, KW, 26.f, 6.f, FLinearColor(0.11f, 0.12f, 0.19f, 0.96f), FLinearColor(0.055f, 0.06f, 0.10f, 0.96f));
			SlashFrame(CX, CY - 13.f, KW, 26.f, 6.f, 1.3f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.55f));
			Text(P.Key, CX + KW * 0.5f + 3.f, CY, 13.f, ColGold, 1, 1, 0.f);
			CX += KW + 12.f;
			Text(P.Value, CX, CY, 14.5f, FLinearColor(0.76f, 0.80f, 0.90f, 0.95f), 0, 1, 0.4f);
			CX += TextW(P.Value, 14.5f) + 34.f;
		}
		if (!RightTag.IsEmpty())
		{
			Text(RightTag, 1882.f, CY, 13.5f, FLinearColor(0.56f, 0.60f, 0.72f, 0.92f), 2, 1, 0.4f);
		}
	}

	/** Kinetic background watermark ticker scrolling smoothly behind front-end chrome. */
	void KineticTicker(float Y, const FString& Phrase, float Speed, float Alpha, const FLinearColor& Col, float Hpx = 96.f)
	{
		if (Alpha <= 0.002f) return;
		const float Period = FMath::Max(420.f, TextW(Phrase, Hpx) + 90.f);
		const float Off = FMath::Fmod(Time * Speed, Period);
		for (float X = -Off - Period; X < 1920.f + Period; X += Period)
		{
			Text(Phrase, X, Y, Hpx, FLinearColor(Col.R, Col.G, Col.B, Alpha), 0, 1, 0.f);
		}
	}

	/** Fast cinematic slash reveal when switching front-end screens. */
	void ScreenEntranceWipe(float StateTime)
	{
		if (StateTime >= 0.24f) return;
		const float T01 = FMath::Clamp(StateTime / 0.24f, 0.f, 1.f);
		const float E = 1.f - FMath::Pow(1.f - T01, 3.f);
		const float A = (1.f - E) * 0.72f;
		Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.01f, 0.008f, 0.022f, A));
		const float BarX = FMath::Lerp(-280.f, 2100.f, E);
		const float FA = (1.f - T01) * 0.42f;
		SlashBox(BarX, 0.f, 180.f, 1080.f, 220.f, FLinearColor(ColGold.R * FA, ColGold.G * FA, ColGold.B * FA, 1.f),
			FLinearColor(ColEmber.R * FA, ColEmber.G * FA, ColEmber.B * FA, 1.f), SE_BLEND_Additive);
	}
};

// =====================================================================================================================
// Main Menu (Live 3D Multi-Scene Storyline Diorama + Editorial Minimalist Title UI)
// =====================================================================================================================

void ADreamAshHUD::DrawMainMenu(FDrawCtx& UI)
{
	ADreamAshGameMode* GM = UI.GM;
	const float Time = UI.Time;
	const float Age = FMath::Max(0.f, GM->StateTime);
	const bool bLive3D = GM->IsMenuDioramaActive();
	ADreamAshMenuDioramaActor* Diorama = GM->GetMenuDiorama();

	// Only draw the static 2D fallback background if running headless/without the live 3D diorama
	if (!bLive3D)
	{
		if (UTexture2D* Bg = UI.Ui(TEXT("main_menu_bg.png")))
		{
			UI.Tile(Bg, 0.f, 0.f, 1920.f, 1080.f);
		}
		else
		{
			UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.016f, 0.016f, 0.032f, 1.f));
		}
	}

	// Smooth cinema crossfade veil between live 3D scenes (sits behind title art & buttons so UI never blinks!)
	if (Diorama)
	{
		const float FadeA = Diorama->GetTransitionFadeAlpha();
		if (FadeA > 0.002f)
		{
			UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.007f, 0.006f, 0.015f, FadeA));
		}
	}

	const int32 SceneIdx = Diorama ? Diorama->GetActiveSceneIndex() : 0;
	const FLinearColor SceneAcc = ADreamAshMenuDioramaActor::GetSceneAccentColor(SceneIdx);

	// Airy, unobtrusive left-edge & bottom atmospheric gradient so the live 3D room and characters own the screen
	UI.QuadGrad(
		FVector2D(0.f, 0.f), FVector2D(540.f, 0.f), FVector2D(490.f, 1080.f), FVector2D(0.f, 1080.f),
		FLinearColor(0.008f, 0.008f, 0.018f, 0.68f), FLinearColor(0.008f, 0.008f, 0.018f, 0.f),
		FLinearColor(0.008f, 0.008f, 0.018f, 0.f),   FLinearColor(0.008f, 0.008f, 0.018f, 0.74f));
	UI.Grad(0.f, 956.f, 1920.f, 124.f,
		FLinearColor(0.006f, 0.006f, 0.014f, 0.f),   FLinearColor(0.006f, 0.006f, 0.014f, 0.f),
		FLinearColor(0.006f, 0.006f, 0.014f, 0.62f), FLinearColor(0.006f, 0.006f, 0.014f, 0.70f));

	// Sleek architectural serif & crimson-eclipse title wordmark (with soft dark feather halo so it pops over moonlit glass & dawn skies too!)
	if (UTexture2D* Shadow = UI.Ui(TEXT("shadow.png")))
	{
		UI.Tile(Shadow, 36.f, 38.f, 590.f, 196.f, FLinearColor(0.004f, 0.004f, 0.012f, 0.66f));
	}
	UI.Glow(316.f, 134.f, 420.f, 130.f, FLinearColor(SceneAcc.R, SceneAcc.G, SceneAcc.B, 0.11f + 0.025f * FMath::Sin(Time * 1.1f)));
	if (UTexture2D* Logo = UI.Ui(TEXT("logo_dreamash.png")))
	{
		const float LW = 492.f;
		const float LH = LW * (float(Logo->GetSizeY()) / FMath::Max(1.f, float(Logo->GetSizeX())));
		UI.Tile(Logo, 84.f, 82.f, LW, LH);
	}
	else
	{
		UI.Text(TEXT("DREAM   ASH"), 96.f, 134.f, 48.f, ColText, 0, 1, 1.0f);
	}
	// Minimalist tapered hairline beneath title emblem
	UI.Grad(96.f, 198.f, 340.f, 1.5f,
		FLinearColor(SceneAcc.R, SceneAcc.G, SceneAcc.B, 0.62f),
		FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.f),
		FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.f),
		FLinearColor(SceneAcc.R, SceneAcc.G, SceneAcc.B, 0.62f));

	// Editorial frosted-glass menu items (preserves DreamAshUI::MainMenuButton(0..3) hit-testing rects!)
	struct FMenuRowDef { const TCHAR* Title; const TCHAR* Sub; FLinearColor Accent; };
	const FMenuRowDef Rows[4] = {
		{ TEXT("PLAY LOCAL"),  TEXT("VERSUS  ·  CPU  ·  TRAINING LAB"), SceneAcc },
		{ TEXT("PLAY ONLINE"), TEXT("ROLLBACK NETPLAY  ·  SOON"),       FLinearColor(0.50f, 0.54f, 0.62f, 1.f) },
		{ TEXT("SETTINGS"),    TEXT("AUDIO  ·  DISPLAY  ·  CONTROLS"),  ColGold },
		{ TEXT("EXIT"),        TEXT("QUIT TO DESKTOP"),                 ColRed },
	};

	for (int32 i = 0; i < 4; ++i)
	{
		const DreamAshUI::FRect HitR = DreamAshUI::MainMenuButton(i);
		const float Delay = i * 0.045f;
		const float Ent = FMath::Clamp((Age - Delay) / 0.22f, 0.f, 1.f);
		const float Ease = 1.f - FMath::Pow(1.f - Ent, 3.f);

		const bool bDisabled = (i == 1);
		const bool bSelected = (GM->MainMenuIndex == i) && !bDisabled;
		const float Hv = bDisabled ? 0.f : HoverMainAnim[i];
		const FLinearColor Acc = Rows[i].Accent;

		const float X = HitR.X - (1.f - Ease) * 56.f + Hv * 12.f;
		const float Y = HitR.Y + 6.f;
		const float W = 396.f + Hv * 18.f;
		const float H = 74.f;

		if (Hv > 0.02f)
		{
			UI.Glow(X + W * 0.38f, Y + H * 0.5f, W * 0.56f, H * 0.90f, FLinearColor(Acc.R, Acc.G, Acc.B, 0.16f * Hv));
		}

		// Frosted dark glass backing tapering softly on the right so it blends into the live 3D room
		const float BgAlphaL = bDisabled ? 0.44f : FMath::Lerp(0.62f, 0.84f, Hv);
		const float BgAlphaR = bDisabled ? 0.14f : FMath::Lerp(0.24f, 0.44f, Hv);
		UI.QuadGrad(
			FVector2D(X, Y), FVector2D(X + W, Y), FVector2D(X + W - 10.f, Y + H), FVector2D(X - 10.f, Y + H),
			FLinearColor(0.016f + Acc.R * 0.05f * Hv, 0.017f + Acc.G * 0.05f * Hv, 0.030f + Acc.B * 0.05f * Hv, BgAlphaL),
			FLinearColor(0.012f, 0.013f, 0.024f, BgAlphaR),
			FLinearColor(0.010f, 0.011f, 0.020f, BgAlphaR),
			FLinearColor(0.012f, 0.013f, 0.024f, BgAlphaL * 0.95f));

		// Crisp hairline top/bottom border on active item
		if (Hv > 0.02f)
		{
			UI.Grad(X, Y, W * 0.88f, 1.4f,
				FLinearColor(Acc.R, Acc.G, Acc.B, 0.72f * Hv), FLinearColor(Acc.R, Acc.G, Acc.B, 0.f),
				FLinearColor(Acc.R, Acc.G, Acc.B, 0.f),        FLinearColor(Acc.R, Acc.G, Acc.B, 0.72f * Hv));
			UI.Grad(X - 10.f, Y + H - 1.4f, W * 0.78f, 1.4f,
				FLinearColor(Acc.R, Acc.G, Acc.B, 0.45f * Hv), FLinearColor(Acc.R, Acc.G, Acc.B, 0.f),
				FLinearColor(Acc.R, Acc.G, Acc.B, 0.f),        FLinearColor(Acc.R, Acc.G, Acc.B, 0.45f * Hv));
		}

		// Razor left accent spine
		const float BarW = bDisabled ? 2.5f : FMath::Lerp(3.f, 5.5f, Hv);
		const FLinearColor BarCol = bDisabled
			? FLinearColor(0.42f, 0.44f, 0.52f, 0.35f)
			: FLinearColor(Acc.R, Acc.G, Acc.B, FMath::Lerp(0.42f, 0.98f, Hv));
		UI.SlashBox(X, Y + 6.f, BarW, H - 12.f, 8.f, BarCol, BarCol);

		// Clean tracked typography (zero WordArt PNGs!)
		const FLinearColor TitleCol = bDisabled
			? FLinearColor(0.54f, 0.57f, 0.65f, 0.56f)
			: FLinearColor(FMath::Lerp(0.86f, 1.0f, Hv), FMath::Lerp(0.88f, 0.99f, Hv), FMath::Lerp(0.94f, 0.98f, Hv), FMath::Lerp(0.84f, 1.0f, Hv));
		UI.Text(Rows[i].Title, X + 24.f, Y + 26.f, 25.f, TitleCol, 0, 1, 0.7f);

		const FLinearColor SubCol = bDisabled
			? FLinearColor(0.48f, 0.50f, 0.58f, 0.48f)
			: FLinearColor(FMath::Lerp(0.58f, 0.84f, Hv), FMath::Lerp(0.62f, 0.88f, Hv), FMath::Lerp(0.72f, 0.96f, Hv), FMath::Lerp(0.68f, 0.94f, Hv));
		UI.Text(Rows[i].Sub, X + 25.f, Y + 53.f, 12.5f, SubCol, 0, 1, 0.45f);

		if (bSelected && Hv > 0.05f)
		{
			const float Pulse = 3.5f * FMath::Sin(Time * 5.2f);
			UI.Diamond(X + W - 28.f + Pulse, Y + H * 0.5f, 5.f * Hv, FLinearColor(Acc.R, Acc.G, Acc.B, 0.92f * Hv));
		}
	}

	// Chill bottom-right storyline scene vignette card (with live progress bar & click/Tab/RB scene skip)
	if (Diorama)
	{
		const DreamAshUI::FRect Pill = DreamAshUI::MainMenuScenePill();
		const float PillHv = GM->bHoverMenuScenePill ? 1.f : 0.f;
		UI.Fill(Pill.X, Pill.Y, Pill.W, Pill.H, FLinearColor(0.010f, 0.011f, 0.022f, 0.64f + 0.14f * PillHv));
		UI.Fill(Pill.X, Pill.Y, 3.f, Pill.H, FLinearColor(SceneAcc.R, SceneAcc.G, SceneAcc.B, 0.88f));

		const FString Header = FString::Printf(TEXT("%02d / %02d   ·   %s"),
			SceneIdx + 1, ADreamAshMenuDioramaActor::NumScenes,
			ADreamAshMenuDioramaActor::GetSceneTitle(SceneIdx));
		UI.Text(Header, Pill.X + 16.f, Pill.Y + 19.f, 13.f,
			FLinearColor(0.95f, 0.94f, 0.98f, 0.95f), 0, 1, 0.5f);

		UI.Text(TEXT("[TAB / RB] NEXT"), Pill.X + Pill.W - 14.f, Pill.Y + 19.f, 11.f,
			GM->bHoverMenuScenePill ? ColGold : FLinearColor(0.68f, 0.72f, 0.82f, 0.84f), 2, 1, 0.4f);

		UI.Text(ADreamAshMenuDioramaActor::GetSceneCaption(SceneIdx), Pill.X + 16.f, Pill.Y + 42.f, 12.f,
			FLinearColor(0.78f, 0.82f, 0.90f, 0.90f), 0, 1, 0.45f);

		// Subtle scene timer progress hairline along bottom edge of card
		const float Prog = Diorama->GetSceneProgress01();
		UI.Fill(Pill.X + 3.f, Pill.Y + Pill.H - 2.f, (Pill.W - 3.f) * Prog, 2.f,
			FLinearColor(SceneAcc.R, SceneAcc.G, SceneAcc.B, 0.78f));
	}

	// Minimalist floating bottom-left prompt row aligned cleanly with the scene card baseline
	UI.Text(TEXT("W / S · D-PAD  NAVIGATE      ENTER / A  CONFIRM      TAB / RB  SWITCH SCENE"),
		96.f, 1022.f, 12.5f, FLinearColor(0.74f, 0.78f, 0.88f, 0.82f), 0, 1, 0.5f);

	UI.ScreenEntranceWipe(Age);
}

// =====================================================================================================================
// Quit Confirmation (Chamfered Obsidian & Crimson Seal Modal)
// =====================================================================================================================

void ADreamAshHUD::DrawConfirmQuit(FDrawCtx& UI)
{
	ADreamAshGameMode* GM = UI.GM;
	const float Time = UI.Time;
	const float Age = FMath::Max(0.f, GM->StateTime);

	DrawMainMenu(UI);

	UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.006f, 0.006f, 0.018f, 0.78f));
	UI.Glow(960.f, 540.f, 700.f, 440.f, FLinearColor(0.95f, 0.22f, 0.14f, 0.16f + 0.04f * FMath::Sin(Time * 2.4f)));
	UI.Tile(UI.Ui(TEXT("vignette.png")), 0.f, 0.f, 1920.f, 1080.f, FLinearColor(1.f, 1.f, 1.f, 0.90f));
	UI.Scanlines(0.06f);

	const DreamAshUI::FRect P = DreamAshUI::QuitConfirmPanel();
	const float Ease = 1.f - FMath::Pow(1.f - FMath::Clamp(Age / 0.18f, 0.f, 1.f), 3.f);
	const float Rise = (1.f - Ease) * 26.f;

	// Chamfered obsidian seal panel with filigree brass corners
	UI.BevelPanel(P.X, P.Y + Rise, P.W, P.H, 22.f,
		FLinearColor(0.055f, 0.045f, 0.088f, 0.97f),
		FLinearColor(0.018f, 0.016f, 0.036f, 0.98f),
		FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.72f),
		ColEmber, true);
	// Kinetic crimson caution stripe along top trim
	UI.Stripes(P.X + 24.f, P.Y + Rise + 5.f, P.W - 48.f, 16.f, 0.45f, 0.24f, ColRed);

	// Rotating diamond crest medallion
	UI.Diamond(P.CX(), P.Y + Rise + 74.f, 48.f, FLinearColor(0.025f, 0.022f, 0.048f, 0.98f));
	if (UTexture2D* DF = UI.Ui(TEXT("diamond_frame.png")))
	{
		UI.Tile(DF, P.CX() - 52.f, P.Y + Rise + 22.f, 104.f, 104.f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.92f));
	}
	if (UTexture2D* Crest = UI.Ui(TEXT("crest.png")))
	{
		UI.Tile(Crest, P.CX() - 32.f, P.Y + Rise + 42.f, 64.f, 64.f, FLinearColor(1.f, 0.88f, 0.66f, 1.f),
			SE_BLEND_Translucent, FVector2D(0.f, 0.f), FVector2D(1.f, 1.f), Time * 14.f, FVector2D(0.5f, 0.5f));
	}

	// Custom display title + ornate rule + clean message
	UI.DrawLabelTex(TEXT("hdr_quit.png"), P.CX(), P.Y + Rise + 158.f, 54.f, P.W - 80.f, 1);
	UI.OrnateRule(P.CX(), P.Y + Rise + 196.f, 290.f, ColBrass);
	UI.Text(TEXT("Return to the desktop? Any local match in progress will end."),
		P.CX(), P.Y + Rise + 230.f, 18.f, FLinearColor(0.84f, 0.88f, 0.96f, 0.96f), 1, 1, 0.5f);

	// Two angled blade buttons: RETURN (cyan) & QUIT GAME (crimson)
	const TCHAR* Pngs[2] = { TEXT("btn_cancel.png"), TEXT("btn_quit.png") };
	const TCHAR* Falls[2] = { TEXT("RETURN"), TEXT("QUIT GAME") };
	for (int32 i = 0; i < 2; ++i)
	{
		DreamAshUI::FRect B = DreamAshUI::QuitConfirmButton(i);
		B.Y += Rise;
		const bool bSel = (GM->QuitConfirmIndex == i);
		const FLinearColor Accent = (i == 0) ? ColCyan : ColRed;
		UI.BladeButton(B, 14.f, HoverQuitAnim[i], bSel, false, Accent, Pngs[i], Falls[i], FString(), false, false, false);
	}

	UI.Text(TEXT("LEFT / RIGHT  |  D-PAD: CHOOSE        ENTER / A: CONFIRM        ESC / B: RETURN"),
		P.CX(), P.Y + Rise + P.H - 34.f, 13.5f, FLinearColor(0.62f, 0.67f, 0.78f, 0.94f), 1, 1, 0.4f);
}

// =====================================================================================================================
// Settings & Keybindings Screen (Audio, Display, Match Rules, Interactive Keyboard & Controller Remapping)
// =====================================================================================================================

void ADreamAshHUD::DrawSettings(FDrawCtx& UI)
{
	ADreamAshGameMode* GM = UI.GM;
	const float Time = UI.Time;
	const float Age = FMath::Max(0.f, GM->StateTime);

	// Atmospheric backdrop (lets the live 3D Main Menu diorama shine softly behind Settings when opened from title!)
	if (!GM->IsMenuDioramaActive())
	{
		UTexture2D* Bg = UI.Ui(TEXT("character_select_bg.png"));
		if (Bg) UI.Tile(Bg, 0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.32f, 0.32f, 0.44f, 1.f));
		else UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.015f, 0.016f, 0.034f, 1.f));
	}
	UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.010f, 0.012f, 0.028f, GM->IsMenuDioramaActive() ? 0.56f : 0.64f));
	UI.Glow(240.f, 520.f, 620.f, 680.f, FLinearColor(0.10f, 0.64f, 0.94f, 0.14f + 0.03f * FMath::Sin(Time * 1.4f)));
	UI.Glow(1680.f, 520.f, 620.f, 680.f, FLinearColor(0.96f, 0.56f, 0.16f, 0.14f + 0.03f * FMath::Sin(Time * 1.4f + 2.f)));
	UI.KineticTicker(520.f, TEXT("SYSTEM SETTINGS   //   KEYBINDINGS   //   DREAMASH   //   "), 24.f, 0.030f, ColGold, 124.f);
	UI.Tile(UI.Ui(TEXT("vignette.png")), 0.f, 0.f, 1920.f, 1080.f, FLinearColor(1.f, 1.f, 1.f, 0.90f));
	UI.Scanlines(0.050f);
	UI.Embers(20, 0.92f, 180.f);

	// Top Header Plate + Back button
	UI.Grad(0.f, 0.f, 1920.f, 134.f,
		FLinearColor(0.010f, 0.010f, 0.026f, 0.88f), FLinearColor(0.010f, 0.010f, 0.026f, 0.88f),
		FLinearColor(0.010f, 0.010f, 0.026f, 0.f), FLinearColor(0.010f, 0.010f, 0.026f, 0.f));
	UI.DrawLabelTex(TEXT("hdr_settings.png"), 960.f, 56.f, 68.f, 520.f, 1);
	UI.OrnateRule(960.f, 104.f, 440.f, ColGold);
	UI.BackButtonTopLeft(HoverTopBackAnim);

	// Top Tabs: GAME SETTINGS | KEYBINDINGS with Q/LB and E/RB flank badges
	{
		UI.SlashBox(504.f, 145.f, 62.f, 28.f, 6.f, FLinearColor(0.10f, 0.11f, 0.18f, 0.95f), FLinearColor(0.05f, 0.055f, 0.09f, 0.95f));
		UI.SlashFrame(504.f, 145.f, 62.f, 28.f, 6.f, 1.3f, FLinearColor(ColBrass.R, ColBrass.G, ColBrass.B, 0.65f));
		UI.Text(TEXT("Q / LB"), 538.f, 159.f, 12.f, ColGold, 1, 1, 0.f);

		UI.SlashBox(1356.f, 145.f, 62.f, 28.f, 6.f, FLinearColor(0.10f, 0.11f, 0.18f, 0.95f), FLinearColor(0.05f, 0.055f, 0.09f, 0.95f));
		UI.SlashFrame(1356.f, 145.f, 62.f, 28.f, 6.f, 1.3f, FLinearColor(ColBrass.R, ColBrass.G, ColBrass.B, 0.65f));
		UI.Text(TEXT("E / RB"), 1390.f, 159.f, 12.f, ColGold, 1, 1, 0.f);

		static const TCHAR* TabNames[2] = { TEXT("GAME SETTINGS"), TEXT("KEYBINDINGS") };
		for (int32 t = 0; t < 2; ++t)
		{
			const DreamAshUI::FRect R = DreamAshUI::SettingsTabButton(t);
			const bool bSel = (GM->SettingsTab == t);
			const bool bHov = (GM->HoverSettingsTab == t);
			const FLinearColor Acc = (t == 0) ? ColCyan : ColGold;
			if (bSel)
			{
				UI.Glow(R.CX(), R.CY(), R.W * 0.62f, R.H * 1.1f, FLinearColor(Acc.R, Acc.G, Acc.B, 0.28f));
				UI.SlashBox(R.X, R.Y, R.W, R.H, 14.f, Acc, FLinearColor(Acc.R * 0.68f, Acc.G * 0.68f, Acc.B * 0.68f, 0.98f));
				UI.SlashFrame(R.X, R.Y, R.W, R.H, 14.f, 2.2f, FLinearColor(1.f, 0.98f, 0.90f, 0.90f));
				UI.Text(TabNames[t], R.CX() + 7.f, R.CY(), 21.f, ColInk, 1, 1, 0.f);
			}
			else
			{
				const float Lift = bHov ? 0.055f : 0.f;
				UI.SlashBox(R.X, R.Y, R.W, R.H, 14.f,
					FLinearColor(0.048f + Lift, 0.052f + Lift, 0.092f + Lift, 0.94f),
					FLinearColor(0.020f, 0.022f, 0.044f, 0.96f));
				UI.SlashFrame(R.X, R.Y, R.W, R.H, 14.f, 1.8f, FLinearColor(Acc.R, Acc.G, Acc.B, bHov ? 0.85f : 0.42f));
				UI.Text(TabNames[t], R.CX() + 7.f, R.CY(), 20.f, bHov ? ColText : FLinearColor(0.76f, 0.80f, 0.90f, 0.95f), 1, 1, 0.4f);
			}
		}
	}

	const DreamAshUI::FRect PanelR = DreamAshUI::SettingsPanel(GM->SettingsTab);
	const FLinearColor TabAccent = (GM->SettingsTab == 0) ? ColCyan : ColGold;
	UI.BevelPanel(PanelR.X, PanelR.Y, PanelR.W, PanelR.H, 20.f,
		FLinearColor(0.042f, 0.044f, 0.082f, 0.95f),
		FLinearColor(0.015f, 0.016f, 0.032f, 0.98f),
		FLinearColor(TabAccent.R, TabAccent.G, TabAccent.B, 0.72f),
		TabAccent, true);

	if (GM->SettingsTab == 0)
	{
		// ---------------- Tab 0: Game Settings ----------------
		struct FSetDef { const TCHAR* Name; const TCHAR* Desc; bool bVolume; };
		const FSetDef Rows[8] = {
			{ TEXT("MASTER VOLUME"),     TEXT("OVERALL AUDIO OUTPUT LEVEL"),                  true  },
			{ TEXT("SFX VOLUME"),        TEXT("COMBAT HITS, BLOCKS, AND MENU EFFECTS"),       true  },
			{ TEXT("ANNOUNCER VOICE"),   TEXT("MATCH INTRO, ROUND CALLS, AND VICTORY VOICE"), true  },
			{ TEXT("DISPLAY MODE"),      TEXT("WINDOWED, BORDERLESS FULLSCREEN, OR EXCLUSIVE"), false },
			{ TEXT("RESOLUTION"),        TEXT("GAME VIEWPORT RESOLUTION"),                    false },
			{ TEXT("ROUND TIMER"),       TEXT("LOCAL VERSUS ROUND CLOCK DURATION"),           false },
			{ TEXT("HITBOX OVERLAY"),    TEXT("SHOW FRAME DATA AND HITBOXES BY DEFAULT"),     false },
			{ TEXT("RESET ALL SETTINGS"),TEXT("RESTORE DEFAULT AUDIO, DISPLAY, AND KEYBINDINGS"), false },
		};

		for (int32 r = 0; r < 8; ++r)
		{
			const DreamAshUI::FRect R = DreamAshUI::SettingsRow(r);
			const bool bSel = (GM->SettingsRowIndex == r);
			const float Hv = HoverSettingsAnim[r];
			const bool bDanger = (r == 7);
			const FLinearColor RowAcc = bDanger ? ColEmber : (r < 3 ? ColGold : ColCyan);

			if (Hv > 0.02f)
			{
				UI.Glow(R.CX(), R.CY(), R.W * 0.54f, R.H * 0.92f, FLinearColor(RowAcc.R, RowAcc.G, RowAcc.B, 0.14f * Hv));
			}
			UI.SlashBox(R.X, R.Y, R.W, R.H, 12.f,
				FLinearColor(
					FMath::Lerp(0.032f, 0.068f + RowAcc.R * 0.08f, Hv),
					FMath::Lerp(0.035f, 0.070f + RowAcc.G * 0.08f, Hv),
					FMath::Lerp(0.065f, 0.110f + RowAcc.B * 0.08f, Hv),
					0.94f),
				FLinearColor(0.014f, 0.016f, 0.032f, 0.96f));
			if (Hv > 0.02f)
			{
				UI.Stripes(R.X + 14.f, R.Y + 4.f, R.W - 28.f, R.H - 8.f, 0.65f, 0.10f * Hv, RowAcc);
			}
			UI.SlashFrame(R.X, R.Y, R.W, R.H, 12.f, bSel ? 2.2f : 1.4f,
				FLinearColor(RowAcc.R, RowAcc.G, RowAcc.B, 0.28f + 0.68f * Hv));
			UI.SlashBox(R.X + 8.f, R.Y + 10.f, 7.f + 3.f * Hv, R.H - 20.f, 8.f,
				FLinearColor(RowAcc.R, RowAcc.G, RowAcc.B, 0.55f + 0.45f * Hv),
				FLinearColor(RowAcc.R * 0.6f, RowAcc.G * 0.6f, RowAcc.B * 0.6f, 0.95f));

			UI.Text(Rows[r].Name, R.X + 38.f, R.Y + 26.f, 22.f, bSel ? FLinearColor::White : FLinearColor(0.88f, 0.91f, 0.97f, 0.96f), 0, 1, 0.55f);
			UI.Text(Rows[r].Desc, R.X + 38.f, R.Y + 53.f, 12.5f, FLinearColor(0.60f + 0.16f * Hv, 0.66f + 0.14f * Hv, 0.78f, 0.92f), 0, 1, 0.3f);

			if (r == 7)
			{
				// Action badge on right for Reset All
				const float BX = R.X + R.W - 280.f;
				UI.SlashBox(BX, R.Y + 14.f, 240.f, R.H - 28.f, 10.f,
					bSel ? ColEmber : FLinearColor(0.16f, 0.07f, 0.07f, 0.95f),
					bSel ? FLinearColor(0.68f, 0.22f, 0.08f, 0.98f) : FLinearColor(0.08f, 0.03f, 0.04f, 0.96f));
				UI.SlashFrame(BX, R.Y + 14.f, 240.f, R.H - 28.f, 10.f, 1.6f, FLinearColor(ColEmber.R, ColEmber.G, ColEmber.B, 0.65f + 0.35f * Hv));
				UI.Text(TEXT("RESTORE DEFAULTS"), BX + 125.f, R.CY(), 16.f, bSel ? ColInk : FLinearColor(1.f, 0.86f, 0.76f, 0.96f), 1, 1, 0.f);
				continue;
			}

			// Left / Right step arrows
			const DreamAshUI::FRect LA = DreamAshUI::SettingsRowLeftArrow(R);
			const DreamAshUI::FRect RA = DreamAshUI::SettingsRowRightArrow(R);
			UI.SlashBox(LA.X, LA.Y, LA.W, LA.H, 7.f, FLinearColor(0.09f + 0.06f * Hv, 0.10f + 0.06f * Hv, 0.16f + 0.06f * Hv, 0.95f), FLinearColor(0.04f, 0.045f, 0.08f, 0.96f));
			UI.SlashFrame(LA.X, LA.Y, LA.W, LA.H, 7.f, 1.5f, FLinearColor(RowAcc.R, RowAcc.G, RowAcc.B, 0.45f + 0.50f * Hv));
			UI.Tri(LA.CX() + 8.f, LA.CY() - 8.f, LA.CX() - 4.f, LA.CY(), LA.CX() + 8.f, LA.CY() + 8.f, bSel ? RowAcc : ColText);

			UI.SlashBox(RA.X, RA.Y, RA.W, RA.H, 7.f, FLinearColor(0.09f + 0.06f * Hv, 0.10f + 0.06f * Hv, 0.16f + 0.06f * Hv, 0.95f), FLinearColor(0.04f, 0.045f, 0.08f, 0.96f));
			UI.SlashFrame(RA.X, RA.Y, RA.W, RA.H, 7.f, 1.5f, FLinearColor(RowAcc.R, RowAcc.G, RowAcc.B, 0.45f + 0.50f * Hv));
			UI.Tri(RA.CX() - 2.f, RA.CY() - 8.f, RA.CX() + 10.f, RA.CY(), RA.CX() - 2.f, RA.CY() + 8.f, bSel ? RowAcc : ColText);

			const float MidX = LA.X + LA.W + 14.f;
			const float MidW = RA.X - MidX - 10.f;

			if (Rows[r].bVolume)
			{
				const int32 Vol = (r == 0) ? GM->Settings.MasterVolume : ((r == 1) ? GM->Settings.SfxVolume : GM->Settings.VoiceVolume);
				const int32 Lit = Vol / 10;
				const float BarW = 19.f;
				const float BarGap = 5.f;
				const float BarStart = MidX + 6.f;
				for (int32 k = 0; k < 10; ++k)
				{
					const float BX = BarStart + k * (BarW + BarGap);
					const bool bOn = (k < Lit);
					if (bOn)
					{
						UI.SlashBox(BX, R.CY() - 12.f, BarW, 24.f, 5.f, RowAcc, FLinearColor(RowAcc.R * 0.65f, RowAcc.G * 0.65f, RowAcc.B * 0.65f, 0.98f));
						UI.Fill(BX + 4.f, R.CY() - 11.f, BarW - 3.f, 4.f, FLinearColor(1.f, 1.f, 1.f, 0.35f));
					}
					else
					{
						UI.SlashBox(BX, R.CY() - 12.f, BarW, 24.f, 5.f, FLinearColor(0.08f, 0.09f, 0.14f, 0.95f), FLinearColor(0.04f, 0.045f, 0.08f, 0.95f));
					}
				}
				UI.Text(FString::Printf(TEXT("%d%%"), Vol), MidX + MidW - 6.f, R.CY(), 19.f, bSel ? ColGold : ColText, 2, 1, 0.5f);
			}
			else
			{
				FString ValStr;
				FLinearColor ValCol = ColText;
				if (r == 3) ValStr = FDreamAshSettings::WindowModeLabel(GM->Settings.WindowMode);
				else if (r == 4) ValStr = FDreamAshSettings::ResolutionLabel(GM->Settings.ResolutionIndex);
				else if (r == 5) ValStr = FDreamAshSettings::RoundTimerLabel(GM->Settings.RoundTimerMode);
				else if (r == 6) { ValStr = GM->Settings.bDefaultHitboxes ? TEXT("ON") : TEXT("OFF"); ValCol = GM->Settings.bDefaultHitboxes ? ColGreen : ColDim; }

				UI.SlashBox(MidX, R.Y + 13.f, MidW, R.H - 26.f, 7.f, FLinearColor(0.020f, 0.022f, 0.042f, 0.96f), FLinearColor(0.012f, 0.014f, 0.028f, 0.98f));
				UI.SlashFrame(MidX, R.Y + 13.f, MidW, R.H - 26.f, 7.f, 1.3f, FLinearColor(RowAcc.R, RowAcc.G, RowAcc.B, 0.32f + 0.42f * Hv));
				UI.Text(ValStr, MidX + MidW * 0.5f + 3.f, R.CY(), 19.f, bSel ? ColGold : ValCol, 1, 1, 0.4f);
			}
		}
	}
	else
	{
		// ---------------- Tab 1: Keybindings ----------------
		static const TCHAR* SubNames[3] = { TEXT("KEYBOARD  (P1)"), TEXT("CONTROLLER"), TEXT("RESET DEFAULTS") };
		for (int32 s = 0; s < 3; ++s)
		{
			const DreamAshUI::FRect R = DreamAshUI::KeybindSubTab(s);
			const bool bSel = (s < 2 && GM->KeybindDeviceTab == s);
			const bool bHov = (GM->HoverKeybindSubTab == s);
			const FLinearColor Acc = (s == 0) ? ColCyan : ((s == 1) ? ColGold : ColEmber);
			if (bSel)
			{
				UI.Glow(R.CX(), R.CY(), R.W * 0.60f, R.H * 1.0f, FLinearColor(Acc.R, Acc.G, Acc.B, 0.25f));
				UI.SlashBox(R.X, R.Y, R.W, R.H, 10.f, Acc, FLinearColor(Acc.R * 0.68f, Acc.G * 0.68f, Acc.B * 0.68f, 0.98f));
				UI.SlashFrame(R.X, R.Y, R.W, R.H, 10.f, 2.f, FLinearColor(1.f, 0.98f, 0.90f, 0.85f));
				UI.Text(SubNames[s], R.CX() + 5.f, R.CY(), 17.5f, ColInk, 1, 1, 0.f);
			}
			else
			{
				const float Lift = bHov ? 0.06f : 0.f;
				UI.SlashBox(R.X, R.Y, R.W, R.H, 10.f,
					FLinearColor(0.055f + Lift, 0.058f + Lift, 0.10f + Lift, 0.94f),
					FLinearColor(0.022f, 0.024f, 0.048f, 0.96f));
				UI.SlashFrame(R.X, R.Y, R.W, R.H, 10.f, 1.6f, FLinearColor(Acc.R, Acc.G, Acc.B, bHov ? 0.92f : 0.48f));
				UI.Text(SubNames[s], R.CX() + 5.f, R.CY(), 16.5f, bHov ? FLinearColor::White : FLinearColor(0.82f, 0.86f, 0.94f, 0.95f), 1, 1, 0.35f);
			}
		}

		const bool bGp = (GM->KeybindDeviceTab == 1);
		const int32 Count = bGp ? FDreamAshSettings::NumGpActions : FDreamAshSettings::NumKbActions;
		const FLinearColor DevAcc = bGp ? ColGold : ColCyan;

		for (int32 i = 0; i < Count; ++i)
		{
			const DreamAshUI::FRect R = DreamAshUI::KeybindRow(i, bGp);
			const bool bSel = (GM->KeybindRowIndex == i);
			const bool bListening = (GM->bListeningForBind && bSel);
			const float Hv = HoverKeybindAnim[i];
			const float Pulse = 0.55f + 0.45f * FMath::Sin(Time * 9.f);
			const FLinearColor Acc = bListening ? ColGold : DevAcc;

			if (bListening || Hv > 0.04f)
			{
				UI.Glow(R.CX(), R.CY(), R.W * 0.54f, R.H * 0.95f, FLinearColor(Acc.R, Acc.G, Acc.B, bListening ? (0.28f + 0.12f * Pulse) : (0.14f * Hv)));
			}
			UI.SlashBox(R.X, R.Y, R.W, R.H, 10.f,
				bListening
					? FLinearColor(0.22f + 0.08f * Pulse, 0.16f + 0.06f * Pulse, 0.05f, 0.97f)
					: FLinearColor(
						FMath::Lerp(0.032f, 0.065f + Acc.R * 0.08f, Hv),
						FMath::Lerp(0.036f, 0.068f + Acc.G * 0.08f, Hv),
						FMath::Lerp(0.066f, 0.105f + Acc.B * 0.08f, Hv),
						0.94f),
				FLinearColor(0.015f, 0.017f, 0.034f, 0.97f));
			UI.SlashFrame(R.X, R.Y, R.W, R.H, 10.f, bListening ? 2.8f : (bSel ? 2.2f : 1.4f),
				FLinearColor(Acc.R, Acc.G, Acc.B, bListening ? 1.f : (0.28f + 0.68f * Hv)));
			UI.SlashBox(R.X + 7.f, R.Y + 9.f, 7.f, R.H - 18.f, 7.f,
				FLinearColor(Acc.R, Acc.G, Acc.B, 0.55f + 0.45f * Hv),
				FLinearColor(Acc.R * 0.6f, Acc.G * 0.6f, Acc.B * 0.6f, 0.95f));

			const TCHAR* ActionName = bGp ? FDreamAshSettings::GpActionLabel(i) : FDreamAshSettings::KbActionLabel(i);
			UI.Text(ActionName, R.X + 34.f, R.CY(), 18.5f, bSel ? FLinearColor::White : FLinearColor(0.86f, 0.90f, 0.97f, 0.96f), 0, 1, 0.45f);

			const float KeyW = bGp ? 280.f : 226.f;
			const float KeyX = R.X + R.W - KeyW - 22.f;
			const float KeyY = R.Y + 12.f;
			const float KeyH = R.H - 24.f;
			if (bListening)
			{
				UI.SlashBox(KeyX, KeyY, KeyW, KeyH, 8.f, ColGold, ColBrass);
				UI.Text(bGp ? TEXT("PRESS BUTTON...") : TEXT("PRESS ANY KEY..."), KeyX + KeyW * 0.5f + 4.f, R.CY(), 16.5f, ColInk, 1, 1, 0.f);
			}
			else
			{
				const FString BoundName = bGp
					? FDreamAshSettings::GpBitDisplayName(GM->Settings.GpButtons[i])
					: FDreamAshSettings::KeyDisplayName(GM->Settings.KbKeys[i]);
				UI.SlashBox(KeyX, KeyY, KeyW, KeyH, 8.f,
					bSel ? FLinearColor(0.11f, 0.13f, 0.22f, 0.98f) : FLinearColor(0.06f, 0.065f, 0.11f, 0.96f),
					FLinearColor(0.025f, 0.028f, 0.052f, 0.98f));
				UI.SlashFrame(KeyX, KeyY, KeyW, KeyH, 8.f, bSel ? 2.f : 1.4f,
					FLinearColor(Acc.R, Acc.G, Acc.B, bSel ? 0.95f : 0.45f));
				UI.Text(BoundName, KeyX + KeyW * 0.5f + 4.f, R.CY(), 17.5f, bSel ? ColGold : ColText, 1, 1, 0.4f);
			}
		}

		// Bottom explanatory ribbon inside panel
		const float FootY = 894.f;
		UI.SlashBox(200.f, FootY, 1520.f, 56.f, 10.f, FLinearColor(0.024f, 0.026f, 0.052f, 0.94f), FLinearColor(0.014f, 0.015f, 0.032f, 0.96f));
		UI.SlashFrame(200.f, FootY, 1520.f, 56.f, 10.f, 1.4f, FLinearColor(ColBrass.R, ColBrass.G, ColBrass.B, 0.50f));
		const FString FootNote = bGp
			? TEXT("FIXED SYSTEM BUTTONS:   START = PAUSE MATCH     /     SELECT (BACK) = TRAINING LAB RESET POSITIONS")
			: TEXT("CLICK OR PRESS ENTER TO REBIND   /   CONFLICTS SWAP AUTOMATICALLY   /   P2 SHARED KEYBOARD: ARROWS + NUMPAD 1-8");
		UI.Text(FootNote, 965.f, FootY + 28.f, 15.f, FLinearColor(0.86f, 0.88f, 0.96f, 0.95f), 1, 1, 0.4f);
	}

	// Bottom Cinema Control Bar
	TArray<TPair<FString, FString>> Hints;
	if (GM->bListeningForBind)
	{
		Hints.Add({ GM->KeybindDeviceTab == 1 ? TEXT("ANY BUTTON") : TEXT("ANY KEY"), TEXT("ASSIGN BINDING") });
		Hints.Add({ GM->KeybindDeviceTab == 1 ? TEXT("START / ESC") : TEXT("ESC"), TEXT("CANCEL") });
	}
	else if (GM->SettingsTab == 0)
	{
		Hints.Add({ TEXT("W / S  |  D-PAD"), TEXT("SELECT") });
		Hints.Add({ TEXT("A / D  |  LEFT / RIGHT"), TEXT("ADJUST") });
		Hints.Add({ TEXT("Q / E  |  LB / RB"), TEXT("SWITCH TAB") });
		Hints.Add({ TEXT("ESC / B"), TEXT("SAVE & BACK") });
	}
	else
	{
		Hints.Add({ TEXT("W / S / A / D"), TEXT("SELECT ACTION") });
		Hints.Add({ TEXT("ENTER / A / CLICK"), TEXT("REBIND") });
		Hints.Add({ TEXT("Q / E  |  LB / RB"), TEXT("SWITCH TAB") });
		Hints.Add({ TEXT("ESC / B"), TEXT("SAVE & BACK") });
	}
	const FString RightTag = (GM->SettingsReturnState == EDreamAshAppState::Battle)
		? TEXT("RETURN TO PAUSED MATCH")
		: TEXT("SETTINGS SAVED AUTOMATICALLY");
	UI.ControlBar(Hints, RightTag);
	UI.ScreenEntranceWipe(Age);
}

// =====================================================================================================================
// Local Play & Training Lab Pause Overlay (Chamfered Obsidian & Burnished Brass Modal)
// =====================================================================================================================

void ADreamAshHUD::DrawBattlePauseOverlay(FDrawCtx& UI)
{
	ADreamAshGameMode* GM = UI.GM;
	const float Time = UI.Time;
	const float Age = FMath::Max(0.f, GM->PauseStateTime);
	const bool bLab = GM->IsTrainingMode();

	// Dark atmospheric scrim over frozen live battle frame
	UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.008f, 0.008f, 0.022f, 0.72f));
	UI.Glow(960.f, 520.f, 680.f, 520.f, bLab
		? FLinearColor(1.00f, 0.56f, 0.16f, 0.15f + 0.04f * FMath::Sin(Time * 2.2f))
		: FLinearColor(0.14f, 0.72f, 0.98f, 0.15f + 0.04f * FMath::Sin(Time * 2.2f)));
	UI.Tile(UI.Ui(TEXT("vignette.png")), 0.f, 0.f, 1920.f, 1080.f, FLinearColor(1.f, 1.f, 1.f, 0.88f));
	UI.Scanlines(0.055f);

	const DreamAshUI::FRect P = DreamAshUI::PausePanel(bLab);
	const float Ease = 1.f - FMath::Pow(1.f - FMath::Clamp(Age / 0.16f, 0.f, 1.f), 3.f);
	const float Rise = (1.f - Ease) * 24.f;
	const FLinearColor PanelAccent = bLab ? ColGold : ColCyan;

	UI.BevelPanel(P.X, P.Y + Rise, P.W, P.H, 20.f,
		FLinearColor(0.046f, 0.046f, 0.088f, 0.96f),
		FLinearColor(0.015f, 0.016f, 0.034f, 0.98f),
		FLinearColor(PanelAccent.R, PanelAccent.G, PanelAccent.B, 0.78f),
		PanelAccent, true);
	UI.Stripes(P.X + 24.f, P.Y + Rise + 5.f, P.W - 48.f, 14.f, 0.50f, 0.20f, PanelAccent);

	// Title emblem + ornate divider
	if (bLab)
	{
		UI.DrawLabelTex(TEXT("hdr_training_pause.png"), P.CX(), P.Y + Rise + 56.f, 54.f, P.W - 88.f, 1);
		UI.OrnateRule(P.CX(), P.Y + Rise + 100.f, 300.f, ColGold);
	}
	else
	{
		UI.DrawLabelTex(TEXT("hdr_paused.png"), P.CX(), P.Y + Rise + 64.f, 62.f, P.W - 100.f, 1);
		UI.OrnateRule(P.CX(), P.Y + Rise + 114.f, 250.f, ColCyan);
	}

	const int32 NumItems = GM->GetPauseItemCount();
	for (int32 i = 0; i < NumItems; ++i)
	{
		DreamAshUI::FRect R = DreamAshUI::PauseItemButton(i, bLab);
		R.Y += Rise;
		const bool bSel = (GM->PauseMenuIndex == i);
		const float Hv = HoverPauseAnim[i];

		FString Label;
		FString RightBadge;
		bool bToggle = false;
		FLinearColor Acc = PanelAccent;

		if (bLab)
		{
			switch (i)
			{
			case 0: Label = TEXT("RESUME LAB");       RightBadge = TEXT("CONTINUE"); Acc = ColCyan; break;
			case 1: Label = TEXT("RESET POSITIONS");  RightBadge = TEXT("SELECT");   Acc = ColGreen; break;
			case 2: Label = TEXT("DUMMY BEHAVIOR");   RightBadge = GM->GetTrainingDummyBehaviorLabel(); bToggle = true; Acc = ColGold; break;
			case 3: Label = TEXT("HITBOX DISPLAY");   RightBadge = GM->bShowHitboxDebug ? TEXT("ON") : TEXT("OFF"); bToggle = true; Acc = GM->bShowHitboxDebug ? ColGreen : ColGold; break;
			case 4: Label = TEXT("TRAINING METER");   RightBadge = FDreamAshSettings::TrainingMeterLabel(GM->Settings.TrainingMeterMode); bToggle = true; Acc = ColCyan; break;
			case 5: Label = TEXT("RESET POSITION");   RightBadge = FDreamAshSettings::TrainingPosLabel(GM->Settings.TrainingStartPos); bToggle = true; Acc = ColGold; break;
			case 6: Label = TEXT("SETTINGS");         RightBadge = TEXT("AUDIO / KEYS"); Acc = ColGold; break;
			case 7: Label = TEXT("CHARACTER SELECT"); RightBadge = TEXT("CHANGE FIGHTERS"); Acc = ColBrass; break;
			case 8: Label = TEXT("MAIN MENU");        RightBadge = TEXT("TITLE SCREEN"); Acc = ColEmber; break;
			default: break;
			}
		}
		else
		{
			switch (i)
			{
			case 0: Label = TEXT("RESUME MATCH");     RightBadge = TEXT("CONTINUE"); Acc = ColCyan; break;
			case 1: Label = TEXT("RESTART MATCH");    RightBadge = TEXT("ROUND 1");  Acc = ColGold; break;
			case 2: Label = TEXT("SETTINGS");         RightBadge = TEXT("AUDIO / KEYS"); Acc = ColGold; break;
			case 3: Label = TEXT("CHARACTER SELECT"); RightBadge = TEXT("CHANGE FIGHTERS"); Acc = ColBrass; break;
			case 4: Label = TEXT("MAIN MENU");        RightBadge = TEXT("TITLE SCREEN"); Acc = ColEmber; break;
			default: break;
			}
		}

		if (Hv > 0.02f)
		{
			UI.Glow(R.CX(), R.CY(), R.W * 0.56f, R.H * 0.95f, FLinearColor(Acc.R, Acc.G, Acc.B, 0.18f * Hv));
		}
		const float ShiftX = 10.f * Hv;
		UI.SlashBox(R.X + ShiftX, R.Y, R.W, R.H, 12.f,
			FLinearColor(
				FMath::Lerp(0.034f, 0.072f + Acc.R * 0.10f, Hv),
				FMath::Lerp(0.038f, 0.074f + Acc.G * 0.10f, Hv),
				FMath::Lerp(0.068f, 0.115f + Acc.B * 0.10f, Hv),
				0.95f),
			FLinearColor(0.015f, 0.017f, 0.034f, 0.97f));
		if (Hv > 0.02f)
		{
			UI.Stripes(R.X + ShiftX + 14.f, R.Y + 4.f, R.W - 28.f, R.H - 8.f, 0.70f, 0.12f * Hv, Acc);
		}
		UI.SlashFrame(R.X + ShiftX, R.Y, R.W, R.H, 12.f, bSel ? 2.3f : 1.5f,
			FLinearColor(Acc.R, Acc.G, Acc.B, 0.30f + 0.68f * Hv));
		UI.SlashBox(R.X + ShiftX + 8.f, R.Y + 8.f, 7.f + 3.f * Hv, R.H - 16.f, 7.f,
			FLinearColor(Acc.R, Acc.G, Acc.B, 0.58f + 0.42f * Hv),
			FLinearColor(Acc.R * 0.6f, Acc.G * 0.6f, Acc.B * 0.6f, 0.95f));

		UI.Text(Label, R.X + ShiftX + 38.f, R.CY(), bLab ? 20.f : 23.f, bSel ? FLinearColor::White : FLinearColor(0.86f, 0.90f, 0.97f, 0.96f), 0, 1, 0.55f);

		if (bToggle)
		{
			const float BoxW = 296.f;
			const float BoxX = R.X + ShiftX + R.W - BoxW - 18.f;
			const float BoxY = R.Y + 10.f;
			const float BoxH = R.H - 20.f;
			UI.SlashBox(BoxX, BoxY, BoxW, BoxH, 8.f, FLinearColor(0.020f, 0.022f, 0.044f, 0.96f), FLinearColor(0.010f, 0.012f, 0.026f, 0.98f));
			UI.SlashFrame(BoxX, BoxY, BoxW, BoxH, 8.f, 1.4f, FLinearColor(Acc.R, Acc.G, Acc.B, 0.38f + 0.52f * Hv));
			UI.Tri(BoxX + 24.f, R.CY() - 6.f, BoxX + 14.f, R.CY(), BoxX + 24.f, R.CY() + 6.f, bSel ? Acc : ColDim);
			UI.Tri(BoxX + BoxW - 16.f, R.CY() - 6.f, BoxX + BoxW - 6.f, R.CY(), BoxX + BoxW - 16.f, R.CY() + 6.f, bSel ? Acc : ColDim);
			UI.Text(RightBadge, BoxX + BoxW * 0.5f + 4.f, R.CY(), 16.f, bSel ? ColGold : ColText, 1, 1, 0.35f);
		}
		else
		{
			if (bSel)
			{
				const float Pulse = 4.f * FMath::Sin(Time * 7.f);
				const float AX = R.X + ShiftX + R.W - 34.f + Pulse;
				UI.Tri(AX, R.CY() - 8.f, AX + 13.f, R.CY(), AX, R.CY() + 8.f, Acc);
			}
			UI.Text(RightBadge, R.X + ShiftX + R.W - (bSel ? 54.f : 28.f), R.CY(), 13.5f,
				bSel ? FLinearColor(Acc.R, Acc.G, Acc.B, 0.95f) : FLinearColor(0.56f, 0.62f, 0.74f, 0.90f), 2, 1, 0.3f);
		}
	}

	// Footer strip inside panel showing exact pause/reset binds
	const FString PauseKeyName = FDreamAshSettings::KeyDisplayName(GM->Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::Pause)]);
	const FString ResetKeyName = FDreamAshSettings::KeyDisplayName(GM->Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::TrainingReset)]);
	const FString PanelFoot = bLab
		? FString::Printf(TEXT("SELECT / %s: RESET POS     |     LEFT / RIGHT: ADJUST LAB OPTIONS"), *ResetKeyName)
		: FString::Printf(TEXT("START / %s / ESC: RESUME MATCH"), *PauseKeyName);
	UI.Text(PanelFoot, P.CX(), P.Y + Rise + P.H - 28.f, 13.5f, FLinearColor(0.70f, 0.76f, 0.88f, 0.95f), 1, 1, 0.4f);

	// Bottom cinema control bar
	TArray<TPair<FString, FString>> Hints = {
		{ TEXT("W / S  |  D-PAD"), TEXT("NAVIGATE") },
		{ TEXT("ENTER / A"),       TEXT("SELECT") },
	};
	if (bLab)
	{
		Hints.Add({ TEXT("A / D  |  LEFT / RIGHT"), TEXT("CHANGE LAB OPTION") });
	}
	Hints.Add({ FString::Printf(TEXT("%s / START"), *PauseKeyName), TEXT("RESUME") });
	UI.ControlBar(Hints, bLab ? TEXT("TRAINING LAB PAUSED") : TEXT("LOCAL PLAY PAUSED"));
}

// =====================================================================================================================
// Local Lobby (AAA Arcade Controller Assignment & Mode Staging)
// =====================================================================================================================

void ADreamAshHUD::DrawLocalLobby(FDrawCtx& UI)
{
	ADreamAshGameMode* GM = UI.GM;
	const float Time = UI.Time;
	const float Age = FMath::Max(0.f, GM->StateTime);

	UTexture2D* Bg = UI.Ui(TEXT("character_select_bg.png"));
	if (Bg) UI.Tile(Bg, 0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.34f, 0.34f, 0.46f, 1.f));
	else UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.016f, 0.016f, 0.036f, 1.f));
	UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.012f, 0.012f, 0.032f, 0.56f));
	UI.Glow(160.f, 540.f, 620.f, 700.f, FLinearColor(0.08f, 0.66f, 0.96f, 0.16f + 0.03f * FMath::Sin(Time * 1.4f)));
	UI.Glow(1760.f, 540.f, 620.f, 700.f, FLinearColor(0.98f, 0.18f, 0.28f, 0.15f + 0.03f * FMath::Sin(Time * 1.4f + 1.8f)));
	UI.KineticTicker(520.f, TEXT("LOCAL VERSUS   //   CONTROLLER ASSIGNMENT   //   "), 26.f, 0.032f, ColCyan, 126.f);
	UI.Tile(UI.Ui(TEXT("vignette.png")), 0.f, 0.f, 1920.f, 1080.f, FLinearColor(1.f, 1.f, 1.f, 0.92f));
	UI.Scanlines(0.055f);
	UI.Embers(18, 0.95f, 180.f);

	// Top header plate
	UI.Grad(0.f, 0.f, 1920.f, 152.f,
		FLinearColor(0.010f, 0.010f, 0.026f, 0.88f), FLinearColor(0.010f, 0.010f, 0.026f, 0.88f),
		FLinearColor(0.010f, 0.010f, 0.026f, 0.f), FLinearColor(0.010f, 0.010f, 0.026f, 0.f));
	if (UTexture2D* Hdr = UI.Ui(TEXT("hdr_local_play.png"))) UI.Tile(Hdr, 280.f, -2.f, 1360.f, 124.4f);
	UI.OrnateRule(960.f, 120.f, 440.f, ColBrass);
	UI.Text(TEXT("ASSIGN YOUR CONTROLLER TO PLAYER 1 OR PLAYER 2"), 960.f, 146.f, 17.5f, FLinearColor(0.86f, 0.90f, 0.98f, 0.96f), 1, 1, 0.7f);

	UI.BackButtonTopLeft(HoverTopBackAnim);

	// Device Deck Rows
	const int32 NumVisible = FMath::Min(GM->Devices.Num(), DreamAshUI::MaxDevices);
	for (int32 v = 0; v < NumVisible; ++v)
	{
		const FDreamAshDevice& Dev = GM->Devices[v];
		const DreamAshUI::FRect R = DreamAshUI::LobbyCard(v, NumVisible);
		const FLinearColor Accent = (Dev.Slot == 1) ? ColCyan : ((Dev.Slot == 2) ? ColRed : FLinearColor(0.55f, 0.60f, 0.72f, 1.f));
		const bool bAssigned = (Dev.Slot != 0);

		if (bAssigned)
		{
			UI.Glow(R.X + 180.f, R.CY(), 360.f, 92.f, FLinearColor(Accent.R, Accent.G, Accent.B, 0.16f));
		}

		UI.BevelPanel(R.X, R.Y, R.W, R.H, 14.f,
			bAssigned ? FLinearColor(0.045f + Accent.R * 0.07f, 0.048f + Accent.G * 0.07f, 0.088f + Accent.B * 0.07f, 0.94f)
			          : FLinearColor(0.036f, 0.040f, 0.070f, 0.90f),
			FLinearColor(0.015f, 0.017f, 0.034f, 0.96f),
			bAssigned ? FLinearColor(Accent.R, Accent.G, Accent.B, 0.85f) : FLinearColor(0.30f, 0.34f, 0.45f, 0.55f),
			bAssigned ? Accent : FLinearColor(0, 0, 0, 0), bAssigned);

		if (bAssigned)
		{
			UI.Stripes(R.X + 16.f, R.Y + 6.f, 220.f, R.H - 12.f, 0.55f, 0.12f, Accent);
			UI.SlashBox(R.X + 10.f, R.Y + 14.f, 8.f, R.H - 28.f, 6.f, Accent, FLinearColor(Accent.R * 0.6f, Accent.G * 0.6f, Accent.B * 0.6f, 1.f));
		}

		// Hardware icon bay
		const float IconY = R.Y + 18.f;
		if (Dev.Kind == EDreamAshDeviceKind::KeyboardMouse)
		{
			if (UTexture2D* Ik = UI.Ui(TEXT("icon_keyboard.png"))) UI.Tile(Ik, R.X + 30.f, IconY, 100.f, 68.75f, bAssigned ? FLinearColor::White : FLinearColor(0.80f, 0.84f, 0.92f, 0.90f));
			if (UTexture2D* Im = UI.Ui(TEXT("icon_mouse.png"))) UI.Tile(Im, R.X + 140.f, IconY + 3.f, 46.f, 63.f, FLinearColor(1.f, 1.f, 1.f, 0.92f));
		}
		else
		{
			if (UTexture2D* Ig = UI.Ui(TEXT("icon_gamepad.png"))) UI.Tile(Ig, R.X + 34.f, IconY, 100.f, 68.75f, bAssigned ? FLinearColor::White : FLinearColor(0.80f, 0.84f, 0.92f, 0.90f));
		}

		// Name + online diamond + guidance
		const FString UpperName = Dev.DisplayName.ToUpper();
		UI.Text(UpperName, R.X + 210.f, R.Y + 34.f, 27.f, FLinearColor(0.96f, 0.97f, 1.f, 1.f), 0, 1, 0.8f);
		const float NameW = UI.TextW(UpperName, 27.f);
		if (R.X + 210.f + NameW + 140.f < R.X + 670.f)
		{
			const float Pulse = 0.65f + 0.35f * FMath::Sin(Time * 3.5f + v);
			UI.Glow(R.X + 210.f + NameW + 28.f, R.Y + 34.f, 14.f, 14.f, FLinearColor(0.25f, 1.f, 0.55f, 0.45f * Pulse));
			UI.Diamond(R.X + 210.f + NameW + 28.f, R.Y + 34.f, 6.f, ColGreen);
			UI.Text(TEXT("ONLINE"), R.X + 210.f + NameW + 42.f, R.Y + 34.f, 12.5f, FLinearColor(0.55f, 0.96f, 0.68f, 0.95f), 0, 1, 0.3f);
		}
		UI.Text(Dev.Kind == EDreamAshDeviceKind::KeyboardMouse ? TEXT("KEYBOARD + MOUSE   //   A / D  TO CLAIM SIDE") : TEXT("GAMEPAD   //   D-PAD LEFT / RIGHT TO CLAIM SIDE"),
			R.X + 211.f, R.Y + 74.f, 14.f, FLinearColor(0.62f, 0.68f, 0.80f, 0.95f), 0, 1, 0.4f);

		// Recessed live input visualizer dock
		UI.BevelPanel(R.X + 668.f, R.Y + 10.f, 386.f, R.H - 20.f, 8.f,
			FLinearColor(0.016f, 0.018f, 0.034f, 0.92f), FLinearColor(0.010f, 0.012f, 0.024f, 0.96f),
			FLinearColor(0.26f, 0.30f, 0.42f, 0.45f), FLinearColor(0, 0, 0, 0), false);
		const float X0 = R.X + 686.f;
		const float Y0 = R.Y + 17.f;
		if (Dev.Kind == EDreamAshDeviceKind::KeyboardMouse)
		{
			UI.Key(X0 + 32.f, Y0, 30.f, 30.f, TEXT("W"), Dev.IsDown(DBtn_Up), Accent, 15.f);
			UI.Key(X0, Y0 + 33.f, 30.f, 30.f, TEXT("A"), Dev.IsDown(DBtn_Left), Accent, 15.f);
			UI.Key(X0 + 32.f, Y0 + 33.f, 30.f, 30.f, TEXT("S"), Dev.IsDown(DBtn_Down), Accent, 15.f);
			UI.Key(X0 + 64.f, Y0 + 33.f, 30.f, 30.f, TEXT("D"), Dev.IsDown(DBtn_Right), Accent, 15.f);
			UI.Key(X0 + 110.f, Y0 + 1.f, 62.f, 28.f, TEXT("ENTER"), Dev.IsDown(DBtn_Confirm), Accent, 12.f);
			UI.Key(X0 + 110.f, Y0 + 34.f, 62.f, 28.f, TEXT("ESC"), Dev.IsDown(DBtn_Back), Accent, 12.f);
			UI.Key(X0 + 190.f, Y0 + 1.f, 30.f, 28.f, TEXT("Q"), Dev.IsDown(DBtn_AltLeft), Accent, 14.f);
			UI.Key(X0 + 224.f, Y0 + 1.f, 30.f, 28.f, TEXT("E"), Dev.IsDown(DBtn_AltRight), Accent, 14.f);
			UI.Text(TEXT("MODE"), X0 + 222.f, Y0 + 47.f, 10.5f, ColDim, 1, 1, 0.f);
			const FLinearColor MouseCol = GM->bMouseLeftHeld ? Accent : FLinearColor(0.40f, 0.45f, 0.58f, 0.95f);
			if (GM->bMouseLeftHeld) UI.Glow(X0 + 296.f, Y0 + 30.f, 34.f, 40.f, FLinearColor(Accent.R, Accent.G, Accent.B, 0.35f));
			UI.Nine(X0 + 280.f, Y0 + 4.f, 32.f, 48.f, 14.f, UI.Ui(TEXT("rounded_outline.png")), MouseCol);
			UI.Fill(X0 + 295.f, Y0 + 10.f, 2.f, 11.f, MouseCol);
			UI.Text(TEXT("CLICK"), X0 + 296.f, Y0 + 63.f, 10.f, ColDim, 1, 1, 0.f);
		}
		else
		{
			UI.Key(X0 + 26.f, Y0 + 3.f, 24.f, 24.f, TEXT("^"), Dev.IsDown(DBtn_Up), Accent, 14.f);
			UI.Key(X0, Y0 + 29.f, 24.f, 24.f, TEXT("<"), Dev.IsDown(DBtn_Left), Accent, 14.f);
			UI.Key(X0 + 26.f, Y0 + 29.f, 24.f, 24.f, TEXT("v"), Dev.IsDown(DBtn_Down), Accent, 14.f);
			UI.Key(X0 + 52.f, Y0 + 29.f, 24.f, 24.f, TEXT(">"), Dev.IsDown(DBtn_Right), Accent, 14.f);
			UI.Key(X0 + 140.f, Y0 + 1.f, 24.f, 24.f, TEXT("Y"), Dev.IsDown(DBtn_FaceUp), Accent, 14.f);
			UI.Key(X0 + 114.f, Y0 + 27.f, 24.f, 24.f, TEXT("X"), Dev.IsDown(DBtn_FaceLeft), Accent, 14.f);
			UI.Key(X0 + 166.f, Y0 + 27.f, 24.f, 24.f, TEXT("B"), Dev.IsDown(DBtn_Back), Accent, 14.f);
			UI.Key(X0 + 140.f, Y0 + 53.f, 24.f, 24.f, TEXT("A"), Dev.IsDown(DBtn_Confirm), Accent, 14.f);
			UI.Key(X0 + 232.f, Y0 + 5.f, 44.f, 24.f, TEXT("LB"), Dev.IsDown(DBtn_AltLeft), Accent, 11.f);
			UI.Key(X0 + 282.f, Y0 + 5.f, 44.f, 24.f, TEXT("RB"), Dev.IsDown(DBtn_AltRight), Accent, 11.f);
			UI.Key(X0 + 232.f, Y0 + 35.f, 44.f, 24.f, TEXT("LT"), Dev.IsDown(DBtn_TriggerL), Accent, 11.f);
			UI.Key(X0 + 282.f, Y0 + 35.f, 44.f, 24.f, TEXT("RT"), Dev.IsDown(DBtn_TriggerR), Accent, 11.f);
		}

		// Slashed OPEN / PLAYER 1 / PLAYER 2 blade switches
		static const TCHAR* SlotNames[3] = { TEXT("OPEN"), TEXT("PLAYER 1"), TEXT("PLAYER 2") };
		for (int32 s = 0; s < 3; ++s)
		{
			const DreamAshUI::FRect B = DreamAshUI::LobbySlotButton(R, s);
			const bool bSel = (Dev.Slot == s);
			const float Hv = HoverSlotAnim[v][s];
			const FLinearColor SlotAccent = (s == 1) ? ColCyan : ((s == 2) ? ColRed : FLinearColor(0.62f, 0.68f, 0.82f, 1.f));
			if (bSel)
			{
				UI.Glow(B.CX(), B.CY(), B.W * 0.66f, B.H * 1.05f, FLinearColor(SlotAccent.R, SlotAccent.G, SlotAccent.B, 0.34f));
				UI.SlashBox(B.X, B.Y, B.W, B.H, 10.f, SlotAccent, FLinearColor(SlotAccent.R * 0.72f, SlotAccent.G * 0.72f, SlotAccent.B * 0.72f, 0.98f));
				UI.SlashFrame(B.X, B.Y, B.W, B.H, 10.f, 2.f, FLinearColor(1.f, 1.f, 1.f, 0.85f));
				UI.Text(SlotNames[s], B.CX() + 5.f, B.CY(), 17.5f, FLinearColor(0.02f, 0.025f, 0.045f, 1.f), 1, 1, 0.f);
			}
			else
			{
				const float L = 0.045f + 0.055f * Hv;
				UI.SlashBox(B.X, B.Y, B.W, B.H, 10.f, FLinearColor(L * 1.2f, L * 1.3f, L * 1.8f, 0.94f), FLinearColor(L * 0.5f, L * 0.55f, L * 0.9f, 0.96f));
				UI.SlashFrame(B.X, B.Y, B.W, B.H, 10.f, 1.6f, FLinearColor(SlotAccent.R, SlotAccent.G, SlotAccent.B, 0.32f + 0.60f * Hv));
				UI.Text(SlotNames[s], B.CX() + 5.f, B.CY(), 16.5f, FLinearColor(0.74f + 0.24f * Hv, 0.78f + 0.20f * Hv, 0.88f + 0.12f * Hv, 1.f), 1, 1, 0.3f);
			}
		}
	}

	// Bottom Deck: Mode Selector (1P) OR 2P Versus Clash Plaque
	const int32 P2Idx = GM->FindDeviceForSlot(2);
	const int32 P1Idx = GM->FindDeviceForSlot(1);
	if (P2Idx < 0)
	{
		struct FBehDef { const TCHAR* Icon; const TCHAR* Png; const TCHAR* Title; const TCHAR* L1; const TCHAR* L2; const TCHAR* Key; FLinearColor Accent; };
		const FBehDef Defs[2] = {
			{ TEXT("icon_dummy.png"), TEXT("btn_training.png"),   TEXT("TRAINING LAB"),  TEXT("Practice combos, blockstrings, and punishes"), TEXT("Dummy HP auto-refills cleanly after every combo"), TEXT("1"), ColGold },
			{ TEXT("icon_cpu.png"),   TEXT("btn_cpu_battle.png"), TEXT("VS CPU BATTLE"), TEXT("Full best-of-three match with intro & announcer"), TEXT("Adaptive AI guards, anti-airs, and gatlings"),      TEXT("2"), ColRed },
		};
		for (int32 b = 0; b < 2; ++b)
		{
			const DreamAshUI::FRect R = DreamAshUI::LobbyBehaviorCard(b);
			const bool bSel = (b == 0) ? (GM->LobbyBehavior == EDreamAshLobbyBehavior::TrainingDummy) : (GM->LobbyBehavior == EDreamAshLobbyBehavior::CpuBattle);
			const float Hv = HoverBehaviorAnim[b];
			const FLinearColor Accent = Defs[b].Accent;
			if (bSel) UI.Glow(R.CX(), R.CY(), R.W * 0.56f, R.H * 0.78f, FLinearColor(Accent.R, Accent.G, Accent.B, 0.20f + 0.05f * FMath::Sin(Time * 3.f)));

			UI.BevelPanel(R.X, R.Y, R.W, R.H, 16.f,
				bSel ? FLinearColor(0.055f + Accent.R * 0.10f, 0.052f + Accent.G * 0.08f, 0.095f + Accent.B * 0.08f, 0.96f)
				     : FLinearColor(0.036f + 0.02f * Hv, 0.040f + 0.02f * Hv, 0.070f + 0.02f * Hv, 0.92f),
				FLinearColor(0.015f, 0.016f, 0.032f, 0.97f),
				bSel ? FLinearColor(Accent.R, Accent.G, Accent.B, 0.95f) : FLinearColor(0.32f + 0.28f * Hv, 0.36f + 0.28f * Hv, 0.48f, 0.62f),
				bSel ? Accent : FLinearColor(0, 0, 0, 0), bSel);
			if (bSel)
			{
				UI.Stripes(R.X + 18.f, R.Y + 5.f, R.W - 36.f, 16.f, 0.6f, 0.22f, Accent);
			}

			// Icon inside diamond medallion
			UI.Diamond(R.X + 82.f, R.CY() + 4.f, 54.f, FLinearColor(0.018f, 0.020f, 0.040f, 0.95f));
			if (UTexture2D* DF = UI.Ui(TEXT("diamond_frame.png")))
			{
				UI.Tile(DF, R.X + 24.f, R.CY() - 54.f, 116.f, 116.f, FLinearColor(Accent.R, Accent.G, Accent.B, bSel ? 0.95f : 0.45f));
			}
			if (UTexture2D* Icon = UI.Ui(Defs[b].Icon))
			{
				UI.Tile(Icon, R.X + 46.f, R.CY() - 32.f, 72.f, 72.f, bSel ? FLinearColor(1.f, 0.98f, 0.92f, 1.f) : FLinearColor(0.70f, 0.74f, 0.84f, 0.78f));
			}

			UI.DrawLabelTex(Defs[b].Png, R.X + 158.f, R.Y + 54.f, 44.f, R.W - 220.f, 0, bSel ? FLinearColor::White : FLinearColor(0.75f, 0.78f, 0.86f, 0.85f));
			UI.Fill(R.X + 158.f, R.Y + 84.f, 180.f, 2.f, FLinearColor(Accent.R, Accent.G, Accent.B, bSel ? 0.85f : 0.30f));
			UI.Text(Defs[b].L1, R.X + 158.f, R.Y + 114.f, 16.f, FLinearColor(0.86f, 0.90f, 0.98f, 0.96f), 0, 1, 0.4f);
			UI.Text(Defs[b].L2, R.X + 158.f, R.Y + 144.f, 15.f, FLinearColor(0.64f, 0.70f, 0.82f, 0.94f), 0, 1, 0.4f);

			// Key badge
			UI.SlashBox(R.X + R.W - 58.f, R.Y + 24.f, 36.f, 32.f, 6.f, bSel ? Accent : FLinearColor(0.10f, 0.11f, 0.17f, 0.95f),
				bSel ? FLinearColor(Accent.R * 0.7f, Accent.G * 0.7f, Accent.B * 0.7f, 0.95f) : FLinearColor(0.05f, 0.055f, 0.09f, 0.95f));
			UI.Text(Defs[b].Key, R.X + R.W - 37.f, R.Y + 40.f, 17.f, bSel ? ColInk : ColText, 1, 1, 0.f);
		}
	}
	else
	{
		const DreamAshUI::FRect R{ 140.f, 808.f, 1188.f, 194.f };
		const FString N1 = (P1Idx >= 0 && GM->Devices.IsValidIndex(P1Idx)) ? GM->Devices[P1Idx].DisplayName.ToUpper() : FString(TEXT("PLAYER 1"));
		const FString N2 = (GM->Devices.IsValidIndex(P2Idx)) ? GM->Devices[P2Idx].DisplayName.ToUpper() : FString(TEXT("PLAYER 2"));
		UI.BevelPanel(R.X, R.Y, R.W, R.H, 16.f,
			FLinearColor(0.048f, 0.050f, 0.088f, 0.95f), FLinearColor(0.016f, 0.018f, 0.036f, 0.97f),
			FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.78f), FLinearColor(0, 0, 0, 0), true);
		UI.Fill(R.X + 20.f, R.Y, R.W * 0.5f - 28.f, 4.f, ColCyan);
		UI.Fill(R.X + R.W * 0.5f + 8.f, R.Y, R.W * 0.5f - 28.f, 4.f, ColRed);

		UI.SlashBox(R.X + 44.f, R.Y + 34.f, 404.f, 54.f, 14.f, ColCyan, FLinearColor(0.08f, 0.56f, 0.74f, 0.96f));
		UI.Text(FString(TEXT("P1  //  ")) + N1, R.X + 252.f, R.Y + 61.f, 18.f, ColInk, 1, 1, 0.f);
		UI.SlashBox(R.X + R.W - 462.f, R.Y + 34.f, 404.f, 54.f, 14.f, ColRed, FLinearColor(0.68f, 0.12f, 0.22f, 0.96f));
		UI.Text(FString(TEXT("P2  //  ")) + N2, R.X + R.W - 254.f, R.Y + 61.f, 18.f, FLinearColor(1.f, 0.96f, 0.96f, 1.f), 1, 1, 0.f);

		UI.DrawLabelTex(TEXT("menu_vs.png"), R.CX(), R.Y + 66.f, 120.f, 220.f, 1);
		UI.Text(TEXT("2P LOCAL VERSUS READY  //  BOTH PLAYERS PICK FIGHTERS NEXT"), R.CX(), R.Y + 136.f, 18.5f, ColGold, 1, 1, 0.7f);
		UI.Text(TEXT("Best of three rounds with full match intro and victory screen."), R.CX(), R.Y + 166.f, 15.f, FLinearColor(0.72f, 0.78f, 0.88f, 0.95f), 1, 1, 0.4f);
	}

	// Right Action Stack: Commanding FIGHTER SELECT blade + BACK blade
	const bool bCanContinue = P1Idx >= 0;
	{
		const DreamAshUI::FRect R = DreamAshUI::LobbyContinueButton();
		const float Hv = HoverContinueAnim;
		if (bCanContinue)
		{
			const float Pulse = 0.65f + 0.35f * FMath::Sin(Time * 3.4f);
			UI.BladeButton(R, 16.f, FMath::Max(Hv, 0.55f + 0.20f * Pulse), true, false, ColCyan,
				TEXT("btn_continue.png"), TEXT("FIGHTER SELECT"), TEXT("PROCEED TO CHARACTER ROSTER"), true, false);
		}
		else
		{
			UI.BladeButton(R, 16.f, 0.f, false, true, ColDim,
				TEXT("btn_continue.png"), TEXT("FIGHTER SELECT"), TEXT("ASSIGN A DEVICE TO P1 FIRST"), false, true);
		}
	}
	{
		const DreamAshUI::FRect R = DreamAshUI::LobbyBackButton();
		const float Hv = HoverBackAnim;
		UI.SlashBox(R.X, R.Y, R.W, R.H, 12.f,
			FLinearColor(0.055f + 0.04f * Hv, 0.06f + 0.04f * Hv, 0.105f + 0.04f * Hv, 0.94f),
			FLinearColor(0.020f, 0.022f, 0.046f, 0.96f));
		UI.SlashFrame(R.X, R.Y, R.W, R.H, 12.f, 1.8f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.35f + 0.55f * Hv));
		UI.Text(TEXT("BACK TO MAIN MENU"), R.CX() + 6.f, R.CY(), 19.f, FLinearColor(0.88f + 0.10f * Hv, 0.90f, 0.97f, 1.f), 1, 1, 0.5f);
	}

	TArray<TPair<FString, FString>> Hints = {
		{ TEXT("A / D  |  D-PAD"),  TEXT("ASSIGN SIDE") },
		{ TEXT("Q / E  |  LB / RB"), TEXT("SWITCH MODE") },
		{ TEXT("ENTER / A"),        TEXT("FIGHTER SELECT") },
		{ TEXT("ESC / B"),          TEXT("BACK") },
	};
	UI.ControlBar(Hints, TEXT("LOCAL PLAY LOBBY"));
	UI.ScreenEntranceWipe(Age);
}

// =====================================================================================================================
// Character Select (Dynamic Character Cut-In Watermarks, Diamond Timer, Blazing VS & Skewed Stat Gauges)
// =====================================================================================================================

void ADreamAshHUD::DrawCharacterSelect(FDrawCtx& UI)
{
	ADreamAshGameMode* GM = UI.GM;
	const float Time = UI.Time;
	const float Dt = UI.Dt;
	const float Age = FMath::Max(0.f, GM->StateTime);

	// Cursor pop timers
	for (int32 s = 0; s < 2; ++s)
	{
		if (LastSelIndex[s] != GM->SelIndex[s])
		{
			LastSelIndex[s] = GM->SelIndex[s];
			CursorPopAnim[s] = 1.f;
		}
		CursorPopAnim[s] = FMath::Max(0.f, CursorPopAnim[s] - Dt * 5.f);
	}

	const FLinearColor P1Theme = CharacterThemeColor(GM->SelIndex[0]);
	const FLinearColor P2Theme = CharacterThemeColor(GM->SelIndex[1]);

	UTexture2D* Bg = UI.Ui(TEXT("character_select_bg.png"));
	if (Bg) UI.Tile(Bg, 0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.36f, 0.36f, 0.48f, 1.f));
	else UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.016f, 0.016f, 0.036f, 1.f));
	UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.012f, 0.012f, 0.032f, 0.44f));

	// Dynamic fighter-colored arena spot washes
	const bool bAllLocked = GM->bSelLocked[0] && GM->bSelLocked[1];
	const bool bP2Choosing = GM->bSelP2Human || GM->bSelLocked[0];
	UI.Glow(280.f, 560.f, 640.f, 760.f, FLinearColor(P1Theme.R, P1Theme.G, P1Theme.B, 0.22f + 0.03f * FMath::Sin(Time * 1.6f)));
	UI.Glow(1640.f, 560.f, 640.f, 760.f, FLinearColor(P2Theme.R, P2Theme.G, P2Theme.B, 0.22f + 0.03f * FMath::Sin(Time * 1.6f + 1.9f)));

	// Dramatic translucent *_cut.png key-art watermarks behind P1 and P2!
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (UTexture2D* Cut = UI.Ui(CutInFile(GM->SelIndex[Side])))
		{
			const float PopShift = CursorPopAnim[Side] * 34.f * (Side == 0 ? -1.f : 1.f);
			const float CW = 960.f;
			const float CH = 540.f;
			const float CX = (Side == 0) ? (-90.f + PopShift) : (1050.f + PopShift);
			const float CY = 128.f;
			const FLinearColor Th = (Side == 0) ? P1Theme : P2Theme;
			const float A = GM->bSelLocked[Side] ? 0.26f : 0.16f;
			const FVector2D UV0 = (Side == 0) ? FVector2D(0.f, 0.f) : FVector2D(1.f, 0.f);
			const FVector2D UV1 = (Side == 0) ? FVector2D(1.f, 1.f) : FVector2D(0.f, 1.f);
			UI.Tile(Cut, CX, CY, CW, CH, FLinearColor(0.55f + 0.45f * Th.R, 0.55f + 0.45f * Th.G, 0.55f + 0.45f * Th.B, A),
				SE_BLEND_Translucent, UV0, UV1);
		}
	}

	UI.Tile(UI.Ui(TEXT("vignette.png")), 0.f, 0.f, 1920.f, 1080.f, FLinearColor(1.f, 1.f, 1.f, 0.92f));
	UI.Scanlines(0.055f);
	UI.Embers(24, 1.0f, 120.f);

	// Top header + Battle-HUD-style Obsidian & Brass Diamond Timer Medallion
	UI.Grad(0.f, 0.f, 1920.f, 150.f,
		FLinearColor(0.010f, 0.010f, 0.026f, 0.85f), FLinearColor(0.010f, 0.010f, 0.026f, 0.85f),
		FLinearColor(0.010f, 0.010f, 0.026f, 0.f), FLinearColor(0.010f, 0.010f, 0.026f, 0.f));
	if (UTexture2D* Hdr = UI.Ui(TEXT("hdr_character_select.png"))) UI.Tile(Hdr, 335.f, -10.f, 1250.f, 114.3f);

	UI.Diamond(960.f, 128.f, 58.f, ColInk);
	if (UTexture2D* DF = UI.Ui(TEXT("diamond_frame.png")))
	{
		UI.Tile(DF, 960.f - 62.f, 128.f - 62.f, 124.f, 124.f, ColGold);
	}
	if (UTexture2D* Crest = UI.Ui(TEXT("crest.png")))
	{
		UI.Tile(Crest, 960.f - 46.f, 128.f - 46.f, 92.f, 92.f, FLinearColor(1.f, 0.72f, 0.28f, 0.22f));
	}
	const int32 Secs = FMath::Clamp(FMath::CeilToInt(GM->SelectTimerSeconds), 0, 99);
	FLinearColor DigitCol(1.f, 0.96f, 0.86f, 1.f);
	if (!bAllLocked && Secs <= 10)
	{
		const float Flick = 0.5f + 0.5f * FMath::Sin(Time * 9.f);
		DigitCol = FMath::Lerp(FLinearColor(1.f, 0.96f, 0.86f, 1.f), FLinearColor(1.f, 0.30f, 0.26f, 1.f), 0.55f + 0.45f * Flick);
	}
	UI.Digits(FString::Printf(TEXT("%02d"), Secs), 960.f, 106.f, 44.f, 2.f, DigitCol, 1);

	// Dynamic center caption
	FString Caption;
	FLinearColor CapCol(0.92f, 0.94f, 0.99f, 0.96f);
	if (bAllLocked) { Caption = TEXT("MATCH LOCKED  //  PREPARE FOR COMBAT"); CapCol = ColGold; }
	else if (!GM->bSelP2Human)
	{
		if (!GM->bSelLocked[0]) Caption = TEXT("PLAYER 1  //  SELECT YOUR FIGHTER");
		else { Caption = TEXT("PLAYER 1  //  SELECT YOUR OPPONENT"); CapCol = FLinearColor(1.f, 0.76f, 0.68f, 0.98f); }
	}
	else
	{
		if (!GM->bSelLocked[0] && !GM->bSelLocked[1]) Caption = TEXT("BOTH PLAYERS  //  SELECT YOUR FIGHTERS");
		else if (!GM->bSelLocked[0]) Caption = TEXT("PLAYER 1  //  SELECT YOUR FIGHTER");
		else Caption = TEXT("PLAYER 2  //  SELECT YOUR FIGHTER");
	}
	UI.Text(Caption, 960.f, 206.f, 17.5f, CapCol, 1, 1, 0.85f);

	// ---------------------------------------------------------------
	// Big animated character sprites on left & right stages
	// ---------------------------------------------------------------
	struct FVisual { UTexture2D* Tex = nullptr; float X0 = 0.f, Y0 = 0.f, X1 = 0.f, Y1 = 0.f, TW = 1.f, TH = 1.f; bool bValid = false; };
	auto ResolveVisual = [&](int32 Side) -> FVisual
	{
		FVisual V;
		const int32 Idx = GM->SelIndex[Side];
		const FDreamAshSelectInfo& Info = ADreamAshGameMode::GetSelectInfo(Idx);
		if (GM->bSelLocked[Side])
		{
			V.Tex = UI.Cache ? UI.Cache->GetCharacterFrameTexture(Info.FolderKey, TEXT("win"), 0) : nullptr;
		}
		if (!V.Tex)
		{
			if (Info.MasterAnchor)
			{
				V.Tex = UI.Cache ? UI.Cache->GetProjectTexture(Info.MasterAnchor) : nullptr;
			}
			else if (UI.Cache)
			{
				const FString Folder(Info.FolderKey);
				const bool bDance = Folder == TEXT("ludora") && UI.Cache->GetAnimFrameCount(Folder, TEXT("silk")) > 1;
				const FString Bank = bDance ? TEXT("silk") : Folder==TEXT("viardic") ? TEXT("reverie") : TEXT("idle");
				const int32 N = FMath::Max(1, UI.Cache->GetAnimFrameCount(Folder, Bank));
				int32 Frame = 0;
				const int32 Step = int32(Time * 10.f);
				if (Folder == TEXT("carmilla") && N > 1)
				{
					Frame = ScarletCels::Idle(int32(Time * 60.f));
				}
				else if (bDance) Frame = (int(Time * 60) % 60) * N / 60;
				else if (Folder == TEXT("yuriho")) Frame = (int32(Time * 6.f)*10) % N;
				else if (Folder == TEXT("viardic")) Frame = int32(Time * 24.f) % N;
				else if (Folder == TEXT("reiju")) Frame = Step % N;
				else if (Folder == TEXT("david")) Frame = 0;
				else if (Folder == TEXT("mule"))
				{
					const int Beat=int32(Time*5.f)%6;
					Frame=(Beat>3?6-Beat:Beat)%N;
				}
				V.Tex = UI.Cache->GetCharacterFrameTexture(Folder, Bank, Frame);
			}
		}
		if (!V.Tex) return V;
		const FTexturePlatformData* PD = V.Tex->GetPlatformData();
		V.TW = PD ? float(PD->SizeX) : 1.f;
		V.TH = PD ? float(PD->SizeY) : 1.f;
		V.X0 = 0.f; V.Y0 = 0.f; V.X1 = V.TW - 1.f; V.Y1 = V.TH - 1.f;
		int32 BX0 = 0, BY0 = 0, BX1 = 0, BY1 = 0;
		if (UI.Cache && UI.Cache->GetOpaqueBoundsPx(V.Tex, BX0, BY0, BX1, BY1) && BX1 >= BX0 && BY1 >= BY0)
		{
			V.X0 = float(BX0); V.Y0 = float(BY0); V.X1 = float(BX1); V.Y1 = float(BY1);
		}
		V.bValid = true;
		return V;
	};

	UTexture2D* GlowTex = UI.Ui(TEXT("glow_add.png"));
	UTexture2D* RaysTex = UI.Ui(TEXT("rays_add.png"));
	UTexture2D* ShadowTex = UI.Ui(TEXT("shadow.png"));

	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float CX = (Side == 0) ? 278.f : 1642.f;
		const float BaseY = 890.f;
		const FLinearColor Accent = (Side == 0) ? ColCyan : ColRed;
		const FLinearColor Theme = (Side == 0) ? P1Theme : P2Theme;
		const bool bLocked = GM->bSelLocked[Side];
		const float LockAge = FMath::Max(0.f, GM->SelLockAge[Side]);
		const int32 Idx = GM->SelIndex[Side];
		const FDreamAshSelectInfo& Info = ADreamAshGameMode::GetSelectInfo(Idx);
		const bool bActive = !bLocked && GM->ActiveSelectSide == Side && (Side == 0 || bP2Choosing);
		FVisual V = ResolveVisual(Side);

		// Ground shadow + glowing stage ring beneath boots
		constexpr float ShadowScale = AshFighterArt::Scale;
		UI.Glow(CX, BaseY - 4.f, 220.f, 34.f, FLinearColor(Theme.R, Theme.G, Theme.B, bLocked ? 0.42f : 0.24f));
		if (ShadowTex) UI.Tile(ShadowTex, CX - 185.f * ShadowScale, BaseY - 26.f * ShadowScale, 370.f * ShadowScale, 82.f * ShadowScale, FLinearColor(0.f, 0.f, 0.f, 0.70f));

		float TopY = BaseY - 680.f;
		if (V.bValid)
		{
			const float RW = V.X1 - V.X0 + 1.f;
			const float RH = V.Y1 - V.Y0 + 1.f;
			const float K = (1920.f / 1080.f) / UDreamAshSpriteCache::GetCharacterPixelsPerUU(Info.FolderKey, int(V.TH));
			const float SW = RW * K;
			const float SH = RH * K;
			const float Floor = V.TH * AshFighterArt::FloorFraction;
			const float SlideIn = CursorPopAnim[Side] * 20.f * (Side == 0 ? -1.f : 1.f);
			const float Left = CX + SlideIn - K * (Side == 0 ? V.TW * 0.5f - V.X0 : V.X1 + 1.f - V.TW * 0.5f);
			const float Top = BaseY - K * (Floor - V.Y0);
			TopY = Top;
			const float U0 = V.X0 / V.TW, V0 = V.Y0 / V.TH, U1 = (V.X1 + 1.f) / V.TW, V1 = (V.Y1 + 1.f) / V.TH;
			const FVector2D UV0 = (Side == 1) ? FVector2D(U1, V0) : FVector2D(U0, V0);
			const FVector2D UV1 = (Side == 1) ? FVector2D(U0, V1) : FVector2D(U1, V1);

			if (bLocked)
			{
				if (RaysTex)
				{
					const float RA = FMath::Clamp(0.54f * FMath::Exp(-LockAge * 1.0f) + 0.16f, 0.f, 0.78f);
					const float RS = SH * 1.28f;
					UI.Tile(RaysTex, CX - RS * 0.5f, BaseY - SH * 0.50f - RS * 0.5f, RS, RS,
						FLinearColor(ColGold.R * RA, ColGold.G * RA, ColGold.B * RA, 1.f),
						SE_BLEND_Additive, FVector2D(0.f, 0.f), FVector2D(1.f, 1.f), LockAge * 50.f * (Side == 0 ? 1.f : -1.f), FVector2D(0.5f, 0.5f));
				}
				UI.Tile(V.Tex, Left, Top, SW, SH, FLinearColor::White, SE_BLEND_Translucent, UV0, UV1);
				const float FlashA = FMath::Exp(-LockAge * 5.2f) * 0.88f;
				if (FlashA > 0.02f)
				{
					UI.Tile(V.Tex, Left, Top, SW, SH, FLinearColor(1.f * FlashA, 0.96f * FlashA, 0.88f * FlashA, 1.f), SE_BLEND_Additive, UV0, UV1);
				}
				if (GlowTex && LockAge < 1.15f)
				{
					for (int32 i = 0; i < 20; ++i)
					{
						const float Sa = float(i) * 2.39996f + 0.7f;
						const float Sr = 0.18f + 0.82f * FMath::Frac(FMath::Sin(float(i) * 5.31f + 2.f) * 9431.7f);
						const float Reach = (SH * 0.44f) * Sr * (1.f - FMath::Exp(-LockAge * 3.4f)) + 34.f;
						const float PX = CX + FMath::Cos(Sa) * Reach * 0.82f;
						const float PY = BaseY - SH * 0.45f + FMath::Sin(Sa) * Reach * 0.62f - LockAge * 65.f;
						const float Size = 10.f + 18.f * FMath::Frac(FMath::Sin(float(i) * 3.77f) * 731.3f);
						const float A = FMath::Clamp(1.f - LockAge / 1.1f, 0.f, 1.f) * 0.68f;
						UI.Tile(GlowTex, PX - Size, PY - Size, Size * 2.f, Size * 2.f, FLinearColor(1.f * A, 0.86f * A, 0.50f * A, 1.f), SE_BLEND_Additive);
					}
				}
			}
			else
			{
				UI.Tile(V.Tex, Left, Top, SW, SH, FLinearColor::White, SE_BLEND_Translucent, UV0, UV1);
			}
		}

		if (bActive)
		{
			const float TY = FMath::Max(118.f, TopY - 34.f) + FMath::Sin(Time * 5.f + Side) * 6.f;
			UI.Glow(CX, TY + 10.f, 44.f, 28.f, FLinearColor(Accent.R, Accent.G, Accent.B, 0.42f));
			UI.Tri(CX - 18.f, TY, CX + 18.f, TY, CX, TY + 24.f, Accent);
			UI.Tri(CX - 12.f, TY - 8.f, CX + 12.f, TY - 8.f, CX, TY + 10.f, FLinearColor(1.f, 0.96f, 0.88f, 0.70f));
		}
	}

	// ---------------------------------------------------------------
	// Blazing central VS emblem between the two dossiers
	// ---------------------------------------------------------------
	{
		const float VsPulse = 1.0f + (bAllLocked ? 0.06f * FMath::Sin(Time * 8.f) : 0.02f * FMath::Sin(Time * 2.8f));
		UI.Glow(960.f, 418.f, 150.f * VsPulse, 150.f * VsPulse, FLinearColor(1.f, 0.48f, 0.16f, bAllLocked ? 0.38f : 0.20f));
		if (RaysTex)
		{
			const float RA = bAllLocked ? 0.34f : 0.14f;
			const float RS = 270.f * VsPulse;
			UI.Tile(RaysTex, 960.f - RS * 0.5f, 418.f - RS * 0.5f, RS, RS,
				FLinearColor(ColGold.R * RA, ColGold.G * RA, ColGold.B * RA, 1.f),
				SE_BLEND_Additive, FVector2D(0.f, 0.f), FVector2D(1.f, 1.f), Time * 32.f, FVector2D(0.5f, 0.5f));
		}
		UI.DrawLabelTex(TEXT("menu_vs.png"), 960.f, 418.f, 168.f * VsPulse, 210.f, 1);
	}

	// ---------------------------------------------------------------
	// Chamfered Fighter Dossiers (P1 left, P2 right)
	// ---------------------------------------------------------------
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const DreamAshUI::FRect R = DreamAshUI::SelectInfoPanel(Side);
		const bool bLocked = GM->bSelLocked[Side];
		const bool bActive = !bLocked && GM->ActiveSelectSide == Side && (Side == 0 || bP2Choosing);
		const FLinearColor Accent = (Side == 0) ? ColCyan : ColRed;
		const FLinearColor Theme = (Side == 0) ? P1Theme : P2Theme;
		const int32 Idx = GM->SelIndex[Side];
		const FDreamAshSelectInfo& Info = ADreamAshGameMode::GetSelectInfo(Idx);

		if (bLocked || bActive)
		{
			UI.Glow(R.CX(), R.CY(), R.W * 0.62f, R.H * 0.58f, FLinearColor(Accent.R, Accent.G, Accent.B, bLocked ? 0.16f : 0.10f));
		}

		UI.BevelPanel(R.X, R.Y, R.W, R.H, 16.f,
			FLinearColor(0.044f + Theme.R * 0.05f, 0.045f + Theme.G * 0.05f, 0.084f + Theme.B * 0.05f, 0.94f),
			FLinearColor(0.015f, 0.016f, 0.032f, 0.97f),
			bLocked ? ColGold : FLinearColor(Accent.R, Accent.G, Accent.B, bActive ? 0.88f : 0.36f),
			bLocked ? ColGold : Accent, true);

		if (bLocked || bActive)
		{
			UI.Stripes(R.X + 18.f, R.Y + 4.f, R.W - 36.f, 14.f, 0.55f, bLocked ? 0.24f : 0.14f, bLocked ? ColGold : Accent);
		}

		// Header row
		const TCHAR* SideLabel = (Side == 0) ? TEXT("PLAYER 1") : (GM->bSelP2Human ? TEXT("PLAYER 2") : (GM->bTrainingMode ? TEXT("DUMMY") : TEXT("CPU")));
		UI.Text(SideLabel, R.X + 20.f, R.Y + 32.f, 17.5f, Accent, 0, 1, 0.6f);
		UI.SlashBox(R.X + R.W - 118.f, R.Y + 20.f, 94.f, 22.f, 6.f,
			bLocked ? ColGold : FLinearColor(0.10f, 0.11f, 0.18f, 0.95f),
			bLocked ? ColBrass : FLinearColor(0.05f, 0.055f, 0.09f, 0.95f));
		UI.Text(bLocked ? TEXT("READY") : TEXT("SELECTING"), R.X + R.W - 68.f, R.Y + 31.f, 11.5f, bLocked ? ColInk : FLinearColor(0.76f, 0.80f, 0.90f, 0.95f), 1, 1, 0.f);
		UI.Fill(R.X + 18.f, R.Y + 49.f, R.W - 36.f, 1.5f, FLinearColor(1.f, 1.f, 1.f, 0.14f));

		// Portrait in chamfered frame + Name sprite + Archetype pill + Tagline
		UI.BevelPanel(R.X + 16.f, R.Y + 58.f, 94.f, 94.f, 8.f,
			FLinearColor(0.02f, 0.022f, 0.04f, 0.96f), FLinearColor(0.01f, 0.012f, 0.024f, 0.98f),
			FLinearColor(Accent.R, Accent.G, Accent.B, 0.82f), FLinearColor(0, 0, 0, 0), false);
		if (UTexture2D* Port = UI.Ui(Info.Portrait))
		{
			UI.Tile(Port, R.X + 20.f, R.Y + 62.f, 86.f, 86.f, FLinearColor::White, SE_BLEND_Translucent,
				Side == 1 ? FVector2D(1.f, 0.f) : FVector2D(0.f, 0.f), Side == 1 ? FVector2D(0.f, 1.f) : FVector2D(1.f, 1.f));
		}
		if (UTexture2D* NameTex = UI.Ui(Info.NameSprite))
		{
			const float Aspect = float(NameTex->GetSizeX()) / FMath::Max(1.f, float(NameTex->GetSizeY()));
			const float NH = FMath::Min(40.f, (R.W - 134.f) / FMath::Max(0.1f, Aspect));
			UI.Tile(NameTex, R.X + 122.f, R.Y + 58.f, NH * Aspect, NH);
		}
		UI.SlashBox(R.X + 122.f, R.Y + 104.f, 96.f, 22.f, 6.f, FLinearColor(Theme.R, Theme.G, Theme.B, 0.90f), FLinearColor(Theme.R * 0.65f, Theme.G * 0.65f, Theme.B * 0.65f, 0.95f));
		UI.Text(Info.Archetype, R.X + 173.f, R.Y + 115.f, 12.5f, ColInk, 1, 1, 0.f);
		UI.Text(Info.Tagline, R.X + 124.f, R.Y + 141.f, 13.f, FLinearColor(0.76f, 0.80f, 0.90f, 0.96f), 0, 1, 0.4f);

		UI.Fill(R.X + 18.f, R.Y + 163.f, R.W - 36.f, 1.f, FLinearColor(1.f, 1.f, 1.f, 0.12f));

		// Skewed Segmented Energy Stat Bars (POWER / SPEED / DEFENSE)
		static const TCHAR* StatNames[3] = { TEXT("POWER"), TEXT("SPEED"), TEXT("DEFENSE") };
		const int32 StatVals[3] = { Info.Power, Info.Speed, Info.Defense };
		const FLinearColor StatCols[3] = { ColEmber, ColCyan, ColGold };
		for (int32 s = 0; s < 3; ++s)
		{
			const float SY = R.Y + 184.f + s * 30.f;
			UI.Text(StatNames[s], R.X + 20.f, SY, 13.5f, FLinearColor(0.80f, 0.85f, 0.94f, 0.96f), 0, 1, 0.4f);
			for (int32 k = 0; k < 5; ++k)
			{
				const float BX = R.X + 112.f + k * 40.f;
				const bool bLit = k < StatVals[s];
				if (bLit)
				{
					UI.SlashBox(BX, SY - 7.f, 34.f, 14.f, 5.f, StatCols[s],
						FLinearColor(StatCols[s].R * 0.62f, StatCols[s].G * 0.62f, StatCols[s].B * 0.62f, 0.96f));
					UI.Fill(BX + 5.f, SY - 6.f, 28.f, 3.f, FLinearColor(1.f, 1.f, 1.f, 0.35f));
				}
				else
				{
					UI.SlashBox(BX, SY - 7.f, 34.f, 14.f, 5.f, FLinearColor(0.08f, 0.09f, 0.14f, 0.95f), FLinearColor(0.05f, 0.055f, 0.09f, 0.95f));
				}
			}
		}

		// Home stage preview row
		UI.Fill(R.X + 18.f, R.Y + 266.f, R.W - 36.f, 1.f, FLinearColor(1.f, 1.f, 1.f, 0.10f));
		UI.Text(TEXT("STAGE"), R.X + 20.f, R.Y + 286.f, 12.f, ColGold, 0, 1, 0.4f);
		UI.Text(StageDisplayName(Idx), R.X + R.W - 20.f, R.Y + 286.f, 12.f, FLinearColor(0.82f, 0.86f, 0.94f, 0.94f), 2, 1, 0.4f);

		// Lock In Slashed Blade Button (inset 10px for clean parallelogram symmetry inside bevel panel)
		const DreamAshUI::FRect BRaw = DreamAshUI::SelectLockButton(Side);
		const DreamAshUI::FRect B{ BRaw.X, BRaw.Y, BRaw.W - 10.f, BRaw.H };
		const float Hv = HoverLockAnim[Side];
		if (bLocked)
		{
			UI.Glow(B.CX() + 5.f, B.CY(), B.W * 0.64f, B.H * 1.15f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.30f));
			UI.SlashBox(B.X, B.Y, B.W, B.H, 10.f, ColGold, ColBrass);
			UI.SlashFrame(B.X, B.Y, B.W, B.H, 10.f, 2.f, FLinearColor(1.f, 0.98f, 0.88f, 0.85f));
			UI.Text(TEXT("LOCKED IN"), B.CX() + 5.f, B.CY(), 18.5f, ColInk, 1, 1, 0.f);

			// Dramatic READY! stamp over subtle frosted ribbon + lock-in horizontal katana slash
			const float LockAge = FMath::Max(0.f, GM->SelLockAge[Side]);
			const float StampEase = 1.f - FMath::Pow(1.f - FMath::Clamp(LockAge / 0.16f, 0.f, 1.f), 3.f);
			const float StampSc = FMath::Lerp(1.65f, 1.0f, StampEase);
			UI.Fill(R.X + 8.f, R.Y + 184.f, R.W - 16.f, 64.f, FLinearColor(0.012f, 0.010f, 0.028f, 0.72f * StampEase));
			UI.Fill(R.X + 12.f, R.Y + 184.f, R.W - 24.f, 1.8f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.75f * StampEase));
			UI.Fill(R.X + 12.f, R.Y + 247.f, R.W - 24.f, 1.8f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.75f * StampEase));
			UI.DrawLabelTex(TEXT("badge_ready.png"), R.CX(), R.Y + 216.f, 60.f * StampSc, R.W - 44.f, 1);
			if (LockAge < 0.38f)
			{
				if (UTexture2D* Flare = UI.Ui(TEXT("slash_streak.png")))
				{
					const float FA = FMath::Square(1.f - LockAge / 0.38f) * 0.95f;
					UI.Tile(Flare, R.X - 60.f, R.Y + 188.f, R.W + 120.f, 56.f, FLinearColor(1.f * FA, 0.88f * FA, 0.55f * FA, 1.f), SE_BLEND_Additive);
				}
			}
		}
		else
		{
			const TCHAR* Label = (Side == 1 && !GM->bSelP2Human) ? TEXT("LOCK IN OPPONENT") : TEXT("LOCK IN FIGHTER");
			if (bActive)
			{
				const float Pulse = 0.72f + 0.28f * FMath::Sin(Time * 3.6f + Side);
				UI.Glow(B.CX(), B.CY(), B.W * 0.65f, B.H * 1.25f, FLinearColor(Accent.R, Accent.G, Accent.B, 0.22f + 0.12f * Pulse + 0.16f * Hv));
				UI.SlashBox(B.X, B.Y, B.W, B.H, 10.f,
					FLinearColor(Accent.R * (0.86f + 0.14f * Hv), Accent.G * (0.86f + 0.14f * Hv), Accent.B * (0.86f + 0.14f * Hv), 0.97f),
					FLinearColor(Accent.R * 0.58f, Accent.G * 0.58f, Accent.B * 0.58f, 0.98f));
				UI.SlashFrame(B.X, B.Y, B.W, B.H, 10.f, 2.f, FLinearColor(1.f, 1.f, 1.f, 0.60f + 0.35f * Hv));
				UI.Text(Label, B.CX() + 5.f, B.CY(), 17.5f, ColInk, 1, 1, 0.f);
			}
			else
			{
				UI.SlashBox(B.X, B.Y, B.W, B.H, 10.f,
					FLinearColor(0.065f + 0.04f * Hv, 0.072f + 0.04f * Hv, 0.12f + 0.04f * Hv, 0.95f),
					FLinearColor(0.028f, 0.032f, 0.060f, 0.96f));
				UI.SlashFrame(B.X, B.Y, B.W, B.H, 10.f, 1.6f, FLinearColor(Accent.R, Accent.G, Accent.B, 0.45f + 0.45f * Hv));
				UI.Text(Label, B.CX() + 5.f, B.CY(), 16.5f, FLinearColor(0.86f, 0.90f, 0.98f, 0.95f), 1, 1, 0.3f);
			}
		}
	}

	// ---------------------------------------------------------------
	// Roster Strip: Chamfered Portrait Cards + Sleek Mystery Monoliths
	// ---------------------------------------------------------------
	{
		UTexture2D* CrestTex = UI.Ui(TEXT("crest.png"));

		// Sleek dark obsidian mystery plaques on flanks
		for (int32 side = 0; side < 2; ++side)
		{
			for (int32 k = 0; k < 4; ++k)
			{
				const DreamAshUI::FRect R = DreamAshUI::SelectLockedTile(side, k);
				const float Hv = (GM->HoverSelLockedTile == k) ? HoverLockedTileAnim : 0.f;
				UI.BevelPanel(R.X, R.Y, R.W, R.H, 8.f,
					FLinearColor(0.032f + 0.02f * Hv, 0.034f + 0.02f * Hv, 0.058f + 0.02f * Hv, 0.86f),
					FLinearColor(0.014f, 0.015f, 0.028f, 0.92f),
					FLinearColor(0.24f + 0.36f * Hv, 0.27f + 0.34f * Hv, 0.38f + 0.32f * Hv, 0.45f + 0.40f * Hv),
					FLinearColor(0, 0, 0, 0), false);
				if (k < 3)
				{
					if (CrestTex) UI.Tile(CrestTex, R.CX() - 22.f, R.CY() - 22.f, 44.f, 44.f, FLinearColor(0.45f + 0.30f * Hv, 0.48f + 0.28f * Hv, 0.62f + 0.24f * Hv, 0.28f + 0.32f * Hv));
					UI.Text(TEXT("LOCKED"), R.CX(), R.Y + R.H - 15.f, 9.5f, FLinearColor(0.48f + 0.26f * Hv, 0.52f + 0.24f * Hv, 0.64f, 0.78f), 1, 1, 0.f);
				}
				else
				{
					UI.Text(TEXT("???"), R.CX(), R.Y + 34.f, 22.f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.45f + 0.40f * Hv), 1, 1, 0.3f);
					UI.Text(TEXT("DLC"), R.CX(), R.Y + 64.f, 10.5f, FLinearColor(0.55f + 0.25f * Hv, 0.58f + 0.22f * Hv, 0.70f, 0.82f), 1, 1, 0.f);
				}
			}
		}

		// Playable Hero Cards
		for (int32 i = 0; i < ADreamAshGameMode::NumPlayableChars(); ++i)
		{
			const DreamAshUI::FRect R = DreamAshUI::SelectRosterTile(i);
			const FDreamAshSelectInfo& Info = ADreamAshGameMode::GetSelectInfo(i);
			const bool bP1Here = (GM->SelIndex[0] == i);
			const bool bP2Here = (GM->SelIndex[1] == i);
			const float Hv = HoverTileAnim[i];
			float Pop = 0.f;
			if (bP1Here) Pop = FMath::Max(Pop, CursorPopAnim[0]);
			if (bP2Here) Pop = FMath::Max(Pop, CursorPopAnim[1]);
			const float Sc = 1.f + 0.04f * Hv + 0.07f * Pop;
			const float X = R.X - (Sc - 1.f) * R.W * 0.5f;
			const float Y = R.Y - (Sc - 1.f) * R.H * 0.5f - 6.f * Hv;
			const float Wd = R.W * Sc;
			const float Ht = R.H * Sc;
			const FLinearColor CardAccent = (bP1Here && bP2Here) ? ColGold : (bP1Here ? ColCyan : (bP2Here ? ColRed : CharacterThemeColor(i)));

			if (bP1Here || bP2Here || Hv > 0.05f)
			{
				UI.Glow(X + Wd * 0.5f, Y + Ht * 0.5f, Wd * 0.76f, Ht * 0.66f,
					FLinearColor(CardAccent.R, CardAccent.G, CardAccent.B, (bP1Here || bP2Here ? 0.26f : 0.14f * Hv) + 0.06f * FMath::Sin(Time * 4.f)));
			}

			UI.BevelPanel(X, Y, Wd, Ht, 10.f,
				FLinearColor(0.05f, 0.055f, 0.095f, 0.96f), FLinearColor(0.018f, 0.020f, 0.038f, 0.98f),
				(bP1Here || bP2Here) ? CardAccent : FLinearColor(0.36f + 0.35f * Hv, 0.40f + 0.35f * Hv, 0.54f + 0.30f * Hv, 0.55f + 0.40f * Hv),
				(bP1Here || bP2Here) ? CardAccent : FLinearColor(0, 0, 0, 0), false);

			if (UTexture2D* Port = UI.Ui(Info.Portrait))
			{
				UI.Tile(Port, X + 7.f * Sc, Y + 8.f * Sc, Wd - 14.f * Sc, Wd - 14.f * Sc);
			}

			// Specular sweep across highlighted roster tile
			if (bP1Here || bP2Here)
			{
				if (UTexture2D* Sheen = UI.Ui(TEXT("sheen_diag.png")))
				{
					const float Sw = FMath::Fmod(Time * 0.7f + i * 0.3f, 2.2f);
					if (Sw < 1.f)
					{
						const float SA = 0.26f * FMath::Sin(PI * Sw);
						UI.Tile(Sheen, X + Sw * (Wd - 50.f), Y + 4.f, 70.f, Ht - 8.f, FLinearColor(1.f * SA, 0.96f * SA, 0.88f * SA, 1.f), SE_BLEND_Additive);
					}
				}
			}

			// Dark skewed name band at bottom of portrait tile
			UI.Fill(X + 5.f, Y + Ht - 46.f * Sc, Wd - 10.f, 40.f * Sc, FLinearColor(0.016f, 0.018f, 0.034f, 0.94f));
			UI.Fill(X + 8.f, Y + Ht - 46.f * Sc, Wd - 16.f, 2.f, FLinearColor(CardAccent.R, CardAccent.G, CardAccent.B, (bP1Here || bP2Here) ? 0.95f : 0.35f));
			UI.Text(ShortRosterName(i), X + Wd * 0.5f, Y + Ht - 26.f * Sc, 15.f * Sc, (bP1Here || bP2Here) ? FLinearColor::White : FLinearColor(0.84f, 0.88f, 0.96f, 1.f), 1, 1, 0.5f);

			// Sharp angled P1 / P2 chips
			if (bP1Here)
			{
				UI.SlashBox(X + 4.f, Y + 5.f, GM->bSelLocked[0] ? 52.f : 36.f, 22.f, 5.f, ColCyan, FLinearColor(0.08f, 0.62f, 0.78f, 0.98f));
				UI.Text(TEXT("P1"), X + (GM->bSelLocked[0] ? 32.f : 24.f), Y + 16.f, 12.f, ColInk, 1, 1, 0.f);
				if (GM->bSelLocked[0]) UI.Fill(X + 4.f, Y + 28.f, 52.f, 3.f, ColGold);
			}
			if (bP2Here)
			{
				const float CW = GM->bSelLocked[1] ? 52.f : 36.f;
				UI.SlashBox(X + Wd - 8.f - CW, Y + 5.f, CW, 22.f, 5.f, ColRed, FLinearColor(0.72f, 0.12f, 0.22f, 0.98f));
				UI.Text(TEXT("P2"), X + Wd - 6.f - CW * 0.5f, Y + 16.f, 12.f, FLinearColor::White, 1, 1, 0.f);
				if (GM->bSelLocked[1]) UI.Fill(X + Wd - 8.f - CW, Y + 28.f, CW, 3.f, ColGold);
			}
		}

		if (GM->HoverSelLockedTile >= 0)
		{
			const TCHAR* Msg = (GM->HoverSelLockedTile == 3) ? TEXT("FUTURE DLC FIGHTER  //  COMING SOON") : TEXT("LOCKED FIGHTER  //  COMING IN FUTURE UPDATE");
			const float TW = UI.TextW(Msg, 14.5f);
			const float PW = TW + 54.f;
			UI.SlashBox(960.f - PW * 0.5f, 774.f, PW, 34.f, 10.f, FLinearColor(0.045f, 0.045f, 0.078f, 0.96f), FLinearColor(0.02f, 0.02f, 0.04f, 0.98f));
			UI.SlashFrame(960.f - PW * 0.5f, 774.f, PW, 34.f, 10.f, 1.5f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.72f));
			UI.Text(Msg, 960.f + 5.f, 791.f, 14.5f, FLinearColor(1.f, 0.90f, 0.70f, 0.98f), 1, 1, 0.f);
		}
	}

	UI.BackButtonTopLeft(HoverTopBackAnim);

	TArray<TPair<FString, FString>> Hints = {
		{ TEXT("A / D  |  D-PAD"), TEXT("CHOOSE FIGHTER") },
		{ TEXT("ENTER / A / CLICK"), TEXT("LOCK IN") },
		{ TEXT("ESC / B"), TEXT("LOBBY") },
	};
	UI.ControlBar(Hints, GM->bTrainingMode ? TEXT("MODE: TRAINING LAB") : (GM->bSelP2Human ? TEXT("MODE: 2P LOCAL VERSUS") : TEXT("MODE: VS CPU BATTLE")));

	// Full-screen lock-in additive pulse
	for (int32 s = 0; s < 2; ++s)
	{
		if (GM->bSelLocked[s] && GM->SelLockAge[s] >= 0.f && GM->SelLockAge[s] < 0.42f)
		{
			const float AgeN = GM->SelLockAge[s] / 0.42f;
			const float A = 0.40f * FMath::Square(1.f - AgeN);
			const FLinearColor FC = (s == 0) ? FLinearColor(0.85f * A, 0.96f * A, 1.f * A, 1.f) : FLinearColor(1.f * A, 0.88f * A, 0.88f * A, 1.f);
			UI.Fill(0.f, 0.f, 1920.f, 1080.f, FC, SE_BLEND_Additive);
		}
	}
	UI.ScreenEntranceWipe(Age);
}

// =====================================================================================================================
// Loading / Full Anime Fighting-Game VS Matchup Screen
// =====================================================================================================================

void ADreamAshHUD::DrawLoading(FDrawCtx& UI)
{
	ADreamAshGameMode* GM = UI.GM;
	const float Time = UI.Time;
	const float Age = FMath::Max(0.f, GM->LoadingElapsed);

	const int32 P1Idx = ADreamAshGameMode::CharIndexFromId(GM->SelectedChar[0]);
	const int32 P2Idx = ADreamAshGameMode::CharIndexFromId(GM->SelectedChar[1]);
	const int32 StageIdx = (GM->LobbyBehavior == EDreamAshLobbyBehavior::TrainingDummy && !GM->bSelP2Human && P1Idx!=int(EDreamAshCharacterId::Viardic)) ? 1 : P1Idx;
	const FDreamAshSelectInfo& P1Info = ADreamAshGameMode::GetSelectInfo(P1Idx);
	const FDreamAshSelectInfo& P2Info = ADreamAshGameMode::GetSelectInfo(P2Idx);
	const FLinearColor P1Theme = CharacterThemeColor(P1Idx);
	const FLinearColor P2Theme = CharacterThemeColor(P2Idx);

	// Stage Painting Backdrop (darkened & atmospheric)
	UTexture2D* StageTex = UI.Cache ? UI.Cache->GetProjectTexture(StageBackdropPath(StageIdx)) : nullptr;
	if (!StageTex) StageTex = UI.Ui(TEXT("loading_bg.png"));
	if (StageTex) UI.Tile(StageTex, 0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.46f, 0.44f, 0.54f, 1.f));
	else UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.015f, 0.015f, 0.032f, 1.f));

	// Split Fighter-Color Dramatic Backlights
	UI.QuadGrad(
		FVector2D(0.f, 0.f), FVector2D(1090.f, 0.f), FVector2D(830.f, 1080.f), FVector2D(0.f, 1080.f),
		FLinearColor(P1Theme.R * 0.28f, P1Theme.G * 0.28f, P1Theme.B * 0.28f, 0.72f),
		FLinearColor(0.01f, 0.01f, 0.03f, 0.55f),
		FLinearColor(0.01f, 0.01f, 0.03f, 0.65f),
		FLinearColor(P1Theme.R * 0.16f, P1Theme.G * 0.16f, P1Theme.B * 0.16f, 0.85f));
	UI.QuadGrad(
		FVector2D(1090.f, 0.f), FVector2D(1920.f, 0.f), FVector2D(1920.f, 1080.f), FVector2D(830.f, 1080.f),
		FLinearColor(0.01f, 0.01f, 0.03f, 0.55f),
		FLinearColor(P2Theme.R * 0.28f, P2Theme.G * 0.28f, P2Theme.B * 0.28f, 0.72f),
		FLinearColor(P2Theme.R * 0.16f, P2Theme.G * 0.16f, P2Theme.B * 0.16f, 0.85f),
		FLinearColor(0.01f, 0.01f, 0.03f, 0.65f));

	// Kinetic scrolling fighter matchup ticker behind cut-ins
	UI.KineticTicker(260.f, FString::Printf(TEXT("%s   VS   %s   //   "), ShortRosterName(P1Idx), ShortRosterName(P2Idx)), 42.f, 0.055f, ColGold, 152.f);

	// Slam-in easing + continuous kinetic drift for BOTH fighters' high-res *_cut.png portraits!
	const float Slam = 1.f - FMath::Pow(1.f - FMath::Clamp(Age / 0.34f, 0.f, 1.f), 3.f);
	const float Drift = Age * 14.f;
	const float CutW = 1140.f;
	const float CutH = 642.f;
	const float CutY = 176.f;

	if (UTexture2D* Cut1 = UI.Ui(CutInFile(P1Idx)))
	{
		const float X1 = FMath::Lerp(-520.f, -96.f, Slam) + Drift;
		UI.Glow(X1 + 520.f, CutY + 320.f, 520.f, 380.f, FLinearColor(ColCyan.R, ColCyan.G, ColCyan.B, 0.24f));
		UI.Tile(Cut1, X1, CutY, CutW, CutH, FLinearColor::White, SE_BLEND_Translucent, FVector2D(0.f, 0.f), FVector2D(1.f, 1.f));
	}
	if (UTexture2D* Cut2 = UI.Ui(CutInFile(P2Idx)))
	{
		const float X2 = FMath::Lerp(1300.f, 876.f, Slam) - Drift;
		UI.Glow(X2 + 520.f, CutY + 320.f, 520.f, 380.f, FLinearColor(ColRed.R, ColRed.G, ColRed.B, 0.24f));
		UI.Tile(Cut2, X2, CutY, CutW, CutH, FLinearColor::White, SE_BLEND_Translucent, FVector2D(1.f, 0.f), FVector2D(0.f, 1.f));
	}

	// Diagonal Obsidian & Molten-Gold Clash Seam slicing down the middle
	UI.QuadGrad(
		FVector2D(1078.f, 0.f), FVector2D(1106.f, 0.f), FVector2D(846.f, 1080.f), FVector2D(818.f, 1080.f),
		FLinearColor(0.01f, 0.008f, 0.022f, 0.96f), FLinearColor(0.01f, 0.008f, 0.022f, 0.96f),
		FLinearColor(0.01f, 0.008f, 0.022f, 0.96f), FLinearColor(0.01f, 0.008f, 0.022f, 0.96f));
	UI.QuadGrad(
		FVector2D(1089.f, 0.f), FVector2D(1095.f, 0.f), FVector2D(835.f, 1080.f), FVector2D(829.f, 1080.f),
		FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.95f), FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.95f),
		FLinearColor(ColEmber.R, ColEmber.G, ColEmber.B, 0.95f), FLinearColor(ColEmber.R, ColEmber.G, ColEmber.B, 0.95f));

	// Monumental Center VS Emblem + Rotating Sunburst + Sparks
	if (UTexture2D* Rays = UI.Ui(TEXT("rays_add.png")))
	{
		const float RA = 0.42f + 0.12f * FMath::Sin(Time * 4.f);
		const float RS = 760.f;
		UI.Tile(Rays, 960.f - RS * 0.5f, 456.f - RS * 0.5f, RS, RS,
			FLinearColor(ColGold.R * RA, ColGold.G * RA, ColGold.B * RA, 1.f),
			SE_BLEND_Additive, FVector2D(0.f, 0.f), FVector2D(1.f, 1.f), Time * 42.f, FVector2D(0.5f, 0.5f));
	}
	UI.Glow(960.f, 456.f, 340.f, 260.f, FLinearColor(1.f, 0.46f, 0.14f, 0.36f));
	const float VsSc = FMath::Lerp(1.65f, 1.0f, Slam) * (1.f + 0.03f * FMath::Sin(Time * 5.f));
	UI.DrawLabelTex(TEXT("menu_vs.png"), 960.f, 456.f, 310.f * VsSc, 460.f, 1);

	UI.Tile(UI.Ui(TEXT("vignette.png")), 0.f, 0.f, 1920.f, 1080.f, FLinearColor(1.f, 1.f, 1.f, 0.82f));
	UI.Embers(34, 1.0f, 80.f);
	UI.Scanlines(0.045f);

	// Top Fighter Name Ribbons (P1 Left, P2 Right)
	{
		// P1 Upper-Left Ribbon
		UI.SlashBox(-18.f, 28.f, 640.f, 128.f, 24.f, FLinearColor(0.025f, 0.030f, 0.062f, 0.92f), FLinearColor(0.012f, 0.014f, 0.032f, 0.96f));
		UI.SlashFrame(-18.f, 28.f, 640.f, 128.f, 24.f, 2.f, FLinearColor(ColCyan.R, ColCyan.G, ColCyan.B, 0.85f));
		UI.SlashBox(28.f, 38.f, 136.f, 26.f, 7.f, ColCyan, FLinearColor(0.08f, 0.62f, 0.78f, 0.98f));
		UI.Text(TEXT("PLAYER 1"), 100.f, 51.f, 14.f, ColInk, 1, 1, 0.f);
		if (UTexture2D* N1 = UI.Ui(P1Info.NameSprite))
		{
			const float NH = 64.f;
			const float NW = FMath::Min(440.f, NH * float(N1->GetSizeX()) / FMath::Max(1.f, float(N1->GetSizeY())));
			UI.Tile(N1, 30.f, 68.f, NW, NH);
		}
		UI.Text(FString::Printf(TEXT("%s  //  %s"), P1Info.Archetype, P1Info.Tagline), 32.f, 140.f, 14.5f, FLinearColor(0.84f, 0.90f, 0.98f, 0.95f), 0, 1, 0.5f);

		// P2 Upper-Right Ribbon
		UI.SlashBox(1298.f, 28.f, 640.f, 128.f, -24.f, FLinearColor(0.025f, 0.030f, 0.062f, 0.92f), FLinearColor(0.012f, 0.014f, 0.032f, 0.96f));
		UI.SlashFrame(1298.f, 28.f, 640.f, 128.f, -24.f, 2.f, FLinearColor(ColRed.R, ColRed.G, ColRed.B, 0.85f));
		const TCHAR* P2Badge = GM->bSelP2Human ? TEXT("PLAYER 2") : (GM->bTrainingMode ? TEXT("TRAINING DUMMY") : TEXT("CPU OPPONENT"));
		UI.SlashBox(1714.f, 38.f, 174.f, 26.f, -7.f, ColRed, FLinearColor(0.70f, 0.12f, 0.22f, 0.98f));
		UI.Text(P2Badge, 1798.f, 51.f, 13.f, FLinearColor::White, 1, 1, 0.f);
		if (UTexture2D* N2 = UI.Ui(P2Info.NameSprite))
		{
			const float NH = 64.f;
			const float NW = FMath::Min(440.f, NH * float(N2->GetSizeX()) / FMath::Max(1.f, float(N2->GetSizeY())));
			UI.Tile(N2, 1890.f - NW, 68.f, NW, NH);
		}
		UI.Text(FString::Printf(TEXT("%s  //  %s"), P2Info.Archetype, P2Info.Tagline), 1888.f, 140.f, 14.5f, FLinearColor(0.96f, 0.84f, 0.86f, 0.95f), 2, 1, 0.5f);
	}

	// Bottom Full-Width Cinema Loading Dock (Stage + Combat Tip + Energy Beam Gauge)
	{
		const float DockY = 876.f;
		const float DockH = 204.f;
		UI.Grad(0.f, DockY - 40.f, 1920.f, 40.f,
			FLinearColor(0.01f, 0.01f, 0.025f, 0.f), FLinearColor(0.01f, 0.01f, 0.025f, 0.f),
			FLinearColor(0.012f, 0.012f, 0.028f, 0.94f), FLinearColor(0.012f, 0.012f, 0.028f, 0.94f));
		UI.Grad(0.f, DockY, 1920.f, DockH,
			FLinearColor(0.022f, 0.022f, 0.045f, 0.96f), FLinearColor(0.022f, 0.022f, 0.045f, 0.96f),
			FLinearColor(0.010f, 0.010f, 0.022f, 0.99f), FLinearColor(0.010f, 0.010f, 0.022f, 0.99f));
		UI.HexMesh(0.f, DockY, 1920.f, DockH, 0.18f);
		UI.Fill(0.f, DockY, 1920.f, 3.f, ColGold);

		// Left side: Rotating Crest + Stage Name + Combat Tip
		if (UTexture2D* Crest = UI.Ui(TEXT("crest.png")))
		{
			UI.Tile(Crest, 38.f, DockY + 34.f, 92.f, 92.f, FLinearColor(1.f, 0.88f, 0.62f, 0.95f),
				SE_BLEND_Translucent, FVector2D(0.f, 0.f), FVector2D(1.f, 1.f), Time * 24.f, FVector2D(0.5f, 0.5f));
		}
		UI.Text(TEXT("ARENA STAGE"), 150.f, DockY + 42.f, 13.f, ColGold, 0, 1, 0.4f);
		UI.Text(StageDisplayName(StageIdx), 150.f, DockY + 72.f, 26.f, FLinearColor(0.98f, 0.96f, 0.90f, 1.f), 0, 1, 0.7f);

		UI.SlashBox(150.f, DockY + 106.f, 64.f, 24.f, 6.f, ColGold, ColBrass);
		UI.Text(TEXT("TIP"), 185.f, DockY + 118.f, 13.f, ColInk, 1, 1, 0.f);
		{
			const TArray<FString>& Tips = ADreamAshGameMode::GetLoadingTips();
			const float TipFade = FMath::Clamp(FMath::Min((4.4f - GM->LoadingTipTimer) / 0.35f, GM->LoadingTipTimer / 0.35f), 0.f, 1.f);
			const FString Tip = Tips.IsValidIndex(GM->LoadingTipIndex) ? Tips[GM->LoadingTipIndex] : FString();
			TArray<FString> Lines;
			UI.Wrap(Tip, 810.f, 18.f, Lines);
			for (int32 li = 0; li < Lines.Num() && li < 2; ++li)
			{
				UI.Text(Lines[li], 232.f, DockY + 118.f + li * 28.f, 18.f, FLinearColor(0.88f, 0.91f, 0.98f, TipFade), 0, 1, 0.45f * TipFade);
			}
		}

		// Vertical brass divider
		UI.Fill(1082.f, DockY + 26.f, 2.f, DockH - 52.f, FLinearColor(ColBrass.R, ColBrass.G, ColBrass.B, 0.42f));

		// Right side: Loading Readout + Skewed Energy-Beam Progress Gauge
		const int32 Dots = 1 + (int32(Time * 2.8f) % 3);
		FString LoadStr = TEXT("PREPARING ARENA");
		for (int32 d = 0; d < Dots; ++d) LoadStr += TEXT(".");
		UI.Text(LoadStr, 1118.f, DockY + 56.f, 24.f, FLinearColor(0.95f, 0.94f, 0.92f, 1.f), 0, 1, 0.7f);

		const int32 Pct = FMath::Clamp(FMath::RoundToInt(GM->LoadingDisplayProgress * 100.f), 0, 100);
		UI.Digits(FString::Printf(TEXT("%d"), Pct), 1834.f, DockY + 26.f, 52.f, 2.f, ColGold, 2);
		UI.Text(TEXT("%"), 1844.f, DockY + 52.f, 24.f, ColEmber, 0, 1, 0.5f);

		const float BarX = 1118.f, BarY = DockY + 102.f, BarW = 750.f, BarH = 22.f;
		UI.SlashBox(BarX, BarY, BarW, BarH, 8.f, FLinearColor(0.055f, 0.058f, 0.10f, 0.98f), FLinearColor(0.025f, 0.028f, 0.052f, 0.98f));
		UI.SlashFrame(BarX, BarY, BarW, BarH, 8.f, 1.8f, FLinearColor(ColBrass.R, ColBrass.G, ColBrass.B, 0.65f));
		const float FillW = FMath::Max(0.f, BarW - 6.f) * GM->LoadingDisplayProgress;
		if (FillW > 2.f)
		{
			const FLinearColor BarCol = FMath::Lerp(ColCyan, ColGold, GM->LoadingDisplayProgress);
			UI.SlashBox(BarX + 3.f, BarY + 3.f, FillW, BarH - 6.f, 6.f, BarCol, FLinearColor(BarCol.R * 0.65f, BarCol.G * 0.65f, BarCol.B * 0.65f, 1.f));
			UI.Fill(BarX + 8.f, BarY + 4.f, FMath::Max(0.f, FillW - 6.f), 4.f, FLinearColor(1.f, 1.f, 1.f, 0.40f));
			UI.Glow(BarX + 4.f + FillW, BarY + BarH * 0.5f, 44.f, 26.f, FLinearColor(BarCol.R, BarCol.G, BarCol.B, 0.55f));
		}
		for (int32 t = 1; t < 10; ++t)
		{
			UI.Fill(BarX + BarW * (t * 0.1f) + 4.f, BarY + 3.f, 1.8f, BarH - 6.f, FLinearColor(0.01f, 0.01f, 0.02f, 0.72f));
		}

		UI.Text(FString::Printf(TEXT("WARMING COMBAT SPRITES   //   %s  VS  %s"), ShortRosterName(P1Idx), ShortRosterName(P2Idx)),
			BarX, DockY + 148.f, 14.f, FLinearColor(0.68f, 0.74f, 0.86f, 0.95f), 0, 1, 0.4f);
		UI.Text(FString::Printf(TEXT("%d / %d FRAMES"), GM->LoadingFilesDone, GM->LoadingFilesTotal),
			BarX + BarW, DockY + 148.f, 14.f, ColGold, 2, 1, 0.4f);
	}
}

// =====================================================================================================================
// Toast pill (Slashed Obsidian & Brass Feedback Banner)
// =====================================================================================================================

void ADreamAshHUD::DrawToast(FDrawCtx& UI)
{
	ADreamAshGameMode* GM = UI.GM;
	if (!GM || GM->ToastTimer <= 0.f || GM->ToastText.IsEmpty()) return;
	const float Alpha = FMath::Clamp(GM->ToastTimer / 0.30f, 0.f, 1.f);
	const float TW = UI.TextW(GM->ToastText, 16.5f);
	const float PW = TW + 72.f;
	const float PH = 40.f;
	// Top-right corner so notifications never obscure cards or buttons on any screen!
	const float PX = 1882.f - PW;
	const float PY = 20.f;
	UI.Glow(PX + PW * 0.5f, PY + PH * 0.5f, PW * 0.58f, 34.f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.16f * Alpha));
	UI.SlashBox(PX, PY, PW, PH, 10.f, FLinearColor(0.045f, 0.048f, 0.088f, 0.96f * Alpha), FLinearColor(0.018f, 0.020f, 0.040f, 0.98f * Alpha));
	UI.SlashFrame(PX, PY, PW, PH, 10.f, 1.8f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.88f * Alpha));
	UI.Diamond(PX + 24.f, PY + PH * 0.5f, 5.f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, Alpha));
	UI.Text(GM->ToastText, PX + PW * 0.5f + 10.f, PY + PH * 0.5f, 16.5f, FLinearColor(1.f, 0.96f, 0.88f, Alpha), 1, 1, 0.f);
}

// =====================================================================================================================
// Battle HUD (original screen-space layout, kept intact)
// =====================================================================================================================

void ADreamAshHUD::DrawFilledRect(float X, float Y, float W, float H, const FLinearColor& Color)
{
	if (Canvas && W > 0.f && H > 0.f)
	{
		DrawRect(Color, X, Y, W, H);
	}
}

void ADreamAshHUD::DrawBorderRect(float X, float Y, float W, float H, float Thickness, const FLinearColor& Color)
{
	DrawFilledRect(X, Y, W, Thickness, Color);
	DrawFilledRect(X, Y + H - Thickness, W, Thickness, Color);
	DrawFilledRect(X, Y, Thickness, H, Color);
	DrawFilledRect(X + W - Thickness, Y, Thickness, H, Color);
}

void ADreamAshHUD::DrawFighterBoxes(const ADreamAshFighter* Fighter, APlayerController* PC)
{
	if (!Fighter || !PC || !Canvas)
	{
		return;
	}

	auto DrawWorldBox = [&](const FBox2DFrame& B, const FLinearColor& Col)
	{
		const FVector WorldMin(B.CenterOffset.X - B.HalfExtents.X, 0.f, B.CenterOffset.Y + B.HalfExtents.Y);
		const FVector WorldMax(B.CenterOffset.X + B.HalfExtents.X, 0.f, B.CenterOffset.Y - B.HalfExtents.Y);
		FVector2D S1, S2;
		if (PC->ProjectWorldLocationToScreen(WorldMin, S1) && PC->ProjectWorldLocationToScreen(WorldMax, S2))
		{
			const float Left = FMath::Min(S1.X, S2.X);
			const float Top = FMath::Min(S1.Y, S2.Y);
			const float Width = FMath::Abs(S2.X - S1.X);
			const float Height = FMath::Abs(S2.Y - S1.Y);
			DrawFilledRect(Left, Top, Width, Height, FLinearColor(Col.R, Col.G, Col.B, 0.20f));
			DrawBorderRect(Left, Top, Width, Height, 2.f, Col);
		}
	};

	// Pushbox (Yellow)
	DrawWorldBox(Fighter->GetWorldPushbox(), FLinearColor(1.f, 0.9f, 0.1f, 0.9f));

	// Body Hurtbox (Green, or White if Fully Invulnerable)
	const FLinearColor BodyCol = Fighter->IsFullyInvulnerableNow()
		? FLinearColor(1.f, 1.f, 1.f, 0.95f)
		: FLinearColor(0.15f, 0.95f, 0.35f, 0.9f);
	DrawWorldBox(Fighter->GetWorldBodyHurtbox(), BodyCol);

	// Head Hurtbox (Cyan when 2H Head-Invulnerable! Blue otherwise)
	const FLinearColor HeadCol = (Fighter->IsFullyInvulnerableNow() || Fighter->IsHeadInvulnerableNow())
		? FLinearColor(0.1f, 0.95f, 1.f, 0.95f)
		: FLinearColor(0.2f, 0.65f, 1.f, 0.9f);
	DrawWorldBox(Fighter->GetWorldHeadHurtbox(), HeadCol);

	// Active Hitbox (Crimson Red)
	FBox2DFrame Hit;
	ADreamAshFighter::FStrikeList Sections;
	if (Fighter->GetActiveWorldHitbox(Hit,&Sections))
	{
		if(Sections.IsEmpty())Sections.Add(Hit);
		for(const auto& Part:Sections)DrawWorldBox(Part,FLinearColor(1.f,.12f,.18f,1.f));
	}
}

void ADreamAshHUD::DrawBattleHUD(ADreamAshGameMode* GM)
{
	if (!GM || !GM->FighterP1 || !GM->FighterP2)
	{
		return;
	}

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;

	const ADreamAshFighter* P1 = GM->FighterP1;
	const ADreamAshFighter* P2 = GM->FighterP2;

	// Canvas uses the same virtual coordinates as character select.
	FDrawCtx UI;
	UI.HUD=this; UI.GM=GM; UI.Canvas=Canvas; UI.Font=Font;
	UI.Cache=UDreamAshSpriteCache::Get(GetWorld());
	UI.PC=GetOwningPlayerController();
	UI.T=DreamAshUI::MakeTransform(W,H);
	UI.U=UI.T.Scale;
	UI.Time=GM->BattleRealTime;
	UI.Dt=GetWorld()->GetDeltaSeconds();
	float XL=0;
	if(Font) Canvas->TextSize(Font,TEXT("Ag"),XL,UI.FontH,1.f,1.f);
	const float P1X=W*.04f, P2X=W*.54f, TopY=H*.14f;
	const FLinearColor Ink(.009f,.008f,.023f,.96f), Brass(.78f,.42f,.13f), Light(1.f,.86f,.56f);
	auto Diamond=[&](float X,float Y,float R,const FLinearColor& C)
	{
		UI.Tri(X-R,Y,X,Y-R,X+R,Y,C);
		UI.Tri(X-R,Y,X,Y+R,X+R,Y,C);
	};
	auto Mark=[&](const TCHAR* File,float X,float Y,float Height,int32 Align)
	{
		auto* Tex=UI.Ui(File);
		if (!Tex) return;
		const float Width=Height*Tex->GetSizeX()/Tex->GetSizeY();
		UI.Tile(Tex,X-Width*Align*.5f,Y,Width,Height);
	};
	auto WorldPoint=[&](FVector2D Point)
	{
		FVector2D Screen{};
		if(UI.PC) UI.PC->ProjectWorldLocationToScreen(FVector(Point.X,0,Point.Y),Screen);
		return UI.T.ToVirtual(Screen.X,Screen.Y);
	};
	auto Flare=[&](const TCHAR* File,FVector2D Point,float Span,float Height,int32 Face,float Angle,float Opacity)
	{
		const FVector2D C=WorldPoint(Point);
		const float Scale=FMath::Abs(WorldPoint(Point+FVector2D(100,0)).X-C.X)*.01f;
		Span*=Scale; Height*=Scale;
		UI.Tile(UI.Ui(File),C.X-Span*.5f,C.Y-Height*.5f,Span,Height,FLinearColor(1,1,1,Opacity),SE_BLEND_Translucent,
			FVector2D(Face<0?1:0,0),FVector2D(Face<0?0:1,1),Angle,FVector2D(0.5f,0.5f));
	};
	if(GM->HomeStage==int(EDreamAshCharacterId::Viardic))
	{
		// Wind-driven petals fold around the midrib as they turn.
		const double T=GM->BattleRealTime;
		FCanvasTriangleItem Petals(FCanvasUVTri{},GWhiteTexture);
		Petals.BlendMode=SE_BLEND_Translucent;
		Petals.TriangleList.Reset();
		for(int I=0;I<44;++I)
		{
			const double V=T*(.77+.11*(I%6)), A=I*1.47+V*1.7;
			const double Y=FMath::Fmod(367.*I+V*74.,1070.)-60.;
			const double X=FMath::Fmod(823.*I+V*108.,2200.)+69.*FMath::Sin(A)-130.;
			const double R=I%4==0?9.:4.6;
			const FVector2D C(X,Y), Axis=FVector2D(FMath::Cos(A),FMath::Sin(A))*R;
			const FVector2D Fold=FVector2D(-Axis.Y,Axis.X)*(.61*FMath::Cos(A*1.8));
			const float Opacity=FMath::Clamp(float(1000-Y)/150.f,0.f,.8f);
			for(int Side:{-1,1})
			{
				auto& Face=Petals.TriangleList.AddDefaulted_GetRef();
				const FVector2D Wing=C+Fold*Side+Axis*.24;
				Face.V0_Pos=UI.T.ToScreen(X-Axis.X,Y-Axis.Y);
				Face.V1_Pos=UI.T.ToScreen(X+Axis.X,Y+Axis.Y);
				Face.V2_Pos=UI.T.ToScreen(Wing.X,Wing.Y);
				Face.V0_UV=Face.V1_UV=Face.V2_UV=FVector2D::ZeroVector;
				Face.V0_Color=Face.V1_Color=FLinearColor(.62f,.008f,.071f,Opacity);
				Face.V2_Color=Side>0?FLinearColor(1.f,.24f,.32f,Opacity):FLinearColor(.3f,.004f,.032f,Opacity);
			}
		}
		Canvas->DrawItem(Petals);
	}
	if(GM->HomeStage==int(EDreamAshCharacterId::Yuriho))
	{
		// Screen-space showers in two depths, with impacts tied to the street plane.
		// Batch every drop and ripple into a single transparent canvas item.
		FCanvasTriangleItem Shower(FCanvasUVTri{},GWhiteTexture);
		Shower.BlendMode=SE_BLEND_Translucent;
		Shower.TriangleList.Reset();
		auto Stroke=[&](FVector2D A,FVector2D B,float Radius,FLinearColor Tint)
		{
			const FVector2D Perp=FVector2D(A.Y-B.Y,B.X-A.X).GetSafeNormal()*Radius;
			auto Triangle=[&](FVector2D U,FVector2D V,FVector2D Z)
			{
				auto& Tri=Shower.TriangleList.AddDefaulted_GetRef();
				Tri.V0_Pos=UI.T.ToScreen(U.X,U.Y);
				Tri.V1_Pos=UI.T.ToScreen(V.X,V.Y);
				Tri.V2_Pos=UI.T.ToScreen(Z.X,Z.Y);
				Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=Tint;
				Tri.V0_UV=Tri.V1_UV=Tri.V2_UV=FVector2D::ZeroVector;
			};
			Triangle(A-Perp,A+Perp,B+Perp);
			Triangle(A-Perp,B+Perp,B-Perp);
		};
		const float Time=GM->BattleRealTime;
		const float FloorY=WorldPoint({0,0}).Y;
		for(int i=0;i<198;++i)
		{
			const bool Near=i%4==0;
			const float Speed=(Near?1730.f:1090.f)+float(i*167%570);
			const float Phase=FMath::Fmod(Time*Speed+i*337.f,1150.f);
			const float SX=FMath::Fmod(180.f+i*769.f-Phase*.083f,1980.f)-30;
			FVector2D Tip{SX,Phase-15};
			Stroke(Tip,Tip+FVector2D(Near?-3.2:-1.6,Near?37:18),Near?.85f:.52f,
				FLinearColor(.55f,.80f,1.f,Near?.25f:.13f));
		}
		for(int i=0;i<38;++i)
		{
			const float Age=FMath::Frac(Time*(1.47f+.17f*(i%6))+i*.61803f);
			const FVector2D Spot{double((i*533+37)%1920),FloorY-72.+(i*91)%227};
			const double R=2+Age*(13+(i*11)%21);
			FVector2D Prev=Spot+FVector2D(R,0);
			for(int n=1;n<=12;++n)
			{
				const double A=UE_TWO_PI*n/12.;
				const FVector2D Next=Spot+FVector2D(R*FMath::Cos(A),.116*R*FMath::Sin(A));
				Stroke(Prev,Next,.62f,FLinearColor(.46f,.78f,1,.35f*FMath::Square(1.f-Age)));
				Prev=Next;
			}
		}
		Canvas->DrawItem(Shower);
	}
	else UI.Embers(32,.9f,35);
	// A boundary materializes just outside the playable edge, behind the
	// fighter's silhouette. Never darken the painted stage at midscreen.
	for(int Side:{-1,1})
	{
		if(!GM->FighterP1 || !GM->FighterP2) continue;
		const double NearWall=FMath::Max(GM->FighterP1->PosXZ.X*Side,GM->FighterP2->PosXZ.X*Side);
		const float Fade=FMath::SmoothStep(800.,1010.,NearWall);
		if(Fade<=.001f) continue;
		const auto Base=WorldPoint({1066.*Side,0});
		const float K=FMath::Abs(WorldPoint({1066.*Side,1}).Y-Base.Y);
		const double R=K*16.;
		for(int Col=0;Col<4;++Col) for(int Row=0;Row<16;++Row)
		{
			const double CY=Base.Y-(Row+.5*(Col%2)+.5)*1.732*R;
			const double CX=Base.X+Side*(Col*1.5+.82)*R;
			const float Alpha=Fade*(1-Col*.23f)*(1-FMath::SmoothStep(9.f,16.f,float(Row)));
			const float Beat=.5f+.5f*FMath::Cos(UI.Time*2.4f-Row*.52f-Col*.63f);
			auto Node=[&](int J,double Size)
			{
				return FVector2D(CX+Side*Size*FMath::Cos(PI*J/3.),CY+Size*FMath::Sin(PI*J/3.));
			};
			for(int J=0;J<6;++J)
			{
				const FVector2D A=Node(J,R),B=Node(J+1,R),C=Node(J+1,R-1.3),D=Node(J,R-1.3);
				FLinearColor Glow(1,.059f,.078f,Alpha*(.26f+.25f*Beat));
				UI.Tri(A.X,A.Y,B.X,B.Y,C.X,C.Y,Glow);
				UI.Tri(A.X,A.Y,C.X,C.Y,D.X,D.Y,Glow);
				UI.Tri(CX,CY,C.X,C.Y,D.X,D.Y,FLinearColor(.85f,.03f,.045f,Alpha*(.035f+.085f*Beat)));
			}
		}
	}
	if(UI.PC)
	{
		const double Unit=FMath::Abs(WorldPoint({100,0}).X-WorldPoint({0,0}).X)*UI.U*.01;
		auto Project=[&](FVector2D P){const auto V=WorldPoint(P);return UI.T.ToScreen(V.X,V.Y);};
		float Dim=0;
		for(auto* F:{P1,P2})
			if(F->InEclipse())
			{
				const float Age=F->EclipseDuration-F->EclipseFrames;
				Dim=FMath::Max(Dim,(1-FMath::SmoothStep(5.f,37.f,Age))*.26f);
			}
		if(Dim>0) UI.Fill(0,0,1920,1080,FLinearColor(.074f,.001f,.024f,Dim));
		// Reflections follow the attack clock, including on a miss or guard.
		// These are visual echoes. They never create a playable Shadowself.
		for(const auto* Caster:{P1,P2})
		{
			const int Age=Caster->MirrorAge();
			if(Age<0 || Age>34 || !UI.Cache || GM->SuperFlashFramesRemaining>0)continue;
			const auto* Target=Caster==P1?P2:P1;
			const float Shade=FMath::SmoothStep(0.f,4.f,float(Age))*(1-FMath::SmoothStep(24.f,33.f,float(Age)));
			UI.Fill(0,0,1920,1080,FLinearColor(.003f,.009f,.038f,.30f*Shade));
			const double Scale=Unit/UI.U/UDreamAshSpriteCache::GetCharacterPixelsPerUU(TEXT("yuriho"),768);
			const auto Echo=[&](int Tick,int Sign,int Pass)
			{
				if(Tick<0 || Tick>13)return;
				static constexpr int Keys[]={3,4,5,5,5,9,9,6,6,7,7,8,8,8};
				const auto* Tex=UI.Cache->GetCharacterFrameTexture(TEXT("yuriho"),TEXT("super"),Keys[Tick]);
				if(!Tex)return;
				const float U=Tick/13.f;
				const float Opacity=FMath::SmoothStep(0.f,.23f,U)*(1-FMath::SmoothStep(.55f,1.f,U));
				const float Radius=Pass==0?206.f:Pass==1?230.f:193.f;
				const auto Foot=WorldPoint(Caster->MirrorFocus(*Target)+FVector2D(Sign*(Radius-88*U),(Pass==1?88-70*U:0)-101));
				const float W=Tex->GetSizeX()*Scale,H=Tex->GetSizeY()*Scale;
				const FVector2D A(Sign>0?1:0,0),B(Sign>0?0:1,1);
				const FLinearColor Ink=Pass==1?FLinearColor(1,.15f,.30f,1):FLinearColor(.19f,.84f,1,1);
				const float Y=Foot.Y-744*Scale;
				for(int J=2;J>0;--J)
					UI.Tile(Tex,Foot.X-W*.5f+Sign*J*23,Y+J*2,W,H,
						FLinearColor(Ink.R*4,Ink.G*4,Ink.B*4,Opacity*.26f/J),SE_BLEND_Translucent,A,B);
				UI.Tile(Tex,Foot.X-W*.5f+Sign*4,Y-1,W,H,FLinearColor(Ink.R*9,Ink.G*9,Ink.B*9,.76f*Opacity),SE_BLEND_Translucent,A,B);
				UI.Tile(Tex,Foot.X-W*.5f,Y,W,H,FLinearColor(Ink.R*2,Ink.G*2,Ink.B*2,.74f*Opacity),SE_BLEND_Translucent,A,B);
			};
			Echo(Age,Caster->FacingSign,0);
			Echo(Age-8,Caster->FacingSign,1);
			Echo(Age-23,Caster->FacingSign,2);
		}
		AshShow::Battle(Canvas,*GM,Project,Unit);
	}
	for(ADreamAshProjectile* Shot:GM->Shots())
	{
		if(!IsValid(Shot) || Shot->IsExpired()) continue;
		const auto& Move=Shot->GetMove();
		const int32 Face=Shot->GetFacing();
		const auto P=Shot->GetPosXZ();
		// Original hand-painted details stay inside their animated silhouettes.
		if(Move.Pattern=="Plate")
			Flare(TEXT("fx0.png"),P,174*AshFighterArt::Scale,268*AshFighterArt::Scale,Face,180,.76f);
		else if(Move.Pattern=="Seal") Flare(TEXT("fx3.png"),P,151,151,Face,0,.91f);
		else if(Move.Pattern=="Bat" || Move.Pattern=="Cat" || Move.Pattern=="Rat")
		{
			const bool Rat=Move.Pattern=="Rat", Bat=Move.Pattern=="Bat";
			const float R=(Rat?88.f:Bat?133.f:126.f)*AshFighterArt::Scale;
			const int Dir=Rat && FMath::Cos(Shot->Age*.105)<0?-Face:Face;
			FString File=FString::Printf(TEXT("%s%d.png"),*Move.Pattern.ToString().ToLower(),Shot->Age/5%4);
			Flare(*File,Bat?P:FVector2D(P.X,R*.5+(Rat?P.Y-18.:0.)),R,R,Dir,0,1);
		}
		else if(Move.Pattern=="Plunge") Flare(TEXT("fx8.png"),P,207*AshLance::Size,145*AshLance::Size,Face,47*Face,.74f);
		else if(Move.Pattern=="Rain" || Move.Pattern=="Lance" || Move.Pattern=="Thorn")
			Flare(TEXT("fx8.png"),P,203*AshLance::Size,147*AshLance::Size,Move.Pattern=="Lance"?Face:1,Move.Pattern=="Rain"?90:Move.Pattern=="Thorn"?-90:0,.72f);
		if(GM->bShowHitboxDebug)
		{
			const auto Half=Shot->GetHalfExtents();
			const auto A=WorldPoint(P-Half), B=WorldPoint(P+Half);
			UI.Fill(A.X,B.Y,B.X-A.X,A.Y-B.Y,FLinearColor(1,0.04f,0.05f,0.35f));
		}
	}
	for (auto* Fighter:{P1,P2})
	{
		if(Fighter->Spec.Id==EDreamAshCharacterId::Yuriho && (Fighter->ShadowLive || Fighter->ShadowCharge>0) && Fighter->State!=EFighterState::KO)
		{
			const bool Aim=Fighter->ShadowCharge!=0;
			const auto Spot=WorldPoint(Aim?Fighter->ShadowAim:Fighter->ShadowPos);
			const auto Tint=Fighter->PlayerIndex?ColRed:ColCyan;
			const float Pulse=.56f+.24f*FMath::Cos(Fighter->AnimationTick()*.15f);
			const float SX=FMath::Clamp(float(Spot.X),42.f,1878.f);
			const float SY=FMath::Clamp(float(Spot.Y),176.f,936.f);
			UI.Glow(SX,SY,74,17,FLinearColor(Tint.R,Tint.G,Tint.B,Pulse));
			if(Spot.X<42 || Spot.X>1878)
			{
				const float Dir=Spot.X<42?-1.f:1.f;
				UI.Tri(SX+16*Dir,SY,SX-6*Dir,SY-12,SX-6*Dir,SY+12,Tint);
			}
			else
			{
				Diamond(SX,SY,10,Ink);
				Diamond(SX,SY,7,Tint);
				if(Aim)Diamond(SX,SY,4,Ink);
				UI.Fill(SX-44,SY-1,29,2,Tint); UI.Fill(SX+15,SY-1,29,2,Tint);
			}
		}
		const auto Pos=Fighter->PosXZ;
		const int32 Face=Fighter->FacingSign;
		// Body-local attachments follow the drawing. World contacts stay on their hitboxes.
		auto Attached=[&](const TCHAR* File,FVector2D Offset,float Width,float Height,int32 Facing,float Angle,float Alpha)
		{
			constexpr float K=AshFighterArt::Scale;
			Flare(File,Pos+Offset*K,Width*K,Height*K,Facing,Angle,Alpha);
		};
		if(Fighter->Bound>0)
			Attached(TEXT("fx7.png"),FVector2D(0,99),175,207,Face,0,.62f);
		if(Fighter->Spec.Id==EDreamAshCharacterId::David && Fighter->State==EFighterState::Idle)
		{
			const auto Tip=WorldPoint(Pos+FVector2D(Face*28,186)*AshFighterArt::Scale);
			UI.Glow(Tip.X,Tip.Y,28,27,FLinearColor(1,.54f,.14f,.17f+.115f*FMath::Cos(Fighter->StateFrame*.056f)));
		}
		if(Fighter->State==EFighterState::Attack)
		{
			const auto& Act=Fighter->ActiveMove;
			const int Age=Fighter->StateFrame;
			if(Act.Pattern=="Plate" && Age<Act.StartupFrames)
				Attached(TEXT("fx0.png"),FVector2D(Face*(65+Age*3),122),174,268,Face,180,.37f+Age*.06f);
		}
		if(Fighter->bShield) Attached(TEXT("fx0.png"),FVector2D(88*Face,128),183,272,Face,180,.71f);
		if(Fighter->Spec.Id==EDreamAshCharacterId::Ludora)
		{

			
			for(int i=0;i<3;++i)
			{
				const auto& D=Fighter->Dolls[i];
				if(!D.HP && !D.Fade) continue;
				const bool Gone=D.HP<=0;
				if(Gone || D.Life<27)
				{
					const float T=Gone?1.f-D.Fade/32.f:D.Life/27.f;
					const float Alpha=FMath::Sin(PI*T);
					const float ShardH=i==0?144.f:i==1?207.f:219.f;
					const float R=i==2?112.f:i==1?78.f:60.f;
					const auto Ground=WorldPoint(D.Pos);
					const float U=FMath::Abs(WorldPoint(D.Pos+FVector2D(100,0)).X-Ground.X)*.01f*AshFighterArt::Scale;
					const FLinearColor Tint(Gone?1.f:.56f,.135f,1.f,Alpha*.88f);
					UI.Glow(Ground.X,Ground.Y-23*U,R*2.4*U,64*U,FLinearColor(.49f,.042f,1,Alpha*.46f));
					const float Radius=R*U*(Gone?.42f+.77f*T:1.f-.55f*T*T);
					for(int q=0;q<48;++q)
					{
						auto Arc=[&](int ix,float radial)
						{
							const float Theta=ix*UE_TWO_PI/48+T*(Gone?-2:2);
							return Ground+FVector2D(FMath::Cos(Theta)*radial,FMath::Sin(Theta)*radial*.19-4*U);
						};
						auto A=Arc(q,Radius),B=Arc(q+1,Radius),C=Arc(q+1,Radius-2*U),E=Arc(q,Radius-2*U);
						UI.Tri(A.X,A.Y,B.X,B.Y,C.X,C.Y,Tint);UI.Tri(C.X,C.Y,E.X,E.Y,A.X,A.Y,Tint);
						if(q%6==0){auto Tip=Arc(q+3,Radius*.53);UI.Tri(A.X,A.Y,B.X,B.Y,Tip.X,Tip.Y,Tint);}
					}
					for(int q=0;q<15;++q)
					{
						const float F=FMath::Frac(T*.82f+q*.315f);
						const float A=q*2.4f+i*1.2f+T*(Gone?-1:1);
						const auto Pt=Ground+FVector2D(R*U*FMath::Cos(A)*(Gone?.26+F:.88-.54*F),-U*ShardH*F*(Gone?.92:1.21));
						const float ShardW=U*(1.1f+q%3),L=ShardW*(Gone?2.4f:4.1f);
						FLinearColor ShardInk=Tint;ShardInk.A*=FMath::Sin(PI*F);
						UI.Tri(Pt.X-ShardW,Pt.Y,Pt.X+ShardW,Pt.Y,Pt.X+ShardW*FMath::Sin(A),Pt.Y-L,ShardInk);
						UI.Tri(Pt.X-ShardW,Pt.Y,Pt.X+ShardW,Pt.Y,Pt.X,Pt.Y+ShardW,FLinearColor(.94f,.7f,1,ShardInk.A));
					}
				}
				if(Gone) continue;
				const FName Key=D.Command;
				
				if(D.Tick>=0)
				{
					const auto& Hit=Fighter->Spec.ShadowMoves.FindChecked(Key);
					const int Swing=AshPuppet::StrikeIndex(Hit,D.Tick);
					if(Swing>=0)
					{
						const auto Strike=D.Pos+FVector2D(D.Face*Hit.Hitbox.CenterOffset.X,Hit.Hitbox.CenterOffset.Y);
						if(i!=2 && Key!="5L")Flare(TEXT("fx10.png"),Strike,153,134,D.Face,0,.85f);
						if(GM->bShowHitboxDebug)
						{
							const auto L=WorldPoint(Strike-Hit.Hitbox.HalfExtents),U=WorldPoint(Strike+Hit.Hitbox.HalfExtents);
							UI.Fill(L.X,U.Y,U.X-L.X,L.Y-U.Y,FLinearColor(1,.1f,0,.3f));
						}
					}
				}
				const bool Rising=D.Pos.Y>0 || (D.Tick>=0 && Key=="2H");
				const double Top=i!=2 ? AshPuppet::Canvas[i] :
					(Rising ? AshPuppet::Canvas[2]*.81 : AshPuppet::BlobBody);
				const auto Cap=WorldPoint(D.Pos+FVector2D(0,Top*AshFighterArt::Scale+8));
				UI.Fill(Cap.X-23,Cap.Y,46,5,FLinearColor(.05f,0,.08f,.9f));
				UI.Fill(Cap.X-22,Cap.Y+1,44.f*D.HP/AshPuppet::Health[i],3,FLinearColor(.75f,.35f,1));
			}
			
		}
		if(Fighter->State==EFighterState::Attack)
		{
			const auto& Move=Fighter->ActiveMove;
			const auto Age=Fighter->StateFrame;
			if(Move.Pattern=="Heal") Attached(TEXT("fx6.png"),FVector2D(0,187),242,421,1,0,.34f);
			if(Move.Pattern=="Hammer" && Fighter->Charge>3) Attached(TEXT("fx1.png"),FVector2D(0,238),145,145,1,Age*5,.6f);
		}
	}
	// Composite over the combat planes and below the HUD. One ink submission and
	// one light submission for all contacts, including mirror matches.
	auto HoldingGuard=[](const ADreamAshFighter* F)
	{
		return F->StunRemaining>0 && F->Impacts.guard.age>6 && F->Impacts.guard.type<=AshImpact::Kind::AirGuard &&
			(F->State==EFighterState::StandBlockstun || F->State==EFighterState::CrouchBlockstun || F->State==EFighterState::AirBlockstun);
	};
	if(UI.PC && (P1->Impacts.count || P2->Impacts.count || HoldingGuard(P1) || HoldingGuard(P2)))
	{
		FCanvasTriangleItem Paint(FCanvasUVTri{},GWhiteTexture),LightPass(FCanvasUVTri{},GWhiteTexture);
		Paint.BlendMode=SE_BLEND_Translucent;
		LightPass.BlendMode=SE_BLEND_Additive;
		Paint.TriangleList.Reset(1280);
		LightPass.TriangleList.Reset(512);
		const double Unit=FMath::Abs(WorldPoint({100,0}).X-WorldPoint({0,0}).X)*UI.U*.01;
		for(const auto* Fighter:{P1,P2})
		{
			// Draw the guard edge first. Only the edge follows the fighter.
			// The sparks, ring and fragments keep their world-space impact position.
			for(int Index=HoldingGuard(Fighter)?-1:0;Index<Fighter->Impacts.count;++Index)
			{
				auto Event=Index<0?Fighter->Impacts.guard:Fighter->Impacts.events[Index];
				if(Index<0)
				{
					const auto Half=Event.type==AshImpact::Kind::LowGuard ? Fighter->Spec.CrouchingHurtboxHalf : Fighter->Spec.StandingHurtboxHalf;
					Event.sign=Fighter->FacingSign;
					Event.worldX=float(Fighter->PosXZ.X+Event.sign*(Half.X+4));
					Event.worldZ=float(Fighter->PosXZ.Y+Half.Y*1.065);
				}
				const FVector2D V=WorldPoint({Event.worldX,Event.worldZ});
				const FVector2D Origin=UI.T.ToScreen(V.X,V.Y);
				auto Pixel=[&](AshImpact::P Q)
				{
					return Origin+FVector2D(Q.x*Unit*Event.sign,Q.y*Unit);
				};
				auto Emit=[&](AshImpact::P A,AshImpact::P B,AshImpact::P C,
					AshImpact::Color CA,AshImpact::Color CB,AshImpact::Color CC,bool bAdd)
				{
					auto Tint=[bAdd](AshImpact::Color Col)
					{
						return bAdd ? FLinearColor(Col.r*Col.a,Col.g*Col.a,Col.b*Col.a,1) :
							FLinearColor(Col.r,Col.g,Col.b,Col.a);
					};
					auto& Face=(bAdd?LightPass:Paint).TriangleList.AddDefaulted_GetRef();
					Face.V0_Pos=Pixel(A);Face.V0_Color=Tint(CA);
					Face.V1_Pos=Pixel(B);Face.V1_Color=Tint(CB);
					Face.V2_Pos=Pixel(C);Face.V2_Color=Tint(CC);
					Face.V0_UV=Face.V1_UV=Face.V2_UV=FVector2D::ZeroVector;
				};
				AshImpact::Paint(Event,Emit,Index<0?float(Fighter->StunRemaining):0.f);
			}
		}
		if(!Paint.TriangleList.IsEmpty()) Canvas->DrawItem(Paint);
		if(!LightPass.TriangleList.IsEmpty()) Canvas->DrawItem(LightPass);
	}
	UI.Tile(UI.Ui(TEXT("vignette.png")),0,0,1920,1080,FLinearColor(1,1,1,0.49f));
	UI.Grad(0,0,1920,202,FLinearColor(0,0,0.01f,0.7f),FLinearColor(0,0,0.01f,0.7f),FLinearColor::Transparent,FLinearColor::Transparent);
	for(int32 Side=0; Side<2; ++Side)
	{
		const auto* F=Side?P2:P1;
		const auto* Enemy=Side?P1:P2;
		const auto& Info=ADreamAshGameMode::GetSelectInfo(int32(F->Spec.Id));
		auto X=[Side](float V){return Side ? 1920-V : V;};
		auto Bar=[&](float L,float Y,float Width,float Height,FLinearColor Color){ UI.Fill(X(L+(Side?Width:0)),Y,Width,Height,Color); };
		auto Slash=[&](float L,float Y,float Width,float Height,float Cut,FLinearColor Color)
		{
			UI.Tri(X(L),Y,X(L+Width),Y,X(L+Width-Cut),Y+Height,Color);
			UI.Tri(X(L),Y,X(L+Width-Cut),Y+Height,X(L+Cut),Y+Height,Color);
		};
		const FLinearColor Accent=Side ? FLinearColor(1,0.16f,0.23f) : FLinearColor(0.04f,0.71f,1);
		const float HP=float(F->CurrentHP)/F->Spec.MaxHP;
		float& Trail=Side?TrailingHP_P2:TrailingHP_P1;
		Trail=FMath::Max(HP,F->ComboCounter>0 ? Trail : FMath::FInterpTo(Trail,HP,UI.Dt,4.f));
		Slash(42,43,861,55,43,Ink);
		Slash(52,46,843,47,39,Brass);
		Slash(60,49,826,42,33,Ink);
		Bar(114,55,729,27,FLinearColor(0.17f,0.015f,0.03f));
		Bar(114,55,729*Trail,27,FLinearColor(0.89f,0.17f,0.05f));
		const FLinearColor HpColor=HP>.23f ? FLinearColor(0.27f,0.85f,0.54f) : FLinearColor(1,0.22f,0.08f);
		Bar(114,55,729*HP,27,HpColor);
		Bar(114,55,729*HP,10,FLinearColor(1,1,0.85f,0.49f));
		Bar(114,76,729*HP,6,FLinearColor(0,0.09f,0.06f,0.33f));
		for(int i=1;i<10;++i) Bar(114+i*72.9f,55,1.7f,27,FLinearColor(0,0,0,0.36f));
		Slash(147,92,328,40,35,Ink);
		Bar(161,91,323,3,Accent);
		Diamond(X(99),76,75,Ink); Diamond(X(99),76,69,Brass); Diamond(X(99),76,65,Ink);
		UI.Tile(UI.Ui(Info.Portrait),X(99)-48,28,96,96,FLinearColor::White,SE_BLEND_Translucent,FVector2D(Side,0),FVector2D(1-Side,1));
		Mark(Info.NameSprite,X(169),86,53,2*Side);
		for(int i=0;i<2;++i)
		{
			Diamond(X(815-i*34),113,14,Brass);
			Diamond(X(815-i*34),113,11,F->RoundsWon>i ? Light : Ink);
		}
		if(F->Spec.Id==EDreamAshCharacterId::Reiju)
		{
			for(int i=0;i<10;++i)
			{
				Diamond(X(505+i*22),111,11,Ink);
				Diamond(X(505+i*22),111,8,i<F->Beads ? Light : FLinearColor(0.22f,0.14f,0.09f));
			}
			if(F->BurstCooldown>0)
				UI.Text(FString::Printf(TEXT("BURST  %.1fs"),F->BurstCooldown/60.f),X(166),151,23,Light,2*Side,1,.9f,true);
		}
		if(F->Spec.Id==EDreamAshCharacterId::Yuriho)
		{
			const bool Aim=F->ShadowCharge>0;
			const bool Ready=F->ShadowLive;
			const auto Tint=Side?ColRed:ColCyan;
			Slash(480,91,260,43,20,Ink);
			const TCHAR* Status=Aim?TEXT("SHADOW  /  RELEASE"):Ready?TEXT("5.R1  /  BLINK"):TEXT("SHADOW  /  10");
			UI.Text(Status,X(607),109,17,Aim || Ready?Tint:Light,1,1,.92f,true);
			Bar(496,124,221,4,FLinearColor(.10f,.13f,.2f));
			const float Fill=Aim?float(F->ShadowCharge)/F->ShadowMaxCharge:Ready?1.f:FMath::Min(F->SuperMeter/1000.f,1.f);
			if(Fill>0) Bar(496,124,221*Fill,4,Tint);
		}
		if(F->Spec.Id==EDreamAshCharacterId::Mule && F->PlateCooldown>0)
			UI.Text(FString::Printf(TEXT("SHIELD  %.1fs"),FMath::CeilToInt(F->PlateCooldown/6.f)/10.f),X(166),151,23,Light,2*Side,1,.9f,true);
		if(F->InEclipse())
		{
			const float Seconds=FMath::CeilToInt(F->EclipseFrames/6.f)*.1f;
			const float Pulse=F->EclipseFrames<=60?.5f+.5f*FMath::Cos(F->EclipseFrames*.314159f):0.f;
			const FLinearColor Blood(1,.035f+.35f*Pulse,.095f+.19f*Pulse);
			Slash(478,91,299,46,23,Brass);
			Slash(481,93,293,42,21,Ink);
			UI.Text(FString::Printf(TEXT("ECLIPSE    %.1fs"),Seconds),X(627),107,21,Light,1,1,.98f,true);
			for(int i=0;i<5;++i)
			{
				const float L=510+46*i;
				const float Part=FMath::Clamp(F->EclipseFrames/60.f-i,0.f,1.f);
				Bar(L,122,42,6,FLinearColor(.21f,.028f,.052f));
				if(Part>0) Bar(L,122,42*Part,6,Blood);
			}
			Diamond(X(99),76,71,FLinearColor(1,.02f,.07f,.13f+.09f*Pulse));
		}
		const float Ratio=F->SuperMeter/10000.f;
		const auto Heat=Ratio>=.5f ? Light : Accent;
		Slash(37,987,635,54,44,Brass);
		Slash(45,990,619,47,40,Ink);
		Bar(110,1000,495,23,FLinearColor(0.08f,0.08f,0.13f));
		Bar(110,1000,495*Ratio,23,Heat);
		Bar(110,1001,495*Ratio,6,FLinearColor(1,1,1,0.45f));
		for(int i=1;i<10;++i) Bar(110+49.5f*i,998,i==5?4:2,28,Ink);
		Diamond(X(84),1010,52,Brass); Diamond(X(84),1010,48,Ink);
		UI.Digits(FString::FromInt(F->SuperMeter/100),X(84),994,32,-2,Light,1);
		UI.Text(F->InEclipse()?TEXT("FREE DRIVE"):Ratio>=.5f ? TEXT("DISTORTION READY") : TEXT("HEAT"),
			X(133),968,24,F->InEclipse()?Light:Heat,2*Side,1,0.95f,true);
		if(F->DashLinks && Enemy->ComboCounter>0)
			UI.Text(FString::Printf(TEXT("NEXT DASH  %d"),F->DashPrice()/100),X(423),968,21,F->SuperMeter>=F->DashPrice()?Light:ColRed,2*Side,1,.94f,true);
		if(F->Spec.Id==EDreamAshCharacterId::David)
		{
			Slash(57,912,584,39,23,Brass);
			Slash(62,915,574,33,21,Ink);
			UI.Text(TEXT("HOLY METER"),X(97),932,20,Light,2*Side,1,.95f,true);
			for(int i=0;i<8;++i)
			{
				Bar(261+i*43,922,39,19,i<F->HolyMeter?FLinearColor(1,.57f,.08f):FLinearColor(.16f,.13f,.11f));
				if(i<F->HolyMeter)Bar(261+i*43,922,39,5,FLinearColor(1,.92f,.58f));
			}
		}
		if(F->Spec.Id==EDreamAshCharacterId::Carmilla)
		{
			static const TCHAR* Pets[]={TEXT("CAT"),TEXT("BAT"),TEXT("RAT")};
			for(int i=0;i<3;++i)
			{
				const int Left=F->FamiliarTicks[i];
				UI.Text(Left?FString::Printf(TEXT("%s  %.1f"),Pets[i],FMath::CeilToInt(Left/6.f)/10.f):FString(Pets[i]),
					X(162+i*125),151,20,Left?Brass:Light,2*Side,1,.92f,true);
			}
		}
		if(Enemy->ComboCounter>1)
		{
			UI.Digits(FString::FromInt(Enemy->ComboCounter),X(140),226,94,-4,Light,1);
			UI.Text(Enemy->bComboEscapable ? TEXT("HITS ?") : TEXT("HITS"),X(208),289,39,Light,2*Side,1,0.9f,true);
			UI.Text(FString::Printf(TEXT("%d   DAMAGE"),Enemy->ComboDamage),X(101),343,23,ColText,2*Side,1,0.9f,true);
		}
		if(F->CalloutTimer>.0f && F->LastCalloutText!=TEXT("SUPER DISTORTION!!"))
			UI.Text(F->LastCalloutText,X(91),382,24,Light,2*Side,1,1,true);
	}
	Diamond(960,69,97,Ink); Diamond(960,69,92,Brass); Diamond(960,69,87,Ink);
	UI.Tile(UI.Ui(TEXT("crest.png")),882,-9,156,156,FLinearColor(1,0.65f,0.22f,0.3f));
	if(GM->IsTrainingMode())
	{
		UI.Text(TEXT("LAB"),960,66,34,Light,1,1,0.9f,true);
		UI.Text(GM->GetP2ModeDisplayString(),960,1016,18,ColText,1,1,0.9f,true);
		UI.Text(FString::Printf(TEXT("SELECT / %s: RESET POS    |    START / %s: PAUSE"),
			*FDreamAshSettings::KeyDisplayName(GM->Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::TrainingReset)]),
			*FDreamAshSettings::KeyDisplayName(GM->Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::Pause)])),
			960,1046,13.5f,ColGold,1,1,0.85f,true);
	}
	else if (GM->Settings.IsTimerInfinite())
	{
		UI.Text(TEXT("INF"),960,66,36,Light,1,1,0.9f,true);
	}
	else UI.Digits(FString::Printf(TEXT("%02d"),GM->GetDisplayTimerSeconds()),960,37,59,-4,Light,1);
	// ---------------- Multi-stage Match Intro / Closing Banner ----------------
	const bool bInBanter = !GM->IsTrainingMode() && (GM->RoundIntroPhase == ERoundIntroPhase::IntroBanterP1 || GM->RoundIntroPhase == ERoundIntroPhase::IntroBanterP2);
	const bool bIntroActive = !GM->IsTrainingMode() && !bInBanter && (GM->RoundIntroPhase != ERoundIntroPhase::None || GM->ActionBannerTailFrames > 0);
	if (bIntroActive)
	{
		auto DrawCard = [&](const TCHAR* File, float CX, float CY, float TargetH, float ScaleMul, float Alpha, bool bAdditive = false, FLinearColor Tint = FLinearColor::White)
		{
			UTexture2D* Tex = UI.Ui(File);
			if (!Tex || Alpha <= 0.004f) return;
			const float Wd = TargetH * ScaleMul * float(Tex->GetSizeX()) / FMath::Max(1.f, float(Tex->GetSizeY()));
			const float Ht = TargetH * ScaleMul;
			const FLinearColor Col = bAdditive
				? FLinearColor(Tint.R * Alpha, Tint.G * Alpha, Tint.B * Alpha, 1.f)
				: FLinearColor(Tint.R, Tint.G, Tint.B, Alpha);
			UI.Tile(Tex, CX - Wd * 0.5f, CY - Ht * 0.5f, Wd, Ht, Col, bAdditive ? SE_BLEND_Additive : SE_BLEND_Translucent);
		};

		const float PF = float(GM->RoundIntroPhaseFrame);
		const float PD = FMath::Max(1.f, float(GM->RoundIntroPhaseDuration));
		const float TNorm = FMath::Clamp(PF / PD, 0.f, 1.f);

		if (GM->RoundIntroPhase == ERoundIntroPhase::Time || GM->RoundIntroPhase == ERoundIntroPhase::TimeHasCome)
		{
			const float InAlpha = (GM->RoundIntroPhase == ERoundIntroPhase::Time)
				? FMath::SmoothStep(0.f, 14.f, PF)
				: 1.f;
			const float OutAlpha = (GM->RoundIntroPhase == ERoundIntroPhase::TimeHasCome)
				? (1.f - FMath::SmoothStep(PD - 16.f, PD, PF))
				: 1.f;
			const float BandA = InAlpha * OutAlpha;

			// Subtle cinematic letterbox bars + atmospheric dark center band
			UI.Fill(0.f, 0.f, 1920.f, 44.f * BandA, FLinearColor(0.01f, 0.008f, 0.02f, 0.72f * BandA));
			UI.Fill(0.f, 1080.f - 44.f * BandA, 1920.f, 44.f * BandA, FLinearColor(0.01f, 0.008f, 0.02f, 0.72f * BandA));
			UI.Fill(0.f, 420.f, 1920.f, 224.f, FLinearColor(0.014f, 0.009f, 0.032f, 0.66f * BandA));

			// Sweeping brass/ember hairline dividers
			const float LineW = 1480.f * FMath::SmoothStep(0.f, 22.f, GM->RoundIntroPhase == ERoundIntroPhase::Time ? PF : 22.f);
			UI.Fill(960.f - LineW * 0.5f, 420.f, LineW, 2.5f, FLinearColor(0.95f, 0.65f, 0.28f, 0.85f * BandA));
			UI.Fill(960.f - LineW * 0.5f, 642.f, LineW, 2.5f, FLinearColor(0.95f, 0.65f, 0.28f, 0.85f * BandA));
			UI.Glow(960.f, 532.f, 760.f, 170.f, FLinearColor(1.f, 0.45f, 0.16f, 0.16f * BandA));

			if (GM->RoundIntroPhase == ERoundIntroPhase::Time)
			{
				const float Ease = 1.f - FMath::Pow(1.f - FMath::Clamp(PF / 18.f, 0.f, 1.f), 3.f);
				const float Sc = FMath::Lerp(1.12f, 1.0f, Ease);
				DrawCard(TEXT("intro_time.png"), 960.f, 532.f, 178.f, Sc, InAlpha);
				const float Flash = FMath::Exp(-PF * 0.18f) * 0.55f;
				if (Flash > 0.02f)
				{
					DrawCard(TEXT("intro_time.png"), 960.f, 532.f, 178.f, Sc * 1.02f, Flash, true, FLinearColor(1.f, 0.88f, 0.60f, 1.f));
				}
			}
			else
			{
				// Echo "TIME..." softly above while "THE TIME HAS COME..." commands center
				const float ComeIn = FMath::SmoothStep(0.f, 16.f, PF);
				const float SlideUp = FMath::SmoothStep(0.f, 18.f, PF);
				const float TimeEchoY = FMath::Lerp(532.f, 466.f, SlideUp);
				const float TimeEchoScale = FMath::Lerp(1.0f, 0.56f, SlideUp);
				const float TimeEchoAlpha = FMath::Lerp(0.95f, 0.48f, SlideUp) * OutAlpha;
				DrawCard(TEXT("intro_time.png"), 960.f, TimeEchoY, 178.f, TimeEchoScale, TimeEchoAlpha);

				const float ComeScale = FMath::Lerp(1.10f, 1.0f, FMath::Clamp(PF / 20.f, 0.f, 1.f));
				DrawCard(TEXT("intro_timecome.png"), 960.f, 566.f, 118.f, ComeScale, ComeIn * OutAlpha);
				const float GlowPulse = (0.35f + 0.15f * FMath::Sin(PF * 0.14f)) * ComeIn * OutAlpha;
				UI.Glow(960.f, 566.f, 820.f, 96.f, FLinearColor(1.f, 0.62f, 0.24f, GlowPulse));
			}
		}
		else if (GM->RoundIntroPhase == ERoundIntroPhase::RoundCall)
		{
			const float SlamT = FMath::Clamp(PF / 11.f, 0.f, 1.f);
			const float EaseOut = 1.f - FMath::Pow(1.f - SlamT, 3.f);
			const float OutAlpha = 1.f - FMath::SmoothStep(PD - 12.f, PD, PF);
			const float Scale = FMath::Lerp(1.62f, 1.0f, EaseOut);
			const FLinearColor Accent = GM->bIntroFinalRound ? FLinearColor(1.f, 0.22f, 0.16f, 1.f) : FLinearColor(1.f, 0.58f, 0.20f, 1.f);

			UI.Fill(0.f, 434.f, 1920.f, 206.f, FLinearColor(0.015f, 0.008f, 0.036f, 0.76f * OutAlpha));
			UI.Fill(0.f, 434.f, 1920.f, 3.5f, FLinearColor(Accent.R, Accent.G, Accent.B, 0.92f * OutAlpha));
			UI.Fill(0.f, 637.f, 1920.f, 3.5f, FLinearColor(Accent.R, Accent.G, Accent.B, 0.92f * OutAlpha));
			UI.Glow(960.f, 536.f, 780.f, 180.f, FLinearColor(Accent.R, Accent.G, Accent.B, (0.28f + 0.22f * (1.f - EaseOut)) * OutAlpha));

			const TCHAR* RoundFile = TEXT("intro_round1.png");
			if (GM->bIntroFinalRound) RoundFile = TEXT("intro_final.png");
			else if (GM->GetRoundNumber() == 2) RoundFile = TEXT("intro_round2.png");
			else if (GM->GetRoundNumber() >= 3) RoundFile = TEXT("intro_round3.png");

			DrawCard(RoundFile, 960.f, 526.f, 196.f, Scale, OutAlpha);
			const float ImpactFlash = FMath::Exp(-PF * 0.26f) * 0.80f;
			if (ImpactFlash > 0.02f)
			{
				DrawCard(RoundFile, 960.f, 526.f, 196.f, Scale * 1.04f, ImpactFlash, true, FLinearColor(1.f, 0.95f, 0.85f, 1.f));
			}

			const FString Sub = GM->bIntroFinalRound
				? TEXT("DECIDING ROUND  //  FIRST TO 2 WINS")
				: FString::Printf(TEXT("FIRST TO 2 WINS  //  P1  %d  -  %d  P2"), P1->RoundsWon, P2->RoundsWon);
			UI.Text(Sub, 960.f, 668.f, 22.f, FLinearColor(Light.R, Light.G, Light.B, 0.92f * OutAlpha), 1, 1, 0.85f * OutAlpha, true);
		}
		else
		{
			// "ACTION!" slam (frames 0..19 locked) + smooth zoom/fade tail (34..0 live!)
			const bool bInTail = (GM->RoundIntroPhase == ERoundIntroPhase::None);
			const float TailT = bInTail ? (1.f - float(GM->ActionBannerTailFrames) / 34.f) : 0.f;
			const float SlamT = bInTail ? 1.f : FMath::Clamp(PF / 8.f, 0.f, 1.f);
			const float EaseOut = 1.f - FMath::Pow(1.f - SlamT, 3.f);
			const float Scale = bInTail ? FMath::Lerp(1.02f, 1.28f, TailT) : FMath::Lerp(1.75f, 1.02f, EaseOut);
			const float Alpha = bInTail ? FMath::Pow(1.f - TailT, 1.6f) : 1.f;

			if (UTexture2D* Rays = UI.Ui(TEXT("rays_add.png")))
			{
				const float RA = (bInTail ? 0.35f * Alpha : 0.55f) * 0.75f;
				const float RS = 980.f * Scale;
				UI.Tile(Rays, 960.f - RS * 0.5f, 536.f - RS * 0.5f, RS, RS, FLinearColor(1.f * RA, 0.58f * RA, 0.18f * RA, 1.f),
					SE_BLEND_Additive, FVector2D(0.f, 0.f), FVector2D(1.f, 1.f), UI.Time * 95.f, FVector2D(0.5f, 0.5f));
			}
			UI.Glow(960.f, 536.f, 760.f * Scale, 220.f * Scale, FLinearColor(1.f, 0.52f, 0.16f, 0.42f * Alpha));
			DrawCard(TEXT("intro_action.png"), 960.f, 536.f, 250.f, Scale, Alpha);

			if (!bInTail)
			{
				const float Flash = FMath::Exp(-PF * 0.28f) * 0.90f;
				if (Flash > 0.02f)
				{
					DrawCard(TEXT("intro_action.png"), 960.f, 536.f, 250.f, Scale * 1.06f, Flash, true, FLinearColor(1.f, 0.96f, 0.85f, 1.f));
					UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(1.f * Flash * 0.25f, 0.88f * Flash * 0.25f, 0.65f * Flash * 0.25f, 1.f), SE_BLEND_Additive);
				}
			}
		}
	}
	else if (!GM->RoundBannerText.IsEmpty() && GM->BattleFadeIn < 0.36f)
	{
		const bool Closing = GM->bRoundClosing || GM->RoundBannerText.Contains(TEXT("SLASH")) || GM->RoundBannerText.Contains(TEXT("KO")) || GM->RoundBannerText.Contains(TEXT("TIME OVER"));
		UI.Fill(0.f, 481.f, 1920.f, 124.f, FLinearColor(0.015f, 0.008f, 0.04f, 0.68f));
		if (GM->RoundBannerText.Contains(TEXT("TIME OVER")))
		{
			UI.Text(TEXT("TIME OVER!"), 960.f, 542.f, 92.f, ColGold, 1, 1, 0.9f, true);
		}
		else
		{
			Mark(Closing ? TEXT("ko.png") : TEXT("fight.png"), 960.f, 450.f, 185.f, 1);
		}
		const FString Title = GM->IsTrainingMode() ? FString(StageDisplayName(GM->HomeStage)) : GM->RoundBannerText;
		UI.Text(Title, 960.f, 646.f, 27.f, Light, 1, 1, 0.9f, true);
	}
	if(GM->SuperFlashFramesRemaining>0)
	{
		const auto* F=GM->FlashSide ? P2 : P1;
		UI.Fill(0,0,1920,1080,FLinearColor(0.03f,0.008f,0.018f,0.76f));
		UI.Glow(1020,540,1250,460,F->Spec.ThemeColor*.84f);
		{
			AshShow::CanvasPass Accents;
			const int T=24-GM->SuperFlashFramesRemaining;
			const bool Right=F->FacingSign>0;
			Accents.Insert({AshShow::Art::Curtain,T,0,0,int(F->Spec.Id)},
				UI.T.ToScreen(Right?674:1246,523),Right?1:-1,UI.U);
			Accents.Submit(Canvas);
		}
		UI.Fill(0,267,1920,4,Brass); UI.Fill(0,813,1920,4,Brass);
		{
			const bool Left=F->FacingSign==1;
			const float D=FMath::Square(GM->SuperFlashFramesRemaining/24.f)*180;
			const FString File=F->Spec.FolderKey+TEXT("_cut.png");
			UI.Tile(UI.Ui(*File),Left?-D:501+D,14,1419,798,FLinearColor::White,SE_BLEND_Translucent,FVector2D(Left?0:1,0),FVector2D(Left?1:0,1));
			if(F->CurrentMoveId=="AltSuper")
			{
				const float Edge=Left?1810.f:110.f;
				const float X=Edge+(Left?D:-D)*.35f;
				const int Align=Left?2:0;
				UI.Fill(Left?X-710:X,674,710,3,Brass);
				UI.Text(TEXT("L2     /     A L T    D I S T O R T I O N"),X,644,27,Light,Align,1,.9f,true);
				const FString TitleFile=F->Spec.FolderKey+TEXT("_alt.png");
				if(auto* TitleArt=UI.Ui(*TitleFile))
				{
					const float Height=FMath::Min(115.f,965.f*TitleArt->GetSizeY()/TitleArt->GetSizeX());
					Mark(*TitleFile,X,738-Height*.5f,Height,Align);
				}
				else UI.Text(F->ActiveMove.DisplayName.ToUpper(),X,731,80,FLinearColor::White,Align,1,1.f,true);
			}
			else
			{
			const FString Name=F->Spec.Id==EDreamAshCharacterId::Reiju ? FString(TEXT("ten_suns.png")) : F->Spec.FolderKey+TEXT("_super.png");
			const bool MirrorTitle=F->Spec.Id==EDreamAshCharacterId::Yuriho;
			Mark(*Name,Left?1860:60,MirrorTitle?672:640,MirrorTitle?111:150,Left?2:0);
			UI.Text(F->InEclipse() ? TEXT("V A M P I R E     /     5 s") : TEXT("D I S T O R T I O N"),Left?1810:110,645,31,Light,Left?2:0,1,0.9f,true);
			}
		}
		
	}

	if (GM->bShowHitboxDebug)
	{
		if (APlayerController* PC = GetOwningPlayerController())
		{
			DrawFighterBoxes(P1, PC);
			DrawFighterBoxes(P2, PC);
		}
		if (P1->State == EFighterState::Attack)
		{
			DrawText(FString::Printf(TEXT("P1 Move: %s | Frame %d (Windup %d  Active %d  Recovery %d)"),
				*P1->ActiveMove.DisplayName, P1->StateFrame+1, P1->ActiveMove.StartupFrames, P1->ActiveMove.ActiveFrames, P1->ActiveMove.RecoveryFrames),
				FLinearColor(0.8f, 1.f, 0.8f, 1.f), P1X, TopY + 50.f, Font, 0.95f);
		}
		if (P2->State == EFighterState::Attack)
		{
			DrawText(FString::Printf(TEXT("P2 Move: %s | Frame %d (Windup %d  Active %d  Recovery %d)"),
				*P2->ActiveMove.DisplayName, P2->StateFrame+1, P2->ActiveMove.StartupFrames, P2->ActiveMove.ActiveFrames, P2->ActiveMove.RecoveryFrames),
				FLinearColor(1.f, 0.85f, 0.8f, 1.f), P2X, TopY + 50.f, Font, 0.95f);
		}
	}

	if (GM->HitboxToastSeconds > 0.f)
	{
		const FLinearColor ToastCol = GM->bShowHitboxDebug ? FLinearColor(1.f, 0.9f, 0.3f, 1.f) : FLinearColor(0.75f, 0.8f, 0.9f, 1.f);
		DrawFilledRect(W * 0.395f, H - 98.f, W * 0.21f, 28.f, FLinearColor(0.05f, 0.04f, 0.08f, 0.88f));
		DrawText(FString::Printf(TEXT("HITBOX DATA: %s"), GM->bShowHitboxDebug ? TEXT("ON") : TEXT("OFF")), ToastCol, W * 0.405f, H - 95.f, Font, 1.0f);
	}

	if(GM->bShowHitboxDebug) UI.Text(TEXT("F1  BOXES     F2  GUARD     F3  REFILL     F5  RELOAD     ESC  MENU"),960,933,21,Light,1,1,0.95f,true);

	// ---------------- Anime Fighting-Game Character Dialogue Banner (Opening Banter & Round Finish) ----------------
	if (!GM->DialogueSubtitleText.IsEmpty() && !GM->bBattlePaused)
	{
		const int32 SpkSide = (GM->DialogueSpeakerSide == 1) ? 1 : 0;
		const ADreamAshFighter* SpkF = (SpkSide == 0) ? P1 : P2;
		const int32 SpkCharIdx = SpkF ? ADreamAshGameMode::CharIndexFromId(SpkF->Spec.Id) : 0;
		const FDreamAshSelectInfo& SpkInfo = ADreamAshGameMode::GetSelectInfo(SpkCharIdx);
		const FLinearColor SpkAcc = (SpkSide == 0) ? ColCyan : ColRed;
		const float InEase = 1.f - FMath::Pow(1.f - FMath::Clamp(GM->DialogueAge / 0.18f, 0.f, 1.f), 3.f);

		if (bInBanter)
		{
			// Subtle cinema letterbox bars frame the pre-fight character exchange
			const float BarH = 34.f * InEase;
			UI.Fill(0.f, 0.f, 1920.f, BarH, FLinearColor(0.008f, 0.008f, 0.020f, 0.80f));
			UI.Fill(0.f, 1080.f - BarH, 1920.f, BarH, FLinearColor(0.008f, 0.008f, 0.020f, 0.80f));
		}

		const float BoxW = 1380.f;
		const float BoxH = 136.f;
		const float BoxX = (1920.f - BoxW) * 0.5f;
		const float BoxY = 812.f + (1.f - InEase) * 28.f;

		UI.Glow(BoxX + BoxW * 0.5f, BoxY + BoxH * 0.5f, BoxW * 0.54f, BoxH * 0.85f, FLinearColor(SpkAcc.R, SpkAcc.G, SpkAcc.B, 0.14f * InEase));
		UI.BevelPanel(BoxX, BoxY, BoxW, BoxH, 16.f,
			FLinearColor(0.038f, 0.040f, 0.076f, 0.94f * InEase),
			FLinearColor(0.014f, 0.015f, 0.032f, 0.97f * InEase),
			FLinearColor(SpkAcc.R, SpkAcc.G, SpkAcc.B, 0.82f * InEase),
			SpkAcc, true);

		// Speaker portrait bay (left for P1, right for P2)
		const float PortSz = 104.f;
		const float PortX = (SpkSide == 0) ? (BoxX + 20.f) : (BoxX + BoxW - 20.f - PortSz);
		const float PortY = BoxY + (BoxH - PortSz) * 0.5f;
		UI.BevelPanel(PortX, PortY, PortSz, PortSz, 10.f, ColInk, ColInk, FLinearColor(SpkAcc.R, SpkAcc.G, SpkAcc.B, 0.90f * InEase), FLinearColor(0, 0, 0, 0), false);
		if (UTexture2D* PortTex = UI.Ui(SpkInfo.Portrait))
		{
			UI.Tile(PortTex, PortX + 4.f, PortY + 4.f, PortSz - 8.f, PortSz - 8.f, FLinearColor(1.f, 1.f, 1.f, InEase), SE_BLEND_Translucent,
				SpkSide == 1 ? FVector2D(1.f, 0.f) : FVector2D(0.f, 0.f), SpkSide == 1 ? FVector2D(0.f, 1.f) : FVector2D(1.f, 1.f));
		}

		// Nameplate + Tag ribbon + Wrapped Spoken Quote
		const float TextL = (SpkSide == 0) ? (BoxX + 148.f) : (BoxX + 34.f);
		const float TextR = (SpkSide == 0) ? (BoxX + BoxW - 34.f) : (BoxX + BoxW - 148.f);
		const float MaxQuoteW = TextR - TextL;

		const FString NameDisp = GM->DialogueSpeakerName.IsEmpty() ? FString(ShortRosterName(SpkCharIdx)) : GM->DialogueSpeakerName;
		UI.Text(NameDisp, (SpkSide == 0) ? TextL : TextR, BoxY + 32.f, 22.f, FLinearColor(ColGold.R, ColGold.G, ColGold.B, InEase), (SpkSide == 0) ? 0 : 2, 1, 0.8f * InEase);

		if (!GM->DialogueTagText.IsEmpty())
		{
			const float TagW = FMath::Max(160.f, UI.TextW(GM->DialogueTagText, 12.f) + 30.f);
			const float TagX = (SpkSide == 0) ? (TextR - TagW) : TextL;
			UI.SlashBox(TagX, BoxY + 18.f, TagW, 24.f, 7.f, FLinearColor(SpkAcc.R, SpkAcc.G, SpkAcc.B, 0.88f * InEase),
				FLinearColor(SpkAcc.R * 0.60f, SpkAcc.G * 0.60f, SpkAcc.B * 0.60f, 0.94f * InEase));
			UI.Text(GM->DialogueTagText, TagX + TagW * 0.5f + 3.f, BoxY + 30.f, 12.f, FLinearColor(ColInk.R, ColInk.G, ColInk.B, InEase), 1, 1, 0.f);
		}
		UI.Fill(TextL, BoxY + 50.f, MaxQuoteW, 1.5f, FLinearColor(SpkAcc.R, SpkAcc.G, SpkAcc.B, 0.40f * InEase));

		const FString Quoted = FString::Printf(TEXT("\"%s\""), *GM->DialogueSubtitleText);
		TArray<FString> Lines;
		UI.Wrap(Quoted, MaxQuoteW, 22.f, Lines);
		for (int32 li = 0; li < Lines.Num() && li < 2; ++li)
		{
			UI.Text(Lines[li], (SpkSide == 0) ? TextL : TextR, BoxY + 76.f + li * 30.f, 22.f,
				FLinearColor(0.97f, 0.96f, 0.94f, InEase), (SpkSide == 0) ? 0 : 2, 1, 0.75f * InEase);
		}

		if (bInBanter)
		{
			UI.Text(TEXT("ENTER / A: SKIP INTRO"), BoxX + BoxW - 24.f, BoxY + BoxH + 18.f, 13.f,
				FLinearColor(0.74f, 0.78f, 0.88f, 0.85f * InEase), 2, 1, 0.6f);
		}
	}

	// Fade-in from black when entering battle
	if (GM->BattleFadeIn > 0.f)
	{
		DrawFilledRect(0.f, 0.f, W, H, FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(GM->BattleFadeIn / 0.75f, 0.f, 1.f)));
	}

	if (GM->bBattlePaused)
	{
		UI.Time = GM->UIRealTime;
		DrawBattlePauseOverlay(UI);
	}
	DrawToast(UI);
}

// =====================================================================================================================
// Post-Match Winner / Results Screen (AAA Slashed Obsidian & Burnished Brass Champion Showcase)
// =====================================================================================================================

void ADreamAshHUD::DrawMatchResults(FDrawCtx& UI)
{
	ADreamAshGameMode* GM = UI.GM;
	const float Time = UI.Time;
	const float Age = FMath::Max(0.f, GM->StateTime);

	const int32 WinSide = (GM->MatchWinnerSide == 1) ? 1 : 0;
	const int32 P1Idx = ADreamAshGameMode::CharIndexFromId(GM->SelectedChar[0]);
	const int32 P2Idx = ADreamAshGameMode::CharIndexFromId(GM->SelectedChar[1]);
	const int32 WinIdx = (WinSide == 0) ? P1Idx : P2Idx;
	const FDreamAshSelectInfo& WinInfo = ADreamAshGameMode::GetSelectInfo(WinIdx);
	const FDreamAshSelectInfo& P1Info = ADreamAshGameMode::GetSelectInfo(P1Idx);
	const FDreamAshSelectInfo& P2Info = ADreamAshGameMode::GetSelectInfo(P2Idx);
	const FLinearColor WinAccent = (WinSide == 0) ? ColCyan : ColRed;
	const FLinearColor WinTheme = CharacterThemeColor(WinIdx);

	// Atmospheric stage backdrop + dramatic diagonal winner cut-in watermark
	UTexture2D* Bg = UI.Cache ? UI.Cache->GetProjectTexture(StageBackdropPath(GM->HomeStage)) : nullptr;
	if (!Bg) Bg = UI.Ui(TEXT("character_select_bg.png"));
	if (Bg) UI.Tile(Bg, 0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.52f, 0.48f, 0.56f, 1.f));
	else UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(0.018f, 0.016f, 0.034f, 1.f));

	if (UTexture2D* WinCut = UI.Ui(CutInFile(WinIdx)))
	{
		UI.Tile(WinCut, -40.f, 80.f, 1180.f, 664.f, FLinearColor(0.65f + 0.35f * WinTheme.R, 0.65f + 0.35f * WinTheme.G, 0.65f + 0.35f * WinTheme.B, 0.16f));
	}

	// Angled obsidian monolith panel on the right for razor-sharp command readability
	UI.QuadGrad(
		FVector2D(1030.f, 0.f), FVector2D(1920.f, 0.f), FVector2D(1920.f, 1080.f), FVector2D(860.f, 1080.f),
		FLinearColor(0.012f, 0.012f, 0.030f, 0.72f), FLinearColor(0.008f, 0.008f, 0.022f, 0.96f),
		FLinearColor(0.008f, 0.008f, 0.022f, 0.98f), FLinearColor(0.012f, 0.012f, 0.030f, 0.80f));
	UI.QuadGrad(
		FVector2D(760.f, 0.f), FVector2D(1030.f, 0.f), FVector2D(860.f, 1080.f), FVector2D(590.f, 1080.f),
		FLinearColor(0.012f, 0.012f, 0.030f, 0.f), FLinearColor(0.012f, 0.012f, 0.030f, 0.72f),
		FLinearColor(0.012f, 0.012f, 0.030f, 0.80f), FLinearColor(0.012f, 0.012f, 0.030f, 0.f));
	UI.QuadGrad(
		FVector2D(1026.f, 0.f), FVector2D(1031.f, 0.f), FVector2D(861.f, 1080.f), FVector2D(856.f, 1080.f),
		FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.65f), FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.65f),
		FLinearColor(ColEmber.R, ColEmber.G, ColEmber.B, 0.18f), FLinearColor(ColEmber.R, ColEmber.G, ColEmber.B, 0.18f));

	UI.KineticTicker(420.f, FString::Printf(TEXT("VICTORY   //   %s   //   "), ShortRosterName(WinIdx)), 28.f, 0.045f, ColGold, 134.f);
	UI.Tile(UI.Ui(TEXT("vignette.png")), 0.f, 0.f, 1920.f, 1080.f, FLinearColor(1.f, 1.f, 1.f, 0.86f));
	UI.Scanlines(0.055f);
	UI.Embers(28, 1.0f, 180.f);

	// ---------------------------------------------------------------
	// Left showcase: Champion in full win pose + golden sunburst
	// ---------------------------------------------------------------
	const float EnterSlide = 1.f - FMath::Pow(1.f - FMath::Clamp(Age / 0.40f, 0.f, 1.f), 3.f);
	const float CharCX = FMath::Lerp(300.f, 480.f, EnterSlide);
	const float BaseY = 966.f;

	UI.Glow(CharCX, 570.f, 460.f, 440.f, FLinearColor(WinTheme.R, WinTheme.G, WinTheme.B, 0.22f + 0.05f * FMath::Sin(Time * 2.2f)));
	if (UTexture2D* ShadowTex = UI.Ui(TEXT("shadow.png")))
	{
		UI.Tile(ShadowTex, CharCX - 240.f, BaseY - 34.f, 480.f, 96.f, FLinearColor(0.f, 0.f, 0.f, 0.74f));
	}
	if (UTexture2D* RaysTex = UI.Ui(TEXT("rays_add.png")))
	{
		const float RA = FMath::Clamp(0.50f * FMath::Exp(-Age * 1.0f) + 0.16f, 0.f, 0.70f);
		const float RS = 980.f;
		UI.Tile(RaysTex, CharCX - RS * 0.5f, 540.f - RS * 0.5f, RS, RS, FLinearColor(ColGold.R * RA, ColGold.G * RA, ColGold.B * RA, 1.f),
			SE_BLEND_Additive, FVector2D(0.f, 0.f), FVector2D(1.f, 1.f), Time * 28.f, FVector2D(0.5f, 0.5f));
	}

	UTexture2D* WinTex = UI.Cache ? UI.Cache->GetCharacterFrameTexture(WinInfo.FolderKey, TEXT("win"), 0) : nullptr;
	if (!WinTex && UI.Cache)
	{
		WinTex = UI.Cache->GetCharacterFrameTexture(WinInfo.FolderKey, TEXT("idle"), 0);
	}
	if (WinTex)
	{
		const FTexturePlatformData* PD = WinTex->GetPlatformData();
		const float TW = PD ? float(PD->SizeX) : 1.f;
		const float TH = PD ? float(PD->SizeY) : 1.f;
		float X0 = 0.f, Y0 = 0.f, X1 = TW - 1.f, Y1 = TH - 1.f;
		int32 BX0 = 0, BY0 = 0, BX1 = 0, BY1 = 0;
		if (UI.Cache && UI.Cache->GetOpaqueBoundsPx(WinTex, BX0, BY0, BX1, BY1) && BX1 >= BX0 && BY1 >= BY0)
		{
			X0 = float(BX0); Y0 = float(BY0); X1 = float(BX1); Y1 = float(BY1);
		}
		const float RW = X1 - X0 + 1.f;
		const float RH = Y1 - Y0 + 1.f;
		const float Boost = 1.14f;
		const float K = Boost * (1920.f / 1080.f) / UDreamAshSpriteCache::GetCharacterPixelsPerUU(WinInfo.FolderKey, int32(TH));
		const float SW = RW * K;
		const float SH = RH * K;
		const float Floor = TH * AshFighterArt::FloorFraction;
		const float Left = CharCX - K * (TW * 0.5f - X0);
		const float Top = BaseY - K * (Floor - Y0);
		const FVector2D UV0(X0 / TW, Y0 / TH);
		const FVector2D UV1((X1 + 1.f) / TW, (Y1 + 1.f) / TH);

		UI.Tile(WinTex, Left, Top, SW, SH, FLinearColor::White, SE_BLEND_Translucent, UV0, UV1);
		const float FlashA = FMath::Exp(-Age * 4.5f) * 0.85f;
		if (FlashA > 0.02f)
		{
			UI.Tile(WinTex, Left, Top, SW, SH, FLinearColor(1.f * FlashA, 0.96f * FlashA, 0.86f * FlashA, 1.f), SE_BLEND_Additive, UV0, UV1);
		}
	}

	// Top-left Champion Identity Ribbon
	{
		const FString WinnerTag = (GM->MatchWinnerSide == 0)
			? TEXT("PLAYER 1 WINS")
			: ((GM->MatchWinnerSide == 1) ? (GM->bSelP2Human ? TEXT("PLAYER 2 WINS") : TEXT("CPU WINS")) : TEXT("MATCH DRAW"));
		UI.SlashBox(64.f, 64.f, 238.f, 38.f, 12.f, WinAccent, FLinearColor(WinAccent.R * 0.65f, WinAccent.G * 0.65f, WinAccent.B * 0.65f, 0.98f));
		UI.SlashFrame(64.f, 64.f, 238.f, 38.f, 12.f, 1.8f, FLinearColor(1.f, 1.f, 1.f, 0.72f));
		UI.Text(WinnerTag, 189.f, 83.f, 18.f, ColInk, 1, 1, 0.f);
		UI.DrawLabelTex(TEXT("badge_winner.png"), 324.f, 83.f, 38.f, 240.f, 0);

		if (UTexture2D* NameTex = UI.Ui(WinInfo.NameSprite))
		{
			const float NH = 92.f;
			const float NW = FMath::Min(560.f, NH * float(NameTex->GetSizeX()) / FMath::Max(1.f, float(NameTex->GetSizeY())));
			UI.Tile(NameTex, 62.f, 110.f, NW, NH);
		}
		UI.OrnateRule(260.f, 212.f, 196.f, ColGold);
		UI.Text(FString::Printf(TEXT("%s   //   %s"), WinInfo.Archetype, WinInfo.Tagline), 68.f, 238.f, 20.f, FLinearColor(0.95f, 0.92f, 0.86f, 0.98f), 0, 1, 0.8f);
	}

	// Lower-left 2-Round Match Victory Quote Plaque (displays the champion's unique post-match victory quote!)
	if (!GM->MatchWinQuoteText.IsEmpty())
	{
		const float QX = 64.f, QY = 858.f, QW = 886.f, QH = 136.f;
		const float QEase = 1.f - FMath::Pow(1.f - FMath::Clamp((Age - 0.14f) / 0.28f, 0.f, 1.f), 3.f);
		UI.BevelPanel(QX, QY + (1.f - QEase) * 24.f, QW, QH, 14.f,
			FLinearColor(0.036f, 0.036f, 0.072f, 0.92f * QEase),
			FLinearColor(0.014f, 0.014f, 0.030f, 0.96f * QEase),
			FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.78f * QEase),
			WinAccent, true);
		UI.SlashBox(QX + 22.f, QY + 14.f + (1.f - QEase) * 24.f, 152.f, 22.f, 6.f, ColGold, ColBrass);
		UI.Text(TEXT("VICTORY QUOTE"), QX + 101.f, QY + 25.f + (1.f - QEase) * 24.f, 11.5f, ColInk, 1, 1, 0.f);
		UI.Text(FString::Printf(TEXT("VS  %s"), ShortRosterName(WinSide == 0 ? P2Idx : P1Idx)),
			QX + QW - 24.f, QY + 25.f + (1.f - QEase) * 24.f, 12.5f, FLinearColor(0.76f, 0.80f, 0.90f, 0.92f * QEase), 2, 1, 0.4f);

		const FString Quoted = FString::Printf(TEXT("\"%s\""), *GM->MatchWinQuoteText);
		TArray<FString> QLines;
		UI.Wrap(Quoted, QW - 52.f, 21.f, QLines);
		for (int32 li = 0; li < QLines.Num() && li < 2; ++li)
		{
			UI.Text(QLines[li], QX + 26.f, QY + 64.f + li * 32.f + (1.f - QEase) * 24.f, 21.f,
				FLinearColor(0.98f, 0.96f, 0.90f, QEase), 0, 1, 0.75f * QEase);
		}
	}

	// ---------------------------------------------------------------
	// Right column: VICTORY header + Chamfered Score Plaque + 3 Slashed Command Blades
	// ---------------------------------------------------------------
	UI.Glow(1458.f, 168.f, 440.f, 150.f, FLinearColor(1.f, 0.58f, 0.18f, 0.26f + 0.06f * FMath::Sin(Time * 2.5f)));
	if (UTexture2D* VicTex = UI.Ui(TEXT("result_victory.png")))
	{
		const float VH = 148.f;
		const float VW = VH * float(VicTex->GetSizeX()) / FMath::Max(1.f, float(VicTex->GetSizeY()));
		const float Sc = FMath::Lerp(1.22f, 1.0f, EnterSlide);
		UI.Tile(VicTex, 1458.f - VW * Sc * 0.5f, 162.f - VH * Sc * 0.5f, VW * Sc, VH * Sc);
	}
	UI.OrnateRule(1458.f, 250.f, 290.f, ColGold);
	UI.Text(TEXT("MATCH COMPLETE   //   BEST OF THREE"), 1458.f, 278.f, 17.5f, ColGold, 1, 1, 0.75f);

	// Chamfered Obsidian & Brass Score Plaque
	{
		const float SX = 1126.f, SY = 314.f, SW = 666.f, SH = 232.f;
		UI.BevelPanel(SX, SY, SW, SH, 18.f,
			FLinearColor(0.048f, 0.048f, 0.088f, 0.95f), FLinearColor(0.016f, 0.016f, 0.036f, 0.98f),
			FLinearColor(ColGold.R, ColGold.G, ColGold.B, 0.78f), ColGold, true);
		UI.Stripes(SX + 20.f, SY + 5.f, SW - 40.f, 15.f, 0.5f, 0.18f, ColGold);

		// P1 Left
		UI.BevelPanel(SX + 30.f, SY + 32.f, 98.f, 98.f, 8.f, ColInk, ColInk, FLinearColor(ColCyan.R, ColCyan.G, ColCyan.B, WinSide == 0 ? 1.f : 0.45f), FLinearColor(0, 0, 0, 0), false);
		if (UTexture2D* P1Port = UI.Ui(P1Info.Portrait)) UI.Tile(P1Port, SX + 34.f, SY + 36.f, 90.f, 90.f);
		UI.Text(TEXT("PLAYER 1"), SX + 79.f, SY + 150.f, 14.f, ColCyan, 1, 1, 0.5f);
		UI.Text(ShortRosterName(P1Idx), SX + 79.f, SY + 174.f, 17.f, ColText, 1, 1, 0.5f);
		for (int32 i = 0; i < 2; ++i)
		{
			UI.Diamond(SX + 61.f + i * 36.f, SY + 204.f, 11.f, ColGold);
			UI.Diamond(SX + 61.f + i * 36.f, SY + 204.f, 7.5f, GM->MatchFinalScore[0] > i ? ColGold : ColInk);
		}

		// P2 Right
		UI.BevelPanel(SX + SW - 128.f, SY + 32.f, 98.f, 98.f, 8.f, ColInk, ColInk, FLinearColor(ColRed.R, ColRed.G, ColRed.B, WinSide == 1 ? 1.f : 0.45f), FLinearColor(0, 0, 0, 0), false);
		if (UTexture2D* P2Port = UI.Ui(P2Info.Portrait)) UI.Tile(P2Port, SX + SW - 124.f, SY + 36.f, 90.f, 90.f, FLinearColor::White, SE_BLEND_Translucent, FVector2D(1.f, 0.f), FVector2D(0.f, 1.f));
		UI.Text(GM->bSelP2Human ? TEXT("PLAYER 2") : TEXT("CPU"), SX + SW - 79.f, SY + 150.f, 14.f, ColRed, 1, 1, 0.5f);
		UI.Text(ShortRosterName(P2Idx), SX + SW - 79.f, SY + 174.f, 17.f, ColText, 1, 1, 0.5f);
		for (int32 i = 0; i < 2; ++i)
		{
			UI.Diamond(SX + SW - 97.f + i * 36.f, SY + 204.f, 11.f, ColGold);
			UI.Diamond(SX + SW - 97.f + i * 36.f, SY + 204.f, 7.5f, GM->MatchFinalScore[1] > i ? ColGold : ColInk);
		}

		// Center Score Readout
		UI.Text(TEXT("ROUNDS WON"), SX + SW * 0.5f, SY + 42.f, 14.5f, ColDim, 1, 1, 0.4f);
		UI.Digits(FString::FromInt(GM->MatchFinalScore[0]), SX + SW * 0.5f - 90.f, SY + 72.f, 80.f, -2.f, WinSide == 0 ? ColGold : ColText, 1);
		UI.Diamond(SX + SW * 0.5f, SY + 114.f, 9.f, ColBrass);
		UI.Digits(FString::FromInt(GM->MatchFinalScore[1]), SX + SW * 0.5f + 90.f, SY + 72.f, 80.f, -2.f, WinSide == 1 ? ColGold : ColText, 1);
		UI.SlashBox(SX + SW * 0.5f - 86.f, SY + 172.f, 172.f, 28.f, 8.f, FLinearColor(0.08f, 0.085f, 0.14f, 0.95f), FLinearColor(0.04f, 0.042f, 0.075f, 0.96f));
		UI.Text(TEXT("FINAL SCORE"), SX + SW * 0.5f + 4.f, SY + 186.f, 14.f, ColGold, 1, 1, 0.f);
	}

	// 3 Signature Slashed Command Blades: REMATCH, CHARACTER SELECT, MAIN MENU
	struct FResBtn { const TCHAR* Png; const TCHAR* Fallback; const TCHAR* Sub; FLinearColor Accent; };
	const FResBtn Defs[3] = {
		{ TEXT("btn_rematch.png"),     TEXT("REMATCH"),          TEXT("FIGHT AGAIN WITH THE SAME FIGHTERS"), ColCyan },
		{ TEXT("btn_char_select.png"), TEXT("CHARACTER SELECT"), TEXT("CHOOSE NEW FIGHTERS"),                ColGold },
		{ TEXT("btn_main_menu.png"),   TEXT("MAIN MENU"),        TEXT("RETURN TO THE TITLE SCREEN"),         ColEmber },
	};
	for (int32 i = 0; i < 3; ++i)
	{
		DreamAshUI::FRect R = DreamAshUI::MatchResultButton(i);
		const float Delay = 0.08f + i * 0.06f;
		const float Ent = FMath::Clamp((Age - Delay) / 0.24f, 0.f, 1.f);
		const float Ease = 1.f - FMath::Pow(1.f - Ent, 3.f);
		R.X += (1.f - Ease) * 110.f;

		const bool bSelected = (GM->ResultMenuIndex == i);
		UI.BladeButton(R, 18.f, HoverResultAnim[i], bSelected, false, Defs[i].Accent,
			Defs[i].Png, Defs[i].Fallback, Defs[i].Sub, true, false);
	}

	TArray<TPair<FString, FString>> Hints = {
		{ TEXT("W / S  |  D-PAD"), TEXT("NAVIGATE") },
		{ TEXT("ENTER / A"),       TEXT("CONFIRM") },
		{ TEXT("MOUSE"),           TEXT("CLICK") },
	};
	UI.ControlBar(Hints, FString(TEXT("STAGE: ")) + StageDisplayName(GM->HomeStage));

	// Golden-white victory flash on arrival
	if (Age < 0.45f)
	{
		const float A = 0.38f * FMath::Square(1.f - Age / 0.45f);
		UI.Fill(0.f, 0.f, 1920.f, 1080.f, FLinearColor(1.f * A, 0.92f * A, 0.72f * A, 1.f), SE_BLEND_Additive);
	}
}

// =====================================================================================================================
// Entry point
// =====================================================================================================================

void ADreamAshHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}

	ADreamAshGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ADreamAshGameMode>() : nullptr;
	if (!GM)
	{
		return;
	}

	const float Dt = FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.f, 0.05f);

	// Hover weight smoothing
	for (int32 i = 0; i < 4; ++i)
	{
		HoverMainAnim[i] = FMath::FInterpTo(HoverMainAnim[i], (GM->AppState == EDreamAshAppState::MainMenu && GM->MainMenuIndex == i && i != 1) ? 1.f : 0.f, Dt, 16.f);
	}
	for (int32 i = 0; i < 3; ++i)
	{
		HoverResultAnim[i] = FMath::FInterpTo(HoverResultAnim[i], (GM->AppState == EDreamAshAppState::MatchResults && GM->ResultMenuIndex == i) ? 1.f : 0.f, Dt, 16.f);
	}
	for (int32 i = 0; i < 2; ++i)
	{
		HoverQuitAnim[i] = FMath::FInterpTo(HoverQuitAnim[i], (GM->AppState == EDreamAshAppState::ConfirmQuit && GM->QuitConfirmIndex == i) ? 1.f : 0.f, Dt, 16.f);
	}
	for (int32 i = 0; i < 9; ++i)
	{
		HoverPauseAnim[i] = FMath::FInterpTo(HoverPauseAnim[i], (GM->AppState == EDreamAshAppState::Battle && GM->bBattlePaused && GM->PauseMenuIndex == i) ? 1.f : 0.f, Dt, 16.f);
	}
	for (int32 i = 0; i < 8; ++i)
	{
		HoverSettingsAnim[i] = FMath::FInterpTo(HoverSettingsAnim[i], (GM->AppState == EDreamAshAppState::Settings && GM->SettingsTab == 0 && GM->SettingsRowIndex == i) ? 1.f : 0.f, Dt, 16.f);
	}
	for (int32 i = 0; i < FDreamAshSettings::NumKbActions; ++i)
	{
		HoverKeybindAnim[i] = FMath::FInterpTo(HoverKeybindAnim[i], (GM->AppState == EDreamAshAppState::Settings && GM->SettingsTab == 1 && GM->KeybindRowIndex == i) ? 1.f : 0.f, Dt, 16.f);
	}
	for (int32 v = 0; v < DreamAshUI::MaxDevices; ++v)
	{
		for (int32 s = 0; s < 3; ++s)
		{
			HoverSlotAnim[v][s] = FMath::FInterpTo(HoverSlotAnim[v][s], (GM->HoverLobbyDev == v && GM->HoverLobbySlot == s) ? 1.f : 0.f, Dt, 16.f);
		}
	}
	for (int32 b = 0; b < 2; ++b)
	{
		HoverBehaviorAnim[b] = FMath::FInterpTo(HoverBehaviorAnim[b], GM->HoverLobbyBehavior == b ? 1.f : 0.f, Dt, 16.f);
	}
	HoverContinueAnim = FMath::FInterpTo(HoverContinueAnim, GM->bHoverLobbyContinue ? 1.f : 0.f, Dt, 16.f);
	HoverBackAnim = FMath::FInterpTo(HoverBackAnim, GM->bHoverLobbyBack ? 1.f : 0.f, Dt, 16.f);
	HoverTopBackAnim = FMath::FInterpTo(HoverTopBackAnim, GM->bHoverTopBack ? 1.f : 0.f, Dt, 16.f);
	for (int32 i = 0; i < DreamAshRosterSize; ++i)
	{
		HoverTileAnim[i] = FMath::FInterpTo(HoverTileAnim[i], GM->HoverSelTile == i ? 1.f : 0.f, Dt, 16.f);
	}
	for (int32 s = 0; s < 2; ++s)
	{
		HoverLockAnim[s] = FMath::FInterpTo(HoverLockAnim[s], GM->HoverSelLock[s] ? 1.f : 0.f, Dt, 16.f);
	}
	HoverLockedTileAnim = FMath::FInterpTo(HoverLockedTileAnim, GM->HoverSelLockedTile >= 0 ? 1.f : 0.f, Dt, 16.f);

	if (GM->AppState == EDreamAshAppState::Battle)
	{
		DrawBattleHUD(GM);
		return;
	}

	FDrawCtx UI;
	UI.HUD = this;
	UI.GM = GM;
	UI.Canvas = Canvas;
	UI.Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	UI.Cache = UDreamAshSpriteCache::Get(GetWorld());
	UI.PC = GetOwningPlayerController();
	UI.T = DreamAshUI::MakeTransform(Canvas->ClipX, Canvas->ClipY);
	UI.U = UI.T.Scale;
	UI.Time = GM->UIRealTime;
	UI.Dt = Dt;
	if (UI.Font && UI.Canvas)
	{
		float XL = 0.f, YL = 0.f;
		UI.Canvas->TextSize(UI.Font, TEXT("Ag"), XL, YL, 1.f, 1.f);
		UI.FontH = FMath::Max(1.f, YL);
	}

	switch (GM->AppState)
	{
	case EDreamAshAppState::MainMenu: DrawMainMenu(UI); break;
	case EDreamAshAppState::ConfirmQuit: DrawConfirmQuit(UI); break;
	case EDreamAshAppState::Settings: DrawSettings(UI); break;
	case EDreamAshAppState::LocalLobby: DrawLocalLobby(UI); break;
	case EDreamAshAppState::CharacterSelect: DrawCharacterSelect(UI); break;
	case EDreamAshAppState::Loading: DrawLoading(UI); break;
	case EDreamAshAppState::MatchResults: DrawMatchResults(UI); break;
	default: break;
	}

	DrawToast(UI);
}
