#include "DreamAshFighter.h"
#include "AshAudio.h"

bool ADreamAshFighter::BlocksShot(FVector2D Center,FVector2D Half) const
{
	return bShield && FMath::Abs(Center.X-PosXZ.X-FacingSign*61)<=Half.X+42 &&
		FMath::Abs(Center.Y-PosXZ.Y-121)<=Half.Y+121;
}

void ADreamAshFighter::RecallShadows(bool Forward,bool Preserve)
{
	const double Base=FMath::Clamp(PosXZ.X+(Forward?FacingSign*170.:0.),-891.,891.);
	const int Rotate=Stagger.RandRange(0,2);
	for(int i=0;i<3;++i)
	{
		auto& D=Dolls[i];
		const bool Living=Preserve && D.HP>0;
		const FVector2D Previous=D.Pos;
		if(!Living)
		{
			D=FMarionette();
			D.HP=AshPuppet::Health[i];
		}
		D.Face=FacingSign;
		D.Pos={Base+FacingSign*(((i+Rotate)%3-1)*100.+Stagger.RandRange(-20,20)),PosXZ.Y};
		if(Living && !Previous.IsNearlyZero())
			Specials.Connect(AshShow::Art::Veil,Previous,D.Pos,FacingSign,18,i);
		D.Lift=0;
		D.Life=D.Fade=0;
	}
}

void ADreamAshFighter::SteerShadows(FInputFrameSample& Input,int X,int Z,ADreamAshFighter* Other)
{
	const uint16 Keys=BTN_Light|BTN_Medium|BTN_Heavy;
	const bool Disabled=State==EFighterState::KO || State==EFighterState::Knockdown || State==EFighterState::Wakeup;
	uint16 Held=Disabled ? 0 : Input.HeldButtons&Keys;
	if(!(Held&BTN_Heavy)) bOwnSweep=false;
	if((Input.PressedButtons&BTN_Heavy) && Input.NumpadDir==3 && PosXZ.Y<=0 && !bConducting)
		bOwnSweep=true;
	if(bOwnSweep) Held&=~BTN_Heavy;
	int Controlled=0;
	const bool HoldDrive=Input.HeldButtons&BTN_Special1;
	if((Input.PressedButtons&BTN_Special2) && !HoldDrive && !(PendingSuperButtonsSeen&BTN_Special1))
	{
		if(!Disabled && !Recall && StunRemaining<=0 && SuperMeter>=1000)
		{
			SuperMeter-=1000;
			RecallShadows(Input.NumpadDir==6,true);
			Recall=18;
		}
		Input.PressedButtons &= ~BTN_Special2;
	}
	static const uint16 Buttons[]={BTN_Light,BTN_Medium,BTN_Heavy};
	static const TCHAR* Commands[][4]={
		{TEXT("5L"),TEXT("2L"),TEXT("6L"),TEXT("jL")},
		{TEXT("5M"),TEXT("2M"),TEXT("6M"),TEXT("jM")},
		{TEXT("5H"),TEXT("2H"),TEXT("6H"),TEXT("jH")}};
	const double Rates[]={949.,465.,Spec.WalkForwardSpeed};
	for(int i=0;i<3;++i)
	{
		auto& D=Dolls[i];
		if(D.HP<=0)
		{
			if(D.Fade>0) --D.Fade;
			D.Pos.Y=FMath::Max(0.,D.Pos.Y-8.);
			continue;
		}
		D.Life=(D.Life+1)%54000;
		if(D.Life==0) D.Life=60;
		const bool Moving=Held&Buttons[i];
		if(Moving) ++Controlled;
		const bool Released=!Moving && (HeldDolls&Buttons[i]) && !Disabled;
		// Release a second medium low on contact, even during the first kick's recovery.
		if(Released && i==1 && Z<0 && D.Command=="5M" && D.bHit) D.Tick=-1;
		if(D.Tick<0)
		{
			if(Other) D.Face=Other->PosXZ.X>=D.Pos.X?1:-1;
			if(Moving)
			{
				D.Pos.X+=X*Rates[i]/60.;
				if(D.Pos.Y<=0 && (Z>0 || DetectDoubleTap(6,12) || DetectDoubleTap(4,12)))
					D.Lift=Z>0 ? Spec.JumpVelocityZ : 585;
			}
			if(Released)
			{
				D.Command=Commands[i][D.Pos.Y>0?3:(Z<0?1:(X==FacingSign?2:0))];
				D.Tick=0;
				D.bHit=false;
				D.bBlocked=false;
				D.Serial=++CastSerial;
			}
		}
		else
		{
			// Ludora's Heavy puppet 5H and 6H are jump-cancelable on hit (not on block or whiff).
			if (i == 2 && Moving && Z > 0 && D.Pos.Y <= 0.5 && D.bHit && !D.bBlocked
				&& (D.Command == "5H" || D.Command == "6H"))
			{
				D.Tick = -1;
				D.Lift = Spec.JumpVelocityZ;
				D.Pos.X += X * Rates[i] / 60.;
			}
			else
			{
				++D.Tick;
				// Cover the original distance by the second active frame.
				const auto& M=Spec.ShadowMoves.FindChecked(D.Command);
				if(D.Command=="6H" && D.Tick>2 && D.Tick<=M.StartupFrames+1)
					D.Pos.X+=D.Face*144./(M.StartupFrames-1);
				if(D.Command=="2H" && D.Tick<=M.StartupFrames)
					D.Pos.X+=D.Face*42./M.StartupFrames;
				if(D.Command=="5H" && (D.Tick==AshPuppet::TalonStart(1) || D.Tick==AshPuppet::TalonStart(2)))
				{
					D.bHit=false; D.bBlocked=false; D.Serial=++CastSerial;
				}
				if(D.Tick >= AshPuppet::EndOfStrike(M)+M.RecoveryFrames)
					D.Tick=-1;
			}
		}
		D.Pos.X=FMath::Clamp(D.Pos.X,-1020.,1020.);
		D.Pos.Y=FMath::Max(0.,D.Pos.Y+D.Lift/60.);
		D.Lift=D.Pos.Y>0 ? D.Lift-Spec.GravityPerFrame : 0;
	}
	// Raise on a fresh command even if idle has already played for several seconds.
	// A single live puppet shares direction with Ludora. Two live puppets take over.
	const bool Neutral=State==EFighterState::Idle && !Recall && !Disabled;
	if (!Neutral) DanceOrigin=0;
	bConducting=Controlled>=2;
	const int32 Before=ConductorPose;
	ConductorPose=bConducting ? FMath::Min(13,ConductorPose+1) : 0;
	if (Neutral && Before && !ConductorPose) DanceOrigin=StateFrame+1;
	HeldDolls=Held;
	// Positive edge strikes with Ludora, negative edge attacks with the puppet.
	// Back + button picks up a live puppet without leaving guard. Up/dash
	// keep the original puppet launch. A broken puppet never takes an input.
	if(!bOwnSweep && PosXZ.Y<=0 && (Input.NumpadDir==4 || Z>0 || DetectDoubleTap(6,12) || DetectDoubleTap(4,12)))
		for(int i=0;i<3;++i) if(Dolls[i].HP>0) Input.PressedButtons&=~Buttons[i];
	if (bConducting)
	{
		Input.PressedButtons=0;
		Input.NumpadDir=5;
	}

}

void ADreamAshFighter::StrikeShadows(ADreamAshFighter* Other)
{
	for(auto& D:Dolls)
	{
		if(D.Tick<0 || D.HP<=0 || D.bHit) continue;
		auto M=Spec.ShadowMoves.FindChecked(D.Command);
		const int Swing=AshPuppet::StrikeIndex(M,D.Tick);
		if(Swing<0) continue;
		M.CastSerial=D.Serial;
		const FVector2D Center=D.Pos+FVector2D(M.Hitbox.CenterOffset.X*D.Face,M.Hitbox.CenterOffset.Y);
		const bool Talons=D.Command=="5H";
		const bool Claw=Talons || D.Command=="6H" || D.Command=="2H" || D.Command=="jH";
		if(D.Tick==(Talons?AshPuppet::TalonStart(Swing):M.StartupFrames))
		{
			const FString SwingKey = FString::Printf(TEXT("%s_%d"), Claw ? TEXT("sfx_swing_claw") : TEXT("sfx_swing_l"), (AudioVariantCounter++) % 3);
			AshAudio::Play(this, *SwingKey, Claw ? 0.58f : 0.44f);
			if(Claw || D.Command=="5L")
			{
				const auto Type=Claw?AshShow::Art::Talon:AshShow::Art::Echo;
				Specials.Start(Type,Center,D.Face,Claw?8:7,Talons?Swing:2,D.Command=="2H");
				Specials.marks[Specials.count-1].key.dx=float(M.Hitbox.HalfExtents.X);
			}
		}
		Other->DamageShadows(M,Center,M.Hitbox.HalfExtents);
		// Assist recovery is relative to the puppet's clock, never Ludora's.
		if(M.PunishFrames>0 && (!Talons || Swing==2))
		{
			const int End=AshPuppet::EndOfStrike(M)+M.RecoveryFrames;
			M.BlockstunFrames=FMath::Max(1,End-D.Tick-M.PunishFrames);
		}
		const int32 PreCombo = Other->ComboCounter;
		D.bHit=Other->CheckAndResolveIncomingHitbox(this,M,Center,M.Hitbox.HalfExtents,true);
		D.bBlocked = D.bHit && (Other->ComboCounter == PreCombo);
	}
}

void ADreamAshFighter::DamageShadows(const FDreamAshMoveDef& Move,FVector2D Center,FVector2D Half,const ADreamAshFighter* Source)
{
	if(Spec.Id!=EDreamAshCharacterId::Ludora || Move.Height==EAttackHeight::Throw) return;
	for(int i=0;i<3;++i)
	{
		auto& D=Dolls[i];
		const double H=i==2?AshPuppet::BlobBody/2.:i==1?96.:59.;
		if(D.HP>0 && D.LastCast!=Move.CastSerial && FMath::Abs(D.Pos.X-Center.X)<Half.X+(i==2?38*AshPuppet::BlobScale:38) &&
			FMath::Abs(D.Pos.Y+H-Center.Y)<Half.Y+H)
		{
			D.HP=FMath::Max(0,D.HP-(Source?Source->ImpactDamage(Move.Damage):Move.Damage));
			D.LastCast=Move.CastSerial;
			if(D.HP==0)
			{
				D.Tick=-1;
				D.Fade=FMarionette::FadeDuration;
				D.Lift=0;
			}
		}
	}
}
