#include "DreamAshRoster.h"
#include "ViardicCut.h"
#include "AshAlt.h"

static FDreamAshMoveDef MakeMove(
	FName Id, const TCHAR* Name, const TCHAR* Anim, bool bAir, EAttackHeight Height,
	int32 Startup, int32 Active, int32 Recovery, int32 Dmg, int32 Hitstun, int32 Blockstun, int32 Hitstop,
	FVector2D BoxCenter, FVector2D BoxHalf, uint32 Cancels, FLinearColor Color)
{
	FDreamAshMoveDef M;
	M.MoveId = Id;
	M.DisplayName = Name;
	M.AnimKey = Anim;
	M.bAirMove = bAir;
	M.Height = Height;
	M.StartupFrames = Startup;
	M.ActiveFrames = Active;
	M.RecoveryFrames = Recovery;
	M.Damage = Dmg;
	M.ChipDamage = (Cancels == (GC_SuperDistortion | GC_DashCancel)) ? FMath::Max(45, Dmg / 10) : 0;
	M.HitstunFrames = Hitstun;
	M.BlockstunFrames = Blockstun;
	M.HitstopFrames = Hitstop;
	M.Hitbox.CenterOffset = BoxCenter;
	M.Hitbox.HalfExtents = BoxHalf;
	M.CancelMask = Cancels;
	M.AccentColor = Color;
	return M;
}

FDreamAshCharacterSpec FDreamAshRoster::BuildCharacterSpec(EDreamAshCharacterId CharacterId)
{
	FDreamAshCharacterSpec S;
	S.Id = CharacterId;

	const uint32 LightCancels  = GC_SelfRapid | GC_Medium | GC_Heavy | GC_CommandNormal | GC_Special | GC_SuperDistortion | GC_DashCancel | GC_JumpCancel;
	const uint32 MediumCancels = GC_Heavy | GC_CommandNormal | GC_Special | GC_SuperDistortion | GC_DashCancel;
	const uint32 HeavyCancels  = GC_CommandNormal | GC_Special | GC_SuperDistortion | GC_DashCancel;
	const uint32 CmdCancels    = GC_Special | GC_SuperDistortion | GC_DashCancel;
	const uint32 SpecCancels   = GC_SuperDistortion | GC_DashCancel;

	using Id = EDreamAshCharacterId;
	using H = EAttackHeight;
	auto Spell = [&](FName Key, const TCHAR* Label, FName Pattern, int Start, int Damage, int Stun,
			FVector2D Origin, FVector2D Half, FVector2D Speed)
	{
		auto M=MakeMove(Key,Label,TEXT("S1_triangle"),false,H::Mid,Start,3,22,Damage,Stun,14,8,
			Origin,Half,SpecCancels,S.ThemeColor);
		M.bSpawnsProjectile=true;
		M.Pattern=Pattern;
		M.ProjectileSpeed=Speed;
		M.HitPushback={95,0};
		S.Moves.Add(Key,M);
	};
	if (CharacterId == EDreamAshCharacterId::Carmilla)
	{
		S.DisplayName = TEXT("Carmilla Ashveil");
		S.Title = TEXT("Crimson Velvet Pixie");
		S.FolderKey = TEXT("carmilla");
		S.MaxHP = 15000;
		S.WalkForwardSpeed = 510.f;
		S.WalkBackwardSpeed = 400.f;
		S.DashSpeed = 1040.f;
		S.DashFrames = 13;
		S.JumpVelocityZ = 1020.f;
		S.ForwardJumpSpeedX = 450.f;
		S.MaxAirJumps = 1;
		S.MaxAirDashes = 1;
		S.AirDashSpeed = 960.f;
		S.StandingHurtboxHalf = FVector2D(44.f, 96.f);
		S.CrouchingHurtboxHalf = FVector2D(48.f, 62.f);
		S.PushboxHalf = FVector2D(36.f, 82.f);
		S.ThemeColor = FLinearColor(0.95f, 0.18f, 0.38f, 1.f);

		// Standing Normals (Circle=5L, X=5M, Square=5H) — V2 art: jab / side kick / bat swarm swipe
		S.Moves.Add("5L", MakeMove("5L", TEXT("Velvet Claw (5L)"), TEXT("5L"), false, EAttackHeight::Mid, 4, 3, 7, 320, 12, 10, 6, FVector2D(82.f, 118.f), FVector2D(46.f, 24.f), LightCancels, S.ThemeColor));
		S.Moves.Add("5M", MakeMove("5M", TEXT("Crimson Side Kick (5M)"), TEXT("5M"), false, EAttackHeight::Mid, 7, 4, 12, 560, 16, 13, 8, FVector2D(112.f, 114.f), FVector2D(62.f, 30.f), MediumCancels | GC_Medium, S.ThemeColor));
		S.Moves.Add("5H", MakeMove("5H", TEXT("Nightfall Bat Swipe (5H)"), TEXT("5H"), false, EAttackHeight::Mid, 11, 4, 17, 860, 20, 16, 11, FVector2D(148.f, 116.f), FVector2D(82.f, 34.f), HeavyCancels, S.ThemeColor));

		// Alternate Low & Anti-Air Normals (2L Low, 2M Low, 2H Anti-Air!) — V2 art: crouch tap / crescent low boot sweep / axe kick
		S.Moves.Add("2L", MakeMove("2L", TEXT("Bat Ankle Tap (2L Low)"), TEXT("crouch"), false, EAttackHeight::Low, 5, 3, 8, 300, 12, 10, 6, FVector2D(86.f, 38.f), FVector2D(48.f, 22.f), LightCancels, S.ThemeColor));
		S.Moves.Add("2M", MakeMove("2M", TEXT("Crimson Low Sweep (2M Low)"), TEXT("trip"), false, EAttackHeight::Low, 8, 4, 15, 600, 18, 13, 9, FVector2D(124.f, 34.f), FVector2D(68.f, 24.f), MediumCancels, S.ThemeColor));

		FDreamAshMoveDef M2H = MakeMove("2H", TEXT("Crimson Bat-Pillar (2H Anti-Air)"), TEXT("2H"), false, EAttackHeight::AntiAirGround, 8, 6, 18, 920, 28, 15, 12, FVector2D(86.f, 182.f), FVector2D(56.f, 88.f), HeavyCancels | GC_JumpCancel, S.ThemeColor);
		M2H.bHeadInvulnerable = true;
		M2H.bLaunches = true;
		M2H.HitPushback = FVector2D(90.f, 840.f);
		S.Moves.Add("2H", M2H);

		// Alternate Forward Command Normals (6L, 6M Standing Overhead!, 6H)
		FDreamAshMoveDef M6L = MakeMove("6L", TEXT("Pixie Step Palm (6L)"), TEXT("5L"), false, EAttackHeight::Mid, 6, 3, 9, 420, 15, 13, 7, FVector2D(96.f, 114.f), FVector2D(52.f, 26.f), CmdCancels | GC_Medium, S.ThemeColor);
		M6L.SelfImpulse = FVector2D(280.f, 0.f);
		S.Moves.Add("6L", M6L);

		FDreamAshMoveDef M6M = MakeMove("6M", TEXT("Guillotine Heel Drop (6M Overhead)"), TEXT("2H"), false, EAttackHeight::Overhead, 19, 4, 14, 720, 19, 13, 10, FVector2D(106.f, 112.f), FVector2D(56.f, 48.f), CmdCancels, S.ThemeColor);
		M6M.SelfImpulse = FVector2D(240.f, 0.f);
		S.Moves.Add("6M", M6M);

		FDreamAshMoveDef M6H = MakeMove("6H", TEXT("Vampire Wing Lunge (6H)"), TEXT("wing"), false, EAttackHeight::Mid, 14, 5, 18, 1020, 25, 16, 13, FVector2D(140.f, 116.f), FVector2D(74.f, 38.f), CmdCancels, S.ThemeColor);
		M6H.SelfImpulse = FVector2D(460.f, 0.f);
		M6H.bWallBounce = true;
		M6H.HitPushback = FVector2D(540.f, 320.f);
		S.Moves.Add("6H", M6H);

		// Air Normals (Beat Crouching Guard in BlazBlue!) — Claw, ribbon kick and diving heel each have their own keys
		S.Moves.Add("jL", MakeMove("jL", TEXT("Air Claw (j.L)"), TEXT("jL"), true, EAttackHeight::Air, 5, 4, 8, 340, 14, 11, 6, FVector2D(76.f, 88.f), FVector2D(46.f, 28.f), LightCancels, S.ThemeColor));
		S.Moves.Add("jM", MakeMove("jM", TEXT("Air Ribbon Kick (j.M)"), TEXT("jM"), true, EAttackHeight::Air, 7, 5, 11, 560, 17, 13, 8, FVector2D(102.f, 78.f), FVector2D(58.f, 34.f), MediumCancels | GC_JumpCancel, S.ThemeColor));
		S.Moves.Add("jH", MakeMove("jH", TEXT("Crimson Scythe Dive (j.H)"), TEXT("jH"), true, EAttackHeight::Air, 10, 5, 14, 840, 20, 16, 11, FVector2D(112.f, 62.f), FVector2D(64.f, 44.f), HeavyCancels | GC_JumpCancel, S.ThemeColor));

		// Specialty (Triangle) & Specialty Alternate (R1)
		Spell("5S1",TEXT("Sanguine Arrow"),"Blood",7,620,29,{95,111},{43,35},{1150,0});
		Spell("6S1",TEXT("Scarlet Double"),"Seal",8,660,28,{0,95},{54,86},{0,0});
		Spell("2S1",TEXT("Widow's Descent"),"Dive",7,610,25,{50,66},{41,35},{980,-700});
		Spell("5S2",TEXT("Velvet Snare"),"Cat",10,410,74,{64,33},{47,32},{790,0});
		Spell("6S2",TEXT("Nocturne"),"Bat",9,510,60,{55,116},{48,28},{810,0});
		Spell("2S2",TEXT("Pestilence"),"Rat",12,190,60,{96,18},{33,18},{0,0});
		S.Moves.FindChecked("2S2").Height=H::Low;
		auto AirCast=[&](FName From,FName Key,const TCHAR* Name,FVector2D Origin)
		{
			auto Shot=S.Moves.FindChecked(From);
			Shot.MoveId=Key;
			Shot.AnimKey=TEXT("nocturne");
			Shot.DisplayName=Name;
			Shot.bAirMove=true;
			Shot.Hitbox.CenterOffset=Origin;
			S.Moves.Add(Key,Shot);
		};
		AirCast("5S1","jS1",TEXT("Sanguine Arrow (air)"),{81,153});
		AirCast("2S1","j2S1",TEXT("Widow's Descent (air)"),{71,95});
		AirCast("6S2","jS2",TEXT("Nocturne (air)"),{74,149});
		for(auto Key:{"5L","5M","5H","6H"}) S.Moves.FindChecked(Key).HitPushback={85,0};
		S.Moves.FindChecked("6H").bWallBounce=false;

		// Non-striking install. The active window is the invulnerable transformation.
		auto Super=MakeMove("Super",TEXT("Crimson Eclipse"),TEXT("Super"),false,H::Mid,
			0,6,6,0,0,0,0,{0,0},{0,0},GC_None,S.ThemeColor);
		Super.Pattern="Eclipse";
		Super.MeterCost=5000;
		Super.MeterGainOnHit=0;
		Super.bUtility=Super.bFullStartupInvuln=true;
		Super.HitPushback=Super.BlockPushback=FVector2D::ZeroVector;
		S.Moves.Add("Super", Super);
	}
	else if (CharacterId == EDreamAshCharacterId::Reiju)
	{
		S.DisplayName = TEXT("Reiju");
		S.Title = TEXT("Guardian of the Last Sun");
		S.FolderKey = TEXT("reiju");
		S.MaxHP = 15000;
		S.WalkForwardSpeed = 445.f;
		S.WalkBackwardSpeed = 345.f;
		S.DashSpeed = 940.f;
		S.DashFrames = 14;
		S.JumpVelocityZ = 970.f;
		S.ForwardJumpSpeedX = 405.f;
		S.MaxAirJumps = 1;
		S.MaxAirDashes = 1;
		S.AirDashSpeed = 860.f;
		S.StandingHurtboxHalf = FVector2D(52.f, 112.f);
		S.CrouchingHurtboxHalf = FVector2D(56.f, 72.f);
		S.PushboxHalf = FVector2D(44.f, 94.f);
		S.ThemeColor = FLinearColor(1.0f, 0.45f, 0.10f, 1.f);

		S.Moves.Add("5L", MakeMove("5L", TEXT("Flicker Jab (5L)"), TEXT("5L"), false, EAttackHeight::Mid, 5, 3, 8, 380, 13, 11, 6, FVector2D(88.f, 134.f), FVector2D(48.f, 24.f), LightCancels, S.ThemeColor));
		FDreamAshMoveDef M5M = MakeMove("5M", TEXT("Temple Side Kick (5M)"), TEXT("5M"), false, EAttackHeight::Mid, 8, 4, 13, 680, 17, 14, 9, FVector2D(108.f, 122.f), FVector2D(58.f, 30.f), MediumCancels, S.ThemeColor);
		M5M.SelfImpulse = FVector2D(180.f, 0.f);
		S.Moves.Add("5M", M5M);

		FDreamAshMoveDef M5H = MakeMove("5H", TEXT("Ignited Haymaker (5H)"), TEXT("5H"), false, EAttackHeight::Mid, 12, 4, 18, 1020, 22, 17, 13, FVector2D(132.f, 128.f), FVector2D(68.f, 36.f), HeavyCancels, S.ThemeColor);
		M5H.SelfImpulse = FVector2D(250.f, 0.f);
		S.Moves.Add("5H", M5H);

		// Lows & Anti-Air
		S.Moves.Add("2L", MakeMove("2L", TEXT("Shin Check (2L Low)"), TEXT("2L"), false, EAttackHeight::Low, 6, 3, 9, 350, 13, 11, 6, FVector2D(90.f, 40.f), FVector2D(50.f, 22.f), LightCancels, S.ThemeColor));
		S.Moves.Add("2M", MakeMove("2M", TEXT("Lotus Sweep (2M Low)"), TEXT("2M_low"), false, EAttackHeight::Low, 9, 4, 15, 700, 19, 14, 9, FVector2D(128.f, 36.f), FVector2D(70.f, 24.f), MediumCancels, S.ThemeColor));

		FDreamAshMoveDef M2H = MakeMove("2H", TEXT("Volcanic Uppercut (2H Anti-Air)"), TEXT("2H_antiair"), false, EAttackHeight::AntiAirGround, 8, 6, 19, 1060, 29, 15, 13, FVector2D(88.f, 190.f), FVector2D(54.f, 92.f), HeavyCancels | GC_JumpCancel, S.ThemeColor);
		M2H.bHeadInvulnerable = true;
		M2H.bLaunches = true;
		M2H.HitPushback = FVector2D(100.f, 870.f);
		S.Moves.Add("2H", M2H);

		// Forward Command Normals
		FDreamAshMoveDef M6L = MakeMove("6L", TEXT("Collar-Check Elbow (6L)"), TEXT("6L"), false, EAttackHeight::Mid, 7, 3, 9, 480, 16, 14, 8, FVector2D(94.f, 132.f), FVector2D(50.f, 26.f), CmdCancels | GC_Medium, S.ThemeColor);
		M6L.SelfImpulse = FVector2D(260.f, 0.f);
		S.Moves.Add("6L", M6L);

		FDreamAshMoveDef M6M = MakeMove("6M", TEXT("Axe-Knuckle Smash (6M Overhead)"), TEXT("6M_overhead"), false, EAttackHeight::Overhead, 20, 4, 14, 820, 20, 14, 11, FVector2D(112.f, 118.f), FVector2D(58.f, 50.f), CmdCancels, S.ThemeColor);
		M6M.SelfImpulse = FVector2D(260.f, 0.f);
		S.Moves.Add("6M", M6M);

		FDreamAshMoveDef M6H = MakeMove("6H", TEXT("Vajra Palm (6H)"), TEXT("6H"), false, EAttackHeight::Mid, 15, 5, 19, 1180, 27, 17, 14, FVector2D(138.f, 120.f), FVector2D(72.f, 38.f), CmdCancels, S.ThemeColor);
		M6H.SelfImpulse = FVector2D(420.f, 0.f);
		M6H.bWallBounce = true;
		M6H.HitPushback = FVector2D(580.f, 340.f);
		S.Moves.Add("6H", M6H);

		// Air Normals
		S.Moves.Add("jL", MakeMove("jL", TEXT("Air Knuckle (j.L)"), TEXT("jL"), true, EAttackHeight::Air, 5, 4, 8, 380, 14, 11, 6, FVector2D(78.f, 96.f), FVector2D(48.f, 28.f), LightCancels, S.ThemeColor));
		S.Moves.Add("jM", MakeMove("jM", TEXT("Air Heel (j.M)"), TEXT("jM"), true, EAttackHeight::Air, 8, 5, 11, 640, 17, 14, 9, FVector2D(98.f, 84.f), FVector2D(58.f, 34.f), MediumCancels, S.ThemeColor));
		S.Moves.Add("jH", MakeMove("jH", TEXT("Meteor Sledge (j.H)"), TEXT("jH"), true, EAttackHeight::Air, 11, 5, 15, 940, 21, 17, 12, FVector2D(108.f, 68.f), FVector2D(64.f, 44.f), HeavyCancels, S.ThemeColor));

		// 6H holds the opponent in place for the accelerating orb confirm.
		auto& Palm = S.Moves.FindChecked("6H");
		Palm.bWallBounce = false;
		Palm.HitPushback = FVector2D(72, 0);
		Palm.HitstunFrames = 32;
		S.Moves.FindChecked("5L").HitPushback.X = 95;
		S.Moves.FindChecked("5M").HitPushback.X = 115;
		S.Moves.FindChecked("5H").HitPushback.X = 110;

		auto Orb = MakeMove("5S1", TEXT("Dawn Seed"), TEXT("cast"), false, EAttackHeight::Mid,
			10, 3, 26, 710, 28, 15, 9, FVector2D(92,122), FVector2D(44,34), SpecCancels, S.ThemeColor);
		Orb.bSpawnsProjectile = Orb.bAccelerates = true;
		Orb.ProjectileSpeed = FVector2D(120,0);
		Orb.HitPushback = FVector2D(140,0);
		S.Moves.Add("5S1", Orb);
		Orb.MoveId = "2S1";
		Orb.DisplayName = TEXT("Ascending Dawn");
		Orb.ProjectileSpeed = FVector2D(85,85);
		S.Moves.Add("2S1", Orb);
		auto Ray = MakeMove("6S1", TEXT("Meridian Ray"), TEXT("cast"), false, EAttackHeight::Mid,
			15, 3, 26, 840, 34, 14, 11, FVector2D(110,130), FVector2D(88,19), SpecCancels, S.ThemeColor);
		Ray.bSpawnsProjectile = Ray.bWallBounce = true;
		Ray.ProjectileSpeed = FVector2D(3100,0);
		Ray.HitPushback = FVector2D(1420,450);
		S.Moves.Add("6S1", Ray);
		auto Prayer = MakeMove("5S2", TEXT("Prayer Bead"), TEXT("cast"), false, EAttackHeight::Mid,
			10, 1, 16, 0, 0, 0, 0, FVector2D::ZeroVector, FVector2D::ZeroVector, GC_None, S.ThemeColor);
		Prayer.bUtility = true;
		S.Moves.Add("5S2", Prayer);
		auto Step = MakeMove("6S2", TEXT("Passing Bell"), TEXT("thrust"), false, EAttackHeight::Mid,
			6, 12, 20, 800, 24, 13, 11, FVector2D(32,111), FVector2D(70,72), GC_None, S.ThemeColor);
		Step.bPiercingStep = true;
		Step.HitPushback = FVector2D(120,0);
		S.Moves.Add("6S2", Step);
		auto Stomp=MakeMove("jS1",TEXT("Solar Impact"),TEXT("ember"),true,H::Mid,
			0,1,19,700,27,15,9,{78,46},{71,47},GC_None,S.ThemeColor);
		Stomp.bSpawnsProjectile=true; Stomp.Pattern="Quake";
		Stomp.ProjectileSpeed={1340,0}; Stomp.HitPushback={330,400};
		S.Moves.Add("jS1",Stomp);
		auto Rise=MakeMove("jS2",TEXT("Phoenix Fist"),TEXT("ember"),true,H::Air,
			5,10,20,880,27,15,9,{69,188},{72,107},GC_None,S.ThemeColor);
		Rise.Pattern="Phoenix"; Rise.bLaunches=true; Rise.HitPushback={155,820};
		S.Moves.Add("jS2",Rise);
		auto Burst = MakeMove("2S2", TEXT("Broken Vow"), TEXT("burst"), false, EAttackHeight::Mid,
			0, 4, 27, 1000, 28, 12, 11, FVector2D(0,106), FVector2D(240,165), GC_None, S.ThemeColor);
		Burst.bBurst = Burst.bFullStartupInvuln = Burst.bHardKnockdown = true;
		Burst.HitPushback = FVector2D(400,340);
		S.Moves.Add("2S2", Burst);
		auto Eclipse = MakeMove("Super", TEXT("Ten Suns Descending"), TEXT("super"), false, EAttackHeight::Mid,
			0, 7, 39, 3100, 44, 17, 21, FVector2D(166,134), FVector2D(174,128), GC_None, S.ThemeColor);
		Eclipse.MeterCost = 5000;
		Eclipse.MeterGainOnHit = 0;
		Eclipse.bFullStartupInvuln = Eclipse.bLaunches = Eclipse.bHardKnockdown = true;
		Eclipse.HitPushback = FVector2D(420,860);
		S.Moves.Add("Super", Eclipse);
	}
	else if (CharacterId==Id::Mule)
	{
		S.DisplayName = TEXT("Mule");
		S.Title = TEXT("Iron Sentinel");
		S.FolderKey = TEXT("mule");
		S.MaxHP = 15000;
		S.WalkForwardSpeed = 300.f;
		S.WalkBackwardSpeed = 235.f;
		S.DashSpeed = 760.f;
		S.DashFrames = 16;
		S.JumpVelocityZ = 910.f;
		S.ForwardJumpSpeedX = 330.f;
		S.MaxAirJumps = 0;
		S.MaxAirDashes = 0;
		S.AirDashSpeed = 740.f;
		S.StandingHurtboxHalf = FVector2D(68.f, 132.f);
		S.CrouchingHurtboxHalf = FVector2D(72.f, 92.f);
		S.PushboxHalf = FVector2D(58.f, 110.f);
		S.ThemeColor = FLinearColor(0.0f, 0.88f, 1.0f, 1.f);

		S.Moves.Add("5L", MakeMove("5L", TEXT("Piston Knuckle (5L)"), TEXT("5L"), false, EAttackHeight::Mid, 6, 4, 10, 460, 14, 12, 7, FVector2D(116.f, 142.f), FVector2D(58.f, 30.f), LightCancels, S.ThemeColor));
		S.Moves.Add("5M", MakeMove("5M", TEXT("Steel Side Kick (5M)"), TEXT("5M"), false, EAttackHeight::Mid, 10, 5, 15, 820, 19, 16, 10, FVector2D(156.f, 138.f), FVector2D(84.f, 38.f), MediumCancels, S.ThemeColor));
		FDreamAshMoveDef M5H = MakeMove("5H", TEXT("Rocket Gauntlet Smash (5H)"), TEXT("5H"), false, EAttackHeight::Mid, 15, 5, 21, 1280, 24, 19, 15, FVector2D(186.f, 136.f), FVector2D(98.f, 46.f), HeavyCancels, S.ThemeColor);
		M5H.bHasSuperArmor = true;
		S.Moves.Add("5H", M5H);

		// Lows & Anti-Air
		S.Moves.Add("2L", MakeMove("2L", TEXT("Hydraulic Stomp (2L Low)"), TEXT("2L"), false, EAttackHeight::Low, 7, 4, 10, 440, 14, 12, 7, FVector2D(108.f, 44.f), FVector2D(58.f, 26.f), LightCancels, S.ThemeColor));
		S.Moves.Add("2M", MakeMove("2M", TEXT("Extendo-Cable Sweep (2M Long Low)"), TEXT("2M_low"), false, EAttackHeight::Low, 11, 5, 17, 860, 20, 15, 11, FVector2D(176.f, 38.f), FVector2D(96.f, 26.f), MediumCancels, S.ThemeColor));

		FDreamAshMoveDef M2H = MakeMove("2H", TEXT("Skyhook (2H)"), TEXT("2H_antiair"), false, EAttackHeight::AntiAirGround, 9, 7, 20, 1260, 30, 17, 14, FVector2D(112.f, 218.f), FVector2D(76.f, 106.f), HeavyCancels, S.ThemeColor);
		M2H.bHeadInvulnerable = true;
		M2H.bLaunches = true;
		M2H.HitPushback = FVector2D(120.f, 900.f);
		S.Moves.Add("2H", M2H);

		// Forward Command Normals
		S.Moves.Add("6L", MakeMove("6L", TEXT("Twin-Rivet Headbutt (6L)"), TEXT("6L"), false, EAttackHeight::Mid, 8, 4, 10, 560, 17, 15, 9, FVector2D(106.f, 148.f), FVector2D(56.f, 34.f), CmdCancels | GC_Medium, S.ThemeColor));

		FDreamAshMoveDef M6M = MakeMove("6M", TEXT("Hydraulic Hammer Slam (6M Overhead)"), TEXT("6M_overhead"), false, EAttackHeight::Overhead, 23, 5, 15, 980, 23, 16, 13, FVector2D(142.f, 122.f), FVector2D(74.f, 62.f), CmdCancels, S.ThemeColor);
		M6M.bHasSuperArmor = true;
		S.Moves.Add("6M", M6M);

		FDreamAshMoveDef M6H = MakeMove("6H", TEXT("Pile Driver (6H)"), TEXT("6H"), false, EAttackHeight::Mid, 17, 6, 21, 1450, 29, 20, 16, FVector2D(188.f, 134.f), FVector2D(98.f, 44.f), CmdCancels, S.ThemeColor);
		M6H.SelfImpulse = FVector2D(380.f, 0.f);
		M6H.bWallBounce = true;
		M6H.HitPushback = FVector2D(660.f, 360.f);
		S.Moves.Add("6H", M6H);

		// Air Normals
		S.Moves.Add("jL", MakeMove("jL", TEXT("Air Piston Jab (j.L)"), TEXT("jL"), true, EAttackHeight::Air, 6, 4, 9, 450, 15, 12, 7, FVector2D(98.f, 108.f), FVector2D(56.f, 32.f), LightCancels, S.ThemeColor));
		S.Moves.Add("jM", MakeMove("jM", TEXT("Thruster Kick (j.M)"), TEXT("jM"), true, EAttackHeight::Air, 9, 5, 12, 780, 18, 15, 10, FVector2D(124.f, 92.f), FVector2D(68.f, 38.f), MediumCancels, S.ThemeColor));
		S.Moves.Add("jH", MakeMove("jH", TEXT("Giga Anchor Drop (j.H)"), TEXT("jH"), true, EAttackHeight::Air, 12, 6, 16, 1140, 23, 19, 14, FVector2D(132.f, 72.f), FVector2D(78.f, 52.f), HeavyCancels, S.ThemeColor));

		// Specialty (Triangle = Plasma Ordinance) & Alt (R1 = Super-Armored Titan Grasp / Seismic Quake)
		for(auto& Pair:S.Moves)
		{
			Pair.Value.Damage=Pair.Value.Damage*63/100;
			Pair.Value.bHasSuperArmor=false;
		}
		auto& Jab=S.Moves.FindChecked("5L");
		Jab.HitPushback={12,0};
		Jab.BlockPushback={12,0};
		Jab.RecoveryFrames=8;
		Jab.CancelMask &= ~GC_SelfRapid;
		S.Moves.FindChecked("2M").bHardKnockdown=true;
		auto& Charge=S.Moves.FindChecked("6H");
		Charge.bWallBounce=false;
		Charge.Height=H::Overhead;
		Charge.Pattern="Hammer";
		auto& Sky=S.Moves.FindChecked("2H");
		Sky.Height=H::Throw;
		Sky.Pattern="Skyhook";
		Sky.CancelMask=GC_DashCancel;
		Sky.Hitbox.CenterOffset={84,239}; Sky.Hitbox.HalfExtents={85,117};
		Sky.HitstopFrames=5;
		auto Grab=MakeMove("5S2",TEXT("Monastery Suplex"),TEXT("skill"),false,H::Throw,5,4,26,840,35,0,12,{78,104},{42,65},GC_DashCancel,S.ThemeColor);
		Grab.Pattern="Suplex"; Grab.HitstopFrames=4;
		Grab.bLaunches=true;
		S.Moves.Add("5S2",Grab);
		Grab.MoveId="2S2";
		S.Moves.Add("2S2",Grab);
		Grab.MoveId="6S2";
		Grab.DisplayName=TEXT("Rail Suplex");
		Grab.StartupFrames=19; Grab.ActiveFrames=6;
		S.Moves.Add("6S2",Grab);
		auto Wall=MakeMove("5S1",TEXT("Ablative Field"),TEXT("skill"),false,H::Mid,0,1,0,0,0,0,0,{0,0},{0,0},0,S.ThemeColor);
		Wall.Pattern="Shield";
		Wall.bUtility=true;
		S.Moves.Add("5S1",Wall);
		Spell("6S1",TEXT("Siege Plate"),"Plate",10,840,34,{100,122},{33,116},{970,0});
		auto& Plate=S.Moves.FindChecked("6S1");
		Plate.bWallBounce=true; Plate.HitPushback={1420,450};
		Plate.BlockstunFrames=14; Plate.HitstopFrames=11;
		auto Ram=MakeMove("jS2",TEXT("Orbital Driver"),TEXT("rocket"),true,H::Throw,
			6,9,22,1160,38,0,5,{73,116},{83,101},GC_None,S.ThemeColor);
		Ram.bLaunches=true; Ram.bWallBounce=true; Ram.Pattern="Rocket"; Ram.HitPushback={1440,525};
		S.Moves.Add("jS2",Ram);

		FDreamAshMoveDef Super = MakeMove("Super", TEXT("Core Meltdown"), TEXT("super_distortion"), false, EAttackHeight::Mid, 8, 12, 26, 2450, 42, 25, 24, FVector2D(0, 120), FVector2D(325, 230), GC_None, S.ThemeColor);
		Super.MeterCost = 5000;
		Super.MeterGainOnHit = 0;
		Super.ChipDamage = 420;
		Super.bFullStartupInvuln = true;
		Super.bLaunches = true;
		Super.bHardKnockdown = true;
		Super.HitPushback = FVector2D(640.f, 780.f);
		S.Moves.Add("Super", Super);
	}

	else if(CharacterId==Id::David)
	{
		S=BuildCharacterSpec(Id::Reiju);
		S.Id=Id::David;
		S.Moves.Remove("jS1"); S.Moves.Remove("jS2");
		S.FolderKey=TEXT("david");
		S.DisplayName=TEXT("Priest David");
		S.Title=TEXT("Apostle of Dawn");
		S.MaxHP=15000;
		S.ThemeColor=FLinearColor(1,.74f,.25f);
		Spell("5S1",TEXT("Consecration"),"Fire",9,200,24,{137,63},{71,63},{0,0});
		Spell("6S1",TEXT("Via Crucis"),"Cross",10,670,26,{89,107},{41,51},{840,0});
		Spell("2S1",TEXT("Sanctuary"),"Orbit",10,350,20,{0,113},{34,37},{0,0});
		Spell("jS1",TEXT("Heaven's Decree"),"Decree",10,620,24,{78,86},{40,44},{760,-740});
		auto& Decree=S.Moves.FindChecked("jS1");
		Decree.bAirMove=true; Decree.Height=H::Air; Decree.RecoveryFrames=20;
		Decree.HitPushback={120,-240}; Decree.CancelMask=GC_Special|GC_SuperDistortion|GC_DashCancel;
		auto Heal=MakeMove("5S2",TEXT("Benediction"),TEXT("skill"),false,H::Mid,0,30,0,0,0,0,0,{0,0},{0,0},0,S.ThemeColor);
		Heal.bFullStartupInvuln=Heal.bUtility=true; Heal.Pattern="Heal";
		S.Moves.Remove("2S2"); S.Moves.Remove("6S2");
		S.Moves.Add("5S2",Heal);
		auto Axe=MakeMove("jS2",TEXT("Penance Axe"),TEXT("jH"),true,H::Air,11,16,14,880,28,16,11,{66,62},{64,58},GC_DashCancel,S.ThemeColor);
		Axe.Pattern="Penance"; Axe.HitPushback={140,260}; Axe.BlockPushback={140,0};
		S.Moves.Add("jS2",Axe);
		auto& Bind=S.Moves.FindChecked("Super");
		Bind.DisplayName=TEXT("Chains of Absolution");
		Bind.Pattern="Chains"; Bind.Height=H::Low; Bind.Damage=1100;
		Bind.HitstunFrames=240;
		Bind.bHardKnockdown=Bind.bLaunches=false;
		Bind.Hitbox.CenterOffset={245,42}; Bind.Hitbox.HalfExtents={261,44}; Bind.HitPushback={0,0};
	}
	else if(CharacterId==Id::Viardic)
	{
		S.DisplayName=TEXT("Viardic");
		S.Title=TEXT("The Silent Sovereign");
		S.FolderKey=TEXT("viardic");
		S.ThemeColor={1.f,.68f,.36f,1.f};
		S.WalkForwardSpeed=380; S.WalkBackwardSpeed=305;
		S.DashSpeed=1310; S.DashFrames=10; S.BackdashFrames=12; S.BackdashInvulnFrames=5;
		S.AirDashSpeed=1100; S.AirDashFrames=11;
		S.JumpVelocityZ=1015; S.ForwardJumpSpeedX=435;
		S.StandingHurtboxHalf={55,129}; S.CrouchingHurtboxHalf={61,79}; S.PushboxHalf={47,106};
		auto Blade=[&](FName Key,const TCHAR* Name,const TCHAR* Bank,H Height,int Start,int Active,int End,
			int Dmg,int Stun,int Block,int Stop,FVector2D Center,FVector2D Half,uint32 Cancel)->FDreamAshMoveDef&
		{
			auto M=MakeMove(Key,Name,Bank,Height==H::Air,Height,Start,Active,End,Dmg,Stun,Block,Stop,Center,Half,Cancel,S.ThemeColor);
			M.HitPushback={Dmg<500?58.:109.,0};
			M.BlockPushback={Dmg<500?92.:169.,0};
			return S.Moves.Add(Key,M);
		};
		Blade("5L",TEXT("Crosscut"),TEXT("slice"),H::Mid,5,3,8,380,13,9,6,{77,157},{54,43},LightCancels);
		Blade("6L",TEXT("Dismissal"),TEXT("arc"),H::Mid,7,3,9,420,15,10,6,{96,125},{63,32},LightCancels).SelfImpulse={210,0};
		Blade("2L",TEXT("Pinprick"),TEXT("low"),H::Low,6,3,9,350,13,9,6,{85,45},{54,26},LightCancels);
		Blade("jL",TEXT("Bent Knee"),TEXT("air"),H::Air,5,4,7,325,13,9,5,{64,104},{54,51},LightCancels);
		Blade("5M",TEXT("Straight Point"),TEXT("point"),H::Mid,8,3,12,545,18,12,7,{112,176},{92,39},MediumCancels);
		Blade("2M",TEXT("Low Line"),TEXT("low"),H::Low,9,4,13,565,18,13,7,{111,49},{94,25},MediumCancels);
		Blade("6M",TEXT("Crown Splitter"),TEXT("arc"),H::Overhead,15,4,14,655,19,12,9,{103,136},{81,69},CmdCancels).SelfImpulse={340,0};
		Blade("jM",TEXT("Silver Thread"),TEXT("air"),H::Air,7,4,11,535,17,12,7,{110,136},{94,44},MediumCancels|GC_JumpCancel);
		Blade("5H",TEXT("Long Measure"),TEXT("point"),H::Mid,13,4,19,855,22,14,10,{135,151},{116,40},HeavyCancels).SelfImpulse={340,0};
		auto& Rise=Blade("2H",TEXT("Spire"),TEXT("low"),H::AntiAirGround,9,5,18,805,27,13,10,{68,189},{65,101},HeavyCancels|GC_JumpCancel);
		Rise.bHeadInvulnerable=Rise.bLaunches=true; Rise.HitPushback={81,885};
		Blade("6H",TEXT("Ascension"),TEXT("arc"),H::Mid,14,5,17,900,26,14,11,{113,154},{81,82},CmdCancels).SelfImpulse={415,0};
		Blade("jH",TEXT("Falling Star"),TEXT("air"),H::Air,10,6,14,755,21,14,10,{97,72},{91,68},HeavyCancels|GC_JumpCancel|GC_Heavy);
		auto& Cut=Blade("j2H",TEXT("Crimson Guillotine"),TEXT("air"),H::Air,
            ViardicCut::Windup,ViardicCut::Active,ViardicCut::Recover,1050,28,16,12,
            {28,13},{85,106},HeavyCancels);
        Cut.Pattern="Guillotine"; Cut.bHardKnockdown=true;
        Cut.HitPushback={193,-1040};

		for(FName Key:{FName("5S1"),FName("6S1"),FName("2S1"),FName("jS1")})
		{
			auto& M=Blade(Key,Key=="2S1"?TEXT("Low Parry"):TEXT("High Parry"),TEXT("guard"),H::Mid,0,10,12,0,0,0,0,{0,0},{0,0},GC_None);
			M.bUtility=true; M.Pattern="Parry"; M.bAirMove=Key=="jS1"; M.MeterGainOnHit=0;
		}
		auto& Riposte=Blade("Riposte",TEXT("Rebuttal"),TEXT("finale"),H::Mid,0,1,0,1050,28,14,10,{88,124},{88,119},GC_None);
		Riposte.HitPushback={165,505}; Riposte.bLaunches=true;
		for(FName Key:{FName("5S2"),FName("6S2"),FName("2S2"),FName("jS2")})
		{
			auto& M=Blade(Key,TEXT("Vanish"),TEXT("motion"),H::Mid,0,6,7,0,0,0,0,{0,0},{0,0},GC_None);
			M.Pattern="Vanish"; M.bUtility=M.bFullStartupInvuln=true; M.bAirMove=Key=="jS2"; M.MeterGainOnHit=0;
		}
		auto& Finale=Blade("Super",TEXT("Last Word"),TEXT("finale"),H::Mid,0,6,39,2350,41,16,14,{179,130},{170,87},GC_None);
		Finale.MeterCost=5000; Finale.Pattern="LastWord"; Finale.bFullStartupInvuln=Finale.bHardKnockdown=true;
		Finale.HitPushback={620,460}; Finale.SelfImpulse={920,0};
	}
	else if(CharacterId==Id::Yuriho)
	{
		S.DisplayName=TEXT("Yuriho");
		S.Title=TEXT("Rain for Hire");
		S.FolderKey=TEXT("yuriho");
		S.MaxHP=15000;
		S.ThemeColor={.12f,.84f,1.f,1.f};
		S.WalkForwardSpeed=535; S.WalkBackwardSpeed=425;
		S.DashSpeed=1170; S.DashFrames=12; S.BackdashFrames=13;
		S.JumpVelocityZ=990; S.ForwardJumpSpeedX=505;
		S.AirDashSpeed=1010; S.AirDashFrames=12;
		S.StandingHurtboxHalf={46,89}; S.CrouchingHurtboxHalf={49,60};
		S.PushboxHalf={36,78};
		auto Strike=[&](FName Key,const TCHAR* Label,const TCHAR* Bank,H Height,int Start,int Active,int Recovery,
			int Damage,int Stun,int Block,int Stop,FVector2D Center,FVector2D Half,uint32 Cancels)->FDreamAshMoveDef&
		{
			auto M=MakeMove(Key,Label,Bank,Height==H::Air,Height,Start,Active,Recovery,Damage,Stun,Block,Stop,Center,Half,Cancels,S.ThemeColor);
			M.HitPushback={78,0};
			return S.Moves.Add(Key,M);
		};
		Strike("5L",TEXT("Knock Twice"),TEXT("l5"),H::Mid,4,2,6,285,11,8,4,{77,123},{46,23},LightCancels);
		Strike("6L",TEXT("Doorstep"),TEXT("l6"),H::Mid,5,3,8,340,14,10,5,{83,145},{48,24},LightCancels).SelfImpulse={315,0};
		Strike("2L",TEXT("Loose Change"),TEXT("l2"),H::Low,5,2,7,275,12,9,4,{77,40},{47,22},LightCancels);
		Strike("jL",TEXT("Short Notice"),TEXT("lj"),H::Air,4,4,7,290,12,9,5,{76,92},{45,37},LightCancels);
		Strike("5M",TEXT("Turnstile"),TEXT("m5"),H::Mid,6,4,10,505,16,12,7,{100,115},{65,31},MediumCancels).SelfImpulse={170,0};
		Strike("2M",TEXT("Gutter Spin"),TEXT("m2"),H::Low,7,4,12,525,18,12,7,{101,28},{67,24},MediumCancels).SelfImpulse={205,0};
		Strike("6M",TEXT("Clock Hand"),TEXT("m6"),H::Overhead,13,4,12,660,20,12,9,{94,135},{55,59},CmdCancels).SelfImpulse={355,0};
		Strike("jM",TEXT("Pinwheel"),TEXT("mj"),H::Air,6,5,10,510,17,13,7,{88,82},{60,43},MediumCancels|GC_JumpCancel);
		Strike("5H",TEXT("Cut the Thread"),TEXT("h5"),H::Mid,8,3,14,755,21,14,9,{109,112},{69,36},HeavyCancels).SelfImpulse={295,0};
		auto& Rise=Strike("2H",TEXT("Reverse Draw"),TEXT("h2"),H::AntiAirGround,7,5,17,795,27,13,10,{61,180},{57,89},HeavyCancels|GC_JumpCancel);
		Rise.bHeadInvulnerable=Rise.bLaunches=true;
		Rise.HitPushback={83,794};
		Strike("6H",TEXT("Spiral Stair"),TEXT("h6"),H::Mid,10,5,15,870,26,15,10,{103,144},{63,74},CmdCancels).SelfImpulse={435,0};
		Strike("jH",TEXT("Black Kite"),TEXT("hj"),H::Air,8,5,13,730,20,15,10,{83,69},{64,53},HeavyCancels|GC_JumpCancel);

		auto Blade=[&](FName Key,const TCHAR* Label,const TCHAR* Bank,FName Pattern,int Start,int Recovery,
			int Damage,int Stun,int Block,int Stop,FVector2D Spawn,FVector2D Half,FVector2D Speed)
		{
			auto& M=Strike(Key,Label,Bank,H::Mid,Start,1,Recovery,Damage,Stun,Block,Stop,Spawn,Half,SpecCancels);
			M.bSpawnsProjectile=true;
			M.ProjectileSpeed=Speed;
			M.Pattern=Pattern;
			M.MeterGainOnHit=Damage<300 ? 95:360;
			M.HitPushback={45,0};
			M.BlockPushback={95,0};
		};
		Blade("5S1",TEXT("Petty Cash"),TEXT("kunai"),"Kunai",5,7,145,6,4,3,{81,114},{25,9},{1310,0});
		Blade("6S1",TEXT("Fuma"),TEXT("fuma"),"Fuma",15,20,1020,60,17,11,{84,109},{47,47},{340,0});
		Blade("2S1",TEXT("Exit Wounds"),TEXT("rain"),"ScatterKnife",12,13,215,10,7,4,{53,81},{16,14},{0,-980});
		Blade("jS1",TEXT("Cloudburst"),TEXT("rain"),"Kunai",6,10,195,8,6,4,{58,79},{18,14},{985,-900});
		S.Moves.FindChecked("jS1").bAirMove=true;
		auto& Mark=Strike("6S2",TEXT("Shadowself"),TEXT("seal"),H::Mid,0,1,6,0,0,0,0,{0,0},{0,0},0);
		Mark.bUtility=true; Mark.Pattern="ShadowPlace";
		auto& Blink=Strike("5S2",TEXT("Rain Check"),TEXT("seal"),H::Mid,0,1,4,0,0,0,0,{0,0},{0,0},0);
		Blink.bUtility=true; Blink.Pattern="ShadowReturn";
		auto& Finale=Strike("Super",TEXT("Mirror Slice"),TEXT("super"),H::Mid,0,29,19,2150,40,10,11,{132,101},{126,90},0);
		Finale.MeterCost=5000; Finale.bFullStartupInvuln=false;
		Finale.Pattern="MirrorSlice"; Finale.bHardKnockdown=true;
		Finale.HitPushback={570,465}; Finale.SelfImpulse={1130,0};
	}
	else
	{
		S=BuildCharacterSpec(Id::Carmilla);
		S.Moves.Reset();
		S.Id=Id::Ludora;
		S.FolderKey=TEXT("ludora");
		S.DisplayName=TEXT("Ludora");
		S.Title=TEXT("The Marionettist");
		S.MaxHP=15000;
		S.WalkForwardSpeed=450; S.WalkBackwardSpeed=360;
		S.DashSpeed*=1.2f;
		S.AirDashSpeed*=1.2f;
		S.ForwardJumpSpeedX*=1.2f;
		S.ThemeColor=FLinearColor(.7f,.18f,1);
		// A/B/C use the roster's L/M/H inputs. Contact is the third drawing
		// of each dedicated sheet. Movement and cancel rules remain on the move.
		auto Normal=[&](FName Key,const TCHAR* Label,const TCHAR* Sheet,H Height,
			int Start,int Active,int Recovery,int Damage,int Stun,int Block,int Stop,
			FVector2D Center,FVector2D Half,uint32 Cancels)->FDreamAshMoveDef&
		{
			auto M=MakeMove(Key,Label,Sheet,Height==H::Air,Height,Start,Active,Recovery,Damage,
				Stun,Block,Stop,Center,Half,Cancels,S.ThemeColor);
			M.HitPushback={Damage<500?36.:82.,0};
			M.BlockPushback={Damage<500?62.:144.,0};
			M.Pattern="Nocturne";
			return S.Moves.Add(Key,M);
		};
		Normal("5L",TEXT("Velvet Touch"),TEXT("lace5A"),H::Mid,5,3,8,380,14,10,6,{65,167},{35,35},LightCancels);
		Normal("2L",TEXT("Needlepoint"),TEXT("lace2A"),H::Low,6,3,9,350,14,10,6,{76,54},{48,26},LightCancels);
		Normal("5M",TEXT("Silk Stocking"),TEXT("lace5B"),H::Mid,8,4,12,540,17,13,8,{99,138},{54,37},MediumCancels);
		Normal("2M",TEXT("Hemline"),TEXT("lace2B"),H::Low,9,5,15,570,18,13,9,{106,29},{64,23},MediumCancels);
		Normal("6M",TEXT("Guillotine Waltz"),TEXT("lace6B"),H::Overhead,18,4,14,710,19,13,10,
			{91,133},{55,55},CmdCancels).SelfImpulse={238,0};
		Normal("5H",TEXT("Widow's Reach"),TEXT("lace5C"),H::Mid,12,5,17,810,22,16,11,
			{113,155},{62,42},HeavyCancels).SelfImpulse={180,0};
		auto& Rise=Normal("2H",TEXT("Witching Hour"),TEXT("lace2C"),H::AntiAirGround,9,6,18,890,28,15,12,
			{65,181},{53,84},HeavyCancels|GC_JumpCancel);
		Rise.bHeadInvulnerable=Rise.bLaunches=true;
		Rise.HitPushback={75,835};
		Normal("6H",TEXT("Moonrise"),TEXT("lace6C"),H::Mid,15,5,18,950,26,16,12,
			{85,167},{54,84},CmdCancels).SelfImpulse={325,0};
		Normal("jL",TEXT("Air Kiss"),TEXT("laceJA"),H::Air,5,4,8,340,14,11,6,{68,127},{40,38},LightCancels);
		Normal("jM",TEXT("Sky Waltz"),TEXT("laceJB"),H::Air,8,5,11,540,17,13,8,
			{95,117},{59,39},MediumCancels|GC_JumpCancel);
		Normal("jH",TEXT("Black Bell"),TEXT("laceJC"),H::Air,11,6,15,790,22,16,11,{88,56},{54,50},HeavyCancels);
		// Stay in the takeoff facing. The whole kick is behind Ludora in either direction.
		Normal("j2H",TEXT("Blindside"),TEXT("laceJ2C"),H::Air,9,7,14,700,21,15,10,{-76,54},{61,46},HeavyCancels);
		auto Shadow=[&](FName Key,const TCHAR* Label,H Height,int Start,int Dmg,FVector2D Center,FVector2D Half)
		{
			auto M=MakeMove(Key,Label,TEXT("shadow"),false,Height,Start,4,13,Dmg,18,12,5,Center,Half,0,S.ThemeColor);
			M.bRemote=true; M.HitPushback={55,0};
			M.bHardKnockdown=Key=="2M";
			M.bLaunches=Key=="2H";
			if(M.bLaunches) M.HitPushback={120,710};
			S.ShadowMoves.Add(Key,M);
		};
		Shadow("5L",TEXT("Echo"),H::Mid,5,340,{0,62},{94,65});
		Shadow("6L",TEXT("Doll Punch"),H::Mid,4,310,{52,81},{44,21});
		Shadow("2L",TEXT("Ankle Tap"),H::Low,5,290,{46,23},{44,21});
		Shadow("5M",TEXT("Iron Heel"),H::Mid,8,530,{68,98},{59,39});
		Shadow("6M",TEXT("Executioner"),H::Overhead,20,760,{70,125},{61,63});
		Shadow("2M",TEXT("Hangman's Sweep"),H::Low,10,540,{82,32},{75,25});
		Shadow("5H",TEXT("Three Talons"),H::Mid,7,220,{66,72},{63,47});
		Shadow("6H",TEXT("Ravager"),H::Mid,10,650,{77,63},{70,53});
		Shadow("2H",TEXT("Devour Sky"),H::AntiAirGround,7,640,{64,143},{62,105});
		for(auto Key:{"jL","jM","jH"}) Shadow(Key,TEXT("Veil Dive"),H::Air,4,440,{50,35},{64,49});
		Spell("5S1",TEXT("Duskfall"),"Rain",10,620,26,{164,470},{27,94},{0,-1350});
		Spell("6S1",TEXT("Night Lance"),"Lance",11,650,24,{100,120},{93,24},{1200,0});
		Spell("2S1",TEXT("Briar"),"Thorn",8,590,24,{110,30},{29,96},{0,1150});
		Spell("jS1",TEXT("Falling Star"),"Plunge",7,570,26,{50,94},{54,54},{950,-1030});
		for(auto Key:{"5S1","6S1","2S1","jS1"})
		{
			auto& Lance=S.Moves.FindChecked(Key);
			Lance.StartupFrames=FMath::RoundToInt(Lance.StartupFrames*AshLance::Windup);
			Lance.Hitbox.HalfExtents*=AshLance::Size;
			Lance.ProjectileSpeed*=AshLance::TravelRate;
		}
		S.Moves.FindChecked("jS1").bAirMove=true;
		S.Moves.FindChecked("jS1").Height=H::Air;
		S.Moves.FindChecked("5S1").Height=H::Overhead;
		S.Moves.FindChecked("2S1").Height=H::Low;
		for(auto Key:{"5H","6H","2H","jH"})
		{
			auto& M=S.ShadowMoves.FindChecked(Key);
			M.Hitbox.CenterOffset*=AshPuppet::BlobScale;
			M.Hitbox.HalfExtents*=AshPuppet::BlobScale;
		}
		auto Reset=MakeMove("5S2",TEXT("Curtain Call"),TEXT("skill"),false,H::Mid,0,1,17,0,0,0,0,{0,0},{0,0},0,S.ThemeColor);
		Reset.bUtility=true;
		S.Moves.Add("5S2",Reset); Reset.MoveId="6S2"; S.Moves.Add("6S2",Reset);
		auto Finale=MakeMove("Super",TEXT("Midnight Waltz"),TEXT("skill"),false,H::Low,0,4,54,890,22,13,8,{81,32},{81,32},0,S.ThemeColor);
		Finale.MeterCost=5000;
		Finale.bFullStartupInvuln=true; Finale.Pattern="Waltz"; Finale.HitPushback={15,0};
		S.Moves.Add("Super",Finale);
	}

	S.MaxAirJumps=CharacterId==Id::Mule ? 0 : CharacterId==Id::Yuriho ? 2 : 1;
	if(CharacterId==Id::Carmilla || CharacterId==Id::Yuriho)
	{
		const bool Vampire=CharacterId==Id::Carmilla;
		if(Vampire) S.Moves.FindChecked("jH").ActiveFrames=9;
		auto Link=MakeMove("jHH",Vampire?TEXT("Scarlet Vow"):TEXT("Crosswind"),TEXT("pursuit"),true,H::Air,
			4,6,12,Vampire?660:510,23,13,8,{92,78},{82,86},GC_SuperDistortion,S.ThemeColor);
		Link.Pattern=Vampire?"HeelDrive":"Crosswind";
		Link.bHardKnockdown=Vampire;
		Link.HitPushback={46,235};
		S.Moves.Add("jHH",Link);
		if(!Vampire)
		{
			auto End=MakeMove("jHHH",TEXT("Downpour"),TEXT("pursuit"),true,H::Air,
				5,6,14,825,36,13,11,{89,56},{82,95},GC_SuperDistortion,S.ThemeColor);
			End.bHardKnockdown=true;
			End.Pattern="Downpour";
			End.HitPushback={155,-1450};
			S.Moves.Add("jHHH",End);
		}
	}
	auto Sweep=MakeMove("3H",TEXT("Reaping Sweep"),TEXT("reap"),false,H::Low,13,5,22,
		CharacterId==Id::Mule?640:760,25,12,10,{103,27},{91,26},GC_None,S.ThemeColor);
	Sweep.bHardKnockdown=true;
	Sweep.Pattern="Sweep";
	Sweep.HitPushback={140,0};
	if(CharacterId==Id::Yuriho)
	{
		Sweep.AnimKey=TEXT("h3"); Sweep.DisplayName=TEXT("Tripwire");
		Sweep.StartupFrames=10; Sweep.ActiveFrames=4; Sweep.RecoveryFrames=19;
		Sweep.Damage=690; Sweep.SelfImpulse={810,0};
	}
	if(CharacterId==Id::Viardic)
	{
		Sweep.AnimKey=TEXT("low"); Sweep.DisplayName=TEXT("Hem Razor");
		Sweep.SelfImpulse={235,0}; Sweep.Hitbox.CenterOffset.X=119; Sweep.Hitbox.HalfExtents.X=108;
	}
	S.Moves.Add("3H",Sweep);
	for (auto* Bank : {&S.Moves,&S.ShadowMoves})
	for (auto& Entry : *Bank)
	{
		FDreamAshMoveDef& Move = Entry.Value;
		Move.AccentColor=S.ThemeColor;
		if(Move.Pattern!="ShadowReturn" && Entry.Key.ToString().EndsWith(TEXT("S2"))) Move.MeterCost=1000;
		// Standardize every 6B (6M) overhead across the roster (including Ludora's Marionette 6M) to 25f startup:
		// slow enough to react to raw, with generous hitstun & tight pushback so universal 6B -> 3C still links cleanly.
		if(Entry.Key=="6M")
		{
			if(CharacterId!=Id::David)
			{
				Move.RecoveryFrames=FMath::RoundToInt(Move.RecoveryFrames*1.2);
				Move.HitstunFrames=FMath::RoundToInt(Move.HitstunFrames*1.3);
			}
			if(Move.Height==EAttackHeight::Overhead)
			{
				Move.StartupFrames = 25;
				Move.HitstunFrames = FMath::Max(25, Move.HitstunFrames);
				if(!Move.bRemote && Move.SelfImpulse.X < 160.0)
				{
					Move.SelfImpulse.X = 165.0;
				}
			}
			Move.HitPushback.X = FMath::Min(Move.HitPushback.X, 85.0);
		}
		if(CharacterId!=Id::Yuriho && (Entry.Key=="5L" || Entry.Key=="2L"))
		{
			const bool Low=Entry.Key=="2L";
			Move.StartupFrames=Low?6:5; Move.ActiveFrames=3;
			Move.RecoveryFrames=Low?9:8; Move.Damage=Low?350:380;
			Move.HitstopFrames=6;
		}
		// Player normals start on press. Puppet normals start on release.
		// Preserve the beast's authored active durations and damage scaling.
		{
			const FName Key=Entry.Key;
			const bool Light=Key=="5L" || Key=="2L" || Key=="6L" || Key=="jL";
			const bool Medium=Key=="5M" || Key=="2M" || Key=="jM";
			const bool Heavy=Key=="5H" || Key=="2H" || Key=="6H" || Key=="3H" || Key=="jH" || Key=="j2H";
			if(Move.bRemote && Light)Move.Damage=(Move.Damage*3+2)/4;
			if(Move.bRemote && Heavy)
			{
				const int A=Move.StartupFrames;
				Move.ActiveFrames=AshPuppet::At(2,A+Move.ActiveFrames)-AshPuppet::At(2,A);
				Move.Damage=(Move.Damage*3+1)/2;
			}
			Move.bTimedNormal=Light || Medium || Heavy || Key=="6M";
			if(Light)
			{
				Move.StartupFrames=4;
				Move.ActiveFrames=4;
				Move.RecoveryFrames=4;
				Move.PunishFrames=1;
			}
			if(Medium || Heavy)
			{
				Move.StartupFrames=Heavy?8:7;
				Move.RecoveryFrames=Heavy?12:8;
			}
			if(Heavy || Key=="6M")Move.PunishFrames=9;
			if(Move.PunishFrames>0)
				Move.BlockstunFrames=Move.ActiveFrames+Move.RecoveryFrames-Move.PunishFrames;
		}
		if(Entry.Key=="5M") Move.CancelMask |= GC_Medium;
		if(Entry.Key=="5H" || Entry.Key=="6H") Move.CancelMask |= GC_JumpCancel;
		if(Entry.Key=="6H")
		{
			Move.bLaunches=true;
			Move.bHardKnockdown=Move.bWallBounce=false;
			Move.HitPushback={85,CharacterId==Id::Viardic?655.:585.};
			Move.HitstunFrames=FMath::Max(26,Move.HitstunFrames);
		}
		if (Entry.Key == "Super" && !Move.bUtility)
		{
			Move.StartupFrames = 0;
			// Mirror Slice spends 29 ticks on its cuts and has a drawn 19-tick exit.
            if(Move.Pattern!="MirrorSlice") Move.RecoveryFrames = FMath::Max(Move.RecoveryFrames, 38);
			Move.BlockPushback.X = 90;
			Move.CancelMask = GC_None;
		}
		Move.ChipDamage = Move.Height == EAttackHeight::Throw || Move.bBurst || Move.bUtility ? 0 :
			(Move.MeterCost == 5000 ? 40 : (Move.MoveId.ToString().Contains(TEXT("S")) ? 12 : 0));
	}
	// Add this after inheritance and normal retiming. In particular, David has
	// Reiju's ground normals, but no solar projectile or prayer-bead interactions.
	auto Alternate=[&](const TCHAR* Name, const TCHAR* Bank, FName Pattern, H Height,
		int Startup, int Recovery, int Damage, FVector2D Offset, FVector2D Radius, int Speed,
		int Stun, int Block, int Stop, FVector2D Push, bool Knockdown=false)
	{
		auto M=MakeMove("AltSuper",Name,Bank,false,Height,Startup,1,Recovery,Damage,Stun,Block,Stop,
			Offset,Radius,GC_None,S.ThemeColor);
		M.Pattern=Pattern;
		M.MeterCost=5000;
		M.MeterGainOnHit=0;
		M.ChipDamage=Damage==0 ? 0 : Pattern=="BlackSquall" ? 6 : 22;
		M.bSpawnsProjectile=true;
		M.ProjectileSpeed={double(Speed),0};
		M.HitPushback=Push;
		M.BlockPushback={Pattern=="BlackSquall"?26.:105.,0};
		M.bLaunches=Push.Y>0;
		M.bHardKnockdown=Knockdown;
		M.bUtility=Damage==0;
		S.Moves.Add(M.MoveId,M);
	};
	switch (CharacterId)
	{
	case Id::Carmilla:
		Alternate(TEXT("Bloodstorm"),TEXT("beckon"),"Bloodstorm",H::Mid,
			9,25,1540,{AshAlt::Storm::First,164},{AshAlt::Storm::Radius,164},0,34,16,10,{195,695},true);
		break;
	case Id::Reiju:
		Alternate(TEXT("Horizon Break"),TEXT("cast"),"HorizonBreak",H::Mid,
			12,27,1920,{96,117},{91,94},825,34,17,13,{460,545},true);
		break;
	case Id::Mule:
		Alternate(TEXT("Fault Line"),TEXT("skill"),"FaultLine",H::Low,
			14,25,1550,{93,43},{82,43},970,30,15,12,{380,335},true);
		break;
	case Id::Ludora:
		Alternate(TEXT("Briar Cage"),TEXT("skill"),"BriarCage",H::Mid,
			10,22,720,{233,146},{127,146},0,37,16,10,{43,0});
		break;
	case Id::David:
		Alternate(TEXT("Divine And Ballin"),TEXT("skill"),"HorizonBreak",H::Mid,
			12,27,1920,{96,117},{91,94},825,34,17,13,{460,545},true);
		break;
	case Id::Viardic:
		Alternate(TEXT("Ivory Verdict"),TEXT("finale"),"IvoryVerdict",H::Mid,
			10,26,1660,{0,164},{88,164},0,37,15,11,{115,660},true);
		break;
	case Id::Yuriho:
		Alternate(TEXT("Black Squall"),TEXT("seal"),"BlackSquall",H::Mid,
			10,24,475,{0,167},{142,166},0,15,10,3,{62,0});
		break;
	}
	return S;
}
