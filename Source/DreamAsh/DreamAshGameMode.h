#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DreamAshFighter.h"
#include "DreamAshUI.h"
#include "AshSettings.h"
#include "AshDialogue.h"
#include "DreamAshGameMode.generated.h"

class ADreamAshProjectile;
class ACameraActor;
class UMaterialInstanceDynamic;
class UTexture2D;

enum class EDreamAshAppState : uint8
{
	MainMenu,
	ConfirmQuit,
	Settings,
	LocalLobby,
	CharacterSelect,
	Loading,
	Battle,
	MatchResults
};

enum class ERoundIntroPhase : uint8
{
	None,
	IntroBanterP1,
	IntroBanterP2,
	Time,
	TimeHasCome,
	RoundCall,
	Action
};

enum class EDreamAshDeviceKind : uint8
{
	KeyboardMouse,
	Gamepad
};

/** Semantic per-device button bits shared by menu navigation and gameplay face buttons. */
enum EDreamAshDeviceBtn : uint32
{
	DBtn_Up         = 1 << 0,
	DBtn_Down       = 1 << 1,
	DBtn_Left       = 1 << 2,
	DBtn_Right      = 1 << 3,
	DBtn_Confirm    = 1 << 4,  // pad A / Enter / Space (battle: Medium)
	DBtn_Back       = 1 << 5,  // pad B / Esc (battle: Light)
	DBtn_FaceLeft   = 1 << 6,  // pad X (battle: Heavy)
	DBtn_FaceUp     = 1 << 7,  // pad Y (battle: Special 1)
	DBtn_AltLeft    = 1 << 8,  // pad LB / Q (battle: Trick Attack)
	DBtn_AltRight   = 1 << 9,  // pad RB / E (battle: Special 2)
	DBtn_Start      = 1 << 10, // pad Start (pause in local play)
	DBtn_TriggerL   = 1 << 11, // pad LT
	DBtn_TriggerR   = 1 << 12, // pad RT (battle: Super chord)
	DBtn_Select     = 1 << 13  // pad Back / Select (training lab position reset)
};

struct FDreamAshDevice
{
	EDreamAshDeviceKind Kind = EDreamAshDeviceKind::KeyboardMouse;
	int32 PadIndex = -1; // XInput slot 0..3; -1 for keyboard; >= 100 for simulated test pads
	FString DisplayName;
	int32 Slot = 0; // 0 = Open, 1 = Player 1, 2 = Player 2
	bool bSimulated = false;
	uint32 Held = 0;
	uint32 PrevHeld = 0;
	uint32 Pressed = 0;
	float StickX = 0.f;
	float StickY = 0.f;

	bool IsDown(uint32 Bit) const { return (Held & Bit) != 0; }
	bool WasPressed(uint32 Bit) const { return (Pressed & Bit) != 0; }
};

enum class EDreamAshLobbyBehavior : uint8
{
	TrainingDummy,
	CpuBattle
};

struct FDreamAshSelectInfo
{
	const TCHAR* Archetype;
	const TCHAR* Tagline;
	const TCHAR* NameSprite;
	const TCHAR* Portrait;
	const TCHAR* FolderKey;
	const TCHAR* MasterAnchor; // optional full-res render used while idling on the select screen
	int32 Power;
	int32 Speed;
	int32 Defense;
};

UCLASS()
class DREAMASH_API ADreamAshGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADreamAshGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void AddHitstop(int32 Frames);
	void AddCameraShake(float Magnitude);
	void TriggerSuperFlash(ADreamAshFighter* Caster, const FString& SuperTitle, bool bAlternate=false);
	void RegisterProjectile(ADreamAshProjectile* Proj);

	int32 GetDisplayTimerSeconds() const { return FMath::CeilToInt(float(RoundFramesRemaining) / 60.f); }
	int32 GetRoundNumber() const { return CurrentRoundNumber; }
	int32 GetRoundTransitionFrames() const { return RoundTransitionFrames; }
	FString GetP2ModeDisplayString() const;

	// ---------------- Front-end state (read by HUD) ----------------
	EDreamAshAppState AppState = EDreamAshAppState::MainMenu;
	TArray<FDreamAshDevice> Devices;
	DreamAshUI::FVirtualTransform Virt;
	FVector2D MouseScreen = FVector2D::ZeroVector;
	FVector2D MouseVirtual = FVector2D::ZeroVector;
	bool bMouseValid = false;
	bool bMouseLeftHeld = false;
	bool bMouseLeftPressed = false;
	float MouseMoveIdle = 999.f; // seconds since the cursor last moved

	float UIRealTime = 0.f;  // ambient animation clock for front-end screens
	float StateTime = 0.f;   // seconds spent in the current AppState

	// Main menu
	int32 MainMenuIndex = 0;
	int32 HoverMain = -1;
	bool bHoverMenuScenePill = false;

	void EnsureMenuDiorama();
	void DestroyMenuDiorama();
	bool IsMenuDioramaActive() const;
	class ADreamAshMenuDioramaActor* GetMenuDiorama() const { return MenuDiorama.Get(); }

	// Quit confirmation
	int32 QuitConfirmIndex = 0; // 0 = Cancel (safe default), 1 = Quit
	int32 HoverQuitConfirm = -1;

	// Local lobby
	EDreamAshLobbyBehavior LobbyBehavior = EDreamAshLobbyBehavior::CpuBattle;
	int32 HoverLobbyDev = -1;
	int32 HoverLobbySlot = -1;
	int32 HoverLobbyBehavior = -1;
	bool bHoverLobbyContinue = false;
	bool bHoverLobbyBack = false;
	bool bHoverTopBack = false;

	// Character select
	int32 SelIndex[2] = { 0, 1 };
	bool bSelLocked[2] = { false, false };
	float SelLockAge[2] = { 0.f, 0.f }; // seconds since lock (valid while bSelLocked)
	float SelectTimerSeconds = 99.f;
	float SelectHoldSeconds = 0.f;
	bool bSelP2Human = false;
	int32 ActiveSelectSide = 0;
	int32 HoverSelTile = -1;
	int32 HoverSelLock[2] = { 0, 0 };
	int32 HoverSelArea[2] = { 0, 0 };
	int32 HoverSelLockedTile = -1;
	EDreamAshCharacterId SelectedChar[2] = { EDreamAshCharacterId::Carmilla, EDreamAshCharacterId::Reiju };

	// Loading
	float LoadingElapsed = 0.f;
	float LoadingDisplayProgress = 0.f;
	int32 LoadingFilesTotal = 0;
	int32 LoadingFilesDone = 0;
	TArray<FString> LoadingQueue;
	int32 LoadingTipIndex = 0;
	float LoadingTipTimer = 0.f;

	// Battle / training
	bool bTrainingMode = false;
	bool bTrainingDummyCPU = false;
	float BattleFadeIn = 0.f;
	float BattleRealTime = 0.f;
	int32 TrainingResetDelay = -1;

	// Persistent user settings & custom keybindings
	FDreamAshSettings Settings;

	// Local battle pause menu state
	bool bBattlePaused = false;
	int32 PauseMenuIndex = 0;
	int32 HoverPauseMenu = -1;
	float PauseStateTime = 0.f;

	// Settings & Keybindings screen state
	EDreamAshAppState SettingsReturnState = EDreamAshAppState::MainMenu;
	int32 SettingsTab = 0;         // 0 = Game Settings, 1 = Keybindings
	int32 SettingsRowIndex = 0;    // 0..7 on General tab
	int32 HoverSettingsRow = -1;
	int32 HoverSettingsTab = -1;
	int32 KeybindDeviceTab = 0;    // 0 = Keyboard (P1), 1 = Controller
	int32 KeybindRowIndex = 0;     // 0..12 (Kb) or 0..6 (Gp)
	int32 HoverKeybindRow = -1;
	int32 HoverKeybindSubTab = -1;
	bool bListeningForBind = false;
	float BindListenCooldown = 0.f;

	// Match intro sequence (Opening Banter -> "Time..." -> "The Time Has Come..." -> "Round One/Two/Final Round" -> "Action!")
	ERoundIntroPhase RoundIntroPhase = ERoundIntroPhase::None;
	int32 RoundIntroPhaseFrame = 0;
	int32 RoundIntroPhaseDuration = 0;
	int32 ActionBannerTailFrames = 0;
	bool bRoundIntroFullOpening = false;
	bool bRoundClosing = false;
	bool bIntroFinalRound = false;

	// Character voice dialogue subtitles (opening banter + mid-match round-finish quote)
	int32 DialogueSpeakerSide = -1; // 0 = P1, 1 = P2, -1 = none
	FString DialogueSpeakerName;
	FString DialogueTagText;
	FString DialogueSubtitleText;
	float DialogueAge = 0.f;
	int32 PendingRoundWinDelayFrames = -1;
	int32 PendingRoundWinSide = -1;
	int32 PendingRoundWinVariant = 0;
	int32 ActiveIntroChatVariant = 0;

	// Post-match winner results screen (first to 2 round wins)
	int32 MatchWinnerSide = 0; // 0 = P1, 1 = P2, -1 = Draw
	int32 MatchFinalScore[2] = { 0, 0 };
	int32 ResultMenuIndex = 0; // 0 = Rematch, 1 = Character Select, 2 = Main Menu
	int32 HoverResultMenu = -1;
	float PendingMatchWinVoiceDelay = -1.f;
	int32 ActiveMatchWinVariant = 0;
	FString MatchWinQuoteText;

	// Music playback state (Main Menu: MainMenuTheme -> MainMenuAltTheme -> silent until next entry; Stage: loops HomeStage song at 40%)
	int32 MainMenuMusicPhase = 0; // 0 = inactive/battle, 1 = MainMenuTheme, 2 = MainMenuAltTheme, 3 = done (silent)
	bool bInFrontEndMenus = false;
	void StartMainMenuMusicSequence();
	void UpdateMusic(float DeltaSeconds);
	static const TCHAR* StageMusicKey(int32 StageId);

	// Toast (front-end feedback pill)
	FString ToastText;
	float ToastTimer = 0.f;

	// ---------------- Front-end API ----------------
	void ShowToast(const FString& Text, float Seconds = 2.2f);
	void EnterMainMenu();
	void EnterLobby();
	void EnterCharacterSelect();
	void BeginLoadingToBattle();
	void EnterBattle();
	void EnterMatchResults(int32 WinnerSide);
	void OpenBattlePause();
	void CloseBattlePause();
	void ResetTrainingPositions();
	void OpenSettings(EDreamAshAppState ReturnTo);
	void CloseSettings();
	void CleanupBattleActors();
	int32 GetPauseItemCount() const { return bTrainingMode ? 9 : 5; }
	int32 GetTrainingDummyBehaviorIndex() const;
	void SetTrainingDummyBehaviorIndex(int32 Idx);
	const TCHAR* GetTrainingDummyBehaviorLabel() const;
	void RequestExit();
	void ExitGame();

	int32 FindDeviceForSlot(int32 Slot) const;
	void SetDeviceSlot(int32 DeviceIndex, int32 NewSlot);
	void LockSelectSide(int32 Side);
	int32 AddSimulatedGamepad(const FString& InName);

	bool IsTrainingMode() const { return bTrainingMode; }
	bool IsTrainingDummyTarget(const ADreamAshFighter* Fighter) const { return bTrainingMode && Fighter != nullptr && Fighter == FighterP2.Get(); }

	bool IsNight() const { return HomeStage==0 || HomeStage==3; }
	static constexpr int32 NumPlayableChars() { return DreamAshRosterSize; }
	static EDreamAshCharacterId CharIdFromIndex(int32 Index) { return static_cast<EDreamAshCharacterId>(FMath::Clamp(Index, 0, NumPlayableChars()-1)); }
	static int32 CharIndexFromId(EDreamAshCharacterId Id) { return FMath::Clamp(static_cast<int32>(Id), 0, NumPlayableChars()-1); }
	static const FDreamAshSelectInfo& GetSelectInfo(int32 Index);
	static const TArray<FString>& GetLoadingTips();

	UPROPERTY(Transient)
	TObjectPtr<ADreamAshFighter> FighterP1;

	UPROPERTY(Transient)
	TObjectPtr<ADreamAshFighter> FighterP2;

	bool bShowHitboxDebug = false;
	float HitboxToastSeconds = 0.f;
	EP2ControlMode P2Mode = EP2ControlMode::CPUFighter;

	int32 SuperFlashFramesRemaining = 0;
	FString SuperFlashTitle;
	int32 FlashSide = 0;
	const TArray<TObjectPtr<ADreamAshProjectile>>& Shots() const { return ActiveProjectiles; }
	int32 HomeStage = 1;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class APaperSpriteActor>> ShadowActors;
	bool bCapture = false;
	bool bBenchmark = false;
	bool bReel = false;
	bool bDanceCapture = false;
	bool bGrapple=false, bNightfall=false;
	int32 Recorded=0, DemoStep=0;
	double PriorDraw=0;
	TArray<double> FrameTimes;
	int32 CaptureFrame = 0;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class ADreamAshLightningCat>> Familiars;
	FRandomStream FightRandom{17381};
	UPROPERTY(Transient)
	TObjectPtr<class ADreamAshStage3DActor> Stage3D;
	FVector CombatCameraTrack = FVector(0.f, 1060.f, 204.f);
	bool bCombatCameraInitialized = false;
	UPROPERTY(Transient)
	TObjectPtr<class ADreamAshMenuDioramaActor> MenuDiorama;
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> MenuCamera;
	bool bMenuTourCapture = false;
	int32 MenuTourFrame = 0;
	UPROPERTY(Transient)
	TObjectPtr<class APaperSpriteActor> Panorama;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class APaperSpriteActor>> ContactShadows;
	void DriveCapture();
	friend class FAshRulesTest;
	friend class FAshLudoraTest;
	friend class FAshYurihoTest;
	friend class FAshAltTest;
	friend class FAshBalanceAndLinksTest;
	friend class FAshVoiceDialogueTest;
	friend class FAshStage3DAndShadowsTest;
	FString RoundBannerText;

private:
	void BuildStageSanctumOfDriftingAsh();
	void StepDeterministicFrame(APlayerController* PC);
	void ReadSlotInput(int32 Slot, APlayerController* PC, int32& OutDirX, int32& OutDirZ, uint16& OutButtons) const;
	void ComputePlayer2OrAIInput(APlayerController* PC, int32& OutDirX, int32& OutDirZ, uint16& OutButtons);
	void ResolvePushboxSeparation();
	void UpdateDynamicFightingCamera(float DeltaSeconds);
	void HandleTrainingAndRosterHotkeys(APlayerController* PC);

	// Front-end tick helpers
	void PollDevices(APlayerController* PC, float DeltaSeconds);
	void UpdateMouse(APlayerController* PC, float DeltaSeconds);
	void ApplyMouseMode(APlayerController* PC, bool bCursorVisible);
	void PreloadFrontEndTextures();
	void TickMainMenu(APlayerController* PC, float DeltaSeconds);
	void TickConfirmQuit(APlayerController* PC, float DeltaSeconds);
	void TickSettings(APlayerController* PC, float DeltaSeconds);
	void TickLobby(APlayerController* PC, float DeltaSeconds);
	void TickCharacterSelect(APlayerController* PC, float DeltaSeconds);
	void TickLoading(APlayerController* PC, float DeltaSeconds);
	void TickBattle(APlayerController* PC, float DeltaSeconds);
	void TickBattlePause(APlayerController* PC, float DeltaSeconds);
	void TickMatchResults(APlayerController* PC, float DeltaSeconds);
	void StartRoundIntro(bool bFullMatchOpening);
	void BeginAnnouncerOpening();
	void PlayRoundCallVoice();
	void PlayFighterDialogue(int32 SpeakerSide, const FString& VoiceKey, const FString& QuoteText, const FString& TagText);
	void ClearDialogueSubtitle();
	void SkipIntroBanter();
	int32 PickNoRepeatVariant(int32 TableKind, EDreamAshCharacterId First, EDreamAshCharacterId Second, int32 NumVariants);

	// Automated UI test harness (-DreamAshUITest / -DreamAshUITest=script)
	void TickUITest(float DeltaSeconds, APlayerController* PC);
	void RequestUITestShot(const FString& FileName);

	UPROPERTY(Transient)
	TArray<TObjectPtr<ADreamAshProjectile>> ActiveProjectiles;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> StageCamera;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> StageBackdropMID;

	double FrameAccumulator = 0.f;
	float CameraShakeMagnitude = 0.f;
	int32 HitstopFramesRemaining = 0;
	int32 RoundFramesRemaining = 99 * 60;
	int32 RoundTransitionFrames = 0;
	int32 CurrentRoundNumber = 1;
	int32 AIBrainCooldown = 0;
	uint16 AIQueuedButtons = 0;
	int32 AIApproachTicks = 0;
	int32 AIHoldDirX = 0;
	int32 AIHoldDirZ = 0;

	int32 SimPadCounter = 0;
	int32 LastVisibleDeviceCount = 0;

	// Test harness
	bool bUITestActive = false;
	FString UITestScript;
	int32 UITestStep = 0;
	float UITestStepTime = 0.f;
	float UITestShotCooldown = 0.f;
	int32 UITestShotCount = 0;
	bool UITestShotRequested = false;
	uint32 UITestInjectKbBits = 0;
	bool UITestInjectActive = false;
	uint32 UITestKbMaskUsed = 0;
	int32 UITestSimPad = -1;
	int32 UITestPhase = 0; // 0 = initial; 1 = after battle->menu reload
	bool bTestP1Override = false;
	int32 TestP1DirX = 0;
	int32 TestP1DirZ = 0;
	uint16 TestP1Buttons = 0;
	bool bUITestLoggedStart = false;
};
