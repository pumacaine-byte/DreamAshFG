#pragma once
#include "ReijuTracks.h"

namespace ReijuCels
{
	inline void Select(const ADreamAshFighter& F, FString& Sheet, int32& Index)
	{
		const int32 T = F.StateFrame;
		int32 Cel = idle[(T / 6) % 8];
		switch (F.State)
		{
		case EFighterState::Idle:
			if (F.VisualLandFrames > 2) Cel = jump[4];
			break;
		case EFighterState::WalkForward: case EFighterState::WalkBackward:
			Cel=88+F.Footwork.index; break;
		case EFighterState::Crouch: Cel = 32; break;
		case EFighterState::JumpStartup: Cel = jump[0]; break;
		case EFighterState::Airborne: Cel = jump[F.VelXZ.Y>300 ? 1 : (F.VelXZ.Y < -300 ? 3 : 2)]; break;
		case EFighterState::DashForward: case EFighterState::AirDash:
			Cel = dash[FMath::Min(3,T/4)]; break;
		case EFighterState::Backdash: Cel = retreat[FMath::Min(3,T/4)]; break;
		case EFighterState::StandBlockstun: case EFighterState::AirBlockstun: Cel = guard[F.StunRemaining>7 ? 0 : F.StunRemaining>3 ? 2 : 3]; break;
		case EFighterState::CrouchBlockstun: Cel = guard[1]; break;
		case EFighterState::CrouchHitstun: Cel = 34; break;
		case EFighterState::StandHitstun: Cel = recoil[T > 4 && F.StunRemaining > 5]; break;
		case EFighterState::AirHitstun: Cel = recoil[T < 5 ? 1 : 2]; break;
		case EFighterState::Knockdown: Cel = fallen[0]; break;
		case EFighterState::Wakeup: Cel = fallen[T<4 ? 1 : 2]; break;
		case EFighterState::KO: Cel = F.PosXZ.Y>0 ? recoil[2] : fallen[0]; break;
		case EFighterState::Attack: Cel = Attack(F.ActiveMove,T); break;
		}
		Sheet = Sheets[Cel / 8];
		Index = Cel % 8;
	}
}

