#pragma once
#include "RosterTracks.h"
namespace RosterCels
{
inline void Select(const ADreamAshFighter& F, FString& Sheet,int32& Index)
{
	const int T=F.StateFrame;
	const bool Witch=F.Spec.Id==EDreamAshCharacterId::Ludora;
	static constexpr int Idle[]={12,13,14,15,14,13};
	int Cel=Idle[T/6%6];
	switch(F.State)
	{
	case EFighterState::Idle:
		if(F.VisualLandFrames>2) Cel=4;
		else if(Witch && F.Recall>0) Cel=F.Recall>10?17:16;
		else if(Witch && F.bConducting) Cel=40+(F.ConductorPose-1)/4;
		break;
	case EFighterState::WalkForward: case EFighterState::WalkBackward:
		{
			Sheet=TEXT("pace");
			Index=F.Footwork.index;
			return;
		}
	case EFighterState::Crouch: Cel=3; break;
	case EFighterState::JumpStartup: Cel=4; break;
	case EFighterState::Airborne:
		if(Witch && F.bConducting){Cel=40+(F.ConductorPose-1)/4;break;}
		if(Witch){ Sheet=TEXT("flight"); Index=F.VelXZ.Y>310?1:F.VelXZ.Y<-310?3:2; return; }
		Cel=F.VelXZ.Y>0?5:6; break;
	case EFighterState::DashForward: case EFighterState::AirDash:
		if(Witch){ Sheet=TEXT("glide"); Index=FMath::Min(3,T/4); return; }
		Cel=T<4?4:T<12?7:2; break;
	case EFighterState::Backdash: Cel=T<4?4:T<11?5:6; break;
	case EFighterState::StandBlockstun: case EFighterState::AirBlockstun: Cel=8; break;
	case EFighterState::CrouchBlockstun:
		if(Witch){Sheet=TEXT("recover");Index=2;return;}
		Cel=3;break;
	case EFighterState::StandHitstun: case EFighterState::CrouchHitstun: Cel=T<5 || F.StunRemaining<5?9:10; break;
	case EFighterState::AirHitstun: Cel=10; break;
	case EFighterState::KO: case EFighterState::Knockdown: Cel=F.PosXZ.Y>1?10:11; break;
	case EFighterState::Wakeup:
		if(Witch){Sheet=TEXT("recover");Index=T<4?0:1;return;}
		Cel=T<4?3:4;break;
	case EFighterState::Attack:
		if(Witch && F.ActiveMove.Pattern=="Nocturne")
		{
			const auto& M=F.ActiveMove;
			const int Contact=T-M.StartupFrames;
			const int Return=Contact-M.ActiveFrames;
			Sheet=M.AnimKey;
			const FName Id=F.CurrentMoveId;
			auto Pose=[&](const TCHAR* Bank,int Frame){ Sheet=Bank; Index=Frame; };
			if(Contact<0)
			{
				Index=T*5<M.StartupFrames*2?0:1;
				// The axe crosses the high diagonal on the downswing. Moonrise
				// passes through a flat extension on the way up instead.
				if(Id=="6M")
				{
					if(T<4) Pose(TEXT("lace5A"),3);
					else if(T<8) Pose(TEXT("lace5B"),0);
					else if(T<13) Index=0;
					else if(T<17) Pose(TEXT("laceJB"),1);
					else if(Contact<-3) Index=1;
					else Pose(TEXT("lace6C"),2);
				}
				else if(Id=="6H" && Contact>=-2) Pose(TEXT("lace5B"),2);
				else if(Id=="5H" && T<3) Pose(TEXT("lace5A"),3);
				else if(Id=="2M" && T<2) Pose(TEXT("lace2A"),0);
			}
			else if(Return<0) Index=2; // hold the actual contact throughout hitstop
			else
			{
				const int Left=M.RecoveryFrames-Return;
				Index=3;
				if(Return<2 && M.RecoveryFrames<=8) return;
				if(M.bAirMove)
				{
					if(Left<=4)Pose(TEXT("flight"),F.VelXZ.Y<-310?3:2);
				}
				else if(Id=="2L" || Id=="2M")
				{
					if(Left<=4)Pose(TEXT("lace2A"),0);
					else if(Id=="2M" && Left<9) Index=0;
				}
				else if(Left<=4) Pose(TEXT("silk"),60-FMath::Clamp(Left,1,4));
				else if(Left<=8 && (Id=="5H" || Id=="2H")) Pose(TEXT("lace5A"),3);
				else if(Left<=9 && (Id=="6M" || Id=="6H")) Pose(TEXT("lace5B"),0);
				else if(Id=="6H" && Return<3) Pose(TEXT("lace5B"),3);
			}
			return;
		}
		if(Witch && F.CurrentMoveId=="jS1")
		{
			Sheet=TEXT("plunge");
			const int Q=T-F.ActiveMove.StartupFrames;
			Index=Q<-4?0:Q<0?1:Q<8?2:3;
			return;
		}
		if(F.Spec.Id==EDreamAshCharacterId::Mule && F.ActiveMove.Height==EAttackHeight::Throw)
		{
			const bool Sky=F.ActiveMove.Pattern=="Skyhook";
			const int Q=F.ThrowTick;
			Sheet=Sky?TEXT("catch"):TEXT("bridge");
			if(Q>=0)
			{
				if(Sky)
				{
					if(Q<3 || Q>=14) { Sheet=TEXT("yoke"); Index=Q<3?1:Q<17?2:3; }
					else Index=Q<6?1:Q<10?2:4;
				}
				else if(Q<2 || (Q>=9 && Q<12) || Q>=18)
				{
					Sheet=TEXT("yoke");
					Index=Q<2?0:Q<12?1:Q<21?2:3;
				}
				else Index=Q<6?2:Q<9?3:Q<15?4:5;
			}
			else if(F.ReleaseTicks>12) { Sheet=TEXT("yoke"); Index=3; }
			else if(F.ReleaseTicks>0) Index=Sky?3:(F.ReleaseTicks>9?6:7);
			else if(F.bMoveHasConnected) { Sheet=TEXT("idle"); Index=0; }
			else if(Sky) Index=T<F.ActiveMove.StartupFrames-2?0:T<F.ActiveMove.StartupFrames+F.ActiveMove.ActiveFrames?1:0;
			else Index=T<F.ActiveMove.StartupFrames-3 || T>F.ActiveMove.StartupFrames+9 ?0:1;
			return;
		}
		Cel=Attack(F.Spec.Id,F.ActiveMove,T);
		if(Witch && F.CurrentMoveId=="Super")
			Cel=T<5?20:T<10?21:T<16?22:T<23?23:T<28?19:T<34?18:T<40?16:T<48?40:12;
		break;
	}
	
	static const TCHAR* Banks[]={TEXT("base"),TEXT("skill"),TEXT("hit"),TEXT("link")};
	if(F.State==EFighterState::Idle && !F.ConductorPose && !F.Recall && F.VisualLandFrames<=2)
	{
		Sheet=TEXT("idle");
		const int Beat=T/12%6;
		// David's neutral idle holds Vespers (idle_00), which has full 60-FPS Atelier breathing, cape, book & hair physics
		// and avoids popping into the legacy Dbreath frames (idle_01..03) whose boots were drawn at a smaller scale.
		Index=Witch ? (3+T/5)%12 : (F.Spec.Id==EDreamAshCharacterId::David ? 0 : (Beat>3?6-Beat:Beat));
		return;
	}
	Sheet=Banks[Cel/12];
	Index=Cel%12;
}
}
