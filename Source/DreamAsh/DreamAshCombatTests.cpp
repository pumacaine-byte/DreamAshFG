#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "DreamAshFighter.h"
#include "DreamAshGameMode.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDreamAshCombatAndBlazBlueGuardTest,
	"DreamAsh.Combat.BlazBlueGuardAndGatling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDreamAshCombatAndBlazBlueGuardTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("DreamAshTestWorld"));
	TestNotNull(TEXT("TestWorld created"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ADreamAshFighter* P1 = TestWorld->SpawnActor<ADreamAshFighter>();
	ADreamAshFighter* P2 = TestWorld->SpawnActor<ADreamAshFighter>();
	P1->InitFighter(0, EDreamAshCharacterId::Carmilla, FVector2D(-55.f, 0.f), 1, nullptr);
	P2->InitFighter(1, EDreamAshCharacterId::Reiju, FVector2D(55.f, 0.f), -1, nullptr);

	// 1. Test Standing Guard (P2 holds +X = Back since facing -1):
	// Should BLOCK 6M Overhead, and LOSE to 2M Low!
	P2->StepFighterFrame(1, 0, 0, P1); // P2 holding 4 (Stand Guard)
	const FDreamAshMoveDef* Overhead6M = P1->Spec.Moves.Find("6M");
	const FDreamAshMoveDef* Low2M = P1->Spec.Moves.Find("2M");
	TestNotNull(TEXT("6M Overhead exists"), Overhead6M);
	TestNotNull(TEXT("2M Low exists"), Low2M);

	const int32 HPBeforeStand = P2->CurrentHP;
	const bool bOverheadConnected = P2->CheckAndResolveIncomingHitbox(P1, *Overhead6M, FVector2D(55.f, 110.f), FVector2D(80.f, 80.f), false);
	TestTrue(TEXT("6M connected on Stand Guard"), bOverheadConnected);
	TestEqual(TEXT("Standing Guard BLOCKED 6M Overhead (0 dmg)"), P2->CurrentHP, HPBeforeStand);
	TestEqual(TEXT("P2 entered StandBlockstun"), P2->State, EFighterState::StandBlockstun);

	// Reset P2 to Stand Guard neutral and test 2M Low -> MUST HIT!
	P2->ResetForNewRound(FVector2D(55.f, 0.f), -1);
	P2->StepFighterFrame(1, 0, 0, P1); // Stand Guard (4)
	P2->CheckAndResolveIncomingHitbox(P1, *Low2M, FVector2D(55.f, 40.f), FVector2D(80.f, 60.f), false);
	TestTrue(TEXT("2M Low BROKE Standing Guard!"), P2->CurrentHP < P2->Spec.MaxHP);

	// 2. Test Crouching Guard (P2 holds +X, -Z = Down-Back 1):
	// Should BLOCK 2M Low, and LOSE to 6M Overhead AND j.H Air Attack!
	P2->ResetForNewRound(FVector2D(55.f, 0.f), -1);
	P2->StepFighterFrame(1, -1, 0, P1); // Crouch Guard (1)
	const int32 HPBeforeCrouch = P2->CurrentHP;
	P2->CheckAndResolveIncomingHitbox(P1, *Low2M, FVector2D(55.f, 40.f), FVector2D(80.f, 60.f), false);
	TestEqual(TEXT("Crouching Guard BLOCKED 2M Low (0 dmg)"), P2->CurrentHP, HPBeforeCrouch);

	P2->ResetForNewRound(FVector2D(55.f, 0.f), -1);
	P2->StepFighterFrame(1, -1, 0, P1); // Crouch Guard (1)
	P2->CheckAndResolveIncomingHitbox(P1, *Overhead6M, FVector2D(55.f, 80.f), FVector2D(80.f, 80.f), false);
	TestTrue(TEXT("6M Overhead BROKE Crouching Guard!"), P2->CurrentHP < P2->Spec.MaxHP);

	const FDreamAshMoveDef* AirJH = P1->Spec.Moves.Find("jH");
	P2->ResetForNewRound(FVector2D(55.f, 0.f), -1);
	P2->StepFighterFrame(1, -1, 0, P1); // Crouch Guard (1)
	P2->CheckAndResolveIncomingHitbox(P1, *AirJH, FVector2D(55.f, 80.f), FVector2D(80.f, 80.f), false);
	TestTrue(TEXT("Air j.H BROKE Crouching Guard (BlazBlue air-overhead rule)!"), P2->CurrentHP < P2->Spec.MaxHP);

	// The same hold-away input guards a grounded anti-air in flight.
	const FDreamAshMoveDef* AntiAir2H = P1->Spec.Moves.Find("2H");
	P2->ResetForNewRound(FVector2D(55.f, 120.f), -1);
	P2->State = EFighterState::Airborne;
	P2->StepFighterFrame(1,0,0,P1);
	P2->CheckAndResolveIncomingHitbox(P1,*AntiAir2H,FVector2D(55.f,160.f),FVector2D(80.f,100.f),false);
	TestEqual(TEXT("Air guard"),P2->CurrentHP,P2->Spec.MaxHP);
	// 4. Test Gatling + 10-Meter Dash Cancel + 50-Meter Super Distortion (Triangle + R1)!
	P1->ResetForNewRound(FVector2D(-40.f, 0.f), 1);
	P2->ResetForNewRound(FVector2D(40.f, 0.f), -1);
	P1->SuperMeter = 6000; // 60 Meter

	// Press Circle (Light = 5L)
	P1->StepFighterFrame(0, 0, BTN_Light, P2);
	TestEqual(TEXT("P1 started 5L"), P1->CurrentMoveId, FName("5L"));
	for (int32 f = 0; f < 5; ++f)
	{
		P1->StepFighterFrame(0, 0, 0, P2);
		P1->StepOffenseFrame(P2);
	}
	TestTrue(TEXT("5L hit P2"), P1->bMoveHasConnected);

	// Gatling cancel 5L -> 5M (Cross / Medium)
	P1->StepFighterFrame(0, 0, BTN_Medium, P2);
	TestEqual(TEXT("Gatling 5L -> 5M succeeded"), P1->CurrentMoveId, FName("5M"));
	for (int32 f = 0; f < 8; ++f)
	{
		P1->StepFighterFrame(0, 0, 0, P2);
		P1->StepOffenseFrame(P2);
	}
	TestTrue(TEXT("5M hit P2"), P1->bMoveHasConnected);

	// 10-Meter Dash Cancel out of 5M!
	const int32 MeterBeforeDashCancel = P1->SuperMeter;
	P1->StepFighterFrame(1, 0, 0, P2);
	P1->StepFighterFrame(0, 0, 0, P2);
	P1->StepFighterFrame(1, 0, 0, P2);
	TestEqual(TEXT("10-Meter Dash Cancel entered DashForward"), P1->State, EFighterState::DashForward);
	TestTrue(TEXT("Dash Cancel deducted 10 Meter"), P1->SuperMeter <= MeterBeforeDashCancel - 980);

	// Simultaneous Triangle + R1 -> 50-Meter Super Distortion (DashForward adds +12 passive tension before cancel, leaving 12)!
	P1->SuperMeter = 5000;
	P1->StepFighterFrame(0, 0, BTN_Special1 | BTN_Special2, P2);
	TestEqual(TEXT("Triangle+R1 triggered Super Distortion"), P1->CurrentMoveId, FName("Super"));
	TestEqual(TEXT("Super Distortion spent exact 5000 (50 Meter)"), P1->SuperMeter, 12);

	TestWorld->DestroyWorld(false);
	return true;
}

#endif
