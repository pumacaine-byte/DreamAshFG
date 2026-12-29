#pragma once
#include "AshSpellId.h"
#include "ViardicCels.h"
#include "AshSpecialArt.h"
#include "DreamAshGameMode.h"
#include "DreamAshProjectile.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"

// Screen-space ink is projected with the battle camera. The contact pass
// runs afterwards so a blocked distortion always keeps its cyan rim.
namespace AshShow
{
    struct CanvasPass
    {
        FCanvasTriangleItem Layers{FCanvasUVTri{},GWhiteTexture};
        FCanvasTriangleItem Radiance{FCanvasUVTri{},GWhiteTexture};
        CanvasPass()
        {
            Layers.BlendMode=SE_BLEND_Translucent;
            Radiance.BlendMode=SE_BLEND_Additive;
            Layers.TriangleList.Reset();
            Radiance.TriangleList.Reset();
        }
        void Insert(Cue key,FVector2D origin,int side,double unit)
        {
            if(key.style==Art::None || key.alpha<=0)return;
            const auto point=[&](P p){return origin+FVector2D(p.x*unit*side,p.y*unit);};
            auto pen=[&](P a,P b,P c,Color x,Color y,Color z,bool add)
            {
                auto tint=[&](Color v)
                {
                    const float opacity=v.a*key.alpha;
                    return add?FLinearColor(v.r*opacity,v.g*opacity,v.b*opacity,1):FLinearColor(v.r,v.g,v.b,opacity);
                };
                auto& tri=(add?Radiance:Layers).TriangleList.AddDefaulted_GetRef();
                tri.V0_Pos=point(a);tri.V1_Pos=point(b);tri.V2_Pos=point(c);
                tri.V0_Color=tint(x);tri.V1_Color=tint(y);tri.V2_Color=tint(z);
                tri.V0_UV=tri.V1_UV=tri.V2_UV=FVector2D::ZeroVector;
            };
            Draw(key,pen);
        }
        void Submit(UCanvas* canvas)
        {
            if(!Layers.TriangleList.IsEmpty())canvas->DrawItem(Layers);
            if(!Radiance.TriangleList.IsEmpty())canvas->DrawItem(Radiance);
        }
    };

    // Keys with a world anchor remain behind when a move cancels or is
    // interrupted. Caster/puppet and projectile cues use their live transforms.
    template<class Emit> void FighterArt(const ADreamAshFighter& actor,const ADreamAshFighter& opponent,Emit& emit)
    {
        using Id=EDreamAshCharacterId;
        using St=EFighterState;
        const FVector2D origin=actor.PosXZ;
        const int side=actor.FacingSign,age=actor.StateFrame;
        const int clock=actor.Specials.clock;
        const auto& move=actor.ActiveMove;
        const bool attack=actor.State==St::Attack;
        for(int j=0;j<actor.Specials.count;j++)
        {
            const auto& event=actor.Specials.marks[j];
            Cue key=event.key;
            if(key.style==Art::Portal && attack && actor.CurrentMoveId=="5S1" && event.face==side &&
               ((Art(key.variant)==Art::Blood && actor.LastShownAnim==TEXT("S1_triangle") && actor.LastShownFrameIdx==2) ||
                (Art(key.variant)==Art::Seed && actor.LastShownAnim==TEXT("cast") && actor.LastShownFrameIdx==5)))
            {
                const P hand=CastHand(Art(key.variant));
                key.dx=hand.x+float((origin.X-event.x)*side);
                key.dy=hand.y+float(event.z-origin.Y);
            }
            if(key.style==Art::Feed)
            {
                key.dx=float((origin.X-event.x)*event.face);
                key.dy=float(event.z-origin.Y-126);
            }
            emit(key,{event.x,event.z},event.face);
        }
        if(actor.Bound>0)
            emit({Art::Bound,240-actor.Bound,0,0,0,false,Sat(actor.Bound/12.f)},origin+FVector2D(0,102),side);
        if(actor.InEclipse() && !actor.bCaught && !actor.IsFloorPinned() && actor.State!=St::Knockdown)
        {
            const auto& regalia=actor.Crown;
            if(regalia.last>=0)
                emit({Art::Vampire,regalia.last,regalia.lateral.position,-regalia.height.position,
                      int(regalia.head),true,Sat(actor.EclipseFrames/14.f)},origin,side);
        }
        if(actor.StormCarryTicks>0)
        {
            const int travel=actor.VelXZ.X==0 ? -side : (actor.VelXZ.X>0?1:-1);
            emit({Art::StormRide,AshAlt::Storm::Gap-actor.StormCarryTicks,float(std::abs(actor.VelXZ.X)/60.),0,actor.ComboCounter},
                origin+FVector2D(0,actor.State==St::CrouchHitstun?78.:114.),travel);
        }
        if(attack && actor.HeelTick>=0 && actor.HeelTick<11)
        {
            const int beat=actor.HeelTick;
            if(beat<4 || beat>=8)
                emit({Art::CrimsonHeel,beat},origin+FVector2D((beat<2?86.:80.)*side,beat<2?10.:23.),side);
        }
        if(actor.FumaStunned)
            emit({Art::Daze,age},origin+FVector2D(0,actor.State==St::CrouchHitstun?151:actor.Spec.StandingHurtboxHalf.Y*2+27),side);
        if(actor.Spec.Id==Id::Viardic && actor.ImpactPose==3)
            emit({Art::Rapier,0,176,-124,4},origin,side);
        if(actor.Spec.Id==Id::Viardic && attack && !move.bSpawnsProjectile)
        {
            const int beat=age-move.StartupFrames;
            if(move.Pattern=="Vanish" && age<move.ActiveFrames)
                emit({Art::Rapier,age,float(actor.VelXZ.X*side/16.),float(-actor.VelXZ.Y/16.),2},origin+FVector2D(0,138),side);
            else if(!move.bUtility && beat>=0 && beat<move.ActiveFrames && actor.CurrentMoveId!="jL" &&
                    actor.CurrentMoveId!="6L" && actor.CurrentMoveId!="5L" && actor.CurrentMoveId!="5M")
            {
                const auto Edge=ViardicCels::Steel(ViardicCels::Contact(actor.CurrentMoveId,beat));
                if(move.Pattern=="Guillotine")
                    emit({Art::Rapier,beat+2,float(Edge.Hand.X),float(-Edge.Hand.Y),5},origin,side);
                else
                    emit({Art::Rapier,beat,float(Edge.Tip.X),float(-Edge.Tip.Y),move.Pattern=="LastWord"?3:0},origin,side);
            }
        }
        if(actor.Spec.Id==Id::Yuriho && attack && !move.bUtility && !move.bSpawnsProjectile)
        {
            const auto name=actor.CurrentMoveId;
            const int path=name=="5M"?0:name=="2M"?1:name=="6M"?2:name=="jM"?3:name=="5H"?4:
                name=="2H"?5:name=="6H"?6:name=="3H"?7:name=="jH"?8:-1;
            const int tick=age-move.StartupFrames+((path==2 || path==5 || path==8)?2:1);
            if(path>=0 && tick>=0 && tick<10)
                emit({Art::NightCut,tick,0,0,path},origin,side);
        }
        if(attack && actor.CurrentMoveId=="AltSuper" && age<move.StartupFrames)
        {
            const float u=float(age+1)/move.StartupFrames;
            FVector2D hand(46*side,137);
            if(actor.Spec.Id==Id::Mule)hand={33.*side,179.+109.*u};
            // Follow the drawn fingertips as beckon changes from standing
            // to crouched. The crouching hand already touches the road.
            if(actor.Spec.Id==Id::Carmilla)
                hand=actor.LastShownFrameIdx==0?FVector2D(48.*side,118.):FVector2D(92.*side,10.);
            if(actor.Spec.Id==Id::Ludora)hand={59.*side,age<3?169.:age<6?182.:242.};
            if(actor.Spec.Id==Id::Yuriho)hand={39.*side,162.};
            if(move.bAirMove)
            {
                if(actor.Spec.Id==Id::Carmilla)hand={(actor.LastShownFrameIdx==0?29.:86.)*side,154.};
                if(actor.Spec.Id==Id::Reiju)hand={21.*side,136.+88.*u};
                if(actor.Spec.Id==Id::David)hand={56.*side,181.+37.*u};
                if(actor.Spec.Id==Id::Ludora)hand={53.*side,185.};
                if(actor.Spec.Id==Id::Yuriho)hand={33.*side,194.};
            }
            emit({Art::AltCharge,age,u,0,int(actor.Spec.Id)},origin+hand,side);
        }
        else if(actor.Spec.Id!=Id::Yuriho && attack && move.bSpawnsProjectile && age<move.StartupFrames && !actor.bProjectileSpawnedThisMove)
        {
            const Art shot=Projectile(move);
            if(shot!=Art::None && shot!=Art::Plate && shot!=Art::Wave)
            {
                FVector2D spot=move.Hitbox.CenterOffset;
                if(shot==Art::Dusk)spot.Y=5;
                else if(shot==Art::Dive && !move.bAirMove)spot=FVector2D(9,96);
                else if(shot==Art::Bat)spot.Y-=8;
                spot.X*=side;
                emit({Art::DrawIn,age,float(age+1)/move.StartupFrames,0,int(shot),actor.InEclipse()},origin+spot,side);
            }
        }
        if(actor.Spec.Id==Id::Reiju)
        {
            if(actor.IsPassing())emit({Art::Rush,clock},origin+FVector2D(0,114),actor.PassFrames>0?actor.PassSign:side);
            if(attack && actor.CurrentMoveId=="5S2")emit({Art::Prayer,age,0,0,actor.Beads},origin,side);
            if(attack && move.Pattern=="Phoenix" && age>=2 && age<22)emit({Art::Phoenix,age},origin,side);
            if(attack && move.Pattern=="Quake" && !actor.bProjectileSpawnedThisMove)emit({Art::Comet,age},origin,side);
        }
        if(actor.Spec.Id==Id::Mule)
        {
            const auto& bank=actor.LastShownAnim;
            const int k=actor.LastShownFrameIdx;
            if(k>=0 && !actor.bCaught && actor.CurrentHP>0)
            {
                static constexpr P idle[]={{9.8f,247.7f},{21.8f,236},{21.8f,235.1f},{9.8f,247.8f}};
                static constexpr P pace[]={{4.4f,244.9f},{22.6f,239.6f},{17.5f,240},{15,240.5f}};
                static constexpr P skill[]={{9.8f,247.7f},{21.8f,236},{21.8f,235.1f},{9.8f,247.8f},
                    {8.5f,244.2f},{15.8f,243},{49,189.1f},{46.6f,203.3f},{7,220.5f},{29.8f,195.5f},{-62.9f,214.3f},{-2.7f,243.7f}};
                static constexpr P base[]={{13.6f,244.2f},{27.8f,237.4f},{37.7f,219.6f},{37.5f,182.1f},
                    {38.8f,184.4f},{40,228.1f},{8.1f,243.8f},{80.8f,175.9f},{2.2f,244.4f}};
                static constexpr P link[]={{10.8f,246},{22.5f,234},{16.8f,247.5f},{-3.9f,243.9f},{26.7f,237.3f},{57.7f,217.7f},
                    {13.6f,234.3f},{6.8f,222.4f},{26.7f,180.1f},{4.3f,174.6f},{43.8f,166.5f},{26.5f,225.2f}};
                const P socket=bank==TEXT("idle") && k<4?idle[k]:bank==TEXT("pace") && k<4?pace[k]:
                    bank==TEXT("skill") && k<12?skill[k]:bank==TEXT("base") && k<9?base[k]:
                    bank==TEXT("link") && k<12?link[k]:P{};
                if(socket.y>0)
                    emit({Art::Visor,actor.AnimationTick(),0,0,bank==TEXT("idle") && !k?1:0,actor.bShield},
                        origin+FVector2D((socket.x+actor.Footwork.offset)*side,socket.y),side);
            }
            if(actor.bShield)emit({Art::Field,clock},origin+FVector2D(86*side,121),side);
            else if(attack && move.Pattern=="Plate" && age<move.StartupFrames)
                emit({Art::Field,age,0,0,0,false,Sat((age+1)/10.f)},origin+FVector2D((66+age*3)*side,122),side);
            if(attack && (move.Pattern=="Suplex" || move.Pattern=="Rocket" || move.Pattern=="Skyhook"))
            {
                if(actor.ThrowTick>=0 && opponent.bCaught)
                {
                    const auto lock=opponent.LockPoint;
                    if(move.Pattern=="Rocket" && actor.ThrowTick>=8)
                        for(int boot=0;boot<2;++boot)
                            emit({Art::Jet,actor.ThrowTick-8,actor.ExhaustAngle,0,boot},actor.RocketNozzle[boot],side);
                    emit({move.Pattern=="Rocket"?Art::Driver:Art::Suplex,actor.ThrowTick,
                          float(side*(origin.X-lock.X)),float(lock.Y-origin.Y-117)},lock,side);
                }
                else if(age<move.StartupFrames+move.ActiveFrames && !actor.bMoveHasConnected)
                {
                    const auto box=move.Hitbox.CenterOffset;
                    emit({Art::Grip,age,0,0,actor.CurrentMoveId=="6S2"?1:0,false,Sat((age+1)/5.f)},
                        origin+FVector2D(side*box.X,box.Y),side);
                }
            }
        }
        if(actor.Spec.Id==Id::Ludora)
        {
            if(attack && move.Pattern=="Nocturne")
            {
                const int t=age-move.StartupFrames;
                if(t>=-3 && t<=7)
                {
                    // Match the stroke to the hand or heel, even while crossing up.
                    const auto id=actor.CurrentMoveId;
                    const int path=id=="5L"?0:id=="2L"?1:id=="5M"?2:id=="2M"?3:id=="6M"?4:
                        id=="5H"?5:id=="2H"?6:id=="6H"?7:id=="jL"?8:id=="jM"?9:id=="jH"?10:11;
                    emit({Art::Lace,t+3,0,0,path},origin,side);
                }
            }
            for(int j=0;j<3;++j)
            {
                const auto& shadow=actor.Dolls[j];
                if(shadow.HP<=0 || actor.State==St::KO)continue;
                static constexpr uint16 controls[]={BTN_Light,BTN_Medium,BTN_Heavy};
                const bool piloted=(actor.HeldDolls&controls[j])!=0;
                if(shadow.Life>15)
                {
                    emit({Art::Wisp,shadow.Life,0,0,j,piloted,Sat((shadow.Life-15)/12.f)},shadow.Pos,shadow.Face);
                    if(piloted && actor.bConducting && actor.LastShownAnim==TEXT("link") &&
                       actor.LastShownFrameIdx>=4 && actor.LastShownFrameIdx<=7 && !actor.bCaught)
                    {
                        static constexpr P fingers[]={{35,153},{74,164},{89,180},{105,186}};
                        const P at=fingers[actor.LastShownFrameIdx-4];
                        const auto start=origin+FVector2D(at.x*side,at.y);
                        const auto end=shadow.Pos+FVector2D(0,j==0?102:j==1?160:184);
                        emit({Art::String,shadow.Life,float((end.X-start.X)*side),float(start.Y-end.Y),
                            j,false,Sat(actor.ConductorPose/7.f)},start,side);
                    }
                    else if(shadow.Tick>=0 && shadow.Tick<9 && actor.LastShownAnim==TEXT("link") &&
                            actor.LastShownFrameIdx==7 && !actor.bCaught)
                    {
                        const auto start=origin+FVector2D(105*side,186);
                        const auto end=shadow.Pos+FVector2D(0,j==0?102:j==1?160:184);
                        emit({Art::String,shadow.Life,float((end.X-start.X)*side),float(start.Y-end.Y),
                            j,false,1-Ease(shadow.Tick/9.f)},start,side);
                    }
                }
                if(shadow.Life>=27)continue;
                emit({Art::Thread,shadow.Life,float((shadow.Pos.X-origin.X)*side),
                    float(origin.Y-shadow.Pos.Y-7),j},origin,side);
            }
        }
        if(attack && move.Pattern=="Heal")emit({Art::Heal,age},origin,side);
        if(attack && move.Pattern=="Penance" && !actor.bMoveHasConnected)
            emit({Art::Penance,age,float(age>=move.StartupFrames?1:0)},origin,side);
    }

    template<class Project> void Battle(UCanvas* canvas,ADreamAshGameMode& game,Project project,double unit)
    {
        CanvasPass pass;
        auto emit=[&](Cue key,FVector2D world,int face){pass.Insert(key,project(world),face,unit);};
        FighterArt(*game.FighterP1,*game.FighterP2,emit);
        FighterArt(*game.FighterP2,*game.FighterP1,emit);
        for(ADreamAshProjectile* shot:game.Shots())
        {
            if(!IsValid(shot) || shot->IsExpired())continue;
            const Art style=Projectile(shot->GetMove());
            const auto* owner=shot->GetOwnerFighter();
            Cue key{style,shot->Age,0,0,0,owner && owner->InEclipse()};
            if(style==Art::Alt && owner)
            {
                key.variant=shot->AltStyle;
                key.dx=float(key.variant==0?shot->StormStride:shot->GetHalfExtents().X);
                key.dy=float(shot->GetHalfExtents().Y);
                key.age=shot->Age>0?shot->Age-1:0;
                const auto clock=AshAlt::Get(key.variant);
                if(key.variant==3)
                    key.alpha=.48f+.52f*Sat((clock.life-key.age)/12.f);
            }
            if(style==Art::Cross && shot->GetMove().Pattern=="Decree")
            {
                key.variant=1;
            }
            if(style==Art::Knife)
            {
                key.dx=float(shot->GetMove().ProjectileSpeed.X);
                key.dy=-float(shot->GetMove().ProjectileSpeed.Y);
            }
            // Use the same end envelope for the attack and its floor ornament.
            if(style==Art::Pyre || style==Art::Sanctuary || style==Art::Seal || style==Art::Rat)
            {
                const int limit=style==Art::Pyre?150:style==Art::Sanctuary?180:style==Art::Seal?120:240;
                key.alpha=.44f+.56f*Sat((limit-key.age)/12.f);
            }
            if(style==Art::Dusk)
            {
                const auto here=shot->GetPosXZ();
                emit({Art::DrawIn,shot->Age+10,1,0,int(style),false,Sat(float(here.Y)/108.f)},
                     {here.X,5},shot->GetFacing());
            }
            const bool lance=style>=Art::Dusk && style<=Art::Plunge;
            const bool storm=style==Art::Alt && key.variant==0;
            pass.Insert(key,project(storm?shot->Anchor:shot->GetPosXZ()),shot->GetFacing(),unit*(lance?AshLance::Size:1.f));
        }
        pass.Submit(canvas);
    }
}

