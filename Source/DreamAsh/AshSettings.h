#pragma once

#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "InputCoreTypes.h"
#include "AshAudio.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "GameFramework/GameUserSettings.h"

/** Rebindable Keyboard (Player 1) actions. */
enum class EDreamAshKbAction : uint8
{
	MoveLeft = 0,
	MoveRight,
	MoveUp,
	MoveDown,
	Light,
	Medium,
	Heavy,
	Special1,
	Special2,
	TrickAttack,
	SuperMacro,
	Pause,
	TrainingReset,
	AltDistortion,
	Count
};

/** Rebindable Gamepad combat actions (Start = Pause and Select/Back = Training Reset stay fixed). */
enum class EDreamAshGpAction : uint8
{
	Light = 0,
	Medium,
	Heavy,
	Special1,
	Special2,
	TrickAttack,
	SuperMacro,
	AltDistortion,
	Count
};

/** Persistent user settings + keyboard/gamepad keybindings for DreamAsh. */
struct FDreamAshSettings
{
	static constexpr int32 NumKbActions = static_cast<int32>(EDreamAshKbAction::Count);
	static constexpr int32 NumGpActions = static_cast<int32>(EDreamAshGpAction::Count);

	// General settings
	int32 MasterVolume = 100;       // 0..100
	int32 SfxVolume = 100;          // 0..100
	int32 VoiceVolume = 100;        // 0..100
	int32 WindowMode = 0;           // 0 = Windowed, 1 = Borderless, 2 = Fullscreen
	int32 ResolutionIndex = 2;      // 0 = 1280x720, 1 = 1600x900, 2 = 1920x1080, 3 = 2560x1440
	int32 RoundTimerMode = 1;       // 0 = 60s, 1 = 99s, 2 = Infinite
	bool bDefaultHitboxes = false;  // Show hitbox overlay by default
	int32 TrainingMeterMode = 1;    // 0 = Normal, 1 = Auto-Refill, 2 = Max 100%
	int32 TrainingStartPos = 0;     // 0 = Center, 1 = Left Corner, 2 = Right Corner

	// Keyboard P1 bindings
	FKey KbKeys[NumKbActions];

	// Gamepad combat bindings (values match EDreamAshDeviceBtn bits)
	uint32 GpButtons[NumGpActions] = {};

	FDreamAshSettings()
	{
		ResetAllDefaults();
	}

	void ResetKeybindingsToDefaults()
	{
		KbKeys[static_cast<int32>(EDreamAshKbAction::MoveLeft)]      = EKeys::A;
		KbKeys[static_cast<int32>(EDreamAshKbAction::MoveRight)]     = EKeys::D;
		KbKeys[static_cast<int32>(EDreamAshKbAction::MoveUp)]        = EKeys::W;
		KbKeys[static_cast<int32>(EDreamAshKbAction::MoveDown)]      = EKeys::S;
		KbKeys[static_cast<int32>(EDreamAshKbAction::Light)]         = EKeys::U;
		KbKeys[static_cast<int32>(EDreamAshKbAction::Medium)]        = EKeys::I;
		KbKeys[static_cast<int32>(EDreamAshKbAction::Heavy)]         = EKeys::O;
		KbKeys[static_cast<int32>(EDreamAshKbAction::Special1)]      = EKeys::P;
		KbKeys[static_cast<int32>(EDreamAshKbAction::Special2)]      = EKeys::LeftBracket;
		KbKeys[static_cast<int32>(EDreamAshKbAction::TrickAttack)]     = EKeys::LeftShift;
		KbKeys[static_cast<int32>(EDreamAshKbAction::SuperMacro)]    = EKeys::SpaceBar;
		KbKeys[static_cast<int32>(EDreamAshKbAction::Pause)]         = EKeys::Tab;
		KbKeys[static_cast<int32>(EDreamAshKbAction::TrainingReset)] = EKeys::BackSpace;
		KbKeys[static_cast<int32>(EDreamAshKbAction::AltDistortion)] = EKeys::RightBracket;

		// Default gamepad layout matching EDreamAshDeviceBtn bit positions:
		// Back=1<<5 (B/Circle), Confirm=1<<4 (A/Cross), FaceLeft=1<<6 (X/Square),
		// FaceUp=1<<7 (Y/Triangle), AltRight=1<<9 (RB/R1), AltLeft=1<<8 (LB/L1), TriggerR=1<<12 (RT/R2)
		GpButtons[static_cast<int32>(EDreamAshGpAction::Light)]      = (1u << 5);
		GpButtons[static_cast<int32>(EDreamAshGpAction::Medium)]     = (1u << 4);
		GpButtons[static_cast<int32>(EDreamAshGpAction::Heavy)]      = (1u << 6);
		GpButtons[static_cast<int32>(EDreamAshGpAction::Special1)]   = (1u << 7);
		GpButtons[static_cast<int32>(EDreamAshGpAction::Special2)]   = (1u << 9);
		GpButtons[static_cast<int32>(EDreamAshGpAction::TrickAttack)]  = (1u << 8);
		GpButtons[static_cast<int32>(EDreamAshGpAction::SuperMacro)] = (1u << 12);
		GpButtons[static_cast<int32>(EDreamAshGpAction::AltDistortion)] = (1u << 11);
	}

	void ResetAllDefaults()
	{
		MasterVolume = 100;
		SfxVolume = 100;
		VoiceVolume = 100;
		WindowMode = 0;
		ResolutionIndex = 2;
		RoundTimerMode = 1;
		bDefaultHitboxes = false;
		TrainingMeterMode = 1;
		TrainingStartPos = 0;
		ResetKeybindingsToDefaults();
	}

	static const TCHAR* KbActionLabel(int32 Index)
	{
		static const TCHAR* Labels[NumKbActions] = {
			TEXT("MOVE LEFT"),
			TEXT("MOVE RIGHT"),
			TEXT("JUMP / UP"),
			TEXT("CROUCH / DOWN"),
			TEXT("LIGHT  (A / CIRCLE)"),
			TEXT("MEDIUM  (B / CROSS)"),
			TEXT("HEAVY  (C / SQUARE)"),
			TEXT("SPECIALTY  (D / TRIANGLE)"),
			TEXT("ALT SPECIAL  (R1)"),
			TEXT("TRICK ATTACK  (L1)"),
			TEXT("SUPER MACRO  (D + R1)"),
			TEXT("PAUSE MATCH"),
			TEXT("LAB POSITION RESET"),
			TEXT("ALT DISTORTION  (L2)"),
		};
		return Labels[FMath::Clamp(Index, 0, NumKbActions - 1)];
	}

	static const TCHAR* KbActionIniKey(int32 Index)
	{
		static const TCHAR* Keys[NumKbActions] = {
			TEXT("KB_MoveLeft"), TEXT("KB_MoveRight"), TEXT("KB_MoveUp"), TEXT("KB_MoveDown"),
			TEXT("KB_Light"), TEXT("KB_Medium"), TEXT("KB_Heavy"), TEXT("KB_Special1"), TEXT("KB_Special2"),
			TEXT("KB_TrickAttack"), TEXT("KB_Super"), TEXT("KB_Pause"), TEXT("KB_LabReset"), TEXT("KB_AltSuper"),
		};
		return Keys[FMath::Clamp(Index, 0, NumKbActions - 1)];
	}

	static const TCHAR* GpActionLabel(int32 Index)
	{
		static const TCHAR* Labels[NumGpActions] = {
			TEXT("LIGHT  (A)"),
			TEXT("MEDIUM  (B)"),
			TEXT("HEAVY  (C)"),
			TEXT("SPECIALTY  (D)"),
			TEXT("ALT SPECIAL  (R1)"),
			TEXT("TRICK ATTACK"),
			TEXT("SUPER MACRO  (D + R1)"),
			TEXT("ALT DISTORTION  (L2)"),
		};
		return Labels[FMath::Clamp(Index, 0, NumGpActions - 1)];
	}

	static const TCHAR* GpActionIniKey(int32 Index)
	{
		static const TCHAR* Keys[NumGpActions] = {
			TEXT("GP_Light"), TEXT("GP_Medium"), TEXT("GP_Heavy"),
			TEXT("GP_Special1"), TEXT("GP_Special2"), TEXT("GP_TrickAttack"), TEXT("GP_Super"), TEXT("GP_AltSuper"),
		};
		return Keys[FMath::Clamp(Index, 0, NumGpActions - 1)];
	}

	static FString GpBitDisplayName(uint32 Bit)
	{
		if (Bit == (1u << 4))  return TEXT("A  /  CROSS");
		if (Bit == (1u << 5))  return TEXT("B  /  CIRCLE");
		if (Bit == (1u << 6))  return TEXT("X  /  SQUARE");
		if (Bit == (1u << 7))  return TEXT("Y  /  TRIANGLE");
		if (Bit == (1u << 8))  return TEXT("LB  /  L1");
		if (Bit == (1u << 9))  return TEXT("RB  /  R1");
		if (Bit == (1u << 11)) return TEXT("LT  /  L2");
		if (Bit == (1u << 12)) return TEXT("RT  /  R2");
		return TEXT("UNBOUND");
	}

	static FString KeyDisplayName(const FKey& Key)
	{
		if (!Key.IsValid()) return TEXT("UNBOUND");
		if (Key == EKeys::LeftBracket)  return TEXT("[");
		if (Key == EKeys::RightBracket) return TEXT("]");
		if (Key == EKeys::Semicolon)    return TEXT(";");
		if (Key == EKeys::SpaceBar)     return TEXT("SPACE");
		if (Key == EKeys::LeftShift)    return TEXT("L-SHIFT");
		if (Key == EKeys::RightShift)   return TEXT("R-SHIFT");
		if (Key == EKeys::LeftControl)  return TEXT("L-CTRL");
		if (Key == EKeys::RightControl) return TEXT("R-CTRL");
		if (Key == EKeys::LeftAlt)      return TEXT("L-ALT");
		if (Key == EKeys::BackSpace)    return TEXT("BACKSPACE");
		return Key.GetDisplayName(false).ToString().ToUpper();
	}

	static FIntPoint ResolutionFromIndex(int32 Idx)
	{
		static const FIntPoint Res[4] = {
			FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080), FIntPoint(2560, 1440)
		};
		return Res[FMath::Clamp(Idx, 0, 3)];
	}

	static const TCHAR* ResolutionLabel(int32 Idx)
	{
		static const TCHAR* Labels[4] = { TEXT("1280 x 720"), TEXT("1600 x 900"), TEXT("1920 x 1080"), TEXT("2560 x 1440") };
		return Labels[FMath::Clamp(Idx, 0, 3)];
	}

	static const TCHAR* WindowModeLabel(int32 Mode)
	{
		static const TCHAR* Labels[3] = { TEXT("WINDOWED"), TEXT("BORDERLESS"), TEXT("FULLSCREEN") };
		return Labels[FMath::Clamp(Mode, 0, 2)];
	}

	static const TCHAR* RoundTimerLabel(int32 Mode)
	{
		static const TCHAR* Labels[3] = { TEXT("60 SECONDS"), TEXT("99 SECONDS"), TEXT("INFINITE") };
		return Labels[FMath::Clamp(Mode, 0, 2)];
	}

	static const TCHAR* TrainingMeterLabel(int32 Mode)
	{
		static const TCHAR* Labels[3] = { TEXT("NORMAL"), TEXT("AUTO-REFILL"), TEXT("MAX 100%") };
		return Labels[FMath::Clamp(Mode, 0, 2)];
	}

	static const TCHAR* TrainingPosLabel(int32 Mode)
	{
		static const TCHAR* Labels[3] = { TEXT("CENTER"), TEXT("LEFT CORNER"), TEXT("RIGHT CORNER") };
		return Labels[FMath::Clamp(Mode, 0, 2)];
	}

	int32 GetRoundFrames() const
	{
		if (RoundTimerMode == 0) return 60 * 60;
		if (RoundTimerMode == 1) return 99 * 60;
		return 99 * 60; // Infinite mode freezes the clock at 99
	}

	bool IsTimerInfinite() const { return RoundTimerMode == 2; }

	/** Bind a keyboard key to ActionIndex, swapping cleanly if another action already uses NewKey. */
	void SetKbKey(int32 ActionIndex, const FKey& NewKey)
	{
		if (ActionIndex < 0 || ActionIndex >= NumKbActions || !NewKey.IsValid()) return;
		const FKey OldKey = KbKeys[ActionIndex];
		for (int32 i = 0; i < NumKbActions; ++i)
		{
			if (i != ActionIndex && KbKeys[i] == NewKey)
			{
				KbKeys[i] = OldKey;
			}
		}
		KbKeys[ActionIndex] = NewKey;
	}

	/** Bind a gamepad button bit to ActionIndex, swapping cleanly if another action already uses NewBit. */
	void SetGpButton(int32 ActionIndex, uint32 NewBit)
	{
		if (ActionIndex < 0 || ActionIndex >= NumGpActions || NewBit == 0) return;
		const uint32 OldBit = GpButtons[ActionIndex];
		for (int32 i = 0; i < NumGpActions; ++i)
		{
			if (i != ActionIndex && GpButtons[i] == NewBit)
			{
				GpButtons[i] = OldBit;
			}
		}
		GpButtons[ActionIndex] = NewBit;
	}

	void ApplyAudio() const
	{
		AshAudio::SetVolumes(MasterVolume, SfxVolume, VoiceVolume);
	}

	void ApplyDisplay() const
	{
		if (UGameUserSettings* GUS = GEngine ? GEngine->GetGameUserSettings() : nullptr)
		{
			const EWindowMode::Type Mode = (WindowMode == 2) ? EWindowMode::Fullscreen
				: (WindowMode == 1 ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
			GUS->SetFullscreenMode(Mode);
			GUS->SetScreenResolution(ResolutionFromIndex(ResolutionIndex));
			GUS->ApplySettings(false);
		}
	}

	static FString SettingsFilePath()
	{
		return FPaths::ProjectSavedDir() / TEXT("Config/DreamAshSettings.ini");
	}

	void Save() const
	{
		FString Out;
		Out += FString::Printf(TEXT("MasterVolume=%d\n"), MasterVolume);
		Out += FString::Printf(TEXT("SfxVolume=%d\n"), SfxVolume);
		Out += FString::Printf(TEXT("VoiceVolume=%d\n"), VoiceVolume);
		Out += FString::Printf(TEXT("WindowMode=%d\n"), WindowMode);
		Out += FString::Printf(TEXT("ResolutionIndex=%d\n"), ResolutionIndex);
		Out += FString::Printf(TEXT("RoundTimerMode=%d\n"), RoundTimerMode);
		Out += FString::Printf(TEXT("DefaultHitboxes=%d\n"), bDefaultHitboxes ? 1 : 0);
		Out += FString::Printf(TEXT("TrainingMeterMode=%d\n"), TrainingMeterMode);
		Out += FString::Printf(TEXT("TrainingStartPos=%d\n"), TrainingStartPos);
		for (int32 i = 0; i < NumKbActions; ++i)
		{
			Out += FString::Printf(TEXT("%s=%s\n"), KbActionIniKey(i), *KbKeys[i].GetFName().ToString());
		}
		for (int32 i = 0; i < NumGpActions; ++i)
		{
			Out += FString::Printf(TEXT("%s=%u\n"), GpActionIniKey(i), GpButtons[i]);
		}
		const FString Path = SettingsFilePath();
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
		FFileHelper::SaveStringToFile(Out, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}

	void Load()
	{
		ResetAllDefaults();
		FString Content;
		if (!FFileHelper::LoadFileToString(Content, *SettingsFilePath()))
		{
			ApplyAudio();
			return;
		}
		TArray<FString> Lines;
		Content.ParseIntoArrayLines(Lines, true);
		for (const FString& Line : Lines)
		{
			FString K, V;
			if (!Line.Split(TEXT("="), &K, &V)) continue;
			K.TrimStartAndEndInline();
			V.TrimStartAndEndInline();
			if (K == TEXT("MasterVolume"))      MasterVolume = FMath::Clamp(FCString::Atoi(*V), 0, 100);
			else if (K == TEXT("SfxVolume"))    SfxVolume = FMath::Clamp(FCString::Atoi(*V), 0, 100);
			else if (K == TEXT("VoiceVolume"))  VoiceVolume = FMath::Clamp(FCString::Atoi(*V), 0, 100);
			else if (K == TEXT("WindowMode"))   WindowMode = FMath::Clamp(FCString::Atoi(*V), 0, 2);
			else if (K == TEXT("ResolutionIndex")) ResolutionIndex = FMath::Clamp(FCString::Atoi(*V), 0, 3);
			else if (K == TEXT("RoundTimerMode"))  RoundTimerMode = FMath::Clamp(FCString::Atoi(*V), 0, 2);
			else if (K == TEXT("DefaultHitboxes")) bDefaultHitboxes = (FCString::Atoi(*V) != 0);
			else if (K == TEXT("TrainingMeterMode")) TrainingMeterMode = FMath::Clamp(FCString::Atoi(*V), 0, 2);
			else if (K == TEXT("TrainingStartPos"))  TrainingStartPos = FMath::Clamp(FCString::Atoi(*V), 0, 2);
			else
			{
				for (int32 i = 0; i < NumKbActions; ++i)
				{
					if (K == KbActionIniKey(i) || (i==int32(EDreamAshKbAction::TrickAttack) && K==TEXT("KB_Dash")))
					{
						const FKey Parsed(*V);
						// Swap through the defaults so pre-L2 saves keep their custom keys.
						if (Parsed.IsValid()) SetKbKey(i, Parsed);
					}
				}
				for (int32 i = 0; i < NumGpActions; ++i)
				{
					if (K == GpActionIniKey(i) || (i==int32(EDreamAshGpAction::TrickAttack) && K==TEXT("GP_Dash")))
					{
						const uint32 Parsed = static_cast<uint32>(FCString::Atoi(*V));
						if (Parsed != 0) SetGpButton(i, Parsed);
					}
				}
			}
		}
		ApplyAudio();
	}

	/** All keyboard keys eligible for keybinding capture. */
	static const TArray<FKey>& BindableKeyboardKeys()
	{
		static const TArray<FKey> Keys = {
			EKeys::A, EKeys::B, EKeys::C, EKeys::D, EKeys::E, EKeys::F, EKeys::G, EKeys::H, EKeys::I, EKeys::J,
			EKeys::K, EKeys::L, EKeys::M, EKeys::N, EKeys::O, EKeys::P, EKeys::Q, EKeys::R, EKeys::S, EKeys::T,
			EKeys::U, EKeys::V, EKeys::W, EKeys::X, EKeys::Y, EKeys::Z,
			EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine,
			EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right,
			EKeys::SpaceBar, EKeys::Tab, EKeys::BackSpace, EKeys::LeftShift, EKeys::RightShift,
			EKeys::LeftControl, EKeys::RightControl, EKeys::LeftAlt, EKeys::RightAlt,
			EKeys::Semicolon, EKeys::Apostrophe, EKeys::Comma, EKeys::Period, EKeys::Slash,
			EKeys::LeftBracket, EKeys::RightBracket, EKeys::Backslash, EKeys::Hyphen, EKeys::Equals,
			EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour,
			EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine,
		};
		return Keys;
	}
};
