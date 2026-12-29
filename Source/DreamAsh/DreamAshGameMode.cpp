#include "DreamAshGameMode.h"
#include "Engine/Texture2D.h"
#include "AshArena.h"
#include "AshStage3D.h"
#include "AshMenuDiorama.h"
#include "AshCelLight.h"
#include "AshFighterArt.h"
#include "AshAudio.h"
#include "DreamAshCat.h"
#include "DreamAshHUD.h"
#include "DreamAshProjectile.h"
#include "DreamAshSpriteCache.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "PaperSpriteActor.h"
#include "PaperSpriteComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "DreamAshFX.h"
#include "UnrealClient.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <Xinput.h>
#include "Windows/HideWindowsPlatformTypes.h"

// Shared unlit material for stage boxes: exact authored colors, immune to exposure/lighting blowout
// (the lit BasicShapeMaterial path washed the obsidian floor/pillars to pale lavender).
static TObjectPtr<UMaterial> GStageUnlitMaterial;

static UMaterial* GetStageUnlitMaterial()
{
	if (GStageUnlitMaterial.Get() != nullptr)
	{
		return GStageUnlitMaterial.Get();
	}

	UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
	Mat->AddToRoot();
	Mat->MaterialDomain = MD_Surface;
	Mat->BlendMode = BLEND_Opaque;
	Mat->SetShadingModel(MSM_Unlit);
	Mat->TwoSided = true;
#if WITH_EDITORONLY_DATA
	UMaterialExpressionVectorParameter* ColorParam = NewObject<UMaterialExpressionVectorParameter>(Mat);
	ColorParam->ParameterName = FName("Color");
	ColorParam->DefaultValue = FLinearColor::White;
	Mat->GetExpressionCollection().AddExpression(ColorParam);
	DreamAshConnectMaterialInput(Mat, MP_EmissiveColor, ColorParam);
	Mat->PostEditChange();
#else
	(void)0;
#endif
	GStageUnlitMaterial = Mat;
	return Mat;
}

// Survives OpenLevel reloads inside the automated UI test (module-scope static, same process).
static int32 GUITestReloadPhase = 0;

ADreamAshGameMode::ADreamAshGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	HUDClass = ADreamAshHUD::StaticClass();
}

// ============================================================================================
//  Front-end data
// ============================================================================================

static const TCHAR* StagePath(int32 Id)
{
	static const TCHAR* Paths[]={TEXT("ArtPipeline/stages/castle.png"),TEXT("ArtPipeline/stages/dojo.png"),
		TEXT("ArtPipeline/stages/factory.png"),TEXT("ArtPipeline/stages/forest.png"),TEXT("ArtPipeline/stages/church.png"),TEXT("ArtPipeline/stages/crossing.png"),TEXT("ArtPipeline/stages/courtyard.png")};
	return Paths[FMath::Clamp(Id,0,DreamAshRosterSize-1)];
}

const TCHAR* ADreamAshGameMode::StageMusicKey(int32 StageId)
{
	static const TCHAR* Keys[DreamAshRosterSize] = {
		TEXT("bgm_stage_0"), // Carmilla (Castle) - CarmillasMasterPlan
		TEXT("bgm_stage_1"), // Reiju (Dojo) - ReijusDetermination
		TEXT("bgm_stage_2"), // Mule (Factory) - MulesPurpose
		TEXT("bgm_stage_3"), // Ludora (Forest) - LudoraTheWitch
		TEXT("bgm_stage_4"), // Priest David (Church) - PriestDavidsStory
		TEXT("bgm_stage_5"), // Yuriho - Last Train Crossing
		TEXT("bgm_stage_0"), // Viardic / Court of Roses, castle theme
	};
	return Keys[FMath::Clamp(StageId, 0, DreamAshRosterSize-1)];
}

void ADreamAshGameMode::StartMainMenuMusicSequence()
{
	bInFrontEndMenus = true;
	MainMenuMusicPhase = 1;
	AshAudio::PlayMusic(this, TEXT("bgm_main_menu"), AshAudio::DefaultMusicVolume, false);
}

void ADreamAshGameMode::UpdateMusic(float DeltaSeconds)
{
	const bool bFinished = AshAudio::TickMusic(DeltaSeconds);
	if (bFinished && bInFrontEndMenus)
	{
		if (MainMenuMusicPhase == 1)
		{
			MainMenuMusicPhase = 2;
			AshAudio::PlayMusic(this, TEXT("bgm_main_menu_alt"), AshAudio::DefaultMusicVolume, false);
		}
		else if (MainMenuMusicPhase == 2)
		{
			// Both main menu tracks completed -> stay silent until the player leaves and re-enters the main menus
			MainMenuMusicPhase = 3;
		}
	}
}

void ADreamAshGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DestroyMenuDiorama();
	AshAudio::StopMusic();
	AshAudio::StopVoices();
	Super::EndPlay(EndPlayReason);
}

const FDreamAshSelectInfo& ADreamAshGameMode::GetSelectInfo(int32 Index)
{
	static const FDreamAshSelectInfo Infos[DreamAshRosterSize] = {
		{ TEXT("VAMP"),    TEXT("Crimson Court Heir"),  TEXT("name_carmilla.png"), TEXT("portrait_carmilla.png"), TEXT("carmilla"), nullptr, 3, 5, 2 },
		{ TEXT("MONK"), TEXT("Guardian of the Last Sun"), TEXT("name_reiju.png"), TEXT("portrait_reiju.png"), TEXT("reiju"), nullptr, 5, 3, 3 },
		{ TEXT("MECHA"), TEXT("Iron Sentinel"), TEXT("name_mule.png"), TEXT("portrait_mule.png"), TEXT("mule"), nullptr, 3, 2, 5 },
		{ TEXT("WITCH"), TEXT("The Marionettist"), TEXT("name_ludora.png"), TEXT("portrait_ludora.png"), TEXT("ludora"), nullptr, 4, 4, 3 },
		{ TEXT("PRIEST"), TEXT("Apostle of Dawn"), TEXT("name_david.png"), TEXT("portrait_david.png"), TEXT("david"), nullptr, 3, 3, 2 },
		{ TEXT("NINJA"), TEXT("Rain for Hire"), TEXT("name_yuriho.png"), TEXT("portrait_yuriho.png"), TEXT("yuriho"), nullptr, 4, 5, 2 },
		{ TEXT("DUELIST"), TEXT("The Silent Sovereign"), TEXT("name_viardic.png"), TEXT("portrait_viardic.png"), TEXT("viardic"), nullptr, 5, 4, 4 },
	};
	return Infos[FMath::Clamp(Index, 0, DreamAshRosterSize-1)];
}

const TArray<FString>& ADreamAshGameMode::GetLoadingTips()
{
	static const TArray<FString> Tips = {
		TEXT("Trick Attack (L1 / LB) fakes an overhead into a low. Crouch to fake low and hit overhead. Either hit knocks down."),
		TEXT("Double-tap forward or back to dash. Double-tap forward on contact to spend heat on a dash cancel."),
		TEXT("Viardic can hold Drive to parry for up to 40 frames. Chain jumping Heavy into down + Heavy on contact."),
		TEXT("Viardic parries mids either way. Stand for overheads or crouch for lows. Throws beat both."),
		TEXT("Parry destroys shots. Only nearby attackers take damage. Act immediately on success or recover for 12 frames on a miss."),
		TEXT("Viardic can cross through attacks with R1 for 10 heat. Aim with the stick, even in the air."),
		TEXT("Yuriho plants one shadow on release. Hold a direction with R1 for range, then tap neutral R1 to blink."),
		TEXT("Chase Yuriho's slow Fuma into a combo. Down + Drive retreats behind a fan of kunai."),
		TEXT("Reiju stores Prayer Beads with R1 (+500 damage each) and spends them on his next R1 attack."),
		TEXT("Hold away to guard. Down and away blocks lows. Stand to block overheads."),
		TEXT("Mule can catch an airborne opponent with down + Heavy, then dash cancel after the slam."),
		TEXT("Dash Cancel your attacks on hit or block for 10% Meter to keep the pressure on."),
		TEXT("Fill the Meter gauge to 50% and press Triangle + R1 to unleash a Super Distortion."),
		TEXT("Ludora strikes on press. Hold to steer a shadow and release to attack. Back + button steers from guard."),
		TEXT("Stand medium links into low medium. Forward medium breaks crouching guard."),
	};
	return Tips;
}

void ADreamAshGameMode::ShowToast(const FString& Text, float Seconds)
{
	ToastText = Text;
	ToastTimer = Seconds;
}

// ============================================================================================
//  Boot / state transitions
// ============================================================================================

void ADreamAshGameMode::PreloadFrontEndTextures()
{
	AshCel::Warm();
	UDreamAshSpriteCache* Cache = UDreamAshSpriteCache::Get(this);
	if (!Cache)
	{
		return;
	}
	static const TCHAR* Files[] = {
		TEXT("main_menu_bg.png"), TEXT("loading_bg.png"), TEXT("character_select_bg.png"),
		TEXT("logo_dreamash.png"), TEXT("hdr_character_select.png"), TEXT("hdr_local_play.png"),
		TEXT("name_carmilla.png"), TEXT("name_reiju.png"), TEXT("name_mule.png"), TEXT("name_ludora.png"), TEXT("name_david.png"),
		TEXT("portrait_carmilla.png"), TEXT("portrait_reiju.png"), TEXT("portrait_mule.png"), TEXT("portrait_ludora.png"), TEXT("portrait_david.png"),
		TEXT("name_yuriho.png"),TEXT("portrait_yuriho.png"),TEXT("yuriho_cut.png"),TEXT("yuriho_super.png"),
		TEXT("carmilla_cut.png"),TEXT("mule_cut.png"),TEXT("ludora_cut.png"),TEXT("david_cut.png"),
		TEXT("carmilla_super.png"),TEXT("mule_super.png"),TEXT("ludora_super.png"),TEXT("david_super.png"),
		TEXT("reiju_cut.png"), TEXT("ten_suns.png"), TEXT("fight.png"), TEXT("ko.png"),
		TEXT("intro_time.png"), TEXT("intro_timecome.png"),
		TEXT("intro_round1.png"), TEXT("intro_round2.png"), TEXT("intro_round3.png"),
		TEXT("intro_final.png"), TEXT("intro_action.png"), TEXT("result_victory.png"),
		TEXT("btn_play_local.png"), TEXT("btn_play_online.png"), TEXT("btn_settings.png"), TEXT("btn_exit.png"),
		TEXT("hdr_settings.png"), TEXT("hdr_paused.png"), TEXT("hdr_training_pause.png"),
		TEXT("btn_rematch.png"), TEXT("btn_char_select.png"), TEXT("btn_main_menu.png"),
		TEXT("btn_continue.png"), TEXT("btn_training.png"), TEXT("btn_cpu_battle.png"),
		TEXT("hdr_quit.png"), TEXT("btn_cancel.png"), TEXT("btn_quit.png"),
		TEXT("badge_ready.png"), TEXT("badge_winner.png"), TEXT("menu_vs.png"),
		TEXT("filigree_corner.png"), TEXT("slash_streak.png"), TEXT("sheen_diag.png"), TEXT("diamond_frame.png"),
		TEXT("sun_orb.png"), TEXT("sun_ray.png"), TEXT("sun_ring.png"), TEXT("sun_impact.png"),
		TEXT("icon_keyboard.png"), TEXT("icon_mouse.png"), TEXT("icon_gamepad.png"),
		TEXT("icon_dummy.png"), TEXT("icon_cpu.png"), TEXT("icon_lock.png"),
		TEXT("crest.png"), TEXT("timer_plate.png"), TEXT("glow.png"), TEXT("glow_add.png"), TEXT("rays.png"), TEXT("rays_add.png"), TEXT("shadow.png"), TEXT("vignette.png"),
		TEXT("grad_h.png"), TEXT("grad_h_rev.png"), TEXT("grad_v.png"), TEXT("grad_v_rev.png"),
		TEXT("rounded.png"), TEXT("rounded_outline.png"), TEXT("star_full.png"), TEXT("star_empty.png"),
		TEXT("digit_0.png"), TEXT("digit_1.png"), TEXT("digit_2.png"), TEXT("digit_3.png"), TEXT("digit_4.png"),
		TEXT("digit_5.png"), TEXT("digit_6.png"), TEXT("digit_7.png"), TEXT("digit_8.png"), TEXT("digit_9.png"),
	};
	for (const TCHAR* File : Files)
	{
		Cache->GetUITexture(File);
	}
	for(int J=0;J<12;++J) Cache->GetUITexture(FString::Printf(TEXT("fx%d.png"),J));
	for(auto* Root:{TEXT("cat"),TEXT("bat"),TEXT("rat"),TEXT("doll"),TEXT("man"),TEXT("blob")})
		for(int J=0;J<4;++J) Cache->GetUITexture(FString::Printf(TEXT("%s%d.png"),Root,J));
	for(auto* Root:{TEXT("doll"),TEXT("man"),TEXT("blob")})
		for(int J=4;J<8;++J) Cache->GetUITexture(FString::Printf(TEXT("%s%d.png"),Root,J));
	Cache->GetTiledUITexture(TEXT("scanlines.png"));
	Cache->GetTiledUITexture(TEXT("stripes_diag.png"));
	Cache->GetTiledUITexture(TEXT("mesh_hex.png"));

}

void ADreamAshGameMode::StartPlay()
{
	Super::StartPlay();
	if (auto* Cap = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))) Cap->Set(60.f, ECVF_SetByGameSetting);
	if (auto* AA = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod"))) AA->Set(0, ECVF_SetByGameSetting);
	if (auto* Screen = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))) Screen->Set(100.f, ECVF_SetByGameSetting);

	// Automated UI test harness: -DreamAshUITest or -DreamAshUITest=full|human2|cpu
	const TCHAR* CmdLine = FCommandLine::Get();
	FString TestArg;
	bUITestActive = FParse::Value(CmdLine, TEXT("DreamAshUITest="), TestArg) || FParse::Param(CmdLine, TEXT("DreamAshUITest"));
	if (bUITestActive)
	{
		UITestScript = TestArg.IsEmpty() ? FString(TEXT("full")) : TestArg.ToLower();
		UITestPhase = GUITestReloadPhase;
		UITestStep = 0;
		UITestStepTime = 0.f;
		UITestShotCooldown = 0.f;
		UITestShotRequested = false;
		UITestInjectActive = false;
		UITestInjectKbBits = 0;
		UITestSimPad = -1;
		UE_LOG(LogTemp, Display, TEXT("DreamAsh UITest: start script=%s phase=%d"), *UITestScript, UITestPhase);
	}

	Settings.Load();
	bShowHitboxDebug = Settings.bDefaultHitboxes;

	bMenuTourCapture = FParse::Param(CmdLine, TEXT("DreamAshMenuTour"));
	bBenchmark = FParse::Param(CmdLine,TEXT("DreamAshBenchmark"));
	bReel=FParse::Param(CmdLine,TEXT("DreamAshReel"));
	bDanceCapture=FParse::Param(CmdLine,TEXT("DreamAshDance")) || FParse::Param(CmdLine,TEXT("DreamAshNormals"))
		|| FParse::Param(CmdLine,TEXT("DreamAshBlindside"));
	bNightfall=FParse::Param(CmdLine,TEXT("DreamAshNightfall"));
	bGrapple=bNightfall || FParse::Param(CmdLine,TEXT("DreamAshGrapple"));
	const bool StartLudora=bDanceCapture || FParse::Param(CmdLine,TEXT("DreamAshLudora"));
	const bool bStageTour=FParse::Param(CmdLine,TEXT("DreamAshStageTour"));
	bCapture = FParse::Param(CmdLine,TEXT("YurihoMotion")) || FParse::Param(CmdLine,TEXT("DreamAshCapture")) || bStageTour || bBenchmark || bReel || bDanceCapture || bGrapple;
	const bool StartMule=FParse::Param(CmdLine,TEXT("DreamAshMule"));
	const bool StartCarmilla=FParse::Param(CmdLine,TEXT("DreamAshCarmilla"));
	const bool StartViardic=FParse::Param(CmdLine,TEXT("DreamAshViardic"));
	const bool StartYuriho=FParse::Param(CmdLine,TEXT("DreamAshYuriho"));
	const bool bDirectBattleBoot = (StartViardic || StartYuriho || StartLudora || StartMule || StartCarmilla || bCapture || FParse::Param(CmdLine,TEXT("DreamAshTraining")) || FParse::Param(CmdLine,TEXT("DreamAshGuard")));

	PreloadFrontEndTextures();
	if (!bDirectBattleBoot)
	{
		EnterMainMenu();
	}
	if (bDirectBattleBoot)
	{
		PollDevices(UGameplayStatics::GetPlayerController(this,0),0.f);
		SetDeviceSlot(0,1);
		SelectedChar[0]=StartViardic ? EDreamAshCharacterId::Viardic : StartYuriho ? EDreamAshCharacterId::Yuriho : StartMule ? EDreamAshCharacterId::Mule :
			StartCarmilla ? EDreamAshCharacterId::Carmilla :
			StartLudora ? EDreamAshCharacterId::Ludora : EDreamAshCharacterId::Reiju;
		SelectedChar[1]=StartCarmilla ? EDreamAshCharacterId::Mule : EDreamAshCharacterId::Carmilla;
		bSelP2Human=false;
		LobbyBehavior=EDreamAshLobbyBehavior::TrainingDummy;
		EnterBattle();
	}
}

void ADreamAshGameMode::ApplyMouseMode(APlayerController* PC, bool bCursorVisible)
{
	if (!PC)
	{
		return;
	}
	PC->bShowMouseCursor = bCursorVisible;
	if (bCursorVisible)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
	}
	else
	{
		FInputModeGameOnly Mode;
		Mode.SetConsumeCaptureMouseDown(false);
		PC->SetInputMode(Mode);
	}
}

void ADreamAshGameMode::RequestExit()
{
	AppState = EDreamAshAppState::ConfirmQuit;
	StateTime = 0.f;
	QuitConfirmIndex = 0; // default to CANCEL; quitting always takes a deliberate extra step
	HoverQuitConfirm = -1;
	ApplyMouseMode(UGameplayStatics::GetPlayerController(this, 0), true);
}

void ADreamAshGameMode::ExitGame()
{
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
	}
}

void ADreamAshGameMode::EnsureMenuDiorama()
{
	if (!FApp::CanEverRender())
	{
		return;
	}
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	if (!IsValid(MenuDiorama))
	{
		MenuDiorama = W->SpawnActor<ADreamAshMenuDioramaActor>(ADreamAshMenuDioramaActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
		if (MenuDiorama)
		{
			MenuDiorama->InitializeDiorama(this, 0); // Always Carmilla (#0) first, Viardic (#1) second!
		}
	}
	if (!IsValid(MenuCamera))
	{
		FVector CamLoc(0.f, 675.f, 178.f);
		FRotator CamRot(-1.0f, -90.f, 0.f);
		if (MenuDiorama)
		{
			MenuDiorama->GetCameraView(CamLoc, CamRot);
		}
		MenuCamera = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), CamLoc, CamRot);
		if (MenuCamera && MenuCamera->GetCameraComponent())
		{
			UCameraComponent* Cam = MenuCamera->GetCameraComponent();
			Cam->SetFieldOfView(54.f);
			Cam->bConstrainAspectRatio = false;
			Cam->bOverrideAspectRatioAxisConstraint = true;
			Cam->AspectRatioAxisConstraint = EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV;
			Cam->PostProcessSettings.bOverride_MotionBlurAmount = true;
			Cam->PostProcessSettings.MotionBlurAmount = 0.f;
			Cam->PostProcessSettings.bOverride_AutoExposureMethod = true;
			Cam->PostProcessSettings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
			Cam->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
			Cam->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
			Cam->PostProcessSettings.bOverride_AutoExposureBias = true;
			Cam->PostProcessSettings.AutoExposureBias = 0.0f;
			Cam->PostProcessSettings.bOverride_BloomIntensity = true;
			Cam->PostProcessSettings.BloomIntensity = 0.16f;
		}
	}
	if (MenuCamera)
	{
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			if (PC->GetViewTarget() != MenuCamera.Get())
			{
				PC->SetViewTarget(MenuCamera);
			}
		}
	}
}

void ADreamAshGameMode::DestroyMenuDiorama()
{
	if (IsValid(MenuDiorama))
	{
		MenuDiorama->Destroy();
	}
	MenuDiorama = nullptr;

	if (IsValid(MenuCamera))
	{
		MenuCamera->Destroy();
	}
	MenuCamera = nullptr;
}

bool ADreamAshGameMode::IsMenuDioramaActive() const
{
	if (!IsValid(MenuDiorama) || !IsValid(MenuCamera))
	{
		return false;
	}
	if (AppState == EDreamAshAppState::MainMenu || AppState == EDreamAshAppState::ConfirmQuit)
	{
		return true;
	}
	if (AppState == EDreamAshAppState::Settings && SettingsReturnState == EDreamAshAppState::MainMenu)
	{
		return true;
	}
	return false;
}

void ADreamAshGameMode::EnterMainMenu()
{
	AshAudio::StopVoices();
	ClearDialogueSubtitle();
	PendingRoundWinDelayFrames = -1;
	PendingRoundWinSide = -1;
	PendingMatchWinVoiceDelay = -1.f;
	CleanupBattleActors();
	AppState = EDreamAshAppState::MainMenu;
	StateTime = 0.f;
	bBattlePaused = false;
	bListeningForBind = false;
	MainMenuIndex = 0;
	HoverMain = -1;
	bHoverMenuScenePill = false;
	HoverQuitConfirm = -1;
	EnsureMenuDiorama();
	ApplyMouseMode(UGameplayStatics::GetPlayerController(this, 0), true);
	if (!bInFrontEndMenus)
	{
		StartMainMenuMusicSequence();
	}
}

void ADreamAshGameMode::OpenSettings(EDreamAshAppState ReturnTo)
{
	SettingsReturnState = ReturnTo;
	AppState = EDreamAshAppState::Settings;
	StateTime = 0.f;
	SettingsTab = 0;
	SettingsRowIndex = 0;
	KeybindRowIndex = 0;
	HoverSettingsRow = -1;
	HoverSettingsTab = -1;
	HoverKeybindRow = -1;
	HoverKeybindSubTab = -1;
	bHoverTopBack = false;
	bListeningForBind = false;
	BindListenCooldown = 0.f;
	ApplyMouseMode(UGameplayStatics::GetPlayerController(this, 0), true);
}

void ADreamAshGameMode::CloseSettings()
{
	Settings.Save();
	bListeningForBind = false;
	if (SettingsReturnState == EDreamAshAppState::Battle && FighterP1 && FighterP2)
	{
		AppState = EDreamAshAppState::Battle;
		bBattlePaused = true;
		PauseStateTime = 0.f;
		HoverPauseMenu = -1;
		ApplyMouseMode(UGameplayStatics::GetPlayerController(this, 0), true);
	}
	else
	{
		AppState = EDreamAshAppState::MainMenu;
		StateTime = 0.f;
		bBattlePaused = false;
		MainMenuIndex = 2; // Keep SETTINGS selected when returning to title
		HoverMain = -1;
		ApplyMouseMode(UGameplayStatics::GetPlayerController(this, 0), true);
	}
}

void ADreamAshGameMode::OpenBattlePause()
{
	if (AppState != EDreamAshAppState::Battle || bBattlePaused)
	{
		return;
	}
	bBattlePaused = true;
	PauseMenuIndex = 0;
	HoverPauseMenu = -1;
	PauseStateTime = 0.f;
	ApplyMouseMode(UGameplayStatics::GetPlayerController(this, 0), true);
	AshAudio::Play(this, TEXT("ui_select"), 0.58f);
}

void ADreamAshGameMode::CloseBattlePause()
{
	if (!bBattlePaused)
	{
		return;
	}
	bBattlePaused = false;
	HoverPauseMenu = -1;
	ApplyMouseMode(UGameplayStatics::GetPlayerController(this, 0), false);
	AshAudio::Play(this, TEXT("ui_move"), 0.48f);
}

int32 ADreamAshGameMode::GetTrainingDummyBehaviorIndex() const
{
	if (P2Mode == EP2ControlMode::DummyStandGuard)  return 1;
	if (P2Mode == EP2ControlMode::DummyCrouchGuard) return 2;
	if (P2Mode == EP2ControlMode::DummyAirGuard)    return 3;
	if (P2Mode == EP2ControlMode::DummyJumpTest2H)  return 4;
	if (bTrainingDummyCPU)                          return 5;
	return 0;
}

void ADreamAshGameMode::SetTrainingDummyBehaviorIndex(int32 Idx)
{
	Idx = ((Idx % 6) + 6) % 6;
	bTrainingDummyCPU = false;
	switch (Idx)
	{
	case 0: P2Mode = EP2ControlMode::CPUFighter; break;
	case 1: P2Mode = EP2ControlMode::DummyStandGuard; break;
	case 2: P2Mode = EP2ControlMode::DummyCrouchGuard; break;
	case 3: P2Mode = EP2ControlMode::DummyAirGuard; break;
	case 4: P2Mode = EP2ControlMode::DummyJumpTest2H; break;
	case 5: P2Mode = EP2ControlMode::CPUFighter; bTrainingDummyCPU = true; break;
	default: P2Mode = EP2ControlMode::CPUFighter; break;
	}
}

const TCHAR* ADreamAshGameMode::GetTrainingDummyBehaviorLabel() const
{
	static const TCHAR* Labels[6] = {
		TEXT("STANDING DUMMY"),
		TEXT("STAND GUARD"),
		TEXT("CROUCH GUARD"),
		TEXT("AIR GUARD"),
		TEXT("JUMP 2H TEST"),
		TEXT("CPU FIGHTER"),
	};
	return Labels[FMath::Clamp(GetTrainingDummyBehaviorIndex(), 0, 5)];
}

void ADreamAshGameMode::ResetTrainingPositions()
{
	if (!FighterP1 || !FighterP2)
	{
		return;
	}
	for (ADreamAshProjectile* Shot : ActiveProjectiles)
	{
		if (IsValid(Shot)) { Shot->Destroy(); }
	}
	ActiveProjectiles.Reset();
	for (auto& Cat : Familiars)
	{
		if (IsValid(Cat)) { Cat->Destroy(); }
	}
	Familiars.Reset();

	HitstopFramesRemaining = 0;
	SuperFlashFramesRemaining = 0;
	CameraShakeMagnitude = 0.f;
	TrainingResetDelay = -1;
	AIBrainCooldown = AIApproachTicks = 0;
	AIQueuedButtons = 0;

	FVector2D P1Pos(-260.f, 0.f);
	FVector2D P2Pos(260.f, 0.f);
	int32 P1Face = 1;
	int32 P2Face = -1;
	if (Settings.TrainingStartPos == 1)
	{
		// Left corner pressure setup: dummy pinned in left corner
		P1Pos = FVector2D(-780.f, 0.f); P1Face = -1;
		P2Pos = FVector2D(-980.f, 0.f); P2Face = 1;
	}
	else if (Settings.TrainingStartPos == 2)
	{
		// Right corner pressure setup: dummy pinned in right corner
		P1Pos = FVector2D(780.f, 0.f); P1Face = 1;
		P2Pos = FVector2D(980.f, 0.f); P2Face = -1;
	}

	FighterP1->ResetForNewRound(P1Pos, P1Face);
	FighterP2->ResetForNewRound(P2Pos, P2Face);
	if (Settings.TrainingMeterMode >= 1)
	{
		FighterP1->SuperMeter = 10000;
		FighterP2->SuperMeter = 10000;
	}
	UpdateDynamicFightingCamera(1.f);
	AshAudio::Play(this, TEXT("ui_move"), 0.56f);
	ShowToast(FString::Printf(TEXT("POSITIONS RESET  //  %s"), FDreamAshSettings::TrainingPosLabel(Settings.TrainingStartPos)), 1.4f);
}

void ADreamAshGameMode::EnterLobby()
{
	DestroyMenuDiorama();
	AppState = EDreamAshAppState::LocalLobby;
	StateTime = 0.f;
	HoverLobbyDev = -1;
	HoverLobbySlot = -1;
	HoverLobbyBehavior = -1;
	bHoverLobbyContinue = false;
	bHoverLobbyBack = false;
	bHoverTopBack = false;
	ApplyMouseMode(UGameplayStatics::GetPlayerController(this, 0), true);
}

void ADreamAshGameMode::EnterCharacterSelect()
{
	DestroyMenuDiorama();
	AshAudio::StopVoices();
	ClearDialogueSubtitle();
	PendingMatchWinVoiceDelay = -1.f;
	AppState = EDreamAshAppState::CharacterSelect;
	StateTime = 0.f;
	if (!bInFrontEndMenus)
	{
		StartMainMenuMusicSequence();
	}
	bSelP2Human = FindDeviceForSlot(2) >= 0;
	bTrainingMode = (!bSelP2Human && LobbyBehavior == EDreamAshLobbyBehavior::TrainingDummy);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		bSelLocked[Side] = false;
		SelLockAge[Side] = -1.f;
		SelIndex[Side] = CharIndexFromId(SelectedChar[Side]);
	}
	SelectTimerSeconds = 99.f;
	SelectHoldSeconds = 0.f;
	ActiveSelectSide = 0;
	HoverSelTile = -1;
	HoverSelLock[0] = HoverSelLock[1] = 0;
	HoverSelArea[0] = HoverSelArea[1] = 0;
	HoverSelLockedTile = -1;
	ApplyMouseMode(UGameplayStatics::GetPlayerController(this, 0), true);
}

void ADreamAshGameMode::LockSelectSide(int32 Side)
{
	if (Side < 0 || Side > 1 || bSelLocked[Side])
	{
		return;
	}
	bSelLocked[Side] = true;
	SelLockAge[Side] = 0.f;
	SelectedChar[Side] = CharIdFromIndex(SelIndex[Side]);
	AshAudio::Play(this, TEXT("ui_select"), 0.72f);
	if (bSelLocked[0] && bSelLocked[1])
	{
		AshAudio::Play(this, TEXT("intro_round"), 0.42f);
	}
	if (!bSelLocked[1 - Side])
	{
		ActiveSelectSide = 1 - Side;
	}
}

void ADreamAshGameMode::BeginLoadingToBattle()
{
	DestroyMenuDiorama();
	bInFrontEndMenus = false;
	MainMenuMusicPhase = 0;
	AshAudio::StopMusic();
	AppState = EDreamAshAppState::Loading;
	StateTime = 0.f;
	LoadingElapsed = 0.f;
	LoadingDisplayProgress = 0.f;
	LoadingFilesDone = 0;
	LoadingQueue.Reset();

	const TArray<FString>& Tips = GetLoadingTips();
	LoadingTipIndex = FMath::RandRange(0, FMath::Max(0, Tips.Num() - 1));
	LoadingTipTimer = 4.4f;

	if (UDreamAshSpriteCache* Cache = UDreamAshSpriteCache::Get(this))
	{
		TSet<FString> Seen;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FString Folder = GetSelectInfo(CharIndexFromId(SelectedChar[Side])).FolderKey;
			TArray<FString> Paths;
			Cache->GetCharacterPngPaths(Folder, Paths);
			for (const FString& Path : Paths)
			{
				if (!Seen.Contains(Path))
				{
					Seen.Add(Path);
					LoadingQueue.Add(Path);
				}
			}
		}
		// Warm the shared backdrops now so the hand-off to gameplay never stalls.
		Cache->GetProjectTexture(StagePath(LobbyBehavior==EDreamAshLobbyBehavior::TrainingDummy && !bSelP2Human && SelectedChar[0]!=EDreamAshCharacterId::Viardic ? 1 : CharIndexFromId(SelectedChar[0])));
		Cache->GetUITexture(TEXT("loading_bg.png"));
	}
	LoadingFilesTotal = LoadingQueue.Num();
	ApplyMouseMode(UGameplayStatics::GetPlayerController(this, 0), false);
}

void ADreamAshGameMode::CleanupBattleActors()
{
	if (IsValid(FighterP1)) { FighterP1->Destroy(); }
	FighterP1 = nullptr;
	if (IsValid(FighterP2)) { FighterP2->Destroy(); }
	FighterP2 = nullptr;

	for (ADreamAshProjectile* Proj : ActiveProjectiles)
	{
		if (IsValid(Proj)) { Proj->Destroy(); }
	}
	ActiveProjectiles.Reset();

	for (auto& Cat : Familiars)
	{
		if (IsValid(Cat)) { Cat->Destroy(); }
	}
	Familiars.Reset();

	if (IsValid(Stage3D)) { Stage3D->Destroy(); }
	Stage3D = nullptr;

	if (IsValid(Panorama)) { Panorama->Destroy(); }
	Panorama = nullptr;

	for (auto& Shadow : ContactShadows)
	{
		if (IsValid(Shadow)) { Shadow->Destroy(); }
	}
	ContactShadows.Reset();

	for (auto& Actor : ShadowActors)
	{
		if (IsValid(Actor)) { Actor->Destroy(); }
	}
	ShadowActors.Reset();

	if (IsValid(StageCamera)) { StageCamera->Destroy(); }
	StageCamera = nullptr;
	StageBackdropMID = nullptr;
}

void ADreamAshGameMode::PlayRoundCallVoice()
{
	AshAudio::Play(this, TEXT("intro_round"), 0.56f);
	if (bIntroFinalRound)
	{
		AshAudio::Play(this, TEXT("vo_final_round"), 0.95f);
	}
	else if (CurrentRoundNumber == 1)
	{
		AshAudio::Play(this, TEXT("vo_round1"), 0.95f);
	}
	else if (CurrentRoundNumber == 2)
	{
		AshAudio::Play(this, TEXT("vo_round2"), 0.95f);
	}
	else
	{
		AshAudio::Play(this, TEXT("vo_round3"), 0.95f);
	}
}

int32 ADreamAshGameMode::PickNoRepeatVariant(int32 TableKind, EDreamAshCharacterId First, EDreamAshCharacterId Second, int32 NumVariants)
{
	if (NumVariants <= 1) return 0;
	// Persists across rematches & level reloads so consecutive fights never repeat the same conversation or win line!
	static int32 LastPicked[3][DreamAshRosterSize][DreamAshRosterSize] = {};
	static bool bInitialized = false;
	if (!bInitialized)
	{
		for (int32 k = 0; k < 3; ++k)
			for (int32 a = 0; a < DreamAshRosterSize; ++a)
				for (int32 b = 0; b < DreamAshRosterSize; ++b)
					LastPicked[k][a][b] = -1;
		bInitialized = true;
	}
	const int32 K = FMath::Clamp(TableKind, 0, 2);
	const int32 A = AshDialogue::FighterIndex(First);
	const int32 B = AshDialogue::FighterIndex(Second);
	const int32 Prev = LastPicked[K][A][B];

	int32 Choice = 0;
	if (bUITestActive)
	{
		Choice = (Prev + 1) % NumVariants;
	}
	else if (Prev >= 0 && Prev < NumVariants)
	{
		const int32 Step = FMath::RandRange(1, NumVariants - 1);
		Choice = (Prev + Step) % NumVariants;
	}
	else
	{
		Choice = FMath::RandRange(0, NumVariants - 1);
	}
	LastPicked[K][A][B] = Choice;
	return Choice;
}

void ADreamAshGameMode::PlayFighterDialogue(int32 SpeakerSide, const FString& VoiceKey, const FString& QuoteText, const FString& TagText)
{
	DialogueSpeakerSide = SpeakerSide;
	const ADreamAshFighter* F = (SpeakerSide == 0) ? FighterP1.Get() : FighterP2.Get();
	DialogueSpeakerName = F ? F->Spec.DisplayName.ToUpper() : FString();
	DialogueTagText = TagText;
	DialogueSubtitleText = QuoteText;
	DialogueAge = 0.f;
	AshAudio::Play(this, *VoiceKey, 0.96f);
}

void ADreamAshGameMode::ClearDialogueSubtitle()
{
	DialogueSpeakerSide = -1;
	DialogueSpeakerName.Empty();
	DialogueTagText.Empty();
	DialogueSubtitleText.Empty();
	DialogueAge = 0.f;
}

void ADreamAshGameMode::BeginAnnouncerOpening()
{
	ClearDialogueSubtitle();
	constexpr int32 DurTime = 68;
	constexpr int32 DurTimeCome = 116;
	const int32 DurRound = bIntroFinalRound ? 94 : 84;
	constexpr int32 DurActionLock = 22;

	RoundIntroPhase = ERoundIntroPhase::Time;
	RoundIntroPhaseFrame = 0;
	RoundIntroPhaseDuration = DurTime;
	RoundTransitionFrames = DurTime + DurTimeCome + DurRound + DurActionLock;
	RoundBannerText = TEXT("TIME...");
	AshAudio::Play(this, TEXT("intro_drone"), 0.48f);
	AshAudio::Play(this, TEXT("vo_time"), 0.96f);
}

void ADreamAshGameMode::SkipIntroBanter()
{
	if (RoundIntroPhase != ERoundIntroPhase::IntroBanterP1 && RoundIntroPhase != ERoundIntroPhase::IntroBanterP2)
	{
		return;
	}
	AshAudio::StopVoices();
	BeginAnnouncerOpening();
}

void ADreamAshGameMode::StartRoundIntro(bool bFullMatchOpening)
{
	ActionBannerTailFrames = 0;
	bRoundClosing = false;
	ClearDialogueSubtitle();
	PendingRoundWinDelayFrames = -1;
	PendingRoundWinSide = -1;

	if (bTrainingMode)
	{
		RoundIntroPhase = ERoundIntroPhase::None;
		RoundIntroPhaseFrame = 0;
		RoundIntroPhaseDuration = 0;
		bRoundIntroFullOpening = false;
		bIntroFinalRound = false;
		RoundBannerText = TEXT("TRAINING  //  READY!");
		RoundTransitionFrames = 70;
		return;
	}

	bRoundIntroFullOpening = bFullMatchOpening;
	bIntroFinalRound = (FighterP1 && FighterP2 && FighterP1->RoundsWon >= 1 && FighterP2->RoundsWon >= 1) || (CurrentRoundNumber >= 4);

	constexpr int32 DurTime = 68;
	constexpr int32 DurTimeCome = 116;
	const int32 DurRound = bIntroFinalRound ? 94 : 84;
	constexpr int32 DurActionLock = 22;

	if (bFullMatchOpening && FighterP1 && FighterP2)
	{
		ActiveIntroChatVariant = PickNoRepeatVariant(0, FighterP1->Spec.Id, FighterP2->Spec.Id, AshDialogue::NumIntroVariants);
		const FString Key1 = AshDialogue::IntroChatVoiceKey(FighterP1->Spec.Id, FighterP2->Spec.Id, ActiveIntroChatVariant, 0);
		const FString Key2 = AshDialogue::IntroChatVoiceKey(FighterP1->Spec.Id, FighterP2->Spec.Id, ActiveIntroChatVariant, 1);
		const float Dur1 = AshAudio::GetDurationSeconds(*Key1);
		const float Dur2 = AshAudio::GetDurationSeconds(*Key2);
		const int32 Frames1 = FMath::Clamp(Dur1 > 0.1f ? FMath::CeilToInt((Dur1 + 0.35f) * 60.f) : 135, 96, 360);
		const int32 Frames2 = FMath::Clamp(Dur2 > 0.1f ? FMath::CeilToInt((Dur2 + 0.35f) * 60.f) : 135, 96, 360);
		const TCHAR* IntroTag = (FighterP1->Spec.Id == FighterP2->Spec.Id) ? TEXT("MIRROR CLASH") : TEXT("OPENING EXCHANGE");

		RoundIntroPhase = ERoundIntroPhase::IntroBanterP1;
		RoundIntroPhaseFrame = 0;
		RoundIntroPhaseDuration = Frames1;
		RoundTransitionFrames = Frames1 + Frames2 + DurTime + DurTimeCome + DurRound + DurActionLock;
		RoundBannerText.Empty();
		PlayFighterDialogue(AshDialogue::Speaker(FighterP1->Spec.Id,FighterP2->Spec.Id,0), Key1, AshDialogue::IntroChatLine(FighterP1->Spec.Id, FighterP2->Spec.Id, ActiveIntroChatVariant, 0), IntroTag);
	}
	else if (bFullMatchOpening)
	{
		BeginAnnouncerOpening();
	}
	else
	{
		RoundIntroPhase = ERoundIntroPhase::RoundCall;
		RoundIntroPhaseFrame = 0;
		RoundIntroPhaseDuration = DurRound;
		RoundTransitionFrames = DurRound + DurActionLock;
		RoundBannerText = bIntroFinalRound ? TEXT("FINAL ROUND") : FString::Printf(TEXT("ROUND %d"), CurrentRoundNumber);
		PlayRoundCallVoice();
	}
}

void ADreamAshGameMode::EnterMatchResults(int32 WinnerSide)
{
	AshAudio::StopMusic();
	AshAudio::StopVoices();
	bInFrontEndMenus = false;
	MainMenuMusicPhase = 0;
	ClearDialogueSubtitle();
	PendingRoundWinDelayFrames = -1;
	PendingRoundWinSide = -1;

	MatchWinnerSide = WinnerSide;
	MatchFinalScore[0] = FighterP1 ? FighterP1->RoundsWon : 0;
	MatchFinalScore[1] = FighterP2 ? FighterP2->RoundsWon : 0;

	const int32 WinIdx = (WinnerSide == 1) ? 1 : 0;
	const int32 LoseIdx = 1 - WinIdx;
	ActiveMatchWinVariant = PickNoRepeatVariant(2, SelectedChar[WinIdx], SelectedChar[LoseIdx], AshDialogue::NumMatchWinVariants);
	MatchWinQuoteText = AshDialogue::MatchWinLine(SelectedChar[WinIdx], SelectedChar[LoseIdx], ActiveMatchWinVariant);

	CleanupBattleActors();

	RoundIntroPhase = ERoundIntroPhase::None;
	RoundIntroPhaseFrame = 0;
	RoundIntroPhaseDuration = 0;
	RoundTransitionFrames = 0;
	ActionBannerTailFrames = 0;
	bRoundClosing = false;
	RoundBannerText.Empty();
	bTestP1Override = false;
	TestP1Buttons = 0;
	TestP1DirX = 0;
	TestP1DirZ = 0;

	AppState = EDreamAshAppState::MatchResults;
	StateTime = 0.f;
	bBattlePaused = false;
	ResultMenuIndex = 0;
	HoverResultMenu = -1;
	ApplyMouseMode(UGameplayStatics::GetPlayerController(this, 0), true);

	AshAudio::Play(this, TEXT("victory"), 0.56f);
	AshAudio::Play(this, TEXT("vo_victory"), 0.96f);
	const float VicDur = AshAudio::GetDurationSeconds(TEXT("vo_victory"));
	PendingMatchWinVoiceDelay = FMath::Clamp(VicDur > 0.1f ? (VicDur + 0.12f) : 0.95f, 0.65f, 2.2f);
}

void ADreamAshGameMode::EnterBattle()
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}

	AshAudio::StopVoices();
	ClearDialogueSubtitle();
	PendingRoundWinDelayFrames = -1;
	PendingRoundWinSide = -1;
	PendingMatchWinVoiceDelay = -1.f;
	DestroyMenuDiorama();
	CleanupBattleActors();

	bTrainingMode = (!bSelP2Human && LobbyBehavior == EDreamAshLobbyBehavior::TrainingDummy);
	bTrainingDummyCPU = false;
	bBattlePaused = false;
	PauseMenuIndex = 0;
	HoverPauseMenu = -1;
	PauseStateTime = 0.f;
	P2Mode = bSelP2Human ? EP2ControlMode::LocalPlayer2 : EP2ControlMode::CPUFighter;

	AppState = EDreamAshAppState::Battle;
	StateTime = 0.f;
	BattleRealTime = 0.f;
	BattleFadeIn = bTrainingMode ? 0.75f : 0.36f;
	ToastTimer = 0.f;
	bShowHitboxDebug = Settings.bDefaultHitboxes;

	CurrentRoundNumber = 1;
	RoundFramesRemaining = Settings.GetRoundFrames();
	RoundTransitionFrames = 0;
	RoundIntroPhase = ERoundIntroPhase::None;
	RoundIntroPhaseFrame = 0;
	RoundIntroPhaseDuration = 0;
	ActionBannerTailFrames = 0;
	bRoundClosing = false;
	bIntroFinalRound = false;
	SuperFlashFramesRemaining = 0;
	HitstopFramesRemaining = 0;
	CameraShakeMagnitude = 0.f;
	FrameAccumulator = 0.f;
	TrainingResetDelay = -1;
	AIBrainCooldown = AIApproachTicks = 0;
	AIQueuedButtons = 0;
	AIHoldDirX = 0;
	AIHoldDirZ = 0;
	bTestP1Override = false;
	TestP1Buttons = 0;
	TestP1DirX = 0;
	TestP1DirZ = 0;
	HitboxToastSeconds = 0.f;

	const bool StreetPractice=bTrainingMode && SelectedChar[0]==EDreamAshCharacterId::Yuriho && FParse::Param(FCommandLine::Get(),TEXT("DreamAshYuriho"));
	HomeStage=bTrainingMode && !StreetPractice && SelectedChar[0]!=EDreamAshCharacterId::Viardic ? 1 : CharIndexFromId(SelectedChar[0]);
	FightRandom.Reset();
	BuildStageSanctumOfDriftingAsh();

	bInFrontEndMenus = false;
	MainMenuMusicPhase = 0;
	AshAudio::PlayMusic(this, StageMusicKey(HomeStage), AshAudio::DefaultMusicVolume, true);

	// Optional quick start for guard practice. The dummy uses the regular
	// hold-back input. At the wall it stays within striking distance.
	const bool GuardPractice=bTrainingMode && FParse::Param(FCommandLine::Get(),TEXT("DreamAshGuard"));
	float StartX1=GuardPractice?845.f:-260.f;
	float StartX2=GuardPractice?1020.f:260.f;
	int32 StartFace1 = 1;
	int32 StartFace2 = -1;
	if (!GuardPractice && bTrainingMode && !bCapture)
	{
		if (Settings.TrainingStartPos == 1)      { StartX1 = -780.f; StartX2 = -980.f; StartFace1 = -1; StartFace2 = 1; }
		else if (Settings.TrainingStartPos == 2) { StartX1 = 780.f;  StartX2 = 980.f;  StartFace1 = 1;  StartFace2 = -1; }
	}
	if(GuardPractice) P2Mode=EP2ControlMode::DummyStandGuard;
	FighterP1 = W->SpawnActor<ADreamAshFighter>(ADreamAshFighter::StaticClass(), FVector(StartX1, 0.f, 148.f), FRotator::ZeroRotator);
	FighterP2 = W->SpawnActor<ADreamAshFighter>(ADreamAshFighter::StaticClass(), FVector(StartX2, 0.f, 148.f), FRotator::ZeroRotator);
	if (FighterP1)
	{
		FighterP1->InitFighter(0, SelectedChar[0], FVector2D(StartX1, 0.f), StartFace1, this);
		if (bTrainingMode && Settings.TrainingMeterMode >= 1) { FighterP1->SuperMeter = 10000; }
	}
	if (FighterP2)
	{
		FighterP2->InitFighter(1, SelectedChar[1], FVector2D(StartX2, 0.f), StartFace2, this);
		if (bTrainingMode && Settings.TrainingMeterMode >= 1) { FighterP2->SuperMeter = 10000; }
	}

	// Warm every frame of both characters before the first round so no disk read or texture upload
	// can hitch (or flash a half-built texture) mid-combo.
	if (UDreamAshSpriteCache* WarmCache = UDreamAshSpriteCache::Get(this))
	{
		if(bBenchmark)
		{
			for(int J=0;J<NumPlayableChars();++J)
			{
				WarmCache->PreloadCharacterFrames(GetSelectInfo(J).FolderKey);
				WarmCache->GetProjectTexture(StagePath(J));
			}
		}
		if (FighterP1)
		{
			WarmCache->PreloadCharacterFrames(FighterP1->Spec.FolderKey);
		}
		if (FighterP2)
		{
			WarmCache->PreloadCharacterFrames(FighterP2->Spec.FolderKey);
		}
	}

	// Camera sits at +Y looking along -Y (Yaw = -90): World -X is Screen Left (P1) and +X is Screen Right (P2).
	StageCamera = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector(0.f, 740.f, 178.f), FRotator(0.f, -90.f, 0.f));
	bCombatCameraInitialized = false;
	if (StageCamera && StageCamera->GetCameraComponent())
	{
		UCameraComponent* Cam = StageCamera->GetCameraComponent();
		Cam->SetFieldOfView(54.f);
		Cam->bConstrainAspectRatio = false;
		Cam->bOverrideAspectRatioAxisConstraint = true;
		Cam->AspectRatioAxisConstraint = EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV;
		Cam->PostProcessSettings.bOverride_MotionBlurAmount=true;
		Cam->PostProcessSettings.MotionBlurAmount=0;
		// Lock manual 2D anime exposure & gentle bloom so dark obsidian floors never trigger auto-exposure blowout!
		Cam->PostProcessSettings.bOverride_AutoExposureMethod = true;
		Cam->PostProcessSettings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
		Cam->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		Cam->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
		Cam->PostProcessSettings.bOverride_AutoExposureBias = true;
		Cam->PostProcessSettings.AutoExposureBias = 0.0f;
		Cam->PostProcessSettings.bOverride_BloomIntensity = true;
		Cam->PostProcessSettings.BloomIntensity = 0.14f;
		Cam->PostProcessSettings.bOverride_ToneCurveAmount = true;
		Cam->PostProcessSettings.ToneCurveAmount = 0.25f;
		Cam->PostProcessSettings.bOverride_ExpandGamut = true;
		Cam->PostProcessSettings.ExpandGamut = 1.0f;
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			PC->SetViewTarget(StageCamera);
		}
	}
	ApplyMouseMode(UGameplayStatics::GetPlayerController(this, 0), false);

	StartRoundIntro(true);
	UpdateDynamicFightingCamera(1.f);
}

// ============================================================================================
//  Devices + mouse polling
// ============================================================================================

int32 ADreamAshGameMode::FindDeviceForSlot(int32 Slot) const
{
	if (Slot == 0)
	{
		return INDEX_NONE;
	}
	for (int32 i = 0; i < Devices.Num(); ++i)
	{
		if (Devices[i].Slot == Slot)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

int32 ADreamAshGameMode::AddSimulatedGamepad(const FString& InName)
{
	FDreamAshDevice Dev;
	Dev.Kind = EDreamAshDeviceKind::Gamepad;
	Dev.PadIndex = 100 + SimPadCounter++;
	Dev.DisplayName = InName;
	Dev.bSimulated = true;
	const int32 Idx = Devices.Add(Dev);
	ShowToast(FString::Printf(TEXT("%s CONNECTED"), *Dev.DisplayName.ToUpper()), 1.6f);
	return Idx;
}

void ADreamAshGameMode::SetDeviceSlot(int32 DeviceIndex, int32 NewSlot)
{
	if (!Devices.IsValidIndex(DeviceIndex))
	{
		return;
	}
	NewSlot = FMath::Clamp(NewSlot, 0, 2);
	const int32 OldSlot = Devices[DeviceIndex].Slot;
	if (OldSlot == NewSlot)
	{
		return;
	}
	// Swap with whoever holds the target slot so a slot is never double-booked: the displaced
	// device inherits this device's previous slot (Open when the mover came from Open).
	if (NewSlot != 0)
	{
		for (int32 i = 0; i < Devices.Num(); ++i)
		{
			if (i != DeviceIndex && Devices[i].Slot == NewSlot)
			{
				Devices[i].Slot = OldSlot;
				break;
			}
		}
	}
	Devices[DeviceIndex].Slot = NewSlot;
	const TCHAR* SlotName = (NewSlot == 1) ? TEXT("PLAYER 1") : (NewSlot == 2) ? TEXT("PLAYER 2") : TEXT("OPEN");
	ShowToast(FString::Printf(TEXT("%s  >>  %s"), *Devices[DeviceIndex].DisplayName.ToUpper(), SlotName), 1.5f);
}

void ADreamAshGameMode::PollDevices(APlayerController* PC, float DeltaSeconds)
{
	// The keyboard/mouse device is always present at index 0.
	int32 KbIdx = INDEX_NONE;
	for (int32 i = 0; i < Devices.Num(); ++i)
	{
		if (Devices[i].Kind == EDreamAshDeviceKind::KeyboardMouse && Devices[i].PadIndex < 0)
		{
			KbIdx = i;
			break;
		}
	}
	if (KbIdx == INDEX_NONE)
	{
		FDreamAshDevice Kb;
		Kb.Kind = EDreamAshDeviceKind::KeyboardMouse;
		Kb.PadIndex = -1;
		Kb.DisplayName = TEXT("Keyboard & Mouse");
		KbIdx = Devices.Insert(Kb, 0);
	}

	if (PC)
	{
		auto Down = [PC](const FKey& Key) { return PC->IsInputKeyDown(Key); };
		FDreamAshDevice& Kb = Devices[KbIdx];
		uint32 H = 0;
		if (Down(EKeys::W) || Down(EKeys::Up)) H |= DBtn_Up;
		if (Down(EKeys::S) || Down(EKeys::Down)) H |= DBtn_Down;
		if (Down(EKeys::A) || Down(EKeys::Left)) H |= DBtn_Left;
		if (Down(EKeys::D) || Down(EKeys::Right)) H |= DBtn_Right;
		if (Down(EKeys::Enter) || Down(EKeys::SpaceBar)) H |= DBtn_Confirm;
		if (Down(EKeys::Escape) || Down(EKeys::BackSpace)) H |= DBtn_Back;
		if (Down(EKeys::Q)) H |= DBtn_AltLeft;
		if (Down(EKeys::E)) H |= DBtn_AltRight;
		if (Down(EKeys::Enter)) H |= DBtn_Start;
		H |= UITestInjectKbBits;
		Kb.PrevHeld = Kb.Held;
		Kb.Held = H;
		Kb.Pressed = Kb.Held & ~Kb.PrevHeld;
		Kb.StickX = 0.f;
		Kb.StickY = 0.f;
	}

	// Sample real XInput pads 0..3.
	XINPUT_STATE States[4];
	bool bConnected[4] = { false, false, false, false };
	for (int32 Pad = 0; Pad < 4; ++Pad)
	{
		FMemory::Memzero(States[Pad]);
		bConnected[Pad] = (XInputGetState(static_cast<unsigned long>(Pad), &States[Pad]) == 0);
	}

	// Drop pads that were unplugged.
	for (int32 i = Devices.Num() - 1; i >= 0; --i)
	{
		const FDreamAshDevice& Dev = Devices[i];
		if (Dev.Kind == EDreamAshDeviceKind::Gamepad && !Dev.bSimulated && Dev.PadIndex >= 0 && Dev.PadIndex < 4 && !bConnected[Dev.PadIndex])
		{
			const FString Name = Dev.DisplayName;
			Devices.RemoveAt(i);
			ShowToast(FString::Printf(TEXT("%s DISCONNECTED"), *Name.ToUpper()), 1.8f);
		}
	}

	// Register newly plugged pads.
	for (int32 Pad = 0; Pad < 4; ++Pad)
	{
		if (!bConnected[Pad])
		{
			continue;
		}
		bool bKnown = false;
		for (const FDreamAshDevice& Dev : Devices)
		{
			if (Dev.Kind == EDreamAshDeviceKind::Gamepad && !Dev.bSimulated && Dev.PadIndex == Pad)
			{
				bKnown = true;
				break;
			}
		}
		if (!bKnown)
		{
			FDreamAshDevice NewDev;
			NewDev.Kind = EDreamAshDeviceKind::Gamepad;
			NewDev.PadIndex = Pad;
			NewDev.DisplayName = FString::Printf(TEXT("Controller %d"), Pad + 1);
			Devices.Add(NewDev);
			ShowToast(FString::Printf(TEXT("%s CONNECTED"), *NewDev.DisplayName.ToUpper()), 1.6f);
		}
	}

	for (FDreamAshDevice& Dev : Devices)
	{
		if (Dev.Kind == EDreamAshDeviceKind::Gamepad && !Dev.bSimulated && Dev.PadIndex >= 0 && Dev.PadIndex < 4)
		{
			const XINPUT_GAMEPAD& G = States[Dev.PadIndex].Gamepad;
			float SX = float(G.sThumbLX) / 32767.f;
			float SY = float(G.sThumbLY) / 32767.f;
			if (FMath::Abs(SX) < 0.22f) SX = 0.f;
			if (FMath::Abs(SY) < 0.22f) SY = 0.f;
			uint32 H = 0;
			if ((G.wButtons & XINPUT_GAMEPAD_DPAD_UP) || SY > 0.55f) H |= DBtn_Up;
			if ((G.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) || SY < -0.55f) H |= DBtn_Down;
			if ((G.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) || SX < -0.55f) H |= DBtn_Left;
			if ((G.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) || SX > 0.55f) H |= DBtn_Right;
			if (G.wButtons & XINPUT_GAMEPAD_A) H |= DBtn_Confirm;
			if (G.wButtons & XINPUT_GAMEPAD_B) H |= DBtn_Back;
			if (G.wButtons & XINPUT_GAMEPAD_X) H |= DBtn_FaceLeft;
			if (G.wButtons & XINPUT_GAMEPAD_Y) H |= DBtn_FaceUp;
			if (G.wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER) H |= DBtn_AltLeft;
			if (G.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER) H |= DBtn_AltRight;
			if (G.wButtons & XINPUT_GAMEPAD_START) H |= DBtn_Start;
			if (G.wButtons & XINPUT_GAMEPAD_BACK)  H |= DBtn_Select;
			if (G.bLeftTrigger > 80) H |= DBtn_TriggerL;
			if (G.bRightTrigger > 80) H |= DBtn_TriggerR;
			Dev.PrevHeld = Dev.Held;
			Dev.Held = H;
			Dev.Pressed = Dev.Held & ~Dev.PrevHeld;
			Dev.StickX = SX;
			Dev.StickY = SY;
		}
		else
		{
			// Keyboard/mouse was already updated above; simulated pads are written directly by the test harness.
			Dev.Pressed = Dev.Held & ~Dev.PrevHeld;
			Dev.PrevHeld = Dev.Held;
		}
	}
	LastVisibleDeviceCount = Devices.Num();
}

void ADreamAshGameMode::UpdateMouse(APlayerController* PC, float DeltaSeconds)
{
	bMouseLeftPressed = false;
	bMouseLeftHeld = false;
	if (!PC)
	{
		bMouseValid = false;
		return;
	}
	int32 VX = 0, VY = 0;
	PC->GetViewportSize(VX, VY);
	Virt = DreamAshUI::MakeTransform(float(VX), float(VY));

	float MX = 0.f, MY = 0.f;
	const bool bGot = PC->GetMousePosition(MX, MY);
	const FVector2D NewScreen(MX, MY);
	if ((NewScreen - MouseScreen).SizeSquared() > 2.25f)
	{
		MouseMoveIdle = 0.f;
	}
	else
	{
		MouseMoveIdle += DeltaSeconds;
	}
	MouseScreen = NewScreen;
	MouseVirtual = Virt.ToVirtual(MX, MY);

	const bool bFrontEnd = (AppState == EDreamAshAppState::MainMenu || AppState == EDreamAshAppState::ConfirmQuit || AppState == EDreamAshAppState::Settings || AppState == EDreamAshAppState::LocalLobby || AppState == EDreamAshAppState::CharacterSelect || AppState == EDreamAshAppState::MatchResults || (AppState == EDreamAshAppState::Battle && bBattlePaused));
	bMouseValid = bGot && VX > 0 && VY > 0 && bFrontEnd;
	if (bFrontEnd)
	{
		bMouseLeftHeld = PC->IsInputKeyDown(EKeys::LeftMouseButton);
		bMouseLeftPressed = PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	}
}

// ============================================================================================
//  Front-end tick helpers
// ============================================================================================

void ADreamAshGameMode::TickMainMenu(APlayerController* PC, float DeltaSeconds)
{
	HoverMain = -1;
	bHoverMenuScenePill = false;
	if (bMouseValid)
	{
		for (int32 i = 0; i < 4; ++i)
		{
			if (DreamAshUI::MainMenuButton(i).Contains(MouseVirtual))
			{
				HoverMain = i;
				break;
			}
		}
		bHoverMenuScenePill = DreamAshUI::MainMenuScenePill().Contains(MouseVirtual);
	}
	// Mouse movement pulls the highlight; keyboard/pad navigation keeps it while the mouse rests.
	if (HoverMain >= 0 && (MouseMoveIdle < 0.35f || bMouseLeftPressed))
	{
		if (MainMenuIndex != HoverMain)
		{
			MainMenuIndex = HoverMain;
			if (HoverMain != 1) { AshAudio::Play(this, TEXT("ui_move"), 0.48f); }
		}
	}

	bool bCycleScene = false;
	if (bMouseValid && bMouseLeftPressed && bHoverMenuScenePill && HoverMain < 0)
	{
		bCycleScene = true;
	}
	if (PC && PC->WasInputKeyJustPressed(EKeys::Tab))
	{
		bCycleScene = true;
	}

	int32 Activate = -1;
	if (bMouseValid && bMouseLeftPressed && HoverMain >= 0)
	{
		Activate = HoverMain;
	}
	for (const FDreamAshDevice& D : Devices)
	{
		if (D.WasPressed(DBtn_AltRight) || D.WasPressed(DBtn_Select))
		{
			bCycleScene = true;
		}
		if (D.WasPressed(DBtn_Down)) { do { MainMenuIndex = (MainMenuIndex + 1) % 4; } while (MainMenuIndex == 1); AshAudio::Play(this, TEXT("ui_move"), 0.48f); }
		if (D.WasPressed(DBtn_Up))   { do { MainMenuIndex = (MainMenuIndex + 3) % 4; } while (MainMenuIndex == 1); AshAudio::Play(this, TEXT("ui_move"), 0.48f); }
		if (D.WasPressed(DBtn_Confirm) || D.WasPressed(DBtn_Start))
		{
			Activate = MainMenuIndex;
		}
		if (D.WasPressed(DBtn_Back))
		{
			AshAudio::Play(this, TEXT("ui_select"), 0.52f);
			RequestExit();
			return;
		}
	}

	if (bCycleScene && MenuDiorama)
	{
		MenuDiorama->RequestNextScene();
		AshAudio::Play(this, TEXT("ui_move"), 0.46f);
	}

	if (Activate == 0)
	{
		AshAudio::Play(this, TEXT("ui_select"), 0.65f);
		EnterLobby();
	}
	else if (Activate == 1)
	{
		ShowToast(TEXT("PLAY ONLINE IS COMING SOON"), 1.8f);
	}
	else if (Activate == 2)
	{
		AshAudio::Play(this, TEXT("ui_select"), 0.62f);
		OpenSettings(EDreamAshAppState::MainMenu);
	}
	else if (Activate == 3)
	{
		AshAudio::Play(this, TEXT("ui_select"), 0.55f);
		RequestExit();
	}
}

void ADreamAshGameMode::TickConfirmQuit(APlayerController* PC, float DeltaSeconds)
{
	HoverQuitConfirm = -1;
	if (bMouseValid)
	{
		for (int32 i = 0; i < 2; ++i)
		{
			if (DreamAshUI::QuitConfirmButton(i).Contains(MouseVirtual))
			{
				HoverQuitConfirm = i;
				break;
			}
		}
	}
	if (HoverQuitConfirm >= 0 && (MouseMoveIdle < 0.35f || bMouseLeftPressed))
	{
		if (QuitConfirmIndex != HoverQuitConfirm)
		{
			QuitConfirmIndex = HoverQuitConfirm;
			AshAudio::Play(this, TEXT("ui_move"), 0.48f);
		}
	}

	int32 Activate = -1;
	bool bCancel = false;
	if (bMouseValid && bMouseLeftPressed)
	{
		if (HoverQuitConfirm >= 0)
		{
			Activate = HoverQuitConfirm;
		}
		else if (!DreamAshUI::QuitConfirmPanel().Contains(MouseVirtual))
		{
			bCancel = true; // clicking the dimmed backdrop backs out
		}
	}
	for (const FDreamAshDevice& D : Devices)
	{
		if (D.WasPressed(DBtn_Left) || D.WasPressed(DBtn_Right) || D.WasPressed(DBtn_Up) || D.WasPressed(DBtn_Down))
		{
			QuitConfirmIndex = 1 - QuitConfirmIndex;
			AshAudio::Play(this, TEXT("ui_move"), 0.48f);
		}
		if (D.WasPressed(DBtn_Confirm) || D.WasPressed(DBtn_Start))
		{
			Activate = QuitConfirmIndex;
		}
		if (D.WasPressed(DBtn_Back))
		{
			bCancel = true;
		}
	}

	if (Activate == 1)
	{
		AshAudio::Play(this, TEXT("ui_select"), 0.60f);
		ExitGame();
	}
	else if (Activate == 0 || bCancel)
	{
		AshAudio::Play(this, TEXT("ui_move"), 0.45f);
		// Back to the main menu with the previous highlight intact
		AppState = EDreamAshAppState::MainMenu;
		StateTime = 0.f;
		HoverMain = -1;
		HoverQuitConfirm = -1;
	}
}

void ADreamAshGameMode::TickSettings(APlayerController* PC, float DeltaSeconds)
{
	// ---------------- Interactive Keybinding Capture Mode ----------------
	if (bListeningForBind)
	{
		if (BindListenCooldown > 0.f)
		{
			BindListenCooldown = FMath::Max(0.f, BindListenCooldown - DeltaSeconds);
			return;
		}
		if (PC && PC->WasInputKeyJustPressed(EKeys::Escape))
		{
			bListeningForBind = false;
			AshAudio::Play(this, TEXT("ui_move"), 0.48f);
			ShowToast(TEXT("REBIND CANCELLED"), 1.2f);
			return;
		}
		if (KeybindDeviceTab == 0)
		{
			if (PC)
			{
				for (const FKey& K : FDreamAshSettings::BindableKeyboardKeys())
				{
					if (PC->WasInputKeyJustPressed(K))
					{
						Settings.SetKbKey(KeybindRowIndex, K);
						Settings.Save();
						bListeningForBind = false;
						AshAudio::Play(this, TEXT("ui_select"), 0.65f);
						ShowToast(FString::Printf(TEXT("%s  >>  %s"),
							FDreamAshSettings::KbActionLabel(KeybindRowIndex),
							*FDreamAshSettings::KeyDisplayName(K)), 1.8f);
						return;
					}
				}
			}
		}
		else
		{
			static const uint32 BindableGpBits[8] = {
				DBtn_Confirm, DBtn_Back, DBtn_FaceLeft, DBtn_FaceUp,
				DBtn_AltLeft, DBtn_AltRight, DBtn_TriggerL, DBtn_TriggerR
			};
			for (const FDreamAshDevice& D : Devices)
			{
				if (D.Kind != EDreamAshDeviceKind::Gamepad) continue;
				if (D.WasPressed(DBtn_Start))
				{
					bListeningForBind = false;
					AshAudio::Play(this, TEXT("ui_move"), 0.48f);
					ShowToast(TEXT("REBIND CANCELLED"), 1.2f);
					return;
				}
				for (uint32 Bit : BindableGpBits)
				{
					if (D.WasPressed(Bit))
					{
						Settings.SetGpButton(KeybindRowIndex, Bit);
						Settings.Save();
						bListeningForBind = false;
						AshAudio::Play(this, TEXT("ui_select"), 0.65f);
						ShowToast(FString::Printf(TEXT("%s  >>  %s"),
							FDreamAshSettings::GpActionLabel(KeybindRowIndex),
							*FDreamAshSettings::GpBitDisplayName(Bit)), 1.8f);
						return;
					}
				}
			}
		}
		return;
	}

	// ---------------- Normal Settings & Keybindings Navigation ----------------
	HoverSettingsTab = -1;
	HoverSettingsRow = -1;
	HoverKeybindSubTab = -1;
	HoverKeybindRow = -1;
	bHoverTopBack = false;

	bool bBack = false;
	int32 StepDir = 0; // -1 left, +1 right
	bool bConfirm = false;

	if (bMouseValid)
	{
		bHoverTopBack = DreamAshUI::BackButtonTopLeft().Contains(MouseVirtual);
		for (int32 t = 0; t < 2; ++t)
		{
			if (DreamAshUI::SettingsTabButton(t).Contains(MouseVirtual))
			{
				HoverSettingsTab = t;
				break;
			}
		}
		if (SettingsTab == 0)
		{
			for (int32 r = 0; r < 8; ++r)
			{
				if (DreamAshUI::SettingsRow(r).Contains(MouseVirtual))
				{
					HoverSettingsRow = r;
					break;
				}
			}
			if (HoverSettingsRow >= 0 && (MouseMoveIdle < 0.35f || bMouseLeftPressed))
			{
				if (SettingsRowIndex != HoverSettingsRow)
				{
					SettingsRowIndex = HoverSettingsRow;
					AshAudio::Play(this, TEXT("ui_move"), 0.45f);
				}
			}
		}
		else
		{
			for (int32 s = 0; s < 3; ++s)
			{
				if (DreamAshUI::KeybindSubTab(s).Contains(MouseVirtual))
				{
					HoverKeybindSubTab = s;
					break;
				}
			}
			const bool bGp = (KeybindDeviceTab == 1);
			const int32 Count = bGp ? FDreamAshSettings::NumGpActions : FDreamAshSettings::NumKbActions;
			for (int32 r = 0; r < Count; ++r)
			{
				if (DreamAshUI::KeybindRow(r, bGp).Contains(MouseVirtual))
				{
					HoverKeybindRow = r;
					break;
				}
			}
			if (HoverKeybindRow >= 0 && (MouseMoveIdle < 0.35f || bMouseLeftPressed))
			{
				if (KeybindRowIndex != HoverKeybindRow)
				{
					KeybindRowIndex = HoverKeybindRow;
					AshAudio::Play(this, TEXT("ui_move"), 0.45f);
				}
			}
		}

		if (bMouseLeftPressed)
		{
			if (bHoverTopBack)
			{
				bBack = true;
			}
			else if (HoverSettingsTab >= 0)
			{
				if (SettingsTab != HoverSettingsTab)
				{
					SettingsTab = HoverSettingsTab;
					AshAudio::Play(this, TEXT("ui_select"), 0.55f);
				}
			}
			else if (SettingsTab == 0 && HoverSettingsRow >= 0)
			{
				const DreamAshUI::FRect RowRect = DreamAshUI::SettingsRow(HoverSettingsRow);
				if (HoverSettingsRow == 7)
				{
					bConfirm = true;
				}
				else if (DreamAshUI::SettingsRowLeftArrow(RowRect).Contains(MouseVirtual))
				{
					StepDir = -1;
				}
				else
				{
					StepDir = 1;
				}
			}
			else if (SettingsTab == 1)
			{
				if (HoverKeybindSubTab == 0 || HoverKeybindSubTab == 1)
				{
					if (KeybindDeviceTab != HoverKeybindSubTab)
					{
						KeybindDeviceTab = HoverKeybindSubTab;
						KeybindRowIndex = 0;
						AshAudio::Play(this, TEXT("ui_select"), 0.55f);
					}
				}
				else if (HoverKeybindSubTab == 2)
				{
					Settings.ResetKeybindingsToDefaults();
					Settings.Save();
					AshAudio::Play(this, TEXT("ui_select"), 0.65f);
					ShowToast(TEXT("KEYBINDINGS RESET TO DEFAULTS"), 1.8f);
				}
				else if (HoverKeybindRow >= 0)
				{
					KeybindRowIndex = HoverKeybindRow;
					bConfirm = true;
				}
			}
		}
	}

	for (const FDreamAshDevice& D : Devices)
	{
		if (D.WasPressed(DBtn_AltLeft) || D.WasPressed(DBtn_AltRight))
		{
			SettingsTab = 1 - SettingsTab;
			AshAudio::Play(this, TEXT("ui_select"), 0.55f);
		}
		if (D.WasPressed(DBtn_Back))
		{
			bBack = true;
		}

		if (SettingsTab == 0)
		{
			if (D.WasPressed(DBtn_Down)) { SettingsRowIndex = (SettingsRowIndex + 1) % 8; AshAudio::Play(this, TEXT("ui_move"), 0.46f); }
			if (D.WasPressed(DBtn_Up))   { SettingsRowIndex = (SettingsRowIndex + 7) % 8; AshAudio::Play(this, TEXT("ui_move"), 0.46f); }
			if (D.WasPressed(DBtn_Left))  { StepDir = -1; }
			if (D.WasPressed(DBtn_Right)) { StepDir = 1; }
			if (D.WasPressed(DBtn_Confirm)) { bConfirm = true; }
		}
		else
		{
			const bool bGp = (KeybindDeviceTab == 1);
			const int32 Count = bGp ? FDreamAshSettings::NumGpActions : FDreamAshSettings::NumKbActions;
			if (D.WasPressed(DBtn_Down)) { KeybindRowIndex = (KeybindRowIndex + 1) % Count; AshAudio::Play(this, TEXT("ui_move"), 0.46f); }
			if (D.WasPressed(DBtn_Up))   { KeybindRowIndex = (KeybindRowIndex + Count - 1) % Count; AshAudio::Play(this, TEXT("ui_move"), 0.46f); }
			if (D.WasPressed(DBtn_Left) || D.WasPressed(DBtn_Right))
			{
				if (!bGp)
				{
					// Hop cleanly between the left column (0..6) and right column (7..12)
					if (KeybindRowIndex < 7) KeybindRowIndex = FMath::Min(KeybindRowIndex + 7, Count - 1);
					else KeybindRowIndex = KeybindRowIndex - 7;
					AshAudio::Play(this, TEXT("ui_move"), 0.46f);
				}
				else
				{
					KeybindDeviceTab = 0;
					KeybindRowIndex = 0;
					AshAudio::Play(this, TEXT("ui_select"), 0.52f);
				}
			}
			if (D.WasPressed(DBtn_Confirm)) { bConfirm = true; }
		}
	}

	if (bBack)
	{
		AshAudio::Play(this, TEXT("ui_move"), 0.48f);
		CloseSettings();
		return;
	}

	if (SettingsTab == 0)
	{
		const int32 Delta = (StepDir != 0) ? StepDir : (bConfirm && SettingsRowIndex < 7 ? 1 : 0);
		if (Delta != 0)
		{
			switch (SettingsRowIndex)
			{
			case 0:
				Settings.MasterVolume = FMath::Clamp(Settings.MasterVolume + Delta * 10, 0, 100);
				Settings.ApplyAudio();
				Settings.Save();
				AshAudio::Play(this, TEXT("ui_move"), 0.55f);
				break;
			case 1:
				Settings.SfxVolume = FMath::Clamp(Settings.SfxVolume + Delta * 10, 0, 100);
				Settings.ApplyAudio();
				Settings.Save();
				AshAudio::Play(this, TEXT("ui_select"), 0.58f);
				break;
			case 2:
				Settings.VoiceVolume = FMath::Clamp(Settings.VoiceVolume + Delta * 10, 0, 100);
				Settings.ApplyAudio();
				Settings.Save();
				AshAudio::Play(this, TEXT("vo_time"), 0.78f);
				break;
			case 3:
				Settings.WindowMode = (Settings.WindowMode + 3 + Delta) % 3;
				Settings.ApplyDisplay();
				Settings.Save();
				AshAudio::Play(this, TEXT("ui_move"), 0.50f);
				break;
			case 4:
				Settings.ResolutionIndex = (Settings.ResolutionIndex + 4 + Delta) % 4;
				Settings.ApplyDisplay();
				Settings.Save();
				AshAudio::Play(this, TEXT("ui_move"), 0.50f);
				break;
			case 5:
				Settings.RoundTimerMode = (Settings.RoundTimerMode + 3 + Delta) % 3;
				Settings.Save();
				AshAudio::Play(this, TEXT("ui_move"), 0.50f);
				break;
			case 6:
				Settings.bDefaultHitboxes = !Settings.bDefaultHitboxes;
				bShowHitboxDebug = Settings.bDefaultHitboxes;
				Settings.Save();
				AshAudio::Play(this, TEXT("ui_move"), 0.50f);
				break;
			default: break;
			}
		}
		else if (bConfirm && SettingsRowIndex == 7)
		{
			Settings.ResetAllDefaults();
			Settings.ApplyAudio();
			Settings.Save();
			bShowHitboxDebug = Settings.bDefaultHitboxes;
			AshAudio::Play(this, TEXT("ui_select"), 0.65f);
			ShowToast(TEXT("ALL SETTINGS RESET TO DEFAULTS"), 1.8f);
		}
	}
	else if (bConfirm)
	{
		bListeningForBind = true;
		BindListenCooldown = 0.14f;
		AshAudio::Play(this, TEXT("ui_select"), 0.55f);
	}
}

void ADreamAshGameMode::TickLobby(APlayerController* PC, float DeltaSeconds)
{
	const int32 NumVisible = FMath::Min(Devices.Num(), DreamAshUI::MaxDevices);

	bool bConfirm = false;
	bool bBack = false;

	// Every visible device can move ITSELF to P1 / P2 / Open, and toggle the P2 bot behavior.
	for (int32 i = 0; i < NumVisible; ++i)
	{
		const FDreamAshDevice& D = Devices[i];
		if (D.WasPressed(DBtn_Left) && D.Slot != 1)
		{
			SetDeviceSlot(i, 1);
			AshAudio::Play(this, TEXT("ui_move"), 0.50f);
		}
		if (D.WasPressed(DBtn_Right) && D.Slot != 2)
		{
			SetDeviceSlot(i, 2);
			AshAudio::Play(this, TEXT("ui_move"), 0.50f);
		}
		if (D.WasPressed(DBtn_Down) && D.Slot != 0)
		{
			SetDeviceSlot(i, 0);
			AshAudio::Play(this, TEXT("ui_move"), 0.46f);
		}
		if (D.WasPressed(DBtn_AltLeft) || D.WasPressed(DBtn_AltRight))
		{
			LobbyBehavior = (LobbyBehavior == EDreamAshLobbyBehavior::TrainingDummy) ? EDreamAshLobbyBehavior::CpuBattle : EDreamAshLobbyBehavior::TrainingDummy;
			AshAudio::Play(this, TEXT("ui_move"), 0.52f);
			ShowToast(LobbyBehavior == EDreamAshLobbyBehavior::TrainingDummy ? TEXT("P2 BOT: TRAINING LAB") : TEXT("P2 BOT: VS CPU BATTLE"), 1.4f);
		}
		if (D.WasPressed(DBtn_Confirm) || D.WasPressed(DBtn_Start))
		{
			bConfirm = true;
		}
		if (D.WasPressed(DBtn_Back))
		{
			bBack = true;
		}
	}

	if (PC)
	{
		if (PC->WasInputKeyJustPressed(EKeys::One))
		{
			LobbyBehavior = EDreamAshLobbyBehavior::TrainingDummy;
		}
		if (PC->WasInputKeyJustPressed(EKeys::Two))
		{
			LobbyBehavior = EDreamAshLobbyBehavior::CpuBattle;
		}
	}

	const int32 P2Idx = FindDeviceForSlot(2);
	const bool bP2Open = (P2Idx < 0);

	HoverLobbyDev = -1;
	HoverLobbySlot = -1;
	HoverLobbyBehavior = -1;
	bHoverLobbyContinue = false;
	bHoverLobbyBack = false;
	bHoverTopBack = false;
	if (bMouseValid)
	{
		for (int32 v = 0; v < NumVisible; ++v)
		{
			const DreamAshUI::FRect Card = DreamAshUI::LobbyCard(v, NumVisible);
			if (Card.Contains(MouseVirtual))
			{
				HoverLobbyDev = v;
				for (int32 s = 0; s < 3; ++s)
				{
					if (DreamAshUI::LobbySlotButton(Card, s).Contains(MouseVirtual))
					{
						HoverLobbySlot = s;
						break;
					}
				}
				break;
			}
		}
		for (int32 b = 0; b < 2; ++b)
		{
			if (DreamAshUI::LobbyBehaviorCard(b).Contains(MouseVirtual))
			{
				HoverLobbyBehavior = b;
			}
		}
		bHoverLobbyContinue = DreamAshUI::LobbyContinueButton().Contains(MouseVirtual);
		bHoverLobbyBack = DreamAshUI::LobbyBackButton().Contains(MouseVirtual);
		bHoverTopBack = DreamAshUI::BackButtonTopLeft().Contains(MouseVirtual);

		if (bMouseLeftPressed)
		{
			if (HoverLobbyDev >= 0 && HoverLobbySlot >= 0)
			{
				SetDeviceSlot(HoverLobbyDev, HoverLobbySlot);
				AshAudio::Play(this, TEXT("ui_move"), 0.50f);
			}
			if (HoverLobbyBehavior >= 0 && bP2Open)
			{
				LobbyBehavior = (HoverLobbyBehavior == 0) ? EDreamAshLobbyBehavior::TrainingDummy : EDreamAshLobbyBehavior::CpuBattle;
				AshAudio::Play(this, TEXT("ui_move"), 0.52f);
			}
			if (bHoverLobbyContinue)
			{
				bConfirm = true;
			}
			if (bHoverLobbyBack || bHoverTopBack)
			{
				bBack = true;
			}
		}
	}

	if (bBack)
	{
		AshAudio::Play(this, TEXT("ui_move"), 0.45f);
		EnterMainMenu();
		return;
	}
	if (bConfirm)
	{
		if (FindDeviceForSlot(1) >= 0)
		{
			AshAudio::Play(this, TEXT("ui_select"), 0.68f);
			EnterCharacterSelect();
		}
		else
		{
			ShowToast(TEXT("ASSIGN A DEVICE TO PLAYER 1 FIRST"), 2.0f);
		}
	}
}

void ADreamAshGameMode::TickCharacterSelect(APlayerController* PC, float DeltaSeconds)
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (bSelLocked[Side])
		{
			SelLockAge[Side] += DeltaSeconds;
		}
	}

	bool bBack = false;

	auto DriveSide = [this, &bBack](const FDreamAshDevice& D, int32 Side)
	{
		if (Side < 0)
		{
			return;
		}
		if (!bSelLocked[Side])
		{
			if (D.WasPressed(DBtn_Left))
			{
				SelIndex[Side] = (SelIndex[Side] + NumPlayableChars() - 1) % NumPlayableChars();
				ActiveSelectSide = Side;
				AshAudio::Play(this, TEXT("ui_move"), 0.50f);
			}
			if (D.WasPressed(DBtn_Right))
			{
				SelIndex[Side] = (SelIndex[Side] + 1) % NumPlayableChars();
				ActiveSelectSide = Side;
				AshAudio::Play(this, TEXT("ui_move"), 0.50f);
			}
			if (D.WasPressed(DBtn_Confirm) || D.WasPressed(DBtn_Start))
			{
				ActiveSelectSide = Side;
				LockSelectSide(Side);
			}
		}
		if (D.WasPressed(DBtn_Back))
		{
			bBack = true;
		}
	};

	const int32 Dev1Idx = FindDeviceForSlot(1);
	const int32 Dev2Idx = bSelP2Human ? FindDeviceForSlot(2) : INDEX_NONE;
	if (Devices.IsValidIndex(Dev1Idx))
	{
		// With one human, the same device drives P1 first and then picks the bot's fighter.
		const int32 Side = (bSelLocked[0] && !bSelP2Human && !bSelLocked[1]) ? 1 : 0;
		DriveSide(Devices[Dev1Idx], Side);
	}
	if (Devices.IsValidIndex(Dev2Idx))
	{
		DriveSide(Devices[Dev2Idx], 1);
	}

	HoverSelTile = -1;
	HoverSelLock[0] = HoverSelLock[1] = 0;
	HoverSelArea[0] = HoverSelArea[1] = 0;
	HoverSelLockedTile = -1;
	bHoverTopBack = false;
	if (bMouseValid)
	{
		int32 MouseSide = -1;
		if (!bSelLocked[0] && !bSelLocked[1])
		{
			MouseSide = bSelP2Human ? ActiveSelectSide : 0;
		}
		else if (!bSelLocked[0])
		{
			MouseSide = 0;
		}
		else if (!bSelLocked[1])
		{
			MouseSide = 1;
		}

		for (int32 t = 0; t < NumPlayableChars(); ++t)
		{
			if (DreamAshUI::SelectRosterTile(t).Contains(MouseVirtual))
			{
				HoverSelTile = t;
			}
		}
		for (int32 s = 0; s < 2; ++s)
		{
			if (DreamAshUI::SelectLockButton(s).Contains(MouseVirtual)) HoverSelLock[s] = 1;
			if (DreamAshUI::SelectCharacterArea(s).Contains(MouseVirtual) || DreamAshUI::SelectInfoPanel(s).Contains(MouseVirtual)) HoverSelArea[s] = 1;
		}
		for (int32 k = 0; k < 8; ++k)
		{
			if (DreamAshUI::SelectLockedTile(k / 4, k % 4).Contains(MouseVirtual))
			{
				HoverSelLockedTile = k % 4;
			}
		}
		bHoverTopBack = DreamAshUI::BackButtonTopLeft().Contains(MouseVirtual);

		if (bMouseLeftPressed)
		{
			if (bHoverTopBack)
			{
				bBack = true;
			}
			if (HoverSelArea[1] && !bSelLocked[1]) MouseSide = 1;
			if (HoverSelArea[0] && !bSelLocked[0]) MouseSide = 0;
			if (HoverSelTile >= 0 && MouseSide >= 0)
			{
				// Clicking a roster tile selects that fighter and locks it in immediately.
				SelIndex[MouseSide] = HoverSelTile;
				ActiveSelectSide = MouseSide;
				LockSelectSide(MouseSide);
			}
			else if (HoverSelLock[0] && !bSelLocked[0])
			{
				LockSelectSide(0);
			}
			else if (HoverSelLock[1] && !bSelLocked[1])
			{
				LockSelectSide(1);
			}
		}
		else if (HoverSelTile >= 0 && MouseSide >= 0 && MouseMoveIdle < 0.3f)
		{
			// Drifting the mouse across the roster previews each fighter's idle animation.
			SelIndex[MouseSide] = HoverSelTile;
			ActiveSelectSide = MouseSide;
		}
	}

	if (bBack)
	{
		EnterLobby();
		return;
	}

	const bool bAllLocked = bSelLocked[0] && bSelLocked[1];
	if (!bAllLocked)
	{
		SelectTimerSeconds = FMath::Max(0.f, SelectTimerSeconds - DeltaSeconds);
		if (SelectTimerSeconds <= 0.f)
		{
			// Time up: lock in whatever cursors the players left on.
			if (!bSelLocked[0]) LockSelectSide(0);
			if (!bSelLocked[1]) LockSelectSide(1);
		}
	}
	if (bSelLocked[0] && bSelLocked[1])
	{
		SelectHoldSeconds += DeltaSeconds;
		if (SelectHoldSeconds >= 2.1f)
		{
			BeginLoadingToBattle();
		}
	}
}

void ADreamAshGameMode::TickLoading(APlayerController* PC, float DeltaSeconds)
{
	LoadingElapsed += DeltaSeconds;

	LoadingTipTimer -= DeltaSeconds;
	if (LoadingTipTimer <= 0.f)
	{
		const TArray<FString>& Tips = GetLoadingTips();
		if (Tips.Num() > 0)
		{
			LoadingTipIndex = (LoadingTipIndex + 1) % Tips.Num();
		}
		LoadingTipTimer = 4.4f;
	}

	if (UDreamAshSpriteCache* Cache = UDreamAshSpriteCache::Get(this))
	{
		int32 Budget = 6;
		while (Budget-- > 0 && LoadingFilesDone < LoadingQueue.Num())
		{
			Cache->PreloadPngFile(LoadingQueue[LoadingFilesDone]);
			++LoadingFilesDone;
		}
	}

	const float FileProgress = (LoadingFilesTotal > 0) ? float(LoadingFilesDone) / float(LoadingFilesTotal) : 1.f;
	const float RawT = FMath::Clamp(LoadingElapsed / 2.6f, 0.f, 1.f);
	const float TimeGate = RawT * RawT * (3.f - 2.f * RawT);
	LoadingDisplayProgress = FMath::Min(FileProgress, TimeGate);
	if (LoadingFilesDone >= LoadingQueue.Num() && LoadingElapsed >= 2.6f)
	{
		LoadingDisplayProgress = 1.f;
		EnterBattle();
	}
}

void ADreamAshGameMode::TickBattlePause(APlayerController* PC, float DeltaSeconds)
{
	PauseStateTime += DeltaSeconds;
	const int32 NumItems = GetPauseItemCount();

	HoverPauseMenu = -1;
	int32 StepDir = 0;
	int32 Activate = -1;
	bool bResume = false;

	if (bMouseValid)
	{
		for (int32 i = 0; i < NumItems; ++i)
		{
			if (DreamAshUI::PauseItemButton(i, bTrainingMode).Contains(MouseVirtual))
			{
				HoverPauseMenu = i;
				break;
			}
		}
		if (HoverPauseMenu >= 0 && (MouseMoveIdle < 0.35f || bMouseLeftPressed))
		{
			if (PauseMenuIndex != HoverPauseMenu)
			{
				PauseMenuIndex = HoverPauseMenu;
				AshAudio::Play(this, TEXT("ui_move"), 0.46f);
			}
		}
		if (bMouseLeftPressed)
		{
			if (HoverPauseMenu >= 0)
			{
				if (bTrainingMode && HoverPauseMenu >= 2 && HoverPauseMenu <= 5)
				{
					const DreamAshUI::FRect R = DreamAshUI::PauseItemButton(HoverPauseMenu, true);
					// Clicking left side of value badge steps left; right side steps right
					const float ValueMidX = R.X + R.W - 154.f;
					StepDir = (MouseVirtual.X < ValueMidX && MouseVirtual.X > R.X + R.W - 310.f) ? -1 : 1;
				}
				else
				{
					Activate = HoverPauseMenu;
				}
			}
			else if (!DreamAshUI::PausePanel(bTrainingMode).Contains(MouseVirtual))
			{
				bResume = true;
			}
		}
	}

	for (const FDreamAshDevice& D : Devices)
	{
		if (D.WasPressed(DBtn_Down))
		{
			PauseMenuIndex = (PauseMenuIndex + 1) % NumItems;
			AshAudio::Play(this, TEXT("ui_move"), 0.46f);
		}
		if (D.WasPressed(DBtn_Up))
		{
			PauseMenuIndex = (PauseMenuIndex + NumItems - 1) % NumItems;
			AshAudio::Play(this, TEXT("ui_move"), 0.46f);
		}
		if (D.WasPressed(DBtn_Left))  { StepDir = -1; }
		if (D.WasPressed(DBtn_Right)) { StepDir = 1; }
		if (D.WasPressed(DBtn_Confirm))
		{
			if (bTrainingMode && PauseMenuIndex >= 2 && PauseMenuIndex <= 5)
			{
				StepDir = 1;
			}
			else
			{
				Activate = PauseMenuIndex;
			}
		}
		if (D.WasPressed(DBtn_Back))
		{
			bResume = true;
		}
	}

	if (bResume)
	{
		CloseBattlePause();
		return;
	}

	if (bTrainingMode && StepDir != 0 && PauseMenuIndex >= 2 && PauseMenuIndex <= 5)
	{
		switch (PauseMenuIndex)
		{
		case 2: // Dummy Behavior
			SetTrainingDummyBehaviorIndex(GetTrainingDummyBehaviorIndex() + StepDir);
			AshAudio::Play(this, TEXT("ui_move"), 0.50f);
			break;
		case 3: // Hitbox Display
			bShowHitboxDebug = !bShowHitboxDebug;
			AshAudio::Play(this, TEXT("ui_move"), 0.50f);
			break;
		case 4: // Training Meter
			Settings.TrainingMeterMode = (Settings.TrainingMeterMode + 3 + StepDir) % 3;
			Settings.Save();
			if (Settings.TrainingMeterMode >= 1 && FighterP1 && FighterP2)
			{
				FighterP1->SuperMeter = 10000;
				FighterP2->SuperMeter = 10000;
			}
			AshAudio::Play(this, TEXT("ui_move"), 0.50f);
			break;
		case 5: // Starting / Reset Position
			Settings.TrainingStartPos = (Settings.TrainingStartPos + 3 + StepDir) % 3;
			Settings.Save();
			ResetTrainingPositions();
			break;
		default: break;
		}
		return;
	}

	if (Activate < 0)
	{
		return;
	}

	if (bTrainingMode)
	{
		switch (Activate)
		{
		case 0: // Resume Lab
			CloseBattlePause();
			break;
		case 1: // Reset Positions
			ResetTrainingPositions();
			CloseBattlePause();
			break;
		case 6: // Settings
			AshAudio::Play(this, TEXT("ui_select"), 0.60f);
			OpenSettings(EDreamAshAppState::Battle);
			break;
		case 7: // Character Select
			AshAudio::Play(this, TEXT("ui_select"), 0.60f);
			bBattlePaused = false;
			CleanupBattleActors();
			EnterCharacterSelect();
			break;
		case 8: // Main Menu
			AshAudio::Play(this, TEXT("ui_select"), 0.60f);
			bBattlePaused = false;
			CleanupBattleActors();
			EnterMainMenu();
			break;
		default: break;
		}
	}
	else
	{
		switch (Activate)
		{
		case 0: // Resume Match
			CloseBattlePause();
			break;
		case 1: // Restart Match
			AshAudio::Play(this, TEXT("ui_select"), 0.62f);
			EnterBattle();
			break;
		case 2: // Settings
			AshAudio::Play(this, TEXT("ui_select"), 0.60f);
			OpenSettings(EDreamAshAppState::Battle);
			break;
		case 3: // Character Select
			AshAudio::Play(this, TEXT("ui_select"), 0.60f);
			bBattlePaused = false;
			CleanupBattleActors();
			EnterCharacterSelect();
			break;
		case 4: // Main Menu
			AshAudio::Play(this, TEXT("ui_select"), 0.60f);
			bBattlePaused = false;
			CleanupBattleActors();
			EnterMainMenu();
			break;
		default: break;
		}
	}
}

void ADreamAshGameMode::TickBattle(APlayerController* PC, float DeltaSeconds)
{
	// Local Play Pause trigger: Tab (or bound Pause key) / Escape on keyboard, or Start on any controller.
	if (!bCapture)
	{
		const FKey PauseKey = Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::Pause)];
		bool bPauseToggle = PC && ((PauseKey.IsValid() && PC->WasInputKeyJustPressed(PauseKey)) || PC->WasInputKeyJustPressed(EKeys::Escape));
		for (const FDreamAshDevice& D : Devices)
		{
			if (D.Kind == EDreamAshDeviceKind::Gamepad && D.WasPressed(DBtn_Start))
			{
				bPauseToggle = true;
				break;
			}
		}

		if (bBattlePaused)
		{
			if (bPauseToggle)
			{
				CloseBattlePause();
				return;
			}
			TickBattlePause(PC, DeltaSeconds);
			return;
		}
		if (bPauseToggle)
		{
			OpenBattlePause();
			return;
		}
	}

	// Training Lab Position Reset: Select/Back on any controller OR bound Lab Reset key (default BackSpace).
	if (bTrainingMode && !bCapture)
	{
		const FKey ResetKey = Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::TrainingReset)];
		bool bLabReset = PC && ResetKey.IsValid() && PC->WasInputKeyJustPressed(ResetKey);
		for (const FDreamAshDevice& D : Devices)
		{
			if (D.Kind == EDreamAshDeviceKind::Gamepad && D.WasPressed(DBtn_Select))
			{
				bLabReset = true;
				break;
			}
		}
		if (bLabReset)
		{
			ResetTrainingPositions();
		}
	}

	// Allow players to skip pre-fight banter straight into Count Varkul's "Time..." countdown.
	if (!bCapture && !bUITestActive
		&& (RoundIntroPhase == ERoundIntroPhase::IntroBanterP1 || RoundIntroPhase == ERoundIntroPhase::IntroBanterP2)
		&& RoundIntroPhaseFrame >= 12)
	{
		for (const FDreamAshDevice& D : Devices)
		{
			if (D.WasPressed(DBtn_Confirm))
			{
				SkipIntroBanter();
				break;
			}
		}
	}

	BattleRealTime += DeltaSeconds;
	BattleFadeIn = FMath::Max(0.f, BattleFadeIn - DeltaSeconds);

	HandleTrainingAndRosterHotkeys(PC);
	if (HitboxToastSeconds > 0.f)
	{
		HitboxToastSeconds = FMath::Max(0.f, HitboxToastSeconds - DeltaSeconds);
	}

	// Accumulate fractional ticks independently of the drawing cadence.
	FrameAccumulator += FMath::Min(double(DeltaSeconds), .25);
	constexpr double FixedStep = 1.0 / 60.0;
	if (bCapture && !bBenchmark) FrameAccumulator = FixedStep;
	if (bBenchmark)
	{
		const double Now=FPlatformTime::Seconds();
		if(PriorDraw>0 && CaptureFrame>=120) FrameTimes.Add((Now-PriorDraw)*1000.);
		PriorDraw=Now;
	}
	while (FrameAccumulator >= FixedStep)
	{
		FrameAccumulator -= FixedStep;
		if (bCapture) DriveCapture();
		StepDeterministicFrame(PC);
		if (AppState != EDreamAshAppState::Battle)
		{
			return;
		}
	}

	CameraShakeMagnitude = FMath::Max(0.f, CameraShakeMagnitude - DeltaSeconds * 9.f);

	UpdateDynamicFightingCamera(DeltaSeconds);
}

void ADreamAshGameMode::TickMatchResults(APlayerController* PC, float DeltaSeconds)
{
	if (PendingMatchWinVoiceDelay > 0.f)
	{
		PendingMatchWinVoiceDelay -= DeltaSeconds;
		if (PendingMatchWinVoiceDelay <= 0.f)
		{
			PendingMatchWinVoiceDelay = -1.f;
			const int32 WinIdx = (MatchWinnerSide == 1) ? 1 : 0;
			const int32 LoseIdx = 1 - WinIdx;
			AshAudio::Play(this, *AshDialogue::MatchWinVoiceKey(SelectedChar[WinIdx], SelectedChar[LoseIdx], ActiveMatchWinVariant), 0.98f);
		}
	}

	HoverResultMenu = -1;
	if (bMouseValid)
	{
		for (int32 i = 0; i < 3; ++i)
		{
			if (DreamAshUI::MatchResultButton(i).Contains(MouseVirtual))
			{
				HoverResultMenu = i;
				break;
			}
		}
	}
	if (HoverResultMenu >= 0 && (MouseMoveIdle < 0.35f || bMouseLeftPressed))
	{
		if (ResultMenuIndex != HoverResultMenu)
		{
			ResultMenuIndex = HoverResultMenu;
			AshAudio::Play(this, TEXT("ui_move"), 0.50f);
		}
	}

	// Brief settle guard so a button mashed on the final KO frame does not skip the winner screen.
	if (StateTime < 0.35f)
	{
		return;
	}

	int32 Activate = -1;
	if (bMouseValid && bMouseLeftPressed && HoverResultMenu >= 0)
	{
		Activate = HoverResultMenu;
	}

	for (const FDreamAshDevice& D : Devices)
	{
		if (D.WasPressed(DBtn_Down))
		{
			ResultMenuIndex = (ResultMenuIndex + 1) % 3;
			AshAudio::Play(this, TEXT("ui_move"), 0.50f);
		}
		if (D.WasPressed(DBtn_Up))
		{
			ResultMenuIndex = (ResultMenuIndex + 2) % 3;
			AshAudio::Play(this, TEXT("ui_move"), 0.50f);
		}
		if (D.WasPressed(DBtn_Confirm) || D.WasPressed(DBtn_Start))
		{
			Activate = ResultMenuIndex;
		}
	}

	if (Activate >= 0)
	{
		AshAudio::Play(this, TEXT("ui_select"), 0.68f);
		if (Activate == 0)
		{
			EnterBattle();
		}
		else if (Activate == 1)
		{
			EnterCharacterSelect();
		}
		else if (Activate == 2)
		{
			EnterMainMenu();
		}
	}
}

void ADreamAshGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	UIRealTime += DeltaSeconds;
	StateTime += DeltaSeconds;
	UpdateMusic(DeltaSeconds);
	if (ToastTimer > 0.f)
	{
		ToastTimer = FMath::Max(0.f, ToastTimer - DeltaSeconds);
	}

	PollDevices(PC, DeltaSeconds);
	UpdateMouse(PC, DeltaSeconds);

	if (bUITestActive)
	{
		TickUITest(DeltaSeconds, PC);
	}

	if (IsMenuDioramaActive())
	{
		MenuDiorama->TickDiorama(bMenuTourCapture ? (1.f / 60.f) : DeltaSeconds);
		FVector CamLoc;
		FRotator CamRot;
		MenuDiorama->GetCameraView(CamLoc, CamRot);
		MenuCamera->SetActorLocationAndRotation(CamLoc, CamRot);
		if (PC && PC->GetViewTarget() != MenuCamera.Get())
		{
			PC->SetViewTarget(MenuCamera);
		}

		if (bMenuTourCapture)
		{
			if (PC) { PC->bShowMouseCursor = false; }
			const int32 F = ++MenuTourFrame;
			const FString OutDir = FPaths::ProjectSavedDir() / TEXT("MenuTour");
			if (F == 1)
			{
				IFileManager::Get().MakeDirectory(*OutDir, true);
				StateTime = 2.0f; // Skip entrance wipe for clean 1080p menu tour captures
				MenuDiorama->SetSceneImmediate(0, 1.4f);
			}
			auto SyncCam = [&]()
			{
				FVector L; FRotator R;
				MenuDiorama->GetCameraView(L, R);
				MenuCamera->SetActorLocationAndRotation(L, R);
			};
			if (F == 24)  { FScreenshotRequest::RequestScreenshot(OutDir / TEXT("menu_live_0_carmilla.png"), true, false); }
			if (F == 34)  { MenuDiorama->SetSceneImmediate(0, 6.2f); SyncCam(); }
			if (F == 48)  { FScreenshotRequest::RequestScreenshot(OutDir / TEXT("menu_live_0b_carmilla_pan.png"), true, false); }
			if (F == 58)  { MenuDiorama->SetSceneImmediate(1, 2.2f); SyncCam(); }
			if (F == 76)  { FScreenshotRequest::RequestScreenshot(OutDir / TEXT("menu_live_1_viardic.png"), true, false); }
			if (F == 86)  { MenuDiorama->SetSceneImmediate(2, 2.8f); SyncCam(); }
			if (F == 104) { FScreenshotRequest::RequestScreenshot(OutDir / TEXT("menu_live_2_ramen.png"), true, false); }
			if (F == 114) { MenuDiorama->SetSceneImmediate(3, 2.4f); SyncCam(); }
			if (F == 132) { FScreenshotRequest::RequestScreenshot(OutDir / TEXT("menu_live_3_ludora.png"), true, false); }
			if (F == 142) { MenuDiorama->SetSceneImmediate(4, 2.2f); SyncCam(); }
			if (F == 160) { FScreenshotRequest::RequestScreenshot(OutDir / TEXT("menu_live_4_david.png"), true, false); }
			if (F >= 174 && !FScreenshotRequest::IsScreenshotRequested())
			{
				FPlatformMisc::RequestExit(false);
			}
		}
	}

	switch (AppState)
	{
	case EDreamAshAppState::MainMenu:        TickMainMenu(PC, DeltaSeconds); break;
	case EDreamAshAppState::ConfirmQuit:     TickConfirmQuit(PC, DeltaSeconds); break;
	case EDreamAshAppState::Settings:        TickSettings(PC, DeltaSeconds); break;
	case EDreamAshAppState::LocalLobby:      TickLobby(PC, DeltaSeconds); break;
	case EDreamAshAppState::CharacterSelect: TickCharacterSelect(PC, DeltaSeconds); break;
	case EDreamAshAppState::Loading:         TickLoading(PC, DeltaSeconds); break;
	case EDreamAshAppState::Battle:          TickBattle(PC, DeltaSeconds); break;
	case EDreamAshAppState::MatchResults:    TickMatchResults(PC, DeltaSeconds); break;
	}
}

// ============================================================================================
//  Stage + battle simulation (unchanged core)
// ============================================================================================

void ADreamAshGameMode::BuildStageSanctumOfDriftingAsh()
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	Stage3D = W->SpawnActor<ADreamAshStage3DActor>(ADreamAshStage3DActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	if (Stage3D)
	{
		Stage3D->BuildStage(HomeStage);
	}
	auto* CacheLayer = UDreamAshSpriteCache::Get(this);
	auto Layer=[&](UTexture2D* Texture, int32 Order)
	{
		auto* Actor=W->SpawnActor<APaperSpriteActor>();
		auto* Component=Actor->GetRenderComponent();
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetSprite(CacheLayer->StageLayer(Texture));
		Component->SetCastShadow(false);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetTranslucentSortPriority(Order);
		return Actor;
	};
	if (CacheLayer)
	{
		for(int32 J=0;J<6;++J)
		{
			auto* Sprite=Layer(CacheLayer->GetUITexture(TEXT("doll0.png")),-1);
			Sprite->SetActorHiddenInGame(true);
			ShadowActors.Add(Sprite);
		}
	}
	// Only build the legacy stage if spawning the 3D stage failed.
	if(Stage3D)return;
	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* PlaneMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	(void)PlaneMesh;

	// Lighting if blank map has none
	TArray<AActor*> ExistingLights;
	UGameplayStatics::GetAllActorsOfClass(W, ADirectionalLight::StaticClass(), ExistingLights);
	if (ExistingLights.Num() == 0)
	{
		ADirectionalLight* KeyLight = W->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FVector(0.f, -500.f, 600.f), FRotator(-28.f, 85.f, 0.f));
		if (KeyLight && KeyLight->GetLightComponent())
		{
			KeyLight->GetLightComponent()->SetIntensity(6.5f);
			KeyLight->GetLightComponent()->SetLightColor(FLinearColor(1.0f, 0.88f, 0.86f));
		}
		ASkyLight* Sky = W->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
		if (Sky && Sky->GetLightComponent())
		{
			Sky->GetLightComponent()->SetIntensity(2.4f);
		}
	}

	if (!CubeMesh)
	{
		return;
	}

	auto SpawnBoxBlock = [&](FVector Loc, FVector Scale, FLinearColor Col) -> AStaticMeshActor*
	{
		AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Loc, FRotator::ZeroRotator);
		if (A && A->GetStaticMeshComponent())
		{
			A->SetMobility(EComponentMobility::Movable);
			A->GetStaticMeshComponent()->SetStaticMesh(CubeMesh);
			A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			A->SetActorScale3D(Scale);
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(GetStageUnlitMaterial(), A);
			Mid->SetVectorParameterValue(TEXT("Color"), Col);
			A->GetStaticMeshComponent()->SetMaterial(0, Mid);
		}
		return A;
	};

	// Obsidian Cathedral Arena Floor (top surface at Z = 0, extending from camera side +240 back to backdrop -340)
	SpawnBoxBlock(FVector(0.f, -50.f, -25.f), FVector(38.f, 6.0f, 0.5f), FLinearColor(0.028f, 0.022f, 0.042f, 1.f));
	// Subtle Glowing Ember Horizon Trim along rear edge of fighting floor
	SpawnBoxBlock(FVector(0.f, -335.f, 1.5f), FVector(38.f, 0.10f, 0.04f), FLinearColor(0.62f, 0.20f, 0.06f, 1.f));

	// Outer Corner Boundary Pillars only (+/- 1090 UU walls, leaving center stage completely unobstructed!)
	const float OuterWallXs[] = { -1090.f, 1090.f };
	for (float PX : OuterWallXs)
	{
		SpawnBoxBlock(FVector(PX, -120.f, 320.f), FVector(0.85f, 2.2f, 7.2f), FLinearColor(0.020f, 0.016f, 0.030f, 1.f));
	}

	// 2D Anime Screencap Backdrop Painting behind fighting plane (Y = -345), tiled 3x horizontally (-1280, 0, +1280)
	// at full vertical resolution (PPU = 1.05 -> 1280 x 731.4 UU per panel) so arches & floor read 1:1 crisp!
	if (UDreamAshSpriteCache* Cache = UDreamAshSpriteCache::Get(this))
	{
		if (UPaperSprite* StageSprite = Cache->GetStageSprite())
		{
			const float PanelOffsets[] = { -1280.f, 0.f, 1280.f };
			for (float PanelX : PanelOffsets)
			{
				APaperSpriteActor* BackdropActor = W->SpawnActor<APaperSpriteActor>(APaperSpriteActor::StaticClass(), FVector(PanelX, -345.f, 272.f), FRotator::ZeroRotator);
				if (BackdropActor && BackdropActor->GetRenderComponent())
				{
					BackdropActor->GetRenderComponent()->SetMobility(EComponentMobility::Movable);
					BackdropActor->GetRenderComponent()->SetSprite(StageSprite);
					BackdropActor->GetRenderComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					BackdropActor->GetRenderComponent()->SetCastShadow(false);
				}
			}
		}
	}
}

void ADreamAshGameMode::AddHitstop(int32 Frames)
{
	HitstopFramesRemaining = FMath::Max(HitstopFramesRemaining, Frames);
}

void ADreamAshGameMode::AddCameraShake(float Magnitude)
{
	CameraShakeMagnitude = FMath::Clamp(FMath::Max(CameraShakeMagnitude, Magnitude), 0.f, 4.f);
}

void ADreamAshGameMode::TriggerSuperFlash(ADreamAshFighter* Caster, const FString& SuperTitle, bool bAlternate)
{
	FlashSide = Caster ? Caster->PlayerIndex : 0;
	SuperFlashFramesRemaining = 24;
	AshAudio::Play(this, TEXT("sfx_super_flash"), 0.94f);
	if (Caster && Caster->Spec.Id!=EDreamAshCharacterId::Viardic)
	{
		const int32 Var = (Caster->SuperVoiceToggle++) & 1;
		const FString SuperVo = FString::Printf(TEXT("vo_%s_%s_%d"), bAlternate?TEXT("atk"):TEXT("super"), AshDialogue::FighterKey(Caster->Spec.Id), Var);
		AshAudio::PlayFighterVoice(this, Caster->PlayerIndex, *SuperVo, 1.0f, true);
		// Keep standard attack barks quiet while the Super Distortion vocal callout finishes cleanly
		Caster->AttackVoiceCooldown = 140;
	}
	SuperFlashTitle = SuperTitle;
}

void ADreamAshGameMode::RegisterProjectile(ADreamAshProjectile* Proj)
{
	if (Proj)
	{
		ActiveProjectiles.Add(Proj);
	}
}

FString ADreamAshGameMode::GetP2ModeDisplayString() const
{
	if (bTrainingMode && P2Mode == EP2ControlMode::CPUFighter)
	{
		return bTrainingDummyCPU ? TEXT("TRAINING   /   CPU FIGHTER") : TEXT("TRAINING   /   STANDING DUMMY");
	}
	switch (P2Mode)
	{
	case EP2ControlMode::CPUFighter: return TEXT("CPU Fighter");
	case EP2ControlMode::DummyStandGuard: return TEXT("Dummy: Stand Guard");
	case EP2ControlMode::DummyCrouchGuard: return TEXT("Dummy: Crouch Guard");
	case EP2ControlMode::DummyAirGuard: return TEXT("Air guard");
	case EP2ControlMode::DummyJumpTest2H: return TEXT("Dummy: Jump Attack (Test 2H!)");
	case EP2ControlMode::LocalPlayer2: return TEXT("Human P2");
	default: return TEXT("CPU");
	}
}

void ADreamAshGameMode::HandleTrainingAndRosterHotkeys(APlayerController* PC)
{
	if (!PC || !FighterP1 || !FighterP2)
	{
		return;
	}

	if (PC->WasInputKeyJustPressed(EKeys::F6)) FighterP1->SwitchCharacter(EDreamAshCharacterId::Viardic);
	if (PC->WasInputKeyJustPressed(EKeys::F7)) FighterP2->SwitchCharacter(EDreamAshCharacterId::Viardic);
	if (PC->WasInputKeyJustPressed(EKeys::One))   FighterP1->SwitchCharacter(EDreamAshCharacterId::Carmilla);
	if (PC->WasInputKeyJustPressed(EKeys::Two))   FighterP1->SwitchCharacter(EDreamAshCharacterId::Reiju);
	if (PC->WasInputKeyJustPressed(EKeys::Three)) FighterP1->SwitchCharacter(EDreamAshCharacterId::Mule);
	if (PC->WasInputKeyJustPressed(EKeys::Four)) FighterP1->SwitchCharacter(EDreamAshCharacterId::Ludora);
	if (PC->WasInputKeyJustPressed(EKeys::Five)) FighterP1->SwitchCharacter(EDreamAshCharacterId::David);
	if (PC->WasInputKeyJustPressed(EKeys::Six)) FighterP1->SwitchCharacter(EDreamAshCharacterId::Yuriho);

	if (PC->WasInputKeyJustPressed(EKeys::Seven)) FighterP2->SwitchCharacter(EDreamAshCharacterId::Carmilla);
	if (PC->WasInputKeyJustPressed(EKeys::Eight)) FighterP2->SwitchCharacter(EDreamAshCharacterId::Reiju);
	if (PC->WasInputKeyJustPressed(EKeys::Nine))  FighterP2->SwitchCharacter(EDreamAshCharacterId::Mule);
	if (PC->WasInputKeyJustPressed(EKeys::Zero))  FighterP2->SwitchCharacter(EDreamAshCharacterId::Ludora);
	if (PC->WasInputKeyJustPressed(EKeys::Hyphen))  FighterP2->SwitchCharacter(EDreamAshCharacterId::David);
	if (PC->WasInputKeyJustPressed(EKeys::Equals)) FighterP2->SwitchCharacter(EDreamAshCharacterId::Yuriho);

	if (PC->WasInputKeyJustPressed(EKeys::F1))
	{
		bShowHitboxDebug = !bShowHitboxDebug;
		HitboxToastSeconds = 1.4f;
	}
	if (PC->WasInputKeyJustPressed(EKeys::F2))
	{
		P2Mode = static_cast<EP2ControlMode>((static_cast<int32>(P2Mode) + 1) % 6);
	}
	if (PC->WasInputKeyJustPressed(EKeys::F3))
	{
		FighterP1->SuperMeter = 10000;
		FighterP2->SuperMeter = 10000;
		FighterP1->BurstCooldown = FighterP2->BurstCooldown = 0;
		FighterP1->CurrentHP = FighterP1->Spec.MaxHP;
		FighterP2->CurrentHP = FighterP2->Spec.MaxHP;
	}
	if (PC->WasInputKeyJustPressed(EKeys::F5))
	{
		if (UDreamAshSpriteCache* Cache = UDreamAshSpriteCache::Get(this))
		{
			Cache->ReloadAll();
		}
		FighterP1->RefreshVisualSprite();
		FighterP2->RefreshVisualSprite();
		FighterP1->LastCalloutText = TEXT("SPRITES HOT-RELOADED!");
		FighterP1->CalloutTimer = 1.2f;
	}
}

void ADreamAshGameMode::ReadSlotInput(int32 Slot, APlayerController* PC, int32& OutDirX, int32& OutDirZ, uint16& OutButtons) const
{
	OutDirX = 0;
	OutDirZ = 0;
	OutButtons = 0;

	const int32 DevIdx = FindDeviceForSlot(Slot);
	if (!Devices.IsValidIndex(DevIdx))
	{
		return;
	}
	const FDreamAshDevice& D = Devices[DevIdx];

	if (D.Kind == EDreamAshDeviceKind::Gamepad)
	{
		if (D.IsDown(DBtn_Left))  OutDirX = -1;
		if (D.IsDown(DBtn_Right)) OutDirX = 1;
		if (D.IsDown(DBtn_Up))    OutDirZ = 1;
		if (D.IsDown(DBtn_Down))  OutDirZ = -1;
		if (D.IsDown(Settings.GpButtons[static_cast<int32>(EDreamAshGpAction::Light)]))      OutButtons |= BTN_Light;
		if (D.IsDown(Settings.GpButtons[static_cast<int32>(EDreamAshGpAction::Medium)]))     OutButtons |= BTN_Medium;
		if (D.IsDown(Settings.GpButtons[static_cast<int32>(EDreamAshGpAction::Heavy)]))      OutButtons |= BTN_Heavy;
		if (D.IsDown(Settings.GpButtons[static_cast<int32>(EDreamAshGpAction::Special1)]))   OutButtons |= BTN_Special1;
		if (D.IsDown(Settings.GpButtons[static_cast<int32>(EDreamAshGpAction::Special2)]))   OutButtons |= BTN_Special2;
		if (D.IsDown(Settings.GpButtons[static_cast<int32>(EDreamAshGpAction::AltDistortion)])) OutButtons |= BTN_AltSuper;
		if (D.IsDown(Settings.GpButtons[static_cast<int32>(EDreamAshGpAction::SuperMacro)])) OutButtons |= (BTN_Special1 | BTN_Special2);
		if (D.IsDown(Settings.GpButtons[static_cast<int32>(EDreamAshGpAction::TrickAttack)]))  OutButtons |= BTN_TrickAttack;
		return;
	}

	if (!PC)
	{
		return;
	}
	auto Down = [PC](const FKey& Key) { return Key.IsValid() && PC->IsInputKeyDown(Key); };
	auto KeyUnusedByOtherBinding = [this](const FKey& Alias)
	{
		for (int32 i = 0; i < FDreamAshSettings::NumKbActions; ++i)
		{
			if (Settings.KbKeys[i] == Alias) return false;
		}
		return true;
	};

	if (Slot == 1)
	{
		// Player 1 keyboard: driven by customizable Settings.KbKeys (preserving secondary J/K/L/;/H aliases when unbound).
		if (Down(Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::MoveLeft)]))   OutDirX = -1;
		if (Down(Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::MoveRight)]))  OutDirX = 1;
		if (Down(Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::MoveUp)]))     OutDirZ = 1;
		if (Down(Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::MoveDown)]))   OutDirZ = -1;
		if (Down(Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::Light)])      || (KeyUnusedByOtherBinding(EKeys::J) && Down(EKeys::J))) OutButtons |= BTN_Light;
		if (Down(Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::Medium)])     || (KeyUnusedByOtherBinding(EKeys::K) && Down(EKeys::K))) OutButtons |= BTN_Medium;
		if (Down(Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::Heavy)])      || (KeyUnusedByOtherBinding(EKeys::L) && Down(EKeys::L))) OutButtons |= BTN_Heavy;
		if (Down(Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::Special1)])   || (KeyUnusedByOtherBinding(EKeys::Semicolon) && Down(EKeys::Semicolon))) OutButtons |= BTN_Special1;
		if (Down(Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::Special2)])   || (KeyUnusedByOtherBinding(EKeys::H) && Down(EKeys::H))) OutButtons |= BTN_Special2;
		if (Down(Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::AltDistortion)])) OutButtons |= BTN_AltSuper;
		if (Down(Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::SuperMacro)])) OutButtons |= (BTN_Special1 | BTN_Special2);
		if (Down(Settings.KbKeys[static_cast<int32>(EDreamAshKbAction::TrickAttack)]))  OutButtons |= BTN_TrickAttack;
	}
	else
	{
		// Player 2 keyboard (shared keyboard): Arrow keys move + Numpad attacks (Right = forward).
		if (Down(EKeys::Left)) OutDirX = -1;
		if (Down(EKeys::Right)) OutDirX = 1;
		if (Down(EKeys::Up)) OutDirZ = 1;
		if (Down(EKeys::Down)) OutDirZ = -1;
		if (Down(EKeys::NumPadOne))   OutButtons |= BTN_Light;
		if (Down(EKeys::NumPadTwo))   OutButtons |= BTN_Medium;
		if (Down(EKeys::NumPadThree)) OutButtons |= BTN_Heavy;
		if (Down(EKeys::NumPadFour))  OutButtons |= BTN_Special1;
		if (Down(EKeys::NumPadFive))  OutButtons |= BTN_Special2;
		if (Down(EKeys::NumPadSix))   OutButtons |= BTN_TrickAttack;
		if (Down(EKeys::NumPadSeven)) OutButtons |= BTN_AltSuper;
		if (Down(EKeys::NumPadEight)) OutButtons |= (BTN_Special1 | BTN_Special2);
	}
}

void ADreamAshGameMode::ComputePlayer2OrAIInput(APlayerController* PC, int32& OutDirX, int32& OutDirZ, uint16& OutButtons)
{
	OutDirX = 0;
	OutDirZ = 0;
	OutButtons = 0;
	if (!FighterP1 || !FighterP2)
	{
		return;
	}

	if (bTrainingMode && P2Mode == EP2ControlMode::CPUFighter && !bTrainingDummyCPU)
	{
		// Immortal training dummy: stands still and takes hits until the player is done.
		return;
	}

	if (P2Mode == EP2ControlMode::LocalPlayer2)
	{
		ReadSlotInput(2, PC, OutDirX, OutDirZ, OutButtons);
		return;
	}

	const int32 AwaySign = -FighterP2->FacingSign;
	const int32 TowardSign = FighterP2->FacingSign;

	if (P2Mode == EP2ControlMode::DummyStandGuard)
	{
		OutDirX = AwaySign; // Holds Standing Back (4): blocks Mid/Overhead/Air, gets opened up by Lows (2L/2M) & Throws!
		return;
	}
	if (P2Mode == EP2ControlMode::DummyCrouchGuard)
	{
		OutDirX = AwaySign;
		OutDirZ = -1;       // Holds Down-Back (1): blocks Mid/Low, gets opened up by Overheads (6M) & Air Normals (j.L/j.M/j.H)!
		return;
	}
	if (P2Mode == EP2ControlMode::DummyAirGuard)
	{
		OutDirX = AwaySign;
		OutDirZ = (FighterP2->PosXZ.Y <= 1.f) ? 1 : 0;
		return;
	}
	if (P2Mode == EP2ControlMode::DummyJumpTest2H)
	{
		OutDirX = TowardSign;
		OutDirZ = (FighterP2->PosXZ.Y <= 1.f) ? 1 : 0;
		if (FighterP2->PosXZ.Y > 90.f && FighterP2->VelXZ.Y < 80.f)
		{
			OutButtons = BTN_Heavy; // Jumps in with j.H so P1 can test 2H Head-Invulnerable Anti-Air!
		}
		return;
	}

	// Active Japanese Anime Fighter AI Opponent!
	const float DistX = FMath::Abs(FighterP1->PosXZ.X - FighterP2->PosXZ.X);

	// Continue Gattling combo if AI just landed a hit!
	if (FighterP2->State == EFighterState::Attack && FighterP2->bMoveHasConnected && !FighterP2->bMoveWasBlocked)
	{
		if (FighterP2->CurrentMoveId == "5L" || FighterP2->CurrentMoveId == "2L") { OutButtons = BTN_Medium; return; }
		if (FighterP2->CurrentMoveId == "5M" || FighterP2->CurrentMoveId == "2M") { OutButtons = BTN_Heavy; return; }
		if (FighterP2->CurrentMoveId == "5H")
		{
			if (FighterP2->SuperMeter >= 5000 && !FighterP2->InEclipse() && FightRandom.FRand() < 0.35f)
			{
				OutButtons = (BTN_Special1 | BTN_Special2);
			}
			else
			{
				OutButtons = BTN_Special1;
			}
			return;
		}
	}

	if (--AIBrainCooldown <= 0)
	{
		AIQueuedButtons = 0;
		const float Roll = FightRandom.FRand();

		// React to P1 attacking nearby with BlazBlue Stand/Crouch guard
		if(FighterP2->Spec.Id==EDreamAshCharacterId::Viardic && FighterP1->State==EFighterState::Attack &&
			DistX<225 && Roll<.24f && FighterP1->ActiveMove.Height!=EAttackHeight::Throw)
		{
			AIHoldDirX=0; AIHoldDirZ=FighterP1->ActiveMove.Height==EAttackHeight::Low?-1:0;
			AIQueuedButtons=BTN_Special1; AIBrainCooldown=18;
		}
		else if(FighterP2->Spec.Id==EDreamAshCharacterId::Viardic && DistX>325 && DistX<620 &&
			FighterP2->SuperMeter>=1000 && Roll<.22f)
		{
			AIHoldDirX=TowardSign; AIHoldDirZ=0; AIQueuedButtons=BTN_Special2; AIBrainCooldown=13;
		}
		else if (FighterP1->State == EFighterState::Attack && DistX < 280.f && Roll < 0.62f)
		{
			AIHoldDirX = AwaySign;
			AIHoldDirZ = (Roll < 0.31f) ? -1 : 0;
			AIBrainCooldown = 14;
		}
		// Anti-Air P1 jump-ins with 2H!
		else if (FighterP1->PosXZ.Y > 95.f && DistX < 230.f && Roll < 0.55f)
		{
			AIHoldDirX = 0;
			AIHoldDirZ = -1;
			AIQueuedButtons = BTN_Heavy; // 2H Anti-Air!
			AIBrainCooldown = 16;
		}
		else if (DistX>240 && DistX<920 && Roll<.16f && FighterP2->SuperMeter>=5000 && FighterP2->PosXZ.Y<=0 &&
			(FighterP2->Spec.Id!=EDreamAshCharacterId::Ludora || DistX<395))
		{
			AIHoldDirX=AIHoldDirZ=0;
			AIQueuedButtons=BTN_AltSuper;
			AIBrainCooldown=29;
		}
		else if(FighterP2->Spec.Id==EDreamAshCharacterId::Yuriho && Roll<.38f)
		{
			AIHoldDirX=0; AIHoldDirZ=0;
			if(FighterP2->ShadowLive) AIQueuedButtons=BTN_Special2;
			else if(DistX<145){ AIHoldDirZ=-1; AIQueuedButtons=BTN_Special1; }
			else { AIHoldDirX=TowardSign; AIQueuedButtons=Roll<.19f && FighterP2->SuperMeter>=1000 ? BTN_Special2 : BTN_Special1; }
			AIBrainCooldown=18;
		}
		// Close-range mixups: 2L Low, 6M Overhead, 5L Gatling, or R1 Special/Grab!
		else if (DistX < 175.f)
		{
			if (Roll < 0.26f)      { AIHoldDirX = 0; AIHoldDirZ = -1; AIQueuedButtons = BTN_Light; }      // 2L Low
			else if (Roll < 0.48f) { AIHoldDirX = TowardSign; AIHoldDirZ = 0; AIQueuedButtons = BTN_Medium; } // 6M Overhead
			else if (Roll < 0.59f) { AIHoldDirX=0; AIHoldDirZ=Roll<.535f?-1:0; AIQueuedButtons=BTN_TrickAttack; }
			else if (Roll < 0.72f) { AIHoldDirX = 0; AIHoldDirZ = 0; AIQueuedButtons = BTN_Light; }       // 5L Gatling
			else                   { AIHoldDirX = 0; AIHoldDirZ = 0; AIQueuedButtons = BTN_Special2; }    // R1
			AIBrainCooldown = 16;
		}
		// Mid-range approach or projectile
		else if (DistX < 420.f)
		{
			if (Roll < 0.35f)      { AIHoldDirX = TowardSign; AIHoldDirZ = 0; AIApproachTicks=3; AIBrainCooldown = 14; }
			else if (Roll < 0.60f) { AIHoldDirX = 0; AIHoldDirZ = 0; AIQueuedButtons = BTN_Special1; AIBrainCooldown = 22; }
			else                   { AIHoldDirX = TowardSign; AIHoldDirZ = 0; AIBrainCooldown = 15; }
		}
		else
		{
			AIHoldDirX = TowardSign;
			AIHoldDirZ = (Roll < 0.15f) ? 1 : 0;
			AIApproachTicks=(Roll>=.15f && Roll<.35f)?3:0;
			AIBrainCooldown = 18;
		}
	}

	// Approach with the same forward, neutral, forward sequence as a player.
	OutDirX = AIApproachTicks==2 ? 0 : AIHoldDirX;
	if(AIApproachTicks>0)--AIApproachTicks;
	OutDirZ = AIHoldDirZ;
	OutButtons = AIQueuedButtons;
	AIQueuedButtons = 0; // Single-frame press trigger
}

void ADreamAshGameMode::ResolvePushboxSeparation()
{
	if (!FighterP1 || !FighterP2 || FighterP1->bCaught || FighterP2->bCaught || FighterP1->HeelTick>=0 || FighterP2->HeelTick>=0 || FighterP1->IsPassing() || FighterP2->IsPassing())
	{
		return;
	}

	const FBox2DFrame B1 = FighterP1->GetWorldPushbox();
	const FBox2DFrame B2 = FighterP2->GetWorldPushbox();
	const float OverlapX = (B1.HalfExtents.X + B2.HalfExtents.X) - FMath::Abs(B1.CenterOffset.X - B2.CenterOffset.X);
	const float OverlapZ = (B1.HalfExtents.Y + B2.HalfExtents.Y) - FMath::Abs(B1.CenterOffset.Y - B2.CenterOffset.Y);

	if (OverlapX > 0.f && OverlapZ > 0.f)
	{
		float Sign = (FighterP1->PosXZ.X <= FighterP2->PosXZ.X) ? -1.f : 1.f;
		if (FMath::IsNearlyEqual(FighterP1->PosXZ.X, FighterP2->PosXZ.X, 0.5f))
		{
			Sign = -float(FighterP1->FacingSign);
		}
		// Walking into a downed fighter never slides the body along the floor.
		const bool FixedA=FighterP1->IsFloorPinned(), FixedB=FighterP2->IsFloorPinned();
		if(FixedA && FixedB) return;
		if(FixedA) FighterP2->PosXZ.X=FMath::Clamp(FighterP2->PosXZ.X-Sign*OverlapX,-1020.,1020.);
		else if(FixedB) FighterP1->PosXZ.X=FMath::Clamp(FighterP1->PosXZ.X+Sign*OverlapX,-1020.,1020.);
		else AshArena::Separate(FighterP1->PosXZ.X,FighterP2->PosXZ.X,Sign,OverlapX);

		FighterP1->SetActorLocation(FVector(FighterP1->PosXZ.X, 0.f, FighterP1->PosXZ.Y + 148.f));
		FighterP2->SetActorLocation(FVector(FighterP2->PosXZ.X, 0.f, FighterP2->PosXZ.Y + 148.f));
	}
}

void ADreamAshGameMode::StepDeterministicFrame(APlayerController* PC)
{
	if (!FighterP1 || !FighterP2)
	{
		return;
	}

	if (SuperFlashFramesRemaining > 0)
	{
		--SuperFlashFramesRemaining;
		auto* Caster = FlashSide ? FighterP2.Get() : FighterP1.Get();
		Caster->RefreshVisualSprite();
		return;
	}

	// Impacts animate through hitstop while fighters hold their contact poses.
	// The cut-in above suspends both. No render time feeds back into game rules.
	FighterP1->Impacts.Tick();
	FighterP2->Impacts.Tick();
	FighterP1->Specials.Tick();
	FighterP2->Specials.Tick();
	if (HitstopFramesRemaining > 0)
	{
		int32 X=0,Y=0;
		uint16 Held=0;
		if (bTestP1Override) FighterP1->BufferInHitstop(TestP1DirX,TestP1DirZ,TestP1Buttons);
		else
		{
			ReadSlotInput(1,PC,X,Y,Held);
			FighterP1->BufferInHitstop(X,Y,Held);
		}
		if (P2Mode==EP2ControlMode::LocalPlayer2)
		{
			ReadSlotInput(2,PC,X,Y,Held);
			FighterP2->BufferInHitstop(X,Y,Held);
		}
		--HitstopFramesRemaining;
		return;
	}

	if (!DialogueSubtitleText.IsEmpty())
	{
		DialogueAge += (1.f / 60.f);
	}
	if (PendingRoundWinDelayFrames > 0)
	{
		if (--PendingRoundWinDelayFrames == 0)
		{
			const int32 WinSide = PendingRoundWinSide;
			PendingRoundWinDelayFrames = -1;
			PendingRoundWinSide = -1;
			if (WinSide >= 0 && FighterP1 && FighterP2)
			{
				const ADreamAshFighter* WinF = (WinSide == 0) ? FighterP1.Get() : FighterP2.Get();
				const ADreamAshFighter* LoseF = (WinSide == 0) ? FighterP2.Get() : FighterP1.Get();
				PlayFighterDialogue(
					WinSide,
					AshDialogue::RoundWinVoiceKey(WinF->Spec.Id, LoseF->Spec.Id, PendingRoundWinVariant),
					AshDialogue::RoundWinLine(WinF->Spec.Id, LoseF->Spec.Id, PendingRoundWinVariant),
					TEXT("ROUND VICTORY"));
			}
		}
	}

	if (RoundTransitionFrames <= 0 && RoundIntroPhase != ERoundIntroPhase::None)
	{
		RoundIntroPhase = ERoundIntroPhase::None;
		RoundIntroPhaseFrame = 0;
		RoundIntroPhaseDuration = 0;
		RoundBannerText.Empty();
		ClearDialogueSubtitle();
	}

	if (ActionBannerTailFrames > 0)
	{
		--ActionBannerTailFrames;
	}

	if (RoundTransitionFrames > 0)
	{
		if (RoundIntroPhase != ERoundIntroPhase::None)
		{
			--RoundTransitionFrames;
			++RoundIntroPhaseFrame;
			if (RoundIntroPhaseFrame >= RoundIntroPhaseDuration)
			{
				RoundIntroPhaseFrame = 0;
				if (RoundIntroPhase == ERoundIntroPhase::IntroBanterP1)
				{
					const FString Key2 = AshDialogue::IntroChatVoiceKey(FighterP1->Spec.Id, FighterP2->Spec.Id, ActiveIntroChatVariant, 1);
					const float Dur2 = AshAudio::GetDurationSeconds(*Key2);
					const TCHAR* IntroTag = (FighterP1->Spec.Id == FighterP2->Spec.Id) ? TEXT("MIRROR CLASH") : TEXT("OPENING EXCHANGE");
					RoundIntroPhase = ERoundIntroPhase::IntroBanterP2;
					RoundIntroPhaseDuration = FMath::Clamp(Dur2 > 0.1f ? FMath::CeilToInt((Dur2 + 0.35f) * 60.f) : 135, 96, 360);
					PlayFighterDialogue(AshDialogue::Speaker(FighterP1->Spec.Id,FighterP2->Spec.Id,1), Key2, AshDialogue::IntroChatLine(FighterP1->Spec.Id, FighterP2->Spec.Id, ActiveIntroChatVariant, 1), IntroTag);
				}
				else if (RoundIntroPhase == ERoundIntroPhase::IntroBanterP2)
				{
					BeginAnnouncerOpening();
				}
				else if (RoundIntroPhase == ERoundIntroPhase::Time)
				{
					RoundIntroPhase = ERoundIntroPhase::TimeHasCome;
					RoundIntroPhaseDuration = 116;
					RoundBannerText = TEXT("THE TIME HAS COME...");
					AshAudio::Play(this, TEXT("vo_time_come"), 0.96f);
				}
				else if (RoundIntroPhase == ERoundIntroPhase::TimeHasCome)
				{
					RoundIntroPhase = ERoundIntroPhase::RoundCall;
					RoundIntroPhaseDuration = bIntroFinalRound ? 94 : 84;
					RoundBannerText = bIntroFinalRound ? TEXT("FINAL ROUND") : FString::Printf(TEXT("ROUND %d"), CurrentRoundNumber);
					PlayRoundCallVoice();
				}
				else if (RoundIntroPhase == ERoundIntroPhase::RoundCall)
				{
					RoundIntroPhase = ERoundIntroPhase::Action;
					RoundIntroPhaseDuration = 22;
					RoundBannerText = TEXT("ACTION!");
					AshAudio::Play(this, TEXT("intro_action"), 0.65f);
					AshAudio::Play(this, TEXT("vo_action"), 0.98f);
					AddCameraShake(5.5f);
				}
				else
				{
					// Action slam finished: unlock player control while "ACTION!" fades out cleanly.
					RoundIntroPhase = ERoundIntroPhase::None;
					RoundIntroPhaseDuration = 0;
					RoundTransitionFrames = 0;
					ActionBannerTailFrames = 34;
					RoundBannerText.Empty();
				}
			}
		}
		else if (--RoundTransitionFrames == 0)
		{
			RoundBannerText.Empty();
			ClearDialogueSubtitle();
			if (!bTrainingMode && (bRoundClosing || FighterP1->CurrentHP <= 0 || FighterP2->CurrentHP <= 0 || RoundFramesRemaining <= 0))
			{
				bRoundClosing = false;
				if (FighterP1->RoundsWon >= 2 || FighterP2->RoundsWon >= 2)
				{
					const int32 WinnerSide = (FighterP1->RoundsWon > FighterP2->RoundsWon) ? 0
						: ((FighterP2->RoundsWon > FighterP1->RoundsWon) ? 1 : -1);
					EnterMatchResults(WinnerSide);
					return;
				}
				for (ADreamAshProjectile* Shot : ActiveProjectiles) if (IsValid(Shot)) Shot->Destroy();
				ActiveProjectiles.Reset();
				for (auto& Cat : Familiars) if (IsValid(Cat)) Cat->Destroy();
				Familiars.Reset();
				FighterP1->ResetForNewRound(FVector2D(-260.f, 0.f), 1);
				FighterP2->ResetForNewRound(FVector2D(260.f, 0.f), -1);
				RoundFramesRemaining = Settings.GetRoundFrames();
				StartRoundIntro(false);
				return;
			}
		}
	}

	int32 P1X = 0, P1Z = 0, P2X = 0, P2Z = 0;
	uint16 P1Btns = 0, P2Btns = 0;
	if (RoundTransitionFrames <= 0)
	{
		ReadSlotInput(1, PC, P1X, P1Z, P1Btns);
		if (bTestP1Override)
		{
			P1X = TestP1DirX;
			P1Z = TestP1DirZ;
			P1Btns = TestP1Buttons;
		}
		ComputePlayer2OrAIInput(PC, P2X, P2Z, P2Btns);
		if(bCapture && FParse::Param(FCommandLine::Get(),TEXT("ViardicReel")))
		{
			const int Beat=CaptureFrame-91;
			if(Beat==732){ P2X=P2Z=0; P2Btns=BTN_Special1; }
			else if(Beat==231 || Beat==308 || Beat==382)
			{
				P2X=Beat==231?-1:0; P2Z=Beat==308?-1:0;
				P2Btns=BTN_Medium;
			}
		}
	}

	FighterP1->StepFighterFrame(P1X, P1Z, P1Btns, FighterP2);
	FighterP2->StepFighterFrame(P2X, P2Z, P2Btns, FighterP1);

	for(auto* F:{FighterP1.Get(),FighterP2.Get()})
	{
		if(F->StateFrame==0 && F->PosXZ.Y<1. &&
			(F->State==EFighterState::DashForward || F->State==EFighterState::Backdash))
			F->EmitImpact(AshImpact::Kind::Dash,{F->PosXZ.X,3},F->VelXZ.X>0?-1:1,.94f,F->Spec.ThemeColor);
	}
	FighterP1->AdvanceThrow(FighterP2);
	FighterP2->AdvanceThrow(FighterP1);
	FighterP1->AdvanceHeel(FighterP2);
	FighterP2->AdvanceHeel(FighterP1);
	if(FighterP1->IsFloorPinned() != FighterP2->IsFloorPinned())
	{
		auto* Fixed=FighterP1->IsFloorPinned()?FighterP1.Get():FighterP2.Get();
		auto* Free=Fixed==FighterP1.Get()?FighterP2.Get():FighterP1.Get();
		Free->PosXZ.X=FMath::Clamp(Free->PosXZ.X,Fixed->PosXZ.X-AshArena::MaxGap,Fixed->PosXZ.X+AshArena::MaxGap);
	}
	else AshArena::Confine(FighterP1->PosXZ.X,FighterP2->PosXZ.X,FighterP1->VelXZ.X,FighterP2->VelXZ.X);
	for(auto* F:{FighterP1.Get(),FighterP2.Get()})
	{
		if(F->PosXZ.Y>280 && F->VelXZ.Y>0)
			F->VelXZ.Y=FMath::Min(F->VelXZ.Y,FMath::Max(0.,(302.-F->PosXZ.Y)*10.));
		F->SetActorLocation(FVector(F->PosXZ.X,0,F->PosXZ.Y+148));
	}
	ResolvePushboxSeparation();

	// Simultaneous Offense Evaluation (allows authentic anime trade hits!)
	FighterP1->StepOffenseFrame(FighterP2);
	FighterP2->StepOffenseFrame(FighterP1);

	for (int i=Familiars.Num()-1;i>=0;--i)
	{
		auto* Cat=Familiars[i].Get();
		if(IsValid(Cat)) Cat->StepFrame();
		if(!IsValid(Cat)) Familiars.RemoveAtSwap(i);
	}
	// Step Projectiles
	// Intercept before either projectile is allowed to touch a fighter.
	for(auto& Wall:ActiveProjectiles)
		if(IsValid(Wall) && Wall->IsScreen())
			for(auto& Incoming:ActiveProjectiles)
				if(IsValid(Wall)) Wall->Intercept(Incoming);
	for (int32 i = ActiveProjectiles.Num() - 1; i >= 0; --i)
	{
		ADreamAshProjectile* Proj = ActiveProjectiles[i];
		if (!IsValid(Proj) || Proj->IsExpired())
		{
			ActiveProjectiles.RemoveAtSwap(i);
			continue;
		}
		ADreamAshFighter* Target = (Proj->GetOwnerFighter() == FighterP1.Get()) ? FighterP2.Get() : FighterP1.Get();
		Proj->StepFrame(Target);
		if(!IsValid(Proj) || Proj->IsExpired()) ActiveProjectiles.RemoveAtSwap(i);
	}

	if(FighterP2->ComboCounter==0) FighterP1->ResetCosts();
	if(FighterP1->ComboCounter==0) FighterP2->ResetCosts();
	FighterP1->RefreshVisualSprite();
	FighterP2->RefreshVisualSprite();

	// Training dummy: after the player's combo drops, wait a short beat and refill the dummy's HP.
	if (bTrainingMode)
	{
		if (Settings.TrainingMeterMode == 2)
		{
			FighterP1->SuperMeter = 10000;
			FighterP2->SuperMeter = 10000;
			FighterP1->BurstCooldown = 0;
			FighterP2->BurstCooldown = 0;
		}
		if (FighterP2->ComboCounter > 0)
		{
			TrainingResetDelay = 42;
		}
		else if (TrainingResetDelay > 0)
		{
			if (--TrainingResetDelay == 0)
			{
				TrainingResetDelay = -1;
				if (Settings.TrainingMeterMode == 1)
				{
					FighterP1->SuperMeter = 10000;
					FighterP1->BurstCooldown = 0;
					FighterP1->PlateCooldown = 0;
				}
				if (FighterP2->CurrentHP < FighterP2->Spec.MaxHP)
				{
					FighterP2->CurrentHP = FighterP2->Spec.MaxHP;
					FighterP2->LastCalloutText = TEXT("HP RESTORED!");
					FighterP2->CalloutTimer = 1.15f;
				}
			}
		}
		return;
	}

	// Check KO or Timeout
	if (RoundTransitionFrames <= 0)
	{
		auto ScheduleMidMatchRoundWinVoice = [this](int32 RoundWinSide, float AnnouncerDur) -> int32
		{
			if (RoundWinSide < 0 || !FighterP1 || !FighterP2) return 115;
			const ADreamAshFighter* WinF = (RoundWinSide == 0) ? FighterP1.Get() : FighterP2.Get();
			const ADreamAshFighter* LoseF = (RoundWinSide == 0) ? FighterP2.Get() : FighterP1.Get();
			// Play the mid-match Round Finish line ONLY when the match is NOT yet won (2-round win plays Match Victory line on Results screen!)
			if (WinF->RoundsWon >= 2) return 115;
			PendingRoundWinVariant = PickNoRepeatVariant(1, WinF->Spec.Id, LoseF->Spec.Id, AshDialogue::NumRoundWinVariants);
			const FString Key = AshDialogue::RoundWinVoiceKey(WinF->Spec.Id, LoseF->Spec.Id, PendingRoundWinVariant);
			const float LineDur = AshAudio::GetDurationSeconds(*Key);
			const int32 DelayFrames = FMath::Clamp(AnnouncerDur > 0.1f ? FMath::CeilToInt((AnnouncerDur + 0.08f) * 60.f) : 44, 34, 72);
			PendingRoundWinSide = RoundWinSide;
			PendingRoundWinDelayFrames = DelayFrames;
			return FMath::Max(135, DelayFrames + FMath::CeilToInt((FMath::Max(LineDur, 1.8f) + 0.45f) * 60.f));
		};

		if (FighterP1->CurrentHP <= 0 || FighterP2->CurrentHP <= 0)
		{
			int32 RoundWinSide = -1;
			if (FighterP2->CurrentHP <= 0 && FighterP1->CurrentHP > 0)
			{
				++FighterP1->RoundsWon;
				RoundWinSide = 0;
				RoundBannerText = FString::Printf(TEXT("SLASH!!  %s WINS!"), *FighterP1->Spec.DisplayName.ToUpper());
			}
			else if (FighterP1->CurrentHP <= 0 && FighterP2->CurrentHP > 0)
			{
				++FighterP2->RoundsWon;
				RoundWinSide = 1;
				RoundBannerText = FString::Printf(TEXT("SLASH!!  %s WINS!"), *FighterP2->Spec.DisplayName.ToUpper());
			}
			else
			{
				RoundBannerText = TEXT("DOUBLE KO!!");
			}
			++CurrentRoundNumber;
			bRoundClosing = true;
			RoundIntroPhase = ERoundIntroPhase::None;
			ActionBannerTailFrames = 0;
			AshAudio::Play(this, TEXT("vo_ko"), 0.96f);
			RoundTransitionFrames = ScheduleMidMatchRoundWinVoice(RoundWinSide, AshAudio::GetDurationSeconds(TEXT("vo_ko")));
		}
		else if (!Settings.IsTimerInfinite() && --RoundFramesRemaining <= 0)
		{
			const float Pct1 = float(FighterP1->CurrentHP) / float(FighterP1->Spec.MaxHP);
			const float Pct2 = float(FighterP2->CurrentHP) / float(FighterP2->Spec.MaxHP);
			const int32 RoundWinSide = (Pct1 >= Pct2) ? 0 : 1;
			if (RoundWinSide == 0) ++FighterP1->RoundsWon;
			else ++FighterP2->RoundsWon;
			RoundBannerText = TEXT("TIME OVER!!");
			++CurrentRoundNumber;
			bRoundClosing = true;
			RoundIntroPhase = ERoundIntroPhase::None;
			ActionBannerTailFrames = 0;
			AshAudio::Play(this, TEXT("vo_timeover"), 0.96f);
			RoundTransitionFrames = ScheduleMidMatchRoundWinVoice(RoundWinSide, AshAudio::GetDurationSeconds(TEXT("vo_timeover")));
		}
	}
}

void ADreamAshGameMode::UpdateDynamicFightingCamera(float DeltaSeconds)
{
	if (!StageCamera || !FighterP1 || !FighterP2)
	{
		return;
	}

	int32 W=0,H=0;
	if (auto* PC=UGameplayStatics::GetPlayerController(this,0)) PC->GetViewportSize(W,H);
	const double Aspect = H > 0 && W > 0 ? double(W)/H : 16./9.;
	if (!bCombatCameraInitialized)
	{
		CombatCameraTrack = StageCamera->GetActorLocation();
		bCombatCameraInitialized = true;
	}
	const FVector Target = AshArena::Camera(CombatCameraTrack, FighterP1->PosXZ, FighterP2->PosXZ, Aspect, DeltaSeconds, SuperFlashFramesRemaining > 0);
	CombatCameraTrack = Target;

	// Frame the combatants without time-based drift. Impact shake is transient.
	const FVector FramedCam=Target;
	const FVector FocalAim(Target.X,0.,Target.Z);
	const double Shake = CameraShakeMagnitude * 2.5;
	const FVector Loc = FramedCam + FVector(Shake * FMath::Sin(BattleRealTime * 134.), 0, Shake * FMath::Cos(BattleRealTime * 105.));
	StageCamera->SetActorLocationAndRotation(Loc, (FocalAim - FramedCam).Rotation());
	if (Panorama)
	{
		const double Width=2.*Target.Y*FMath::Tan(FMath::DegreesToRadians(27.));
		const double Depth=(Target.Y+240.)/Target.Y;
		const double Height=Width/Aspect;
		const double Zoom=FMath::Max(1.06,Aspect/2.48);
		const double Scale=Height*Zoom*Depth/793.;
		// Artwork horizon is y=590. Register the playable plane at 83.6% of the image.
		const double Pan=FMath::Clamp(Target.X/1020.,-1.,1.)*(1983.*Scale-Width*Depth)*.48;
		Panorama->SetActorScale3D(FVector(Scale,1.,Scale));
		Panorama->SetActorLocation(FVector(Target.X-Pan,-240.,Scale*793.*.316-Target.Z*240./Target.Y));
	}
	if (ShadowActors.Num() >= 6)
	{
		static const TCHAR* Names[]={TEXT("doll"),TEXT("man"),TEXT("blob")};
		constexpr auto Heights=AshPuppet::Canvas;
		for (int i=0;i<2;++i)
		{
			auto* F = i ? FighterP2.Get() : FighterP1.Get();
			for(int j=0;j<3;++j)
			{
				auto* Puppet=ShadowActors[i*3+j].Get();
				if (!Puppet) continue;
				// The planted double is purely visual. It has no pushbox or projectile contacts.
				if(j==0 && F->Spec.Id==EDreamAshCharacterId::Yuriho && (F->ShadowLive || F->ShadowCharge) && F->State!=EFighterState::KO)
				{
					const bool Aiming=F->ShadowCharge>0;
					const FVector2D Spot=Aiming?F->ShadowAim:F->ShadowPos;
					const auto* Rival=i?FighterP1.Get():FighterP2.Get();
					const int Sign=Rival && Rival->PosXZ.X<Spot.X?-1:1;
					const int Beat=F->AnimationTick();
					auto* Cache=UDreamAshSpriteCache::Get(this);
					auto* Render=Puppet->GetRenderComponent();
					Render->SetSprite(Cache->GetCharacterFrameSprite(TEXT("yuriho"),Spot.Y>0?TEXT("jump"):TEXT("idle"),Spot.Y>0?3:Beat%120));
					const float Pulse=.5f+.5f*FMath::Cos(Beat*.109f);
					const float Alpha=Aiming?.29f:.51f+.12f*Pulse;
					Render->SetSpriteColor(i?FLinearColor(.97f,.09f,.28f,Alpha):FLinearColor(.045f,.65f,1.f,Alpha));
					const double ShadowHeight=768./Cache->GetCharacterPixelsPerUU(TEXT("yuriho"),768);
					Puppet->SetActorScale3D(FVector(Sign,1,1));
					Puppet->SetActorRotation(FRotator::ZeroRotator);
					Puppet->SetActorLocation(FVector(Spot.X,-7,Spot.Y+ShadowHeight*(AshFighterArt::FloorFraction-.5)));
					Puppet->SetActorHiddenInGame(false);
					continue;
				}
				const auto& D=F->Dolls[j];
				const bool Active=F->Spec.Id==EDreamAshCharacterId::Ludora && (D.HP>0 || D.Fade>0) && F->State!=EFighterState::KO;
				Puppet->SetActorHiddenInGame(!Active);
				if(!Active) continue;
				int Frame=D.Pos.Y>0 && D.HP>0 ? 3:D.Form();
				if(D.Tick>=0)
				{
					const auto& M=F->Spec.ShadowMoves.FindChecked(D.Command);
					const int Windup=AshPuppet::At(j,4);
					if(D.Command=="5H")
					{
						// Carry the open hand through the gaps. The middle swing
						// passes low. Only StrikeIndex opens the damage windows.
						const int First=AshPuppet::TalonStart(0);
						const int End=AshPuppet::TalonEnd(2);
						if(D.Tick>=First && D.Tick<End+2)
							Frame=D.Tick>=AshPuppet::TalonStart(1)-2 && D.Tick<AshPuppet::TalonStart(2)-2?2:1;
					}
					else if(D.Tick>=M.StartupFrames-Windup && D.Tick<AshPuppet::EndOfStrike(M)+Windup)
						Frame=D.Command=="2H" || D.Pos.Y>0 ? 3 : (D.Command=="6M" || D.Command=="6H" || D.Command=="6L"?2:1);
				}
				auto* Cache=UDreamAshSpriteCache::Get(this);
				auto* Image=Cache->GetUITexture(FString::Printf(TEXT("%s%d.png"),Names[j],Frame));
				if(!Image) continue;
				auto* Render=Puppet->GetRenderComponent();
				Render->SetSprite(Cache->StageLayer(Image));
				const float Gleam=D.HP>0 ? FMath::Max(0.f,1-D.Life/20.f):FMath::Max(0.f,(D.Fade-25)/7.f);
				Render->SetSpriteColor(FLinearColor(1.34f+Gleam*2.4f,1.32f,1.52f+Gleam*4,.98f*D.Opacity()));
				static constexpr float Ritual[]={164,239,315};
				static constexpr float Period[]={132,168,108};
				const float Span=(Frame>=4?Ritual[j]:Heights[j])*AshFighterArt::Scale;
				const float Scl=Span/Image->GetSizeX();
				const float Foot=(Frame>=4?.48125f:.5f)*Span;
				const float Air=Frame==0 && D.Tick<0 ? FMath::SmoothStep(16.f,32.f,float(D.Life)):0.f;
				const float Phase=UE_TWO_PI*D.Life/Period[j]+j*2.1f;
				const float Inhale=Air*(FMath::Sin(Phase)-.13f*FMath::Cos(Phase*2));
				const float Rise=1.f+Inhale*(j==2?.021f:.011f);
				const float Lean=Air*(j==2?1.1f:.48f)*FMath::Sin(Phase-.5f)*D.Face;
				Puppet->SetActorScale3D(FVector(Scl*D.Face*(1+.004*Inhale),1,Scl*Rise));
				Puppet->SetActorRotation(FRotator(Lean,0,0));
				Puppet->SetActorLocation(FVector(D.Pos.X+FMath::Sin(FMath::DegreesToRadians(Lean))*Foot*Rise,-6-j,D.Pos.Y+Foot*Rise));
			}
		}
	}
	for (int i=0;i<ContactShadows.Num();++i)
	{
		auto* F = i ? FighterP2.Get() : FighterP1.Get();
		auto* S = ContactShadows[i].Get();
		if (!S || !F) continue;
		const double Size=AshFighterArt::Scale*(1.-FMath::Clamp(F->PosXZ.Y/800.,0.,.6));
		S->GetRenderComponent()->SetSpriteColor(FLinearColor(.012f,.006f,.02f,.9f));
		S->SetActorLocation(FVector(F->PosXZ.X,-2,2));
		S->SetActorScale3D(FVector(Size*190./256.,1.,Size*27./128.));
	}
	if (Stage3D)
	{
		Stage3D->UpdateFrame(FramedCam, FighterP1.Get(), FighterP2.Get());
	}
}

// ============================================================================================
//  Automated UI test harness (drives the real input pipeline and captures screenshots)
// ============================================================================================

void ADreamAshGameMode::RequestUITestShot(const FString& FileName)
{
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("UIShots");
	IFileManager::Get().MakeDirectory(*Dir, true);
	FScreenshotRequest::RequestScreenshot(Dir / FileName, false, false);
	UITestShotRequested = true;
	UITestShotCooldown = 0.45f;
	++UITestShotCount;
}

void ADreamAshGameMode::TickUITest(float DeltaSeconds, APlayerController* PC)
{
	if (!bUITestActive)
	{
		return;
	}

	// Clear the one-frame keyboard injection after PollDevices consumed it this frame.
	if (UITestInjectActive)
	{
		UITestInjectKbBits = 0;
		UITestInjectActive = false;
	}

	// Hold the script until the requested screenshot has been written.
	if (UITestShotRequested)
	{
		if (FScreenshotRequest::IsScreenshotRequested())
		{
			return;
		}
		UITestShotRequested = false;
	}
	if (UITestShotCooldown > 0.f)
	{
		UITestShotCooldown -= DeltaSeconds;
		return;
	}

	UITestStepTime += DeltaSeconds;
	const float T = UITestStepTime;

	auto InjectKb = [this](uint32 Bits)
	{
		// One press per step per button, no matter how many frames a timing window spans
		if (UITestKbMaskUsed & Bits)
		{
			return;
		}
		UITestKbMaskUsed |= Bits;
		UITestInjectKbBits = Bits;
		UITestInjectActive = true;
	};
	auto SimPad = [this](uint32 Bits)
	{
		if (Devices.IsValidIndex(UITestSimPad))
		{
			Devices[UITestSimPad].Held = Bits;
		}
	};
	auto Next = [this]()
	{
		++UITestStep;
		UITestStepTime = 0.f;
		UITestKbMaskUsed = 0;
	};
	auto ShotNext = [this](const TCHAR* Name)
	{
		RequestUITestShot(Name);
		++UITestStep;
		UITestStepTime = 0.f;
		UITestKbMaskUsed = 0;
	};
	auto Finish = [this, PC]()
	{
		UE_LOG(LogTemp, Display, TEXT("DreamAsh UITest: COMPLETE script=%s shots=%d"), *UITestScript, UITestShotCount);
		bUITestActive = false;
		UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
	};

	if (UITestScript==TEXT("viardic"))
	{
		if(UITestStep==0 && T>.45f)
		{
			SelectedChar[0]=EDreamAshCharacterId::Viardic;
			SelectedChar[1]=EDreamAshCharacterId::Carmilla;
			EnterCharacterSelect();
			Next();
		}
		else if(UITestStep==1 && T>1.1f)ShotNext(TEXT("ViardicSelect.png"));
		else if(UITestStep==2 && T>.25f)Finish();
		return;
	}
	if (UITestPhase >= 1)
	{
		// Post-reload check: battle -> OpenLevel must land cleanly back on the main menu,
		// then exit must go through the quit confirmation dialog (cancel first, then confirm).
		switch (UITestStep)
		{
		case 0:
			if (T >= 1.1f)
			{
				UE_LOG(LogTemp, Display, TEXT("DreamAsh UITest: phase1 state=%d (expect 0 MainMenu) devices=%d"), (int32)AppState, Devices.Num());
				ShotNext(TEXT("19_main_menu_after_battle.png"));
			}
			break;
		case 1: // Down skips Play Online -> Settings -> Exit
			if (T < 0.06f) { InjectKb(DBtn_Down); }
			if (T > 0.24f && T < 0.30f) { UITestKbMaskUsed = 0; InjectKb(DBtn_Down); }
			if (T >= 0.65f) { ShotNext(TEXT("20_main_menu_exit_highlighted.png")); }
			break;
		case 2: // Enter on EXIT opens the confirmation dialog instead of quitting
			if (T < 0.06f) { InjectKb(DBtn_Confirm); }
			if (T >= 0.80f)
			{
				UE_LOG(LogTemp, Display, TEXT("DreamAsh UITest: exit confirm state=%d (expect 1 ConfirmQuit) index=%d (expect 0 Cancel)"), (int32)AppState, QuitConfirmIndex);
				ShotNext(TEXT("21_quit_confirm_dialog.png"));
			}
			break;
		case 3: // Right moves the highlight to QUIT
			if (T < 0.06f) { InjectKb(DBtn_Right); }
			if (T >= 0.55f) { ShotNext(TEXT("22_quit_confirm_quit_selected.png")); }
			break;
		case 4: // Esc/B cancels: returns to the main menu without quitting
			if (T < 0.06f) { InjectKb(DBtn_Back); }
			if (T >= 0.50f)
			{
				UE_LOG(LogTemp, Display, TEXT("DreamAsh UITest: cancel from confirm state=%d (expect 0 MainMenu)"), (int32)AppState);
				ShotNext(TEXT("23_main_menu_after_cancel.png"));
			}
			break;
		case 5: // EXIT is still highlighted; Enter reopens the dialog with Cancel pre-selected
			if (T < 0.06f) { InjectKb(DBtn_Confirm); }
			if (T >= 0.70f)
			{
				UE_LOG(LogTemp, Display, TEXT("DreamAsh UITest: reopen confirm state=%d (expect 1 ConfirmQuit) index=%d (expect 0)"), (int32)AppState, QuitConfirmIndex);
				Next();
			}
			break;
		case 6: // Right -> QUIT, then Confirm -> the game should exit here
			if (T > 0.10f && T < 0.20f) { InjectKb(DBtn_Right); }
			if (T > 0.45f && T < 0.50f)
			{
				UE_LOG(LogTemp, Display, TEXT("DreamAsh UITest: confirming QUIT index=%d (expect 1)"), QuitConfirmIndex);
				InjectKb(DBtn_Confirm);
			}
			if (T >= 1.2f)
			{
				UE_LOG(LogTemp, Error, TEXT("DreamAsh UITest: confirm QUIT did not exit the game (state=%d)"), (int32)AppState);
				Finish();
			}
			break;
		default:
			Finish();
			break;
		}
		return;
	}

	if (UITestScript == TEXT("human2"))
	{
		switch (UITestStep)
		{
		case 0: // Main menu -> Play Local
			if (T < 0.06f) { InjectKb(DBtn_Confirm); }
			if (T >= 0.80f) { Next(); }
			break;
		case 1: // Lobby: simulated pad connects; keyboard -> P1, pad -> P2
			if (UITestSimPad < 0) { UITestSimPad = AddSimulatedGamepad(TEXT("Arcade Stick")); }
			if (T > 0.20f && T < 0.26f) { InjectKb(DBtn_Left); }
			if (T > 0.40f && T < 0.52f) { SimPad(DBtn_Right); }
			if (T > 0.64f && T < 0.68f) { SimPad(0); }
			if (T >= 2.55f) { ShotNext(TEXT("h2_01_lobby_two_humans.png")); }
			break;
		case 2: // Pad A -> Character Select (two humans)
			if (T < 0.08f) { SimPad(DBtn_Confirm); }
			if (T > 0.20f && T < 0.24f) { SimPad(0); }
			if (T >= 1.05f) { ShotNext(TEXT("h2_02_select_two_humans.png")); }
			break;
		case 3: // P1 (keyboard) picks Reiju and locks; P2 (pad) picks Aegis-09 and locks
			if (T > 0.05f && T < 0.11f) { InjectKb(DBtn_Right); }
			if (T > 0.25f && T < 0.31f) { InjectKb(DBtn_Confirm); }
			if (T > 0.55f && T < 0.66f) { SimPad(DBtn_Right); }
			if (T > 0.78f && T < 0.82f) { SimPad(0); }
			if (T > 0.95f && T < 1.06f) { SimPad(DBtn_Confirm); }
			if (T > 1.18f && T < 1.22f) { SimPad(0); }
			if (T >= 1.24f) { ShotNext(TEXT("h2_03_select_both_locked_flash.png")); }
			break;
		case 4: // Locked poses on both sides
			if (T >= 0.70f) { ShotNext(TEXT("h2_04_select_locked_poses.png")); }
			break;
		case 5: // Battle start
			if (AppState == EDreamAshAppState::Battle && BattleFadeIn <= 0.01f) { ShotNext(TEXT("h2_05_battle_start.png")); }
			break;
		case 6: // Both humans move in and attack
			if (T < 0.05f) { bTestP1Override = true; TestP1DirX = 1; TestP1DirZ = 0; TestP1Buttons = 0; }
			if (T > 0.55f && T < 0.70f) { TestP1Buttons = BTN_Heavy; }
			if (T > 0.70f) { TestP1Buttons = 0; }
			if (T > 0.10f && T < 0.85f) { SimPad(DBtn_Left); }
			if (T > 0.85f && T < 0.95f) { SimPad(0); }
			if (T > 0.92f && T < 1.05f) { SimPad(DBtn_FaceLeft); }
			if (T > 1.07f && T < 1.10f) { SimPad(0); }
			if (T >= 1.32f) { ShotNext(TEXT("h2_06_battle_two_humans.png")); }
			break;
		case 7:
			UE_LOG(LogTemp, Display, TEXT("DreamAsh UITest: human2 end P2Mode=%d P1HP=%d P2HP=%d P1=(%.0f,%.0f) P2=(%.0f,%.0f)"),
				(int32)P2Mode,
				FighterP1 ? FighterP1->CurrentHP : -1, FighterP2 ? FighterP2->CurrentHP : -1,
				FighterP1 ? FighterP1->PosXZ.X : 0.f, FighterP1 ? FighterP1->PosXZ.Y : 0.f,
				FighterP2 ? FighterP2->PosXZ.X : 0.f, FighterP2 ? FighterP2->PosXZ.Y : 0.f);
			Finish();
			break;
		default:
			Finish();
			break;
		}
		return;
	}

	if (UITestScript == TEXT("menus"))
	{
		// Captures all 6 front-end menus in sequence for visual inspection.
		switch (UITestStep)
		{
		case 0: // Main Menu
			if (T >= 0.70f) { ShotNext(TEXT("mn_01_main_menu.png")); }
			break;
		case 1: // Quit Confirm Modal
			if (T < 0.05f) { RequestExit(); }
			if (T >= 0.50f) { ShotNext(TEXT("mn_02_quit_confirm.png")); }
			break;
		case 2: // Local Lobby (1P + simulated pad + CPU Battle selected)
			if (T < 0.05f)
			{
				EnterLobby();
				if (UITestSimPad < 0) { UITestSimPad = AddSimulatedGamepad(TEXT("Arcade Stick")); }
				SetDeviceSlot(0, 1);
				LobbyBehavior = EDreamAshLobbyBehavior::CpuBattle;
			}
			if (T >= 0.65f) { ShotNext(TEXT("mn_03_lobby_1p.png")); }
			break;
		case 3: // Local Lobby (2P Local Versus banner)
			if (T < 0.05f && Devices.IsValidIndex(UITestSimPad))
			{
				SetDeviceSlot(UITestSimPad, 2);
			}
			if (T >= 0.55f) { ShotNext(TEXT("mn_04_lobby_2p.png")); }
			break;
		case 4: // Character Select (idle P1 Carmilla vs P2 Reiju)
			if (T < 0.05f)
			{
				EnterCharacterSelect();
				SelIndex[0] = 0; // Carmilla
				SelIndex[1] = 1; // Reiju
			}
			if (T >= 0.70f) { ShotNext(TEXT("mn_05_charselect_idle.png")); }
			break;
		case 5: // Character Select (P1 locked in Ludora, P2 locked in Reiju)
			if (T < 0.05f)
			{
				SelIndex[0] = 3; // Ludora
				SelIndex[1] = 1; // Reiju
				LockSelectSide(0);
				LockSelectSide(1);
			}
			if (T >= 0.65f) { ShotNext(TEXT("mn_06_charselect_locked.png")); }
			break;
		case 6: // Loading / VS Matchup Screen
			if (AppState == EDreamAshAppState::Loading && LoadingElapsed >= 0.75f)
			{
				ShotNext(TEXT("mn_07_loading_vs.png"));
			}
			break;
		case 7: // Match Results Winner Screen
			if (AppState != EDreamAshAppState::MatchResults)
			{
				SelectedChar[0] = EDreamAshCharacterId::Reiju;
				SelectedChar[1] = EDreamAshCharacterId::Carmilla;
				HomeStage = 1;
				bSelP2Human = false;
				EnterMatchResults(0);
				MatchFinalScore[0] = 2;
				MatchFinalScore[1] = 1;
			}
			else if (StateTime >= 0.70f)
			{
				ShotNext(TEXT("mn_08_match_results.png"));
			}
			break;
		case 8: // Settings: Game Settings tab
			if (AppState != EDreamAshAppState::Settings)
			{
				OpenSettings(EDreamAshAppState::MainMenu);
				SettingsTab = 0;
				SettingsRowIndex = 2;
			}
			else if (StateTime >= 0.55f)
			{
				ShotNext(TEXT("mn_09_settings_general.png"));
			}
			break;
		case 9: // Settings: Keybindings Keyboard tab
			if (SettingsTab != 1 || KeybindDeviceTab != 0)
			{
				SettingsTab = 1;
				KeybindDeviceTab = 0;
				KeybindRowIndex = 4;
			}
			if (T >= 0.45f)
			{
				ShotNext(TEXT("mn_10_settings_keybinds_kb.png"));
			}
			break;
		case 10: // Settings: Keybindings Controller tab
			if (KeybindDeviceTab != 1)
			{
				KeybindDeviceTab = 1;
				KeybindRowIndex = 2;
			}
			if (T >= 0.45f)
			{
				ShotNext(TEXT("mn_11_settings_keybinds_pad.png"));
			}
			break;
		case 11: // Local Versus Battle Pause Overlay
			if (AppState != EDreamAshAppState::Battle || bTrainingMode)
			{
				bSelP2Human = false;
				LobbyBehavior = EDreamAshLobbyBehavior::CpuBattle;
				SelectedChar[0] = EDreamAshCharacterId::Reiju;
				SelectedChar[1] = EDreamAshCharacterId::Carmilla;
				EnterBattle();
				BattleFadeIn = 0.f;
				RoundTransitionFrames = 0;
				RoundIntroPhase = ERoundIntroPhase::None;
				RoundBannerText.Empty();
				ClearDialogueSubtitle();
				OpenBattlePause();
			}
			else if (PauseStateTime >= 0.45f)
			{
				ShotNext(TEXT("mn_12_pause_versus.png"));
			}
			break;
		case 12: // Training Lab Pause Overlay (with extra lab options!)
			if (!bTrainingMode)
			{
				bSelP2Human = false;
				LobbyBehavior = EDreamAshLobbyBehavior::TrainingDummy;
				SelectedChar[0] = EDreamAshCharacterId::Reiju;
				SelectedChar[1] = EDreamAshCharacterId::Mule;
				EnterBattle();
				BattleFadeIn = 0.f;
				RoundTransitionFrames = 0;
				RoundIntroPhase = ERoundIntroPhase::None;
				RoundBannerText.Empty();
				ClearDialogueSubtitle();
				SetTrainingDummyBehaviorIndex(1); // Stand Guard
				bShowHitboxDebug = true;
				OpenBattlePause();
				PauseMenuIndex = 2;
			}
			else if (PauseStateTime >= 0.45f)
			{
				ShotNext(TEXT("mn_13_pause_training.png"));
			}
			break;
		default:
			Finish();
			break;
		}
		return;
	}

	if (UITestScript == TEXT("matchflow"))
	{
		switch (UITestStep)
		{
		case 0: // Start a real local 1P vs CPU match immediately
			SetDeviceSlot(0, 1);
			SelectedChar[0] = EDreamAshCharacterId::Reiju;
			SelectedChar[1] = EDreamAshCharacterId::Carmilla;
			bSelP2Human = false;
			LobbyBehavior = EDreamAshLobbyBehavior::CpuBattle;
			EnterBattle();
			BattleFadeIn = 0.f;
			Next();
			break;
		case 1: // Capture P1 Opening Banter (Reiju vs Carmilla)
			if (RoundIntroPhase == ERoundIntroPhase::IntroBanterP1 && RoundIntroPhaseFrame >= 24)
			{
				ShotNext(TEXT("mf_00a_intro_p1.png"));
			}
			break;
		case 2: // Capture P2 Opening Banter Reply (Carmilla vs Reiju)
			if (RoundIntroPhase == ERoundIntroPhase::IntroBanterP2 && RoundIntroPhaseFrame >= 24)
			{
				ShotNext(TEXT("mf_00b_intro_p2.png"));
			}
			break;
		case 3: // Capture "TIME..."
			if (RoundIntroPhase == ERoundIntroPhase::Time && RoundIntroPhaseFrame >= 24)
			{
				ShotNext(TEXT("mf_01_intro_time.png"));
			}
			break;
		case 4: // Capture "THE TIME HAS COME..."
			if (RoundIntroPhase == ERoundIntroPhase::TimeHasCome && RoundIntroPhaseFrame >= 36)
			{
				ShotNext(TEXT("mf_02_intro_timecome.png"));
			}
			break;
		case 5: // Capture "ROUND ONE"
			if (RoundIntroPhase == ERoundIntroPhase::RoundCall && RoundIntroPhaseFrame >= 24)
			{
				ShotNext(TEXT("mf_03_intro_round1.png"));
			}
			break;
		case 6: // Capture "ACTION!"
			if (RoundIntroPhase == ERoundIntroPhase::Action && RoundIntroPhaseFrame >= 6)
			{
				ShotNext(TEXT("mf_04_intro_action.png"));
			}
			break;
		case 7: // Wait until gameplay unlocks, then trigger P1 Round 1 KO
			if (RoundTransitionFrames <= 0 && ActionBannerTailFrames <= 0 && FighterP2)
			{
				FighterP2->CurrentHP = 0;
				Next();
			}
			break;
		case 8: // Capture Round 1 Finish quote (different from 2-round Match Victory!)
			if (!DialogueSubtitleText.IsEmpty() && DialogueAge >= 0.25f)
			{
				ShotNext(TEXT("mf_04b_round1_finish_quote.png"));
			}
			break;
		case 9: // Capture "ROUND TWO"
			if (RoundIntroPhase == ERoundIntroPhase::RoundCall && CurrentRoundNumber == 2 && RoundIntroPhaseFrame >= 24)
			{
				ShotNext(TEXT("mf_05_round2.png"));
			}
			break;
		case 10: // Wait until Round 2 unlocks, then trigger P2 Round 2 KO -> 1-1
			if (CurrentRoundNumber == 2 && RoundTransitionFrames <= 0 && FighterP1)
			{
				FighterP1->CurrentHP = 0;
				Next();
			}
			break;
		case 11: // Capture "FINAL ROUND"
			if (RoundIntroPhase == ERoundIntroPhase::RoundCall && bIntroFinalRound && RoundIntroPhaseFrame >= 24)
			{
				ShotNext(TEXT("mf_06_final_round.png"));
			}
			break;
		case 12: // Wait until Final Round unlocks, then P1 wins 2-1 -> MatchResults
			if (CurrentRoundNumber == 3 && RoundTransitionFrames <= 0 && FighterP2)
			{
				FighterP2->CurrentHP = 0;
				Next();
			}
			break;
		case 13: // Capture Match Results screen (with 2-Round Victory Quote!)
			if (AppState == EDreamAshAppState::MatchResults && StateTime >= 0.70f)
			{
				UE_LOG(LogTemp, Display, TEXT("DreamAsh UITest: matchflow results winner=%d score=%d-%d quote=%s"),
					MatchWinnerSide, MatchFinalScore[0], MatchFinalScore[1], *MatchWinQuoteText);
				ShotNext(TEXT("mf_07_match_results.png"));
			}
			break;
		case 14: // Highlight Character Select, capture, then test Rematch -> back in Battle Round 1
			if (T < 0.06f) { InjectKb(DBtn_Down); }
			if (T >= 0.45f) { ShotNext(TEXT("mf_08_results_charselect_hl.png")); }
			break;
		case 15: // Move up to Rematch and Confirm
			if (T < 0.06f) { InjectKb(DBtn_Up); }
			if (T > 0.30f && T < 0.36f) { InjectKb(DBtn_Confirm); }
			if (AppState == EDreamAshAppState::Battle && RoundIntroPhase == ERoundIntroPhase::IntroBanterP1 && RoundIntroPhaseFrame >= 18)
			{
				UE_LOG(LogTemp, Display, TEXT("DreamAsh UITest: matchflow rematch OK round=%d phase=%d"), CurrentRoundNumber, (int32)RoundIntroPhase);
				ShotNext(TEXT("mf_09_rematch_started.png"));
			}
			break;
		case 16: // Jump straight back to Results and test Character Select option
			EnterMatchResults(0);
			Next();
			break;
		case 17:
			if (StateTime >= 0.42f && T < 0.50f) { InjectKb(DBtn_Down); }
			if (StateTime >= 0.65f && T < 0.75f) { InjectKb(DBtn_Confirm); }
			if (AppState == EDreamAshAppState::CharacterSelect && StateTime >= 0.50f)
			{
				UE_LOG(LogTemp, Display, TEXT("DreamAsh UITest: matchflow charselect OK"));
				ShotNext(TEXT("mf_10_back_to_charselect.png"));
			}
			break;
		default:
			Finish();
			break;
		}
		return;
	}

	if (UITestScript == TEXT("cpu"))
	{
		switch (UITestStep)
		{
		case 0: // Main menu -> Play Local
			if (T < 0.06f) { InjectKb(DBtn_Confirm); }
			if (T >= 0.75f) { Next(); }
			break;
		case 1: // Keyboard -> P1; bot stays on default CPU Mock Battle
			if (T > 0.15f && T < 0.21f) { InjectKb(DBtn_Left); }
			if (T >= 2.35f) { ShotNext(TEXT("cpu_01_lobby_cpu_selected.png")); }
			break;
		case 2: // Continue -> Character Select
			if (T < 0.06f) { InjectKb(DBtn_Confirm); }
			if (T >= 0.95f) { ShotNext(TEXT("cpu_02_select_p1_cursor.png")); }
			break;
		case 3: // P1 locks Carmilla, then picks the CPU opponent (Reiju)
			if (T < 0.06f) { InjectKb(DBtn_Confirm); }
			if (T >= 0.55f) { Next(); }
			break;
		case 4:
			if (T < 0.06f) { InjectKb(DBtn_Confirm); }
			if (T >= 0.40f) { ShotNext(TEXT("cpu_03_select_p2_locked_flash.png")); }
			break;
		case 5: // Wait for the fight to actually start
			if (AppState == EDreamAshAppState::Battle && RoundTransitionFrames <= 0) { Next(); }
			break;
		case 6:
			if (T >= 0.5f) { ShotNext(TEXT("cpu_04_battle_fight_round1.png")); }
			break;
		case 7: // Let the CPU AI fight for a bit
			if (T >= 2.4f) { ShotNext(TEXT("cpu_05_battle_ai_cpu.png")); }
			break;
		case 8:
			UE_LOG(LogTemp, Display, TEXT("DreamAsh UITest: cpu end P2Mode=%d P1HP=%d P2HP=%d P1=(%.0f,%.0f) P2=(%.0f,%.0f)"),
				(int32)P2Mode,
				FighterP1 ? FighterP1->CurrentHP : -1, FighterP2 ? FighterP2->CurrentHP : -1,
				FighterP1 ? FighterP1->PosXZ.X : 0.f, FighterP1 ? FighterP1->PosXZ.Y : 0.f,
				FighterP2 ? FighterP2->PosXZ.X : 0.f, FighterP2 ? FighterP2->PosXZ.Y : 0.f);
			Finish();
			break;
		default:
			Finish();
			break;
		}
		return;
	}

	// ---------------- full: menu -> lobby (training) -> select -> loading -> training battle -> reload ----------------
	switch (UITestStep)
	{
	case 0: // settle on main menu
		if (T >= 0.9f) { ShotNext(TEXT("01_main_menu.png")); }
		break;
	case 1: // Down skips the disabled Play Online slot and lands on Exit (disabled slot stays visible)
		if (T < 0.06f) { InjectKb(DBtn_Down); }
		if (T >= 0.55f) { ShotNext(TEXT("02_main_menu_online_disabled.png")); }
		break;
	case 2: // Up skips back over the disabled slot to Play Local
		if (T < 0.06f) { InjectKb(DBtn_Up); }
		if (T >= 0.30f) { Next(); }
		break;
	case 3: // Enter -> Local Lobby
		if (T < 0.06f) { InjectKb(DBtn_Confirm); }
		if (T >= 0.85f) { Next(); }
		break;
	case 4: // Lobby: simulated pad connects; keyboard assigns itself to P1
		if (UITestSimPad < 0) { UITestSimPad = AddSimulatedGamepad(TEXT("Arcade Stick")); }
		if (T > 0.30f && T < 0.36f) { InjectKb(DBtn_Left); }
		if (T >= 2.35f) { ShotNext(TEXT("03_lobby_keyboard_p1_cpu.png")); }
		break;
	case 5: // Q (AltLeft) toggles the P2 bot to Training Dummy
		if (T < 0.06f) { InjectKb(DBtn_AltLeft); }
		if (T >= 0.60f) { ShotNext(TEXT("04_lobby_training_dummy.png")); }
		break;
	case 6: // Simulated pad presses Left: pad claims P1, keyboard swaps out to Open
		if (T < 0.12f) { SimPad(DBtn_Left); }
		if (T > 0.24f && T < 0.27f) { SimPad(0); }
		if (T >= 2.25f) { ShotNext(TEXT("05_lobby_pad_p1_keyboard_open.png")); }
		break;
	case 7: // Pad A -> Character Select
		if (T < 0.10f) { SimPad(DBtn_Confirm); }
		if (T > 0.22f && T < 0.25f) { SimPad(0); }
		if (T >= 1.05f) { ShotNext(TEXT("06_select_p1_carmilla_idle.png")); }
		break;
	case 8: // Pad Right x2 -> highlight Aegis-09
		if (T < 0.10f) { SimPad(DBtn_Right); }
		if (T > 0.22f && T < 0.26f) { SimPad(0); }
		if (T > 0.38f && T < 0.48f) { SimPad(DBtn_Right); }
		if (T > 0.60f && T < 0.64f) { SimPad(0); }
		if (T >= 1.05f) { ShotNext(TEXT("07_select_aegis_highlighted.png")); }
		break;
	case 9: // Pad Left x2 -> back to Carmilla, then A -> lock P1 (capture the flash)
		if (T < 0.10f) { SimPad(DBtn_Left); }
		if (T > 0.22f && T < 0.26f) { SimPad(0); }
		if (T > 0.38f && T < 0.48f) { SimPad(DBtn_Left); }
		if (T > 0.60f && T < 0.64f) { SimPad(0); }
		if (T > 0.80f && T < 0.90f) { SimPad(DBtn_Confirm); }
		if (T > 1.02f && T < 1.05f) { SimPad(0); }
		if (T >= 1.08f) { ShotNext(TEXT("08_select_p1_lock_flash.png")); }
		break;
	case 10: // P1 locked: win animation
		if (T >= 0.80f) { ShotNext(TEXT("09_select_p1_win_pose.png")); }
		break;
	case 11: // Solo human now picks the bot's fighter (P2-side cursor idling on Reiju)
		if (T >= 0.35f) { ShotNext(TEXT("10_select_p2_picking_reiju.png")); }
		break;
	case 12: // Pad A -> lock the opponent (Reiju)
		if (T < 0.06f) { SimPad(DBtn_Confirm); }
		if (T > 0.18f && T < 0.21f) { SimPad(0); }
		if (T >= 0.24f) { ShotNext(TEXT("11_select_p2_lock_flash.png")); }
		break;
	case 13: // Both locked: win poses + "get ready"
		if (T >= 0.60f) { ShotNext(TEXT("12_select_both_locked.png")); }
		break;
	case 14: // Loading screen, early
		if (AppState == EDreamAshAppState::Loading && LoadingElapsed >= 0.80f) { ShotNext(TEXT("13_loading_early.png")); }
		break;
	case 15: // Loading screen, late
		if ((AppState == EDreamAshAppState::Loading && LoadingDisplayProgress >= 0.86f) || AppState == EDreamAshAppState::Battle)
		{
			if (AppState == EDreamAshAppState::Loading) { ShotNext(TEXT("14_loading_late.png")); }
			else { Next(); }
		}
		break;
	case 16: // Battle: banner still visible
		if (AppState == EDreamAshAppState::Battle && BattleFadeIn <= 0.01f && RoundTransitionFrames > 0) { ShotNext(TEXT("15_battle_round_start.png")); }
		break;
	case 17: // Teleport both fighters close so the next heavy connects
		if (T < 0.04f && FighterP1 && FighterP2)
		{
			FighterP1->PosXZ = FVector2D(-70.f, 0.f);
			FighterP2->PosXZ = FVector2D(80.f, 0.f);
			FighterP1->SetActorLocation(FVector(-70.f, 0.f, 148.f));
			FighterP2->SetActorLocation(FVector(80.f, 0.f, 148.f));
		}
		if (T >= 0.55f) { Next(); }
		break;
	case 18: // P1 Heavy on the dummy (capture the hit / combo counter)
		bTestP1Override = true;
		TestP1DirX = 0;
		TestP1DirZ = 0;
		TestP1Buttons = (T < 0.12f) ? BTN_Heavy : 0;
		if (T >= 0.40f) { ShotNext(TEXT("16_training_hit.png")); }
		break;
	case 19: // Dummy HP refills after the combo drops
		TestP1Buttons = 0;
		UE_LOG(LogTemp, Verbose, TEXT("DreamAsh UITest: pre-restore shot P2HP=%d timer=%.2f callout=%.2f"), FighterP2 ? FighterP2->CurrentHP : -1, T, FighterP2 ? FighterP2->CalloutTimer : 0.f);
		if (T >= 1.10f) { ShotNext(TEXT("17_training_hp_restored.png")); }
		break;
	case 20:
		bTestP1Override = false;
		TestP1Buttons = 0;
		UE_LOG(LogTemp, Display, TEXT("DreamAsh UITest: training end bTraining=%d P2Mode=%d P1HP=%d P2HP=%d/%d"),
			bTrainingMode ? 1 : 0, (int32)P2Mode,
			FighterP1 ? FighterP1->CurrentHP : -1,
			FighterP2 ? FighterP2->CurrentHP : -1, FighterP2 ? FighterP2->Spec.MaxHP : -1);
		// Return to the menu through the real reload path, then verify it comes back clean.
		GUITestReloadPhase = 1;
		UGameplayStatics::OpenLevel(this, FName(*GetWorld()->GetOutermost()->GetName()));
		Next();
		break;
	case 21:
	default:
		break;
	}
}

// Reproducible visual regression tour. Only active with -DreamAshCapture.
void ADreamAshGameMode::DriveCapture()
{
	if (!FighterP1 || !FighterP2) return;
	const int32 T=CaptureFrame++;
	bTestP1Override=true;
	TestP1DirX=TestP1DirZ=TestP1Buttons=0;
	auto Place=[&](double X,double Y)
	{
		FighterP1->ResetForNewRound({X,0},1);
		FighterP2->ResetForNewRound({Y,0},-1);
		FighterP1->SuperMeter=10000;
		HitstopFramesRemaining=SuperFlashFramesRemaining=0;
	};
	auto Shot=[&](const TCHAR* Name){if (!bBenchmark && !bReel) RequestUITestShot(FString(Name)+TEXT(".png"));};
	// With both flags, replay the same input trace at wall-clock speed. Do
	// not include synchronous screenshot readback in frame timing.
	auto FinishTiming=[&](const TCHAR* OutputFile)
	{
		if (bBenchmark && FrameTimes.Num())
		{
			const int N=FrameTimes.Num();
			FrameTimes.Sort();
			double Total=0;
			int Slow=0;
			for(double V:FrameTimes){ Total+=V; Slow+=V>20.; }
			FString Stats=FString::Printf(TEXT("Frames %d, measured FPS %.2f, median %.2f ms, p95 %.2f ms, p99 %.2f ms, max %.2f ms, over 20ms %d\n"),
				N,1000.*N/Total,FrameTimes[N/2],FrameTimes[N*95/100],FrameTimes[N*99/100],FrameTimes.Last(),Slow);
			FFileHelper::SaveStringToFile(Stats,*(FPaths::ProjectSavedDir()/OutputFile));
		}
	};
	if (FParse::Param(FCommandLine::Get(), TEXT("DreamAshStageTour")))
	{
		RoundTransitionFrames = 0;
		RoundIntroPhase = ERoundIntroPhase::None;
		ActionBannerTailFrames = 0;
		RoundBannerText.Empty();
		BattleFadeIn = 0.f;
		const int32 TourStepFrames = 36;
		const int32 PreStageIdx = T / TourStepFrames;
		const int32 PreSub = T % TourStepFrames;
		BattleRealTime = (PreStageIdx == 6 && PreSub >= 24) ? 11.5f : 5.0f;
		static const EDreamAshCharacterId TourP1[DreamAshRosterSize] = {
			EDreamAshCharacterId::Carmilla, EDreamAshCharacterId::Reiju, EDreamAshCharacterId::Mule,
			EDreamAshCharacterId::Ludora,   EDreamAshCharacterId::David, EDreamAshCharacterId::Yuriho, EDreamAshCharacterId::Viardic
		};
		static const EDreamAshCharacterId TourP2[DreamAshRosterSize] = {
			EDreamAshCharacterId::Reiju,  EDreamAshCharacterId::Carmilla, EDreamAshCharacterId::Reiju,
			EDreamAshCharacterId::Carmilla, EDreamAshCharacterId::Ludora, EDreamAshCharacterId::David, EDreamAshCharacterId::Carmilla
		};
		static const TCHAR* TourNames[DreamAshRosterSize] = {
			TEXT("stage3d_0_castle"), TEXT("stage3d_1_dojo"), TEXT("stage3d_2_factory"),
			TEXT("stage3d_3_forest"), TEXT("stage3d_4_church"), TEXT("stage3d_5_crossing"), TEXT("stage3d_6_courtyard")
		};
		constexpr int32 StepFrames = 36;
		const int32 StageIdx = T / StepFrames;
		const int32 Sub = T % StepFrames;
		if (StageIdx < DreamAshRosterSize)
		{
			if (Sub == 0)
			{
				for (ADreamAshProjectile* Obj : ActiveProjectiles) if (IsValid(Obj)) Obj->Destroy();
				ActiveProjectiles.Reset();
				FighterP1->SwitchCharacter(TourP1[StageIdx]);
				FighterP2->SwitchCharacter(TourP2[StageIdx]);
				Place(-230.0, 230.0);
				if (StageIdx == 3)
				{
					for (int32 J = 0; J < 3; ++J) FighterP1->Dolls[J].Pos = { -320.0 + J * 150.0, 0.0 };
				}
				HomeStage = StageIdx;
				if (Stage3D) { Stage3D->BuildStage(HomeStage); }
			}
			if (Sub == 18)
			{
				Shot(TourNames[StageIdx]);
			}
			if (StageIdx == 1 && Sub == 22)
			{
				TestP1DirZ = 1; // Jump on Dojo to verify airborne directional shadow projection
			}
			if (StageIdx == 1 && Sub == 32)
			{
				Shot(TEXT("stage3d_1_dojo_air_shadow"));
			}
			if (StageIdx == 6 && Sub == 24)
			{
				// Jump ahead ~6.5s in Ken Burns + fountain cycle so we can compare two distinct frames of the drift & water!
				BattleRealTime += 6.5f;
				if (Stage3D) { Stage3D->AdvanceStageAnimTime(6.5f); }
			}
			if (StageIdx == 6 && Sub == 32)
			{
				Shot(TEXT("stage3d_6_courtyard_kenburns"));
			}
		}
		else if (T >= DreamAshRosterSize * StepFrames + 20 && !FScreenshotRequest::IsScreenshotRequested())
		{
			FPlatformMisc::RequestExit(false);
		}
		return;
	}
	// Reproducible two-route showcase for all fighters with the real input bit.
	if(FParse::Param(FCommandLine::Get(),TEXT("TrickReel")))
	{
		const int U=T-90, Duration=66, Total=2*Duration*DreamAshRosterSize;
		if(U>=0 && U<Total)
		{
			const int Take=U/Duration, Beat=U%Duration;
			if(Beat==0)
			{
				if(!(Take&1))FighterP1->SwitchCharacter(EDreamAshCharacterId(Take/2));
				Place(-64,64);
				TrainingResetDelay=-1;
			}
			if((Take&1) && Beat<10)TestP1DirZ=-1;
			if(Beat==9)TestP1Buttons=BTN_TrickAttack;
			const FString Dir=FPaths::ProjectSavedDir()/TEXT("TrickReel");
			if(U==0)IFileManager::Get().MakeDirectory(*Dir,true);
			FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("frame_%04d.png"),U),false,false);
			UE_LOG(LogTemp,Display,TEXT("TRICK %d %s %s %d %s %d %d %d"),U,*FighterP1->Spec.FolderKey,
				*FighterP1->LastShownAnim,FighterP1->LastShownFrameIdx,*FighterP1->CurrentMoveId.ToString(),
				FighterP1->StateFrame,FighterP2->CurrentHP,int(FighterP2->bForcedDown));
		}
		if(U>Total && !FScreenshotRequest::IsScreenshotRequested())FPlatformMisc::RequestExit(false);
		return;
	}
	if(FParse::Param(FCommandLine::Get(),TEXT("Moonlight")))
	{
		const int U=T-90;
		if(U==-85 || U==406 || U==485)
		{
			if(U<0)FighterP2->SwitchCharacter(EDreamAshCharacterId::Ludora);
			Place(U<0?-230:-74,U<0?230:74);
			TrainingResetDelay=-1;
		}
		if(U==300 || U==321 || U==342 || U==355 || U==416 || U==428 || U==440 || U==497)
			TestP1Buttons=BTN_Light;
		if(U==376 || U==452 || U==513)TestP1Buttons=BTN_Medium;
		if(U==497 || U==513)TestP1DirZ=-1;
		if(U>=0 && U<540)
		{
			const FString Dir=FPaths::ProjectSavedDir()/TEXT("Moonlight");
			if(U==0)IFileManager::Get().MakeDirectory(*Dir,true);
			FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("frame_%04d.png"),U),false,false);
			UE_LOG(LogTemp,Display,TEXT("MOON %d %s %d %s %d"),U,*FighterP1->LastShownAnim,FighterP1->LastShownFrameIdx,*FighterP2->LastShownAnim,FighterP2->LastShownFrameIdx);
		}
		if(U>540 && !FScreenshotRequest::IsScreenshotRequested())FPlatformMisc::RequestExit(false);
		return;
	}
	// Unopposed footwork pass. Real training inputs, no frozen opponent hits.
	if(FParse::Param(FCommandLine::Get(),TEXT("ViardicForms")))
	{
		const int U=T-90;
		if(U==-85 || U==322 || U==526)
		{
			Place(-292,290);
			TrainingResetDelay=-1;
		}
		if(U>=0 && U<39)TestP1DirX=1;
		if(U>=39 && U<88)TestP1DirX=-1;
		if(U==104 || U==106 || U==127 || U==129)TestP1DirX=U<=106?1:-1;
		if(U>=151 && U<178)TestP1DirZ=-1;
		if(U>=151 && U<171)TestP1Buttons=BTN_Special1;
		if(U==187 || U==211 || U==242)
			TestP1Buttons=U==187?BTN_Light:U==211?BTN_Medium:BTN_Heavy;
		if(U==286){TestP1DirX=1;TestP1Buttons=BTN_Medium;}
		if(U==335 || U==365 || U==403)
		{
			TestP1DirZ=-1;TestP1DirX=U==403?1:0;
			TestP1Buttons=U==335?BTN_Medium:BTN_Heavy;
		}
		if(U==446 || U==536){TestP1DirZ=1;}
		if(U==466 || U==558){TestP1DirZ=U==558?-1:0;TestP1Buttons=BTN_Heavy;}
		if(U>=0 && U<614)
		{
			const FString Dir=FPaths::ProjectSavedDir()/TEXT("ViardicForms");
			if(U==0)IFileManager::Get().MakeDirectory(*Dir,true);
			FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("frame_%04d.png"),U),false,false);
		}
		if(U>614 && !FScreenshotRequest::IsScreenshotRequested())FPlatformMisc::RequestExit(false);
		return;
	}
	if(FParse::Param(FCommandLine::Get(),TEXT("ViardicReel")))
	{
		const int U=T-90;
		if(U==-85 || U==226 || U==303 || U==377 || U==443 || U==512 || U==614 || U==720)
		{
			const double Gap=U<0?456:U==720?520:U==614?510:U==512?287:U==443?176:128;
			Place(-Gap*.5,Gap*.5);
			TrainingResetDelay=-1;
			Settings.TrainingMeterMode=0;
		}
		if(U>=120 && U<167)TestP1DirX=1;
		if(U>=167 && U<202)TestP1DirX=-1;
		if(U==203 || U==205)TestP1DirX=1;
		if(U==245 || U==312){TestP1DirZ=U==312?-1:0; TestP1Buttons=BTN_Special1;}
		if(U==387){TestP1DirX=1;TestP1Buttons=BTN_Special2;}
		if(U==408){TestP1DirX=-1;TestP1DirZ=1;TestP1Buttons=BTN_Special2;}
		if(U==449)TestP1Buttons=BTN_Medium;
		if(U==465)TestP1Buttons=BTN_Heavy;
		if(U==518)TestP1Buttons=BTN_Special1|BTN_Special2;
		if(U==620)TestP1Buttons=BTN_AltSuper;
		if(U>=733 && U<=758)TestP1Buttons=BTN_Special1;
		if(U==765 || U==767)TestP1DirX=1;
		if(U==840 || U==930)
		{
			const double Spacing=U==840?229.:109.;
			Place(-Spacing*.5,Spacing*.5);
			TrainingResetDelay=-1;
		}
		if(U==850 || U==940){TestP1DirX=U==850?1:0;TestP1DirZ=1;}
		if(U==868 || U==964){TestP1DirZ=-1;TestP1Buttons=BTN_Heavy;}
		if(U>=0 && U<1020)
		{
			const FString Dir=FPaths::ProjectSavedDir()/TEXT("ViardicReel");
			if(U==0)IFileManager::Get().MakeDirectory(*Dir,true);
			if(!FParse::Param(FCommandLine::Get(),TEXT("ViardicStills")) || U%60==0 || U==140 || U==155 || U==210 || U==458 || U==482 || U==249 || U==318 || U==389 || U==547 || U==668 || U==759 || (U>=868 && U<=907 && U%2==0) || (U>=962 && U<1000 && U%4==0))
				FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("frame_%04d.png"),U),false,false);
			UE_LOG(LogTemp,Display,TEXT("VIARDIC %d %s %d %s %d %d"),U,*FighterP1->LastShownAnim,FighterP1->LastShownFrameIdx,
				*FighterP1->CurrentMoveId.ToString(),FighterP1->CurrentHP,FighterP2->CurrentHP);
		}
		if(U>1020 && !FScreenshotRequest::IsScreenshotRequested())FPlatformMisc::RequestExit(false);
		return;
	}
	if(FParse::Param(FCommandLine::Get(),TEXT("YurihoMotion")))
	{
		const bool AirReel=FParse::Param(FCommandLine::Get(),TEXT("AltAirReel"));
		if(AirReel || FParse::Param(FCommandLine::Get(),TEXT("AltReel")))
		{
			constexpr int Span=120;
			const int U=T-90;
			if(U>=0 && U<Span*DreamAshRosterSize)
			{
				const int ID=U/Span, Beat=U%Span;
				if(Beat==0)
				{
					for(auto& P:ActiveProjectiles) if(IsValid(P))P->Destroy();
					ActiveProjectiles.Reset();
					FighterP1->SwitchCharacter(EDreamAshCharacterId(ID));
					FighterP2->SwitchCharacter(ID==0?EDreamAshCharacterId::Yuriho:EDreamAshCharacterId::Carmilla);
					const double Gap=ID==0?144.:ID==3?273.:ID==2?543.:ID==1?585.:458.;
					Place(-Gap*.5,Gap*.5);
					TrainingResetDelay=-1;
					Settings.TrainingMeterMode=0;
				}
				if(AirReel && Beat==1)TestP1DirZ=1;
				if(Beat==14)TestP1Buttons=BTN_AltSuper;
				const FString Dir=FPaths::ProjectSavedDir()/(AirReel?TEXT("AltAirReel"):TEXT("AltReel"));
				if(U==0)IFileManager::Get().MakeDirectory(*Dir,true);
				FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("frame_%04d.png"),U),false,false);
				if(AirReel && Beat==15)UE_LOG(LogTemp,Display,TEXT("AERIAL %d %d %.2f"),ID,int(FighterP1->ActiveMove.bAirMove),FighterP1->PosXZ.Y);
				UE_LOG(LogTemp,Display,TEXT("ALT %d %s %d %d %d %d %d"),U,*FighterP1->LastShownAnim,
					FighterP1->LastShownFrameIdx,FighterP1->CurrentHP,FighterP2->CurrentHP,FighterP2->ComboCounter,ActiveProjectiles.Num());
			}
			if(U>Span*DreamAshRosterSize && !FScreenshotRequest::IsScreenshotRequested()) FPlatformMisc::RequestExit(false);
			return;
		}
        if(FParse::Param(FCommandLine::Get(),TEXT("YurihoWalk")))
        {
            // Continuous footwork study. Keep visible starts and stops at each
            // end and finish with a reversal and a brief spacing adjustment.
            const int U=T-90;
            if(U==-88)Place(-400,340);
            if(U>=18 && U<80)TestP1DirX=1;
            if(U>=108 && U<180)TestP1DirX=-1;
            if(U>=204 && U<247)TestP1DirX=1;
            if(U>=247 && U<273)TestP1DirX=-1;
            if(U>=294 && U<298)TestP1DirX=1;
            if(U>=0 && U<320)
            {
                const FString Dir=FPaths::ProjectSavedDir()/TEXT("YurihoWalk");
                if(U==0)IFileManager::Get().MakeDirectory(*Dir,true);
                FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("frame_%04d.png"),U),false,false);
                UE_LOG(LogTemp,Display,TEXT("FOOTWORK %d %s %d %.3f %d"),U,
                    *FighterP1->LastShownAnim,FighterP1->LastShownFrameIdx,FighterP1->PosXZ.X,FighterP1->FacingSign);
            }
            if(U>320 && !FScreenshotRequest::IsScreenshotRequested()) FPlatformMisc::RequestExit(false);
            return;
        }
        // Run real inputs and save every simulated 60 Hz frame, including hitstop.
		struct FMove {int Key,X,Z; bool Air=false;};
		static constexpr FMove Moves[]={
			{BTN_Medium,0,0},{BTN_Medium,1,0},{BTN_Heavy,1,-1},{BTN_Medium,0,-1},
			{BTN_Light,0,0},{BTN_Light,1,0},{BTN_Light,0,-1},
			{BTN_Heavy,0,0},{BTN_Heavy,1,0},{BTN_Heavy,0,-1},
			{BTN_Special1,0,0},{BTN_Special1,1,0},{BTN_Special1,0,-1},
			{BTN_Light,0,0,true},{BTN_Medium,0,0,true},{BTN_Heavy,0,0,true},{BTN_Special1,0,0,true}};
		constexpr int Intro=270,Span=54,End=Intro+UE_ARRAY_COUNT(Moves)*Span;
		const bool Proof=FParse::Param(FCommandLine::Get(),TEXT("MirrorProof"));
        const bool Solo=Proof || FParse::Param(FCommandLine::Get(),TEXT("MirrorReview"));
		const int Frame=T-90+(Solo?End+250:0);
		const int Duration=End+396+(Proof?3*146:0);
		if(Frame==0) Place(-156,228);
		if(Frame>=120 && Frame<140)TestP1DirX=1;
		if(Frame>=140 && Frame<166)TestP1DirX=-1;
		if(Frame==170 || Frame==172 || Frame==173)TestP1DirX=1;
		if(Frame>=192 && Frame<195)TestP1DirZ=1;
		auto Clear=[&](double Start,double Rival)
		{
			for(ADreamAshProjectile* P:ActiveProjectiles) if(IsValid(P)) P->Destroy();
			ActiveProjectiles.Reset();
			Place(Start,Rival);
		};
		if(Frame>=Intro && Frame<End)
		{
			const int I=(Frame-Intro)/Span,U=(Frame-Intro)%Span;
			const auto& M=Moves[I];
			if(!U) Clear(-144,222);
			if(M.Z<0 && U>=2 && U<7)TestP1DirZ=-1;
			if(U==7)
			{
				if(M.Air)
				{
					FighterP1->State=EFighterState::Airborne;
					FighterP1->PosXZ.Y=92;
					FighterP1->VelXZ.Y=414;
				}
				TestP1DirX=M.X;TestP1DirZ=M.Z;TestP1Buttons=M.Key;
			}
		}
		if(Frame==End) Clear(-223,75);
		const int Finale=Frame-End;
		if(Finale>=6 && Finale<36){TestP1DirX=1;TestP1Buttons=BTN_Special2;}
		if(Finale==54)TestP1Buttons=BTN_Special2;
		if(Finale==77) Clear(-89,36);
		if(Finale==86)TestP1Buttons=BTN_Medium;
		if(Finale==134)Clear(-89,36);
		if(Finale==144){TestP1DirX=1;TestP1Buttons=BTN_Medium;}
		if(Finale==195)Clear(-89,36);
		if(Finale==204){TestP1DirX=1;TestP1DirZ=-1;TestP1Buttons=BTN_Heavy;}
		if(Finale==250)Clear(-130,55);
		if(Finale==259)TestP1Buttons=BTN_Special1|BTN_Special2;
        if(Proof && Finale>=396)
        {
            // Repeat against empty space, guard, and an incoming Sanguine Arrow.
            const int Phase=(Finale-250)/146, U=(Finale-250)%146;
            if(U==0 && Phase<=3)
            {
                const bool Guard=Phase==2;
                Clear(Guard?-130:-300,Guard?55:300);
                P2Mode=Guard?EP2ControlMode::DummyStandGuard:EP2ControlMode::CPUFighter;
                if(Phase==3)FighterP2->StepFighterFrame(0,0,BTN_Special1,FighterP1);
            }
            if(U==9)TestP1Buttons=BTN_Special1|BTN_Special2;
        }
		if(!bBenchmark && Frame>=(Solo?End+250:0) && Frame<Duration)
		{
			const FString D=FPaths::ProjectSavedDir()/(Proof?TEXT("MirrorProof"):Solo?TEXT("MirrorReview"):TEXT("ShinobiReview"));
			if(!Recorded)IFileManager::Get().MakeDirectory(*D,true);
			FScreenshotRequest::RequestScreenshot(D/FString::Printf(TEXT("frame_%04d.png"),Recorded++),false,false);
			UE_LOG(LogTemp,Display,TEXT("SHINOBI %d %s %d %s %d X%.1f Y%.1f HP%d"),Frame,
				*FighterP1->LastShownAnim,FighterP1->LastShownFrameIdx,*FighterP1->CurrentMoveId.ToString(),FighterP1->StateFrame,
				FighterP1->PosXZ.X,FighterP1->PosXZ.Y,FighterP2->CurrentHP);
			if(Proof)UE_LOG(LogTemp,Display,TEXT("FLURRY %d %d %d %d %d"),Frame-End-250,FighterP1->MirrorCuts,FighterP1->MirrorHits,FighterP1->CurrentHP,FighterP2->CurrentHP);
            if(Finale>=259)
				UE_LOG(LogTemp,Display,TEXT("MIRROR %d %d %d %d"),Frame,FighterP1->MirrorAge(),FighterP2->ComboCounter,FighterP2->ComboDamage);
		}
		if(Frame>Duration && !FScreenshotRequest::IsScreenshotRequested())
        {
            FinishTiming(TEXT("YurihoTiming.txt"));
            FPlatformMisc::RequestExit(false);
        }
		return;
	}
	if (bGrapple)
	{
		using Id=EDreamAshCharacterId;
		auto Stage=[&](Id Character,double X,double Y)
		{
			for(ADreamAshProjectile* P:ActiveProjectiles) if(IsValid(P)) P->Destroy();
			ActiveProjectiles.Reset();
			FighterP1->SwitchCharacter(Character);
			FighterP2->SwitchCharacter(Id::Reiju);
			Place(X,Y);
			HomeStage=int(Character);
			if (Stage3D) { Stage3D->BuildStage(HomeStage); }
			if (Panorama)
			{
				auto* Cache=UDreamAshSpriteCache::Get(this);
				Panorama->GetRenderComponent()->SetSprite(Cache->StageLayer(Cache->GetProjectTexture(StagePath(HomeStage))));
			}
		};
		if(bNightfall)
		{
			if(T==0 || T==154 || T==230) Stage(Id::Carmilla,-238,238);
			if(T==80 || T==158 || T==234) TestP1DirZ=1;
			if(T==92 || T==177) { TestP1Buttons=BTN_Special1; TestP1DirZ=T==177?-1:0; }
			if(T==247) {TestP1Buttons=BTN_Special2; TestP1DirZ=-1;}
			if(T==308)
			{
				Stage(Id::Ludora,-300,300);
				for(int J=0;J<3;++J) FighterP1->Dolls[J].Pos={-140.+J*159.,0};
			}
			if(T==474 || T==487 || T==500)
			{
				const int I=(T-474)/13;
				const auto& Doll=FighterP1->Dolls[I];
				auto M=FighterP2->Spec.Moves.FindChecked("5H");
				M.Damage=1600; M.CastSerial=2000+T;
				FighterP1->DamageShadows(M,Doll.Pos+FVector2D(0,50),{1,1});
			}
			if(T==565) TestP1Buttons=BTN_Special2;
			if(T>=78 && T<668 && T%2==0)
			{
				const FString Dir=FPaths::ProjectSavedDir()/TEXT("Nightfall");
				if(!Recorded) IFileManager::Get().MakeDirectory(*Dir,true);
				FScreenshotRequest::RequestScreenshot(Dir/FString::Printf(TEXT("scene_%04d.png"),Recorded++),false,false);
			}
			if(T>=670 && !FScreenshotRequest::IsScreenshotRequested()) FPlatformMisc::RequestExit(false);
			return;
		}
		if(T==0) Stage(Id::Mule,-55,55);
		if(T==95) TestP1Buttons=BTN_Special2;
		if(T==121 || T==123 || T==197 || T==199) TestP1DirX=FighterP1->FacingSign;
		if(T==164) Stage(Id::Mule,-60,60);
		if(T==168)
		{
			FighterP2->PosXZ.Y=112; FighterP2->VelXZ.Y=324; FighterP2->State=EFighterState::Airborne;
			TestP1Buttons=BTN_Heavy; TestP1DirZ=-1;
		}
		if(T==240) Stage(Id::Mule,645,1010);
		if(T>=246 && T<=313) TestP1Buttons=BTN_Special1;
		if(T>=251 && T<261) TestP1DirZ=-1;
		if(T==264) TestP1DirZ=1;
		if(T==316) Stage(Id::Ludora,-185,185);
		if(T>=349 && T<374){TestP1Buttons=BTN_Heavy|BTN_Light;TestP1DirX=1;}
		if(T==407) Stage(Id::Ludora,-129,129);
		if(T==410) TestP1DirZ=1;
		if(T==430) TestP1Buttons=BTN_Special1;
		if(T==488) Stage(Id::David,-57,57);
		if(T==524){TestP1Buttons=BTN_Heavy; TestP1DirX=1; TestP1DirZ=-1;}
		if(T==578) Stage(Id::Carmilla,-145,145);
		if(T>=584 && T<=626) TestP1DirZ=-1;
		if(T==594) TestP1Buttons=BTN_Light;
		if(T==615) TestP1Buttons=BTN_Medium;
		if(T>=80 && T<650 && T%2==0)
		{
			const FString D=FPaths::ProjectSavedDir()/TEXT("Storm");
			if(!Recorded) IFileManager::Get().MakeDirectory(*D,true);
			FScreenshotRequest::RequestScreenshot(D/FString::Printf(TEXT("test_%04d.png"),Recorded++),false,false);
		}
		if(T>=652 && !FScreenshotRequest::IsScreenshotRequested()) FPlatformMisc::RequestExit(false);
		return;
	}
	if (bDanceCapture)
	{
		if(FParse::Param(FCommandLine::Get(),TEXT("DreamAshBlindside")))
		{
			const int Frame=T-90;
			if(Frame==0) Place(-154,154);
			if(Frame==10) TestP1DirX=TestP1DirZ=1;
			if(Frame>=50 && Frame<75){TestP1Buttons=BTN_Heavy; TestP1DirZ=-1;}
			if(Frame>=0 && Frame<108)
			{
				const FString D=FPaths::ProjectSavedDir()/TEXT("LudoraNormals");
				if(!Recorded) IFileManager::Get().MakeDirectory(*D,true);
				FScreenshotRequest::RequestScreenshot(D/FString::Printf(TEXT("cross_%05d.png"),Recorded++),false,false);
				if(Frame==61) UE_LOG(LogTemp,Display,TEXT("Blindside %s hit=%d distance=%.1f"),
					*FighterP1->LastShownAnim,int(FighterP1->bMoveHasConnected),FighterP1->PosXZ.X-FighterP2->PosXZ.X);
			}
			if(Frame>=110 && !FScreenshotRequest::IsScreenshotRequested()) FPlatformMisc::RequestExit(false);
			return;
		}
		if(FParse::Param(FCommandLine::Get(),TEXT("DreamAshNormals")))
		{
			// Drive the real input reader. Twelve solo whiffs, then a coordinated
			// strike, the sweep, and each of the four projectile trajectories.
			struct FBeat { int Button,X,Z; bool Air=false; };
			static constexpr FBeat Beats[]={
				{BTN_Light,0,0},{BTN_Light,0,-1},{BTN_Medium,0,0},{BTN_Medium,0,-1},
				{BTN_Medium,1,0},{BTN_Heavy,0,0},{BTN_Heavy,0,-1},{BTN_Heavy,1,0},
				{BTN_Light,0,0,true},{BTN_Medium,0,0,true},{BTN_Heavy,0,0,true},{BTN_Heavy,0,-1,true},
				{BTN_Light,0,0},{BTN_Heavy,1,-1},{BTN_Special1,0,0},{BTN_Special1,1,0},
				{BTN_Special1,0,-1},{BTN_Special1,0,0,true}};
			constexpr int Span=54, Duration=Span*UE_ARRAY_COUNT(Beats);
			const int Frame=T-90;
			if(Frame>=0 && Frame<Duration)
			{
				const int Step=Frame/Span, Phase=Frame%Span;
				const auto& Beat=Beats[Step];
				if(!Phase)
				{
					for(ADreamAshProjectile* P:ActiveProjectiles) if(IsValid(P)) P->Destroy();
					ActiveProjectiles.Reset();
					Place(-135,Step==12?-45:Step==13?0:195);
					if(Step==12) FighterP1->Dolls[0].Pos={-110,0};
					else for(auto& D:FighterP1->Dolls) D.HP=0;
				}
				if(Phase==7)
				{
					if(Beat.Air)
					{
						FighterP1->State=EFighterState::Airborne;
						FighterP1->PosXZ.Y=95;
						FighterP1->VelXZ.Y=450;
					}
					TestP1Buttons=Beat.Button; TestP1DirX=Beat.X; TestP1DirZ=Beat.Z;
				}
				if(Step==12 && Phase==8) TestP1DirZ=-1;
				const FString D=FPaths::ProjectSavedDir()/TEXT("LudoraNormals");
				if(!Recorded) IFileManager::Get().MakeDirectory(*D,true);
				FScreenshotRequest::RequestScreenshot(D/FString::Printf(TEXT("normal_%05d.png"),Recorded++),false,false);
				UE_LOG(LogTemp,Display,TEXT("Lace %d %s %d"),Frame,*FighterP1->LastShownAnim,FighterP1->LastShownFrameIdx);
			}
			if(Frame>=Duration+2 && !FScreenshotRequest::IsScreenshotRequested()) FPlatformMisc::RequestExit(false);
			return;
		}
		// Four uninterrupted loops plus a puppet command and return to neutral.
		if(T>=340 && T<372) { TestP1Buttons=BTN_Light|BTN_Medium; TestP1DirX=1; }
		if(T>=90 && T<450)
		{
			const FString D=FPaths::ProjectSavedDir()/TEXT("DanceMotion");
			if(!Recorded) IFileManager::Get().MakeDirectory(*D,true);
			FScreenshotRequest::RequestScreenshot(D/FString::Printf(TEXT("idle_%05d.png"),Recorded++),false,false);
			UE_LOG(LogTemp,Display,TEXT("DanceCheck %d %s %d"),T,*FighterP1->LastShownAnim,FighterP1->LastShownFrameIdx);
		}
		if(T>=452 && !FScreenshotRequest::IsScreenshotRequested()) FPlatformMisc::RequestExit(false);
		return;
	}
	if (T==90) Shot(TEXT("01_dojo"));
	if (T==98) TestP1Buttons=BTN_Special1;
	if (T==136) Shot(TEXT("02_orb"));
	if (T==188) Place(924,1020);
	if (T==218) Shot(TEXT("03_right"));
	if (T==224) Place(-1020,-930);
	if (T==254) Shot(TEXT("04_left"));
	if (T==260) Place(-1020,1020);
	if (T==284) Shot(TEXT("05_wide"));
	if (T==290) Place(-92,70);
	if (T==320) TestP1Buttons=BTN_Special1|BTN_Special2;
	if (T==333) Shot(TEXT("06_sun"));
	if (T==350) Shot(TEXT("07_impact"));
	if (T==400) Place(-66,55);
	if (T==418) {TestP1DirZ=-1; TestP1Buttons=BTN_Heavy; bShowHitboxDebug=true;}
	if (T==430) Shot(TEXT("08_boxes"));
	if (T==450) bShowHitboxDebug=false;
	if (T==480) Place(-150,150);
	if (T==495) {TestP1DirX=1; TestP1Buttons=BTN_Special2;}
	if (T==510) Shot(TEXT("09_step"));
	auto Pair=[&](EDreamAshCharacterId Id1,EDreamAshCharacterId Id2,double W)
	{
		for(ADreamAshProjectile* Obj:ActiveProjectiles) if(IsValid(Obj)) Obj->Destroy();
		ActiveProjectiles.Reset();
		FighterP1->SwitchCharacter(Id1);
		FighterP2->SwitchCharacter(Id2);
		Place(-W,W);
		HomeStage=int(Id1);
		if (Stage3D) { Stage3D->BuildStage(HomeStage); }
		if (Panorama)
		{
			auto* Cache=UDreamAshSpriteCache::Get(this);
			auto* Tex=Cache->GetProjectTexture(StagePath(HomeStage));
			Panorama->GetRenderComponent()->SetSprite(Cache->StageLayer(Tex));
		}
	};
	using Id=EDreamAshCharacterId;
	if(T==545) Pair(Id::Carmilla,Id::David,235);
	if(T==557) TestP1Buttons=BTN_Special2;
	if(T==589) Shot(TEXT("10_castle"));
	if(T==620) Pair(Id::Mule,Id::Carmilla,200);
	if(T>=642 && T<668) TestP1Buttons=BTN_Special1;
	if(T==658) Shot(TEXT("11_factory"));
	if(T==685) Pair(Id::Ludora,Id::Mule,218);
	if(T==713) Shot(TEXT("12_forest"));
	if(T>=720 && T<745){ TestP1Buttons=BTN_Medium|BTN_Heavy; TestP1DirX=1; }
	if(T==746) Shot(TEXT("13_shadows"));
	if(T==790) Pair(Id::David,Id::Ludora,221);
	if(T==806) TestP1Buttons=BTN_Special1;
	if(T==833) Shot(TEXT("14_church"));
	if(T==842) TestP1Buttons=BTN_Special2;
	if(T==859) Shot(TEXT("15_heal"));
	if(T==890) Pair(Id::Reiju,Id::Carmilla,110);
	if(T==909) Shot(TEXT("16_stance"));
	if(T==920) TestP1DirZ=1;
	if(T==949) Shot(TEXT("17_apex"));
	if(T>995 && T<1020) TestP1DirZ=-1;
	if(T==1010) Shot(TEXT("18_crouch"));
	if(T==1032) Place(-53,53);
	if(T==1041) TestP1Buttons=BTN_Light;
	if(T==1049) Shot(TEXT("19_jab"));
	if(T==1081) {TestP1Buttons=BTN_Heavy;TestP1DirX=1;}
	if(T==1118) Shot(TEXT("20_lift"));
	if(T==1140) Pair(Id::Carmilla,Id::Reiju,100);
	if(T==1240) Pair(Id::Mule,Id::Reiju,100);
	if(T==1340) Pair(Id::Ludora,Id::Reiju,100);
	if(T==1440) Pair(Id::David,Id::Reiju,100);
	if(T>=1150 && T<=1450 && T%100==50) TestP1Buttons=BTN_Special1|BTN_Special2;
	if(T==1163) Shot(TEXT("21_eclipse"));
	if(T==1263) Shot(TEXT("22_core"));
	if(T==1363) Shot(TEXT("23_waltz"));
	if(T==1463) Shot(TEXT("24_bind"));
	if(T==1488) Shot(TEXT("25_chains"));
	if(T==1530) Pair(Id::Reiju,Id::Carmilla,62);
	if(T==1541) {TestP1Buttons=BTN_Special2; TestP1DirZ=-1;}
	if(T==1582) Shot(TEXT("26_burst"));
	if(T==1610) { Pair(Id::Reiju,Id::Carmilla,55); DemoStep=0; }
	if(T>=1640 && !SuperFlashFramesRemaining && !HitstopFramesRemaining)
	{
		// Replay on the public input path, including contact gating and the paid cancel.
		const bool Ready=FighterP1->bMoveHasConnected && FighterP1->State==EFighterState::Attack;
		auto Link=[&](uint16 Key,int X=0,int Y=0)
		{
			UE_LOG(LogTemp,Display,TEXT("Showcase step %d at frame %d, combo %d, gap %.1f"), DemoStep,T,FighterP2->ComboCounter,FighterP2->PosXZ.X-FighterP1->PosXZ.X);
			TestP1Buttons=Key; TestP1DirX=X; TestP1DirZ=Y; ++DemoStep;
		};
		switch(DemoStep)
		{
		case 0: Link(BTN_Light); break;
		case 1: if(Ready && FighterP2->ComboCounter==1) Link(BTN_Medium); break;
		case 2: if(Ready) Link(BTN_Heavy); break;
		case 3: if(Ready) Link(BTN_Heavy,1); break;
		case 4: if(Ready) Link(BTN_Special1); break;
		case 5: if(Ready && FighterP2->ComboCounter==5 && !HitstopFramesRemaining)
			{
				TestP1DirX=1; DemoStep=50;
			}
			break;
		case 50: TestP1DirX=0;DemoStep=51;break;
		case 51: TestP1DirX=1;DemoStep=6;break;
		case 6: if(FighterP1->State==EFighterState::DashForward && FighterP1->StateFrame>=4) Link(BTN_Medium); break;
		case 7: if(Ready) Link(BTN_Heavy,0,-1); break;
		case 8: if(FighterP2->ComboCounter>=7)
			{
				UE_LOG(LogTemp,Display,TEXT("DreamAsh route in game: %d hits, %d damage"),FighterP2->ComboCounter,FighterP2->ComboDamage);
				Shot(TEXT("27_launcher")); ++DemoStep;
			}
			break;
		default: break;
		}
	}
	if(bReel)
	{
		const bool Clip=(T>=82 && T<168) || (T>=303 && T<391) || (T>=548 && T<885) ||
			(T>=896 && T<1030) || (T>=1141 && T<1529) || (T>=1612 && T<1860);
		if(Clip)
		{
			const FString D=FPaths::ProjectSavedDir()/TEXT("AshMotion");
			if(!Recorded) IFileManager::Get().MakeDirectory(*D,true);
			FScreenshotRequest::RequestScreenshot(D/FString::Printf(TEXT("play_%05d.png"),Recorded++),false,false);
		}
	}
	if (T>=1865 && !FScreenshotRequest::IsScreenshotRequested())
	{
		FinishTiming(TEXT("BattleTiming.txt"));
		FPlatformMisc::RequestExit(false);
	}
}
