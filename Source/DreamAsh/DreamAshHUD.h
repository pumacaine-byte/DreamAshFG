#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "DreamAshTypes.h"
#include "DreamAshUI.h"
#include "AshSettings.h"
#include "DreamAshHUD.generated.h"

class ADreamAshFighter;
class ADreamAshGameMode;

UCLASS()
class DREAMASH_API ADreamAshHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	struct FDrawCtx;

	void DrawMainMenu(FDrawCtx& UI);
	void DrawConfirmQuit(FDrawCtx& UI);
	void DrawSettings(FDrawCtx& UI);
	void DrawLocalLobby(FDrawCtx& UI);
	void DrawCharacterSelect(FDrawCtx& UI);
	void DrawLoading(FDrawCtx& UI);
	void DrawMatchResults(FDrawCtx& UI);
	void DrawBattlePauseOverlay(FDrawCtx& UI);
	void DrawToast(FDrawCtx& UI);

	// Battle HUD (screen-space, original layout)
	void DrawBattleHUD(ADreamAshGameMode* GM);
	void DrawFilledRect(float X, float Y, float W, float H, const FLinearColor& Color);
	void DrawBorderRect(float X, float Y, float W, float H, float Thickness, const FLinearColor& Color);
	void DrawFighterBoxes(const ADreamAshFighter* Fighter, APlayerController* PC);

	// Smoothed hover weights for front-end widgets
	float HoverMainAnim[4] = { 0.f, 0.f, 0.f, 0.f };
	float HoverResultAnim[3] = { 0.f, 0.f, 0.f };
	float HoverQuitAnim[2] = { 0.f, 0.f };
	float HoverPauseAnim[9] = {};
	float HoverSettingsAnim[8] = {};
	float HoverKeybindAnim[FDreamAshSettings::NumKbActions] = {};
	float HoverSlotAnim[DreamAshUI::MaxDevices][3] = {};
	float HoverBehaviorAnim[2] = { 0.f, 0.f };
	float HoverContinueAnim = 0.f;
	float HoverBackAnim = 0.f;
	float HoverTopBackAnim = 0.f;
	float HoverTileAnim[DreamAshRosterSize] = { 0.f, 0.f, 0.f };
	float HoverLockAnim[2] = { 0.f, 0.f };
	float HoverLockedTileAnim = 0.f;
	float CursorPopAnim[2] = { 0.f, 0.f };
	int32 LastSelIndex[2] = { -1, -1 };

	float TrailingHP_P1 = 1.0f;
	float TrailingHP_P2 = 1.0f;
};
