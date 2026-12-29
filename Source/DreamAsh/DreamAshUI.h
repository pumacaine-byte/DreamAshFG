#pragma once

#include "CoreMinimal.h"
#include "DreamAshTypes.h"

/** Shared virtual-resolution (1920x1080) layout for the DreamAsh front-end. Both the game mode
 *  (hit testing) and the HUD (drawing) read these rects so clicks always match what is on screen. */
namespace DreamAshUI
{
	constexpr float VW = 1920.f;
	constexpr float VH = 1080.f;

	struct FVirtualTransform
	{
		float Scale = 1.f;
		float OffX = 0.f;
		float OffY = 0.f;

		FVector2D ToScreen(float X, float Y) const { return FVector2D(OffX + X * Scale, OffY + Y * Scale); }
		FVector2D ToVirtual(float SX, float SY) const { return FVector2D((SX - OffX) / Scale, (SY - OffY) / Scale); }
	};

	inline FVirtualTransform MakeTransform(float ScreenW, float ScreenH)
	{
		FVirtualTransform T;
		T.Scale = FMath::Max(0.0001f, FMath::Min(ScreenW / VW, ScreenH / VH));
		T.OffX = (ScreenW - VW * T.Scale) * 0.5f;
		T.OffY = (ScreenH - VH * T.Scale) * 0.5f;
		return T;
	}

	struct FRect
	{
		float X = 0.f;
		float Y = 0.f;
		float W = 0.f;
		float H = 0.f;

		bool Contains(const FVector2D& P) const { return P.X >= X && P.X <= X + W && P.Y >= Y && P.Y <= Y + H; }
		float CX() const { return X + W * 0.5f; }
		float CY() const { return Y + H * 0.5f; }
	};

	// ---------------- Main Menu ----------------
	inline FRect MainMenuButton(int32 Index) // 0 Play Local, 1 Play Online, 2 Settings, 3 Exit
	{
		return FRect{ 104.f, 470.f + Index * 106.f, 530.f, 88.f };
	}
	inline FRect MainMenuScenePill()
	{
		return FRect{ 1244.f, 990.f, 628.f, 60.f };
	}

	// ---------------- Battle Pause Overlay ----------------
	inline FRect PausePanel(bool bTraining)
	{
		return bTraining ? FRect{ 565.f, 104.f, 790.f, 816.f } : FRect{ 620.f, 216.f, 680.f, 610.f };
	}
	inline FRect PauseItemButton(int32 Index, bool bTraining)
	{
		if (bTraining)
		{
			return FRect{ 608.f, 228.f + Index * 72.f, 704.f, 60.f };
		}
		return FRect{ 668.f, 360.f + Index * 82.f, 584.f, 68.f };
	}

	// ---------------- Settings & Keybindings ----------------
	inline FRect SettingsTabButton(int32 TabIdx) // 0 Game Settings, 1 Keybindings
	{
		return FRect{ 588.f + TabIdx * 384.f, 132.f, 360.f, 54.f };
	}
	inline FRect SettingsPanel(int32 TabIdx)
	{
		return (TabIdx == 0) ? FRect{ 240.f, 212.f, 1440.f, 770.f } : FRect{ 160.f, 212.f, 1600.f, 770.f };
	}
	inline FRect SettingsRow(int32 RowIdx) // 0..7
	{
		return FRect{ 290.f, 248.f + RowIdx * 88.f, 1340.f, 74.f };
	}
	inline FRect SettingsRowLeftArrow(const FRect& Row)
	{
		return FRect{ Row.X + Row.W - 438.f, Row.Y + 12.f, 52.f, Row.H - 24.f };
	}
	inline FRect SettingsRowRightArrow(const FRect& Row)
	{
		return FRect{ Row.X + Row.W - 64.f, Row.Y + 12.f, 52.f, Row.H - 24.f };
	}
	inline FRect KeybindSubTab(int32 SubIdx) // 0 Keyboard, 1 Controller, 2 Reset Defaults
	{
		if (SubIdx == 0) return FRect{ 200.f, 236.f, 320.f, 48.f };
		if (SubIdx == 1) return FRect{ 542.f, 236.f, 320.f, 48.f };
		return FRect{ 1400.f, 236.f, 320.f, 48.f };
	}
	inline FRect KeybindRow(int32 Index, bool bGamepad)
	{
		if (bGamepad)
		{
			return FRect{ 410.f, 308.f + Index * 70.f, 1100.f, 61.f };
		}
		const int32 Col = (Index < 7) ? 0 : 1;
		const int32 Row = (Index < 7) ? Index : (Index - 7);
		return FRect{ Col == 0 ? 200.f : 984.f, 308.f + Row * 80.f, 736.f, 68.f };
	}

	// ---------------- Quit Confirmation ----------------
	inline FRect QuitConfirmPanel() { return FRect{ 540.f, 326.f, 840.f, 428.f }; }
	inline FRect QuitConfirmButton(int32 Index) // 0 Cancel, 1 Quit
	{
		return FRect{ 594.f + Index * 394.f, 598.f, 324.f, 76.f };
	}

	// ---------------- Local Lobby ----------------
	constexpr int32 MaxDevices = 5;
	inline FRect LobbyCard(int32 VisibleIndex, int32 TotalVisible)
	{
		const float CardW = 1640.f;
		const float CardH = 108.f;
		const float Gap = 14.f;
		return FRect{ (VW - CardW) * 0.5f, 172.f + VisibleIndex * (CardH + Gap), CardW, CardH };
	}

	inline FRect LobbySlotButton(const FRect& Card, int32 SlotIndex) // 0 Open, 1 P1, 2 P2
	{
		const float SegW = 156.f;
		const float SegH = 54.f;
		const float SegGap = 10.f;
		const float StartX = Card.X + Card.W - 28.f - (SegW * 3.f + SegGap * 2.f);
		return FRect{ StartX + SlotIndex * (SegW + SegGap), Card.Y + (Card.H - SegH) * 0.5f, SegW, SegH };
	}

	inline FRect LobbyBehaviorCard(int32 Index) // 0 Training Dummy, 1 CPU Mock Battle
	{
		return FRect{ 140.f + Index * 604.f, 808.f, 584.f, 194.f };
	}

	inline FRect LobbyContinueButton() { return FRect{ 1360.f, 808.f, 420.f, 114.f }; }
	inline FRect LobbyBackButton() { return FRect{ 1360.f, 938.f, 420.f, 64.f }; }
	inline FRect BackButtonTopLeft() { return FRect{ 22.f, 18.f, 154.f, 46.f }; }

	// ---------------- Character Select ----------------
	inline FRect SelectRosterTile(int32 CharIndex)
	{
		const float TileW = 142.f;
		const float TileH = 190.f;
		const float Gap = 14.f;
		const float StartX = (VW - (TileW * DreamAshRosterSize + Gap * (DreamAshRosterSize-1))) * 0.5f;
		return FRect{ StartX + CharIndex * (TileW + Gap), 824.f, TileW, TileH };
	}

	inline FRect SelectLockedTile(int32 Side, int32 Index) // Side 0 = left block, 1 = right block; Index 0..3 (2x2)
	{
		const float S = 88.f;
		const float G = 10.f;
		const float BlockW = S * 2.f + G;
		const float HeroLeft = SelectRosterTile(0).X;
		const float HeroRight = VW - HeroLeft;
		const float LeftX = HeroLeft - 18.f - BlockW;
		const float RightX = HeroRight + 18.f;
		const float X = (Side == 0 ? LeftX : RightX) + (Index % 2) * (S + G);
		const float Y = 826.f + (Index / 2) * (S + G);
		return FRect{ X, Y, S, S };
	}

	inline FRect SelectInfoPanel(int32 PlayerIdx) // 0 = P1, 1 = P2
	{
		return FRect{ PlayerIdx == 0 ? 540.f : 1036.f, 232.f, 344.f, 374.f };
	}

	inline FRect SelectLockButton(int32 PlayerIdx)
	{
		const FRect Pan = SelectInfoPanel(PlayerIdx);
		return FRect{ Pan.X + 20.f, Pan.Y + Pan.H - 64.f, Pan.W - 40.f, 46.f };
	}

	inline FRect SelectCharacterArea(int32 PlayerIdx)
	{
		return PlayerIdx == 0 ? FRect{ 10.f, 190.f, 520.f, 820.f } : FRect{ 1390.f, 190.f, 520.f, 820.f };
	}

	inline FRect SelectTimerPlate() { return FRect{ 880.f, 102.f, 160.f, 56.f }; }

	// ---------------- Match Results ----------------
	inline FRect MatchResultButton(int32 Index) // 0 Rematch, 1 Character Select, 2 Main Menu
	{
		return FRect{ 1126.f, 594.f + Index * 112.f, 666.f, 92.f };
	}
}
