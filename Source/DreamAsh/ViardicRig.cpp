#include "ViardicRig.h"
#include "ViardicArt.h"
#include "ViardicCut.h"
#include "AshFighterArt.h"
#include "DreamAshFighter.h"
#include "ProceduralMeshComponent.h"
#include <cmath>

namespace ViardicRig
{
using P=FVector2D;
using St=EFighterState;
constexpr double Scale=.538*AshFighterArt::Scale/2.5;
constexpr double Radians=UE_DOUBLE_PI/180.;
static P Perp(P V){return {-V.Y,V.X};}
static double Angle(P V){return std::atan2(V.Y,V.X)/Radians;}
static P Rotate(P V,double D){return V*std::cos(D*Radians)+Perp(V)*std::sin(D*Radians);}
static double Unit(double T){return FMath::Clamp(T,0.,1.);}
static double Ease(double T){T=Unit(T); return T*T*(3.-2.*T);}

static Pose Blend(const Pose& A,const Pose& B,double W)
{
    Pose R;
    R.Hip=A.Hip+(B.Hip-A.Hip)*W;
    R.Back=A.Back+(B.Back-A.Back)*W;
    R.Front=A.Front+(B.Front-A.Front)*W;
    R.Hand=A.Hand+(B.Hand-A.Hand)*W;
    R.Free=A.Free+(B.Free-A.Free)*W;
    R.Lean=A.Lean+(B.Lean-A.Lean)*W;
    R.Look=A.Look+(B.Look-A.Look)*W;
    R.Turn=A.Turn+(B.Turn-A.Turn)*W;
    R.Roll=A.Roll+(B.Roll-A.Roll)*W;
    R.Blade=A.Blade+(B.Blade-A.Blade)*W;
    R.Toe=A.Toe+(B.Toe-A.Toe)*W;
    R.HeelAngle=A.HeelAngle+(B.HeelAngle-A.HeelAngle)*W;
    R.Wind=A.Wind+(B.Wind-A.Wind)*W;
    R.Lift=A.Lift+(B.Lift-A.Lift)*W;
    R.Fold=A.Fold+(B.Fold-A.Fold)*W;
    return R;
}

static Pose Quiet(double Time)
{
    // Two seconds per breath, smooth interpolation between the 12 idle beats.
    const double U=Time*UE_DOUBLE_PI/60., Rise=std::sin(U), Drift=std::sin(U-.72);
    Pose A;
    A.Hip+=P(12.*Drift,7.-9.*Rise);
    A.Lean=2.7*std::sin(U-.32); A.Look=-2.3*std::sin(U-.86);
    A.Turn=7*Rise; A.Roll=-2*Drift;
    A.Hand+=P(23*Drift,-14*std::sin(U-.95));
    A.Free+=P(-18*Drift,6*Rise); A.Blade=39+3.5*std::sin(U-1.25);
    return A;
}

static Pose Walk(const ADreamAshFighter& F)
{
    Pose A;
    const double Phase=F.Footwork.phase, Q=Phase*UE_DOUBLE_PI*.5;
    const double Swing=std::sin(Q), Bob=std::cos(2*Q);
    const double Dir=F.State==St::WalkForward?1.:-1.;
    // Half a cycle on the floor. Weight passes through the planted ankle
    // at exactly the rate at which the simulation advances the actor.
    auto Foot=[](double T,double Level,double& Pitch)->P
    {
        if(T>=4)T-=4;
        const double S=(T-2)*.5, Reach=AshCadence::Steps[6].travel*.25/Scale;
        const double Arc=T<2?0.:std::sin(S*UE_DOUBLE_PI);
        Pitch=Arc*(12.+18*std::cos(S*UE_DOUBLE_PI));
        return {732.+Reach*(T<2?1.-T:2.*Ease(S)-1.),Level-97*Arc*Arc};
    };
    A.Back=Foot(Phase+1.,1124,A.HeelAngle);
    A.Front=Foot(Phase+3.,1115,A.Toe);
    A.Hip={730+19*std::sin(2*Q-.25),484-20*Bob};
    A.Roll=6*Swing; A.Lean=3.7*Dir-4.2*Swing;
    A.Look=-2.7*Dir+2.5*std::sin(Q-.5);
    A.Turn=52+28*Swing;
    A.Hand={889+27*std::sin(Q-.45),425-24*Bob+18*Swing};
    A.Blade=-84+4.3*std::sin(Q-.7);
    A.Free={730-142*Swing,545+29*Bob};
    A.Wind=.32*Dir+.08*Swing;
    return A;
}

static Pose Low(double U)
{
    Pose A;
    A.Hip={651+10*std::sin(U),784+10*std::cos(U)};
    A.Back={417,1090}; A.Front={947,1115};
    A.HeelAngle=-36; A.Lean=21; A.Look=3; A.Roll=-13;
    A.Hand={816,890+16*std::sin(U)}; A.Blade=8; A.Free={500,690};
    A.Turn=37; A.Fold=1.;
    return A;
}

static Pose Flight(double Speed)
{
    Pose A;
    const double Rise=Unit(.5+Speed/1700.), Apex=4*Rise*(1-Rise);
    A.Hip={720,520-47*Rise};
    A.Back={433-82*Apex,1034-253*Rise-100*Apex};
    A.Front={885+121*Apex,912-183*Rise+134*(1-Apex)};
    A.HeelAngle=55+19*Rise; A.Toe=19+34*(1-Rise);
    A.Lean=-6+22*Rise; A.Look=14-26*Rise; A.Roll=-13*Rise;
    A.Hand={485+307*Rise,436+122*Rise-91*Apex}; A.Blade=19+42*Rise-41*Apex;
    A.Free={971-418*Rise,427-250*Rise}; A.Wind=.6; A.Lift=1.-Rise;
    return A;
}

static Pose Rush(bool Backward,bool Air)
{
    Pose A;
    A.Hip=Backward?P(637,579):P(809,656);
    A.Back=Backward?P(365,1112):P(235,1049);
    A.Front=Backward?P(1100,1080):P(1040,1115);
    A.Lean=Backward?-27:52; A.Look=Backward?7:-5;
    A.Roll=Backward?11:-14; A.Turn=Backward?83:0;
    A.Hand=Backward?P(803,373):P(521,452); A.Blade=Backward?-37:-175;
    A.Free=Backward?P(407,180):P(717,181);
    A.HeelAngle=Backward?-12:-53; A.Toe=Backward?14:0;
    A.Wind=Backward?-.92:1.4; A.Lift=.48;
    if(Air){A.Front.Y-=210; A.Back.Y-=245; A.Toe=23;}
    return A;
}

static Pose Guard(bool LowLine,bool Air,bool Impact)
{
    Pose A=Air?Flight(0):LowLine?Low(0):Pose{};
    if(!LowLine && !Air)
    {
        A.Hip={685,550}; A.Back.X=466; A.Front.X=943;
    }
    A.Lean=LowLine?9:-11; A.Look=LowLine?1:6; A.Turn=111;
    A.Hand=LowLine?P(874,771):P(795,394);
    A.Blade=LowLine?-23:-66; A.Free=LowLine?P(452,527):P(497,273);
    if(Impact){A.Lean-=10;A.Hand+=P(-61,-57);A.Blade-=21;A.Look-=6;A.Wind=-.5;}
    return A;
}

// The shoulder, rear foot and free arm each have a different path through
// preparation, contact and release. All timing comes from the move table.
static Pose Thrust(double Reach)
{
    Pose A;
    A.Hip={765+145*Reach,500+206*Reach};
    A.Back={539-245*Reach,1124-70*Reach}; A.Front={910+245*Reach,1115};
    A.Lean=13+32*Reach; A.Look=-4; A.Roll=-3-12*Reach;
    A.Turn=99+21*Reach;
    A.Hand={1105+238*Reach,317+115*Reach}; A.Blade=1;
    A.Free={604-33*Reach,232+104*Reach}; A.HeelAngle=-47*Reach; A.Wind=.38+.8*Reach;
    return A;
}
static Pose Strike(const ADreamAshFighter& F,const Pose& Rest)
{
    const auto& M=F.ActiveMove;
    const auto K=F.CurrentMoveId;
    const int D=F.StateFrame-M.StartupFrames, E=D-M.ActiveFrames;
    const bool Air=M.bAirMove, LowLine=K=="2L" || K=="2M" || K=="2H" || K=="3H";
    const bool Grand=K=="Super", Verdict=K=="AltSuper";
    const bool Heavy=Grand || K=="5H" || K=="6H" || K=="6M" || Verdict;
    const Pose Neutral=Air?Flight(F.VelXZ.Y):LowLine?Low(F.StateFrame*.053):Rest;
    Pose Load=Neutral;
    Load.Hip+=P(-93,81); Load.Lean-=11; Load.Roll+=9; Load.Turn=-12;
    Load.Hand=Load.Hip+P(-279,-48); Load.Free=Load.Hip+P(281,-137);
    Load.Blade=LowLine?1:-12; Load.Wind=-.28;
    Pose Hit=Thrust(Grand?1.18:Heavy?1.:K=="5M"?.58:.14);
    if(Air)
    {
        Hit=Flight(-220);
        Hit.Lean=K=="jL"?-17:K=="jM"?24:41;
        Hit.Turn=87; Hit.Hand={1120,450}; Hit.Blade=K=="jM"?12:36;
        Hit.Front={877,860}; Hit.Free={545,132}; Hit.Wind=1.;
        if(K=="jL"){Hit.Front={1030,630};Hit.Hand={438,370};Hit.Blade=52;}
        if(K=="jH" || Verdict){Load.Hand={555,190};Load.Blade=-126;}
    }
    else if(K=="6L")
    {
        Load.Front={851,851}; Load.Toe=38;
        Hit=Pose{}; Hit.Hip={696,501}; Hit.Front={1324,456}; Hit.Back={601,1124};
        Hit.Lean=-33; Hit.Look=9; Hit.Hand={425,514}; Hit.Blade=-146;
        Hit.Free={925,237}; Hit.Toe=-32; Hit.Roll=-22; Hit.Wind=.85;
    }
    else if(K=="6M")
    {
        const double Flourish=FMath::Sin(FMath::Clamp(F.StateFrame/18.,0.,1.)*PI);
        Load.Hand={587-75.*Flourish,60-38.*Flourish};
        Load.Blade=-137-28.*Flourish;
        Load.Lean=-16-5.*Flourish;
        Load.Turn=95;
        Load.Wind=.68;
        Load.Lift=.45*Flourish;
        Hit.Hand={1235,513}; Hit.Blade=27; Hit.Look=14;
    }
    else if(K=="2H" || K=="6H" || Verdict)
    {
        Load=Low(0); Load.Hand={556,897}; Load.Blade=11;
        Hit=Thrust(.38); Hit.Hip={786,431};Hit.Lean=Verdict?-8:6; Hit.Look=-24;
        Hit.Hand=Verdict?P(868,-63):P(1062,91); Hit.Blade=Verdict?-83:-56;
        Hit.Free={491,374}; Hit.Wind=.71; Hit.Lift=.72;
    }
    else if(LowLine)
    {
        Hit=Low(0);Hit.Hip={K=="2L"?728.:837.,816};Hit.Lean=K=="2L"?23:38;
        Hit.Front.X=1090; Hit.Back={335,1063}; Hit.Hand={1167,934}; Hit.Blade=5;
        Hit.Turn=127; Hit.Free={585,530}; Hit.Wind=.8;
        if(K=="3H"){Hit.Lean=53;Hit.Hand={1190,1047};Hit.Back.X=258;Hit.Wind=1.2;}
    }
    if(Grand){Load=Guard(false,false,false);Load.Blade=-101; Hit.Hand={1460,435};}
    const double Length=Heavy?6.:LowLine?3.:4.;
    const double Draw=Ease((F.StateFrame+1.)/FMath::Max(1.,M.StartupFrames-Length));
    const double Contact=Ease(1.+D/Length);
    Pose Key=Blend(Blend(Neutral,Load,Draw),Hit,Contact);
    if(D<0)
    {
        const double Arc=4.*Contact*(1.-Contact);
        Key.Hand.Y-=Arc*(K=="6M"?124:42);
        Key.Hip.X+=Arc*33;
        Key.Lean+=Arc*4; Key.Free.Y+=Arc*43;
        return Key;
    }
    const double Finish=Ease(double(D)/FMath::Max(3,M.ActiveFrames+1));
    Key.Lean+=6*Finish; Key.Hip+=P(27,23)*Finish; Key.Look+=3*Finish;
    Key.Hand+=P(18,38)*Finish; Key.Blade+=Finish*(K=="6M"?17.:4.);
    const double Release=Ease((E-1.)/FMath::Max(4.,M.RecoveryFrames*.86));
    Pose Return=Blend(Key,Neutral,Release);
    const double Arc=4.*Release*(1.-Release);
    Return.Hand+=P(-72,114)*Arc; Return.Hip+=P(-26,49)*Arc;
    Return.Free.Y-=Arc*65; Return.Lean-=Arc*6;
    Return.Blade-=Arc*(Grand || Verdict?42.:12.);
    return Return;
}
static Pose Guillotine(int Beat)
{
    const double Phase=Ease((Beat+14.)/8.), Unfold=Ease((Beat+6.)/6.);
    Pose Gather=Flight(244);
    Gather.Hand={399,329}; Gather.Blade=55;
    Gather.Hip={746,565}; Gather.Roll=9; Gather.Look=-18;
    Pose Tuck=Gather;
    Tuck.Hip={742,667}; Tuck.Lean=46; Tuck.Look=65;
    Tuck.Back={442,796}; Tuck.Front={704,857};
    Tuck.Hand={968,581}; Tuck.Free={840,537}; Tuck.Blade=62;
    Tuck.Roll=-25; Tuck.HeelAngle=-54; Tuck.Toe=32; Tuck.Turn=39;
    Tuck.Wind=1.04; Tuck.Lift=1.15; Tuck.Fold=.55;
    Pose Curl=Blend(Gather,Tuck,Phase);
    const double Cut=Ease(Beat/7.);
    const double Direction=ViardicCut::Degrees(FMath::Clamp(Beat,-2,7));
    Pose Slash;
    Slash.Hip={732+38*Cut,679-63*Cut}; Slash.Lean=37+14*Cut; Slash.Look=29+22*Cut;
    Slash.Back={284+94*Cut,825+126*Cut}; Slash.Front={703+144*Cut,941-188*Cut};
    Slash.HeelAngle=-54; Slash.Toe=35; Slash.Roll=-17; Slash.Turn=95-77*Cut;
    Slash.Free={480-63*Cut,265-94*Cut};
    Slash.Blade=Direction;
    Slash.Hand=P(730.+ViardicCut::PivotX/Scale,1247.-ViardicCut::PivotY/Scale)
        +Rotate(P(ViardicCut::Handle/Scale,0),Direction);
    Slash.Wind=1.07; Slash.Lift=1.03; Slash.Fold=.46;
    if(Beat<0)return Blend(Curl,Slash,Unfold);
    const double Open=Ease((Beat-7.)/9.);
    Pose Landing=Flight(-800);
    Landing.Lean=19;Landing.Free={815,197};Landing.Back={500,1065};Landing.Front={873,1085};
    Landing.Hand={475,482};Landing.Blade=24;Landing.Look=8;
    Pose Exit=Blend(Slash,Landing,Open);
    Exit.Hand.Y-=249.*4*Open*(1.-Open);
    Exit.Hand.X-=88.*4*Open*(1.-Open);
    return Exit;
}

static Pose Target(const ADreamAshFighter& F,int Step,double& Response)
{
    const int T=F.StateFrame;
    const auto& M=F.ActiveMove;
    const bool Air=F.PosXZ.Y>.5;
    const auto Idle=Quiet(Step);
    const auto Jump=Flight(F.VelXZ.Y);
    const auto Crouch=Low(Step*.052);
    Response=.34;
    if(F.ImpactPose==3){Response=1.;return Thrust(.88);}
    if(F.ImpactPose==4 || F.ImpactPose==5){Response=.87;return Guard(F.ImpactPose==5,Air,true);}
    switch(F.State)
    {
    case St::WalkForward: case St::WalkBackward:
        Response=.51;return Walk(F);
    case St::Idle:
        if(F.LastShownAnim==TEXT("win") || F.LastShownAnim==TEXT("finale") ||
           (F.LastShownAnim==TEXT("accent") && F.LastShownFrameIdx>=132))
        {
            Pose A=Idle;
            A.Hand={807,282}; A.Blade=-91; A.Turn=66;
            A.Look=12*std::sin(.05*FMath::Min(T,63)); A.Free={565,420};
            return Blend(A,Idle,Ease((T-17.)/22.));
        }
        if(F.SwordMotion.Reply>8)return Blend(Idle,Thrust(.88),F.SwordMotion.Reply*.078);
        if(F.VisualLandFrames>0 || F.SwordMotion.Brake>0)
        {
            const double Weight=F.VisualLandFrames>0?.7*Unit(F.VisualLandFrames/6.):.56*F.SwordMotion.Brake/8.;
            Pose A=Blend(Idle,Crouch,Weight);
            A.Hand.X-=272*Weight; A.Blade+=15*Weight; A.Lift=.7*Weight; A.Lean+=16*Weight;
            return A;
        }
        return Idle;
    case St::Crouch:Response=.45;return Crouch;
    case St::JumpStartup:Response=.55;return Blend(Idle,Crouch,.76);
    case St::Airborne:return Jump;
    case St::DashForward:case St::Backdash:case St::AirDash:
    {
        const bool Backward=F.State==St::Backdash || (F.State==St::AirDash && F.bAirDashBackward);
        const int Duration=F.State==St::AirDash?F.Spec.AirDashFrames:Backward?F.Spec.BackdashFrames:F.Spec.DashFrames;
        Pose A=Rush(Backward,F.State==St::AirDash);
        const double Sweep=std::sin(Unit(double(T)/Duration)*UE_DOUBLE_PI);
        A.Lean+=(Backward?-9:9)*Sweep; A.Hand.Y-=82*Sweep; A.Hip.Y-=93*Sweep;
        A.Front.X+=110*Sweep; A.Blade-=Sweep*9;
        Response=.48;
        return Blend(A,Air?Jump:Blend(Idle,Crouch,.44),.56*Ease((T-Duration+4.)/4.));
    }
    case St::StandBlockstun:case St::CrouchBlockstun:case St::AirBlockstun:
        Response=.55;return Blend(Guard(F.State==St::CrouchBlockstun,Air,true),
                                   Guard(F.State==St::CrouchBlockstun,Air,false),Ease(T/10.));
    case St::StandHitstun:case St::CrouchHitstun:
    {
        Response=.63;
        Pose A=F.State==St::CrouchHitstun?Crouch:Idle;
        const double Weight=1.-.76*Ease(T/12.);
        A.Hip+=P(-77,98)*Weight; A.Lean-=31*Weight; A.Look-=27*Weight;
        A.Hand+=P(-213,-241)*Weight; A.Blade-=32*Weight; A.Free+=P(212,-131)*Weight; A.Wind=-.83;
        return A;
    }
    case St::Wakeup:
    {
        Pose A=Crouch; A.Lean=63;A.Hand={843,1064};A.Look=42;
        return Blend(A,Idle,Ease(T/11.));
    }
    case St::Attack:break;
    default:return Idle;
    }
    if(M.Pattern=="Guillotine")
    {
        Response=T<4?.51:1.;
        return Guillotine(T-M.StartupFrames);
    }
    if(M.Pattern=="Vanish")
    {
        Response=.61;
        Pose A=Rush(F.VelXZ.X*F.FacingSign<0,Air);
        if(std::abs(F.VelXZ.Y)>100)
        {
            A=Blend(A,Jump,.72); A.Look=F.VelXZ.Y>0?-32:29; A.Lift=1.;
            A.Free.Y-=102; A.HeelAngle=57;
        }
        return Blend(A,Air?Jump:Idle,Ease((T-M.ActiveFrames+1.)/M.RecoveryFrames));
    }
    if(M.Pattern=="Parry")
    {
        Response=.64;
        const bool Down=F.CurrentMoveId=="2S1";
        Pose A=Guard(Down,M.bAirMove,false);
        A.Blade+=19*std::sin(T*.34); A.Hand.X+=65*std::sin(T*.29); A.Lean+=10*std::sin(T*.31);
        return Blend(A,M.bAirMove?Jump:Down?Crouch:Idle,Ease((T-M.ActiveFrames)/double(M.RecoveryFrames)));
    }
    Response=T==M.StartupFrames?1.:T<M.StartupFrames?.66:.54;
    return Strike(F,Idle);
}

// Two-link chains solve from the end effector. Project impossible targets
// back to reach before positioning the guard and wrist together.
static P Reach(P Root,P End,double Radius)
{
    return Root+(End-Root).GetClampedToMaxSize(Radius);
}
static P Joint(P Root,P End,double A,double B,double Sign)
{
    const P D=End-Root;
    const double L=FMath::Max(1.,D.Size());
    const double X=.5*(L+(A*A-B*B)/L);
    const double Y=std::sqrt(FMath::Max(0.,A*A-X*X));
    return Root+(D*X+Perp(D)*(Y*Sign))/L;
}

struct Painter
{
    TArray<FVector>& Points;
    double Offset;
    bool Init;
    TArray<int32> Indices;
    TArray<P> UV;
    double Depth=0., Spin=0.;
    P SpinAxis{0,0};
    Painter(TArray<FVector>& V,double Z,bool Start):Points(V),Offset(Z),Init(Start){ Points.Reset(); }
    template<class Fn> void Grid(const ViardicArt::Region& R,int Columns,int Rows,Fn Transform)
    {
        const int Stride=Columns+1;
        Depth+=.008;
        for(int Y=0;Y<=Rows;++Y)
        for(int X=0;X<=Columns;++X)
        {
            const double U=double(X)/Columns,V=double(Y)/Rows;
            P Q=Transform(P(R.X+U*R.W,R.Y+V*R.H),U,V);
            if(Spin!=0.)Q=SpinAxis+Rotate(Q-SpinAxis,Spin);
            const int J=Points.Emplace((Q.X-730.)*Scale,Depth,(1247.-Q.Y)*Scale-Offset);
            if(!Init)continue;
            UV.Emplace((R.U+U*R.W)/ViardicArt::Width,(R.V+V*R.H)/ViardicArt::Height);
            if(X<Columns && Y<Rows)Indices.Append({J,J+1,J+Stride,J+1,J+Stride+1,J+Stride});
        }
    }
    void Piece(const ViardicArt::Region& R,P Pivot,P Target,double Pitch,double Size=1.)
    {
        Grid(R,1,1,[&](P Q,double,double){return Target+Rotate(Q-Pivot,Pitch)*Size;});
    }
    void Bone(const ViardicArt::Region& R,P A,P B,P C,P D)
    {
        const P Axis=(B-A).GetSafeNormal(),Next=(D-C).GetSafeNormal();
        Grid(R,1,1,[&](P Q,double,double)
        {
            return C+(D-C)*(P::DotProduct(Q-A,Axis)/(B-A).Size())+
                Perp(Next)*P::DotProduct(Q-A,Perp(Axis));
        });
    }
};

void Track::Present(UProceduralMeshComponent& Cloth,const ADreamAshFighter& F,int Step)
{
    using namespace ViardicArt;
    if(Active && Step==Tick && Face==F.FacingSign)return;
    const bool Init=!Active;
    const bool Cut=Init || Step<Tick || Step>Tick+8;
    double W=0;
    const Pose Goal=Target(F,Step,W);
    const Pose Before=Cut?Goal:Body;
    const int Frames=Cut?1:FMath::Clamp(Step-Tick,1,8);
    const bool Walking=F.State==St::WalkForward || F.State==St::WalkBackward;
    for(int I=0;I<Frames;++I)
    {
        const Pose Last=Cut?Goal:Body;
        Body=Blend(Last,Goal,Cut?1.:W);
        if(Walking)
        {
            // Settle into stride during the first step, including a quick reversal.
            const double Plant=Ease(F.SwordMotion.Lift*.2);
            Body.Back+=(Goal.Back-Body.Back)*Plant;
            Body.Front+=(Goal.Front-Body.Front)*Plant;
        }
        const double Impulse=(Body.Hip.X-Last.Hip.X)*.004+(Body.Lean-Last.Lean)*.022;
        const float Breeze=float(FMath::Clamp(Body.Wind+Impulse,-1.6,1.9));
        Cape.To(Breeze,.30f); Curl.To(float(Body.Lift+.40*std::abs(Breeze)),.24f);
        Fringe.To(Breeze,.47f); Silk.To(Breeze,.37f);
        Pin.To(float(Body.Roll+.27*Body.Lean+23*Breeze),.45f);
    }
    if(Walking && F.SwordMotion.Lift>=5 && F.SwordMotion.Close==0)
        Body.Blade=Goal.Blade;
    Tick=Step; Face=F.FacingSign; Active=true;
    Pose A=Body;
    // Toe roll pivots about ground contact. Drive the rear ankle in an
    // arc around the toe instead of floating the whole boot off the stage.
    if(!Walking && F.PosXZ.Y<=.5 && F.State!=St::Airborne)
    {
        const double Sole=122.*std::cos(A.HeelAngle*Radians)+19.*std::abs(std::sin(A.HeelAngle*Radians));
        A.Back.Y=1246.-Sole;
        if(A.Front.Y>1010 && F.CurrentMoveId!="6L")A.Front.Y=1115.-109.*std::sin(A.Toe*Radians);
    }
    const double Time=Step*.065;
    const double Hem=Cape.position, Sail=Curl.position, Locks=Fringe.position;
    const P H=A.Hip;
    auto Spine=[&](P Q){return H+Rotate(Q-P(756,457),A.Lean);};
    auto Waist=[&](P Q){return H+Rotate(Q-P(756,457),A.Roll);};
    const P Neck=Spine({700,144}), Shoulder=Spine({574,265})+P(A.Turn*.69,A.Turn*.14);
    const P Far=Spine({816,249})-P(.62*A.Turn,-.18*A.Turn);
    const P Fasten=Spine({566,219})+P(A.Turn*.29,0);
    const double Z=F.LastShownSizeUU.Y*(AshFighterArt::FloorFraction-.5);
    Painter Pen(Vertices,Z,Init);

    const bool Flip=F.State==St::Attack && F.ActiveMove.Pattern=="Guillotine";
    const int Beat=Flip?F.StateFrame-F.ActiveMove.StartupFrames:99;
    const double Spin=Flip?Ease((Beat+13.)/13.):0.;
    const double Tuck=std::sin(UE_DOUBLE_PI*Spin);
    if(Flip && Beat<0)
    {
        Pen.Spin=360.*Spin;
        Pen.SpinAxis=H+P(0.,-29.);
    }

    // Cloth follows the moving pins. The hem has greater inertia and is
    // constrained by the floor, even as a crouch compresses the folds.
    Pen.Grid(Mantle,14,24,[&](P Q,double U,double V)
    {
        const double Edge=1.-U, Wave=std::sin(Time*1.31-6*V+3*U);
        const double Drop=Fasten.Y-219.;
        // Spread the lift along the whole train so the hem keeps its
        // width through the flip instead of folding inside out at the tip.
        const double Lift=(.76*V+.24*V*V)*FMath::Min(555.,Sail*(183+129*Edge)+A.Fold*(51+48*Edge));
        const double CurlX=(31+35*Sail)*Wave-282*Hem-A.Fold*205;
        P L=Fasten+Rotate(Q-P(566,219),A.Lean*(1.-V)*(1.-V)*.43);
        L.X+=V*CurlX+V*V*(Before.Hip.X-H.X)*.33;
        L.Y+=V*(Wave*16.-Drop*.81)-Lift;
        L.Y+=76.*V*std::sin(2.35*Time-3.*U-4.*V)*FMath::Min(1.,Sail);
        L.Y=FMath::Min(L.Y,1240.+F.PosXZ.Y/Scale);
        if(Tuck>0.)
        {
            const P Arc=Rotate(L-Fasten,-Tuck*V*83);
            L=Fasten+Arc*(1.-Tuck*V*.32);
        }
        return L;
    });
    Pen.Piece(FarErmine,{835,255},Far,Pin.position*.64+11);
    const P Wrist=Reach(Far,A.Free,322);
    const P OffJoint=Joint(Far,Wrist,148,176,1.);
    Pen.Bone(Upper,{574,265},{543,399},Far,OffJoint);
    Pen.Bone(Lower,{543,399},{543,577},OffJoint,Wrist);
    Pen.Piece(OpenHand,{385,291},Wrist,Angle(Wrist-OffJoint)-75,1.86);

    const P FarLeg=Waist({798,470}),NearLeg=Waist({704,478});
    const P Knee=Joint(FarLeg,A.Front,351,298,-1);
    const P NearKnee=Joint(NearLeg,A.Back,365,296,-1);
    Pen.Bone(Trouser,{798,470},{818,850},FarLeg,Knee);
    Pen.Bone(FarBoot,{818,850},{844,1115},Knee,A.Front);
    const double AirFold=Unit(F.PosXZ.Y/62.);
    const double FarPitch=FMath::Clamp(FMath::UnwindDegrees(Angle(A.Front-Knee)-85.),-63.,96.);
    Pen.Piece(Shoe,{844,1115},A.Front,FMath::Lerp(A.Toe,FarPitch,AirFold*.77));
    Pen.Bone(Thigh,{704,478},{610,850},NearLeg,NearKnee);
    Pen.Bone(Boot,{610,850},{568,1124},NearKnee,A.Back);
    const double NearPitch=FMath::Clamp(FMath::UnwindDegrees(Angle(A.Back-NearKnee)-90.),-76.,129.);
    Pen.Piece(Heel,{568,1124},A.Back,FMath::Lerp(A.HeelAngle,NearPitch,AirFold));

    Pen.Grid(Sash,3,11,[&](P Q,double,double V)
    {
        return H+Rotate(Q-P(756,457),A.Roll*(1-V)+Silk.position*(22+18*V)+
            5*std::sin(Time-3*V)-A.Fold*24);
    });
    Pen.Bone(SideSilk,{704,478},{610,850},NearLeg,NearKnee);
    Pen.Piece(FarPin,{814,244},Far,A.Lean*.72);
    Pen.Piece(Torso,{756,457},H,A.Lean);
    Pen.Piece(Belt,{756,457},H,A.Roll);
    const P Cord=Waist({677,463});
    const double Chain=Pin.position+8+5*std::sin(Time-.3)+30*A.Fold;
    Pen.Grid(Pendant,2,10,[&](P Q,double,double V)
    {
        P Jewel=Cord+Rotate(Q-P(482,605),Chain+6.*V*std::sin(Time*1.6-2.*V));
        Jewel.Y=FMath::Min(Jewel.Y,1237.+F.PosXZ.Y/Scale);
        return Jewel;
    });
    auto HairFlow=[&](P Q,double V,double Delay)
    {
        const double Sweep=V*(34*Locks+12*Sail+9*std::sin(Time*1.5-4*V-Delay));
        return Neck+Rotate(Q-P(700,144),A.Look*(1.-V)+Sweep+V*Delay*6-Tuck*V*43);
    };
    Pen.Grid(Hair,5,17,[&](P Q,double,double V){return HairFlow(Q,V,0);});
    Pen.Grid(Lock,4,16,[&](P Q,double,double V){return HairFlow(Q,V,1.);});
    Pen.Piece(Head,{700,144},Neck,A.Look);
    Pen.Grid(FrontLock,3,14,[&](P Q,double,double V)
    {
        return Neck+Rotate(Q-P(700,144),A.Look+V*(23*Locks+6*std::sin(Time*1.8-V*3)));
    });
    const P Grip=Reach(Shoulder,A.Hand,360);
    const P Elbow=Joint(Shoulder,Grip,151,211,1.);
    const P Cuff=Grip+(Elbow-Grip).GetSafeNormal()*28.;
    Pen.Bone(Upper,{574,265},{543,399},Shoulder,Elbow);
    Pen.Bone(Lower,{543,399},{543,577},Elbow,Cuff);
    const double Armour=A.Lean*.53+.15*FMath::UnwindDegrees(Angle(Elbow-Shoulder)-103.);
    Pen.Piece(Pauldron,{574,265},Shoulder,Armour);
    Pen.Piece(Chains,{574,265},Shoulder,Armour);
    Pen.Piece(Tassels,{612,231},Shoulder+Rotate({38,-34},Armour),Pin.position+4*std::sin(Time*2));

    // A single unscaled swept hilt and blade. The tip cannot go underground.
    const double Limit=std::asin(Unit((1238.-Grip.Y+F.PosXZ.Y/Scale)/870.))/Radians;
    const double Direction=(Flip && Beat<8)?A.Blade:A.Blade>90?FMath::Max(180.-Limit,A.Blade):FMath::Min(Limit,A.Blade);
    auto Steel=[&](double Distance)
    {
        const P Q=Grip+Rotate(P(Distance,0.),Direction);
        return P((Q.X-730.)*Scale,(1247.-Q.Y)*Scale);
    };
    const int Contact=F.StateFrame-F.ActiveMove.StartupFrames;
    const P Point=Steel(863.);
    PreviousTip=Cut?Point:Tip;
    Tip=Point;
    Spark=Steel(278.+509.*Ease((Contact+1.)/7.));
    Pen.Piece(Rapier,{100,100},Grip,Direction);
    Pen.Piece(Glove,{1037,216},Grip,Angle(Grip-Elbow)+6,2.03);
    if(Init)
    {
        TArray<FColor> White;
        White.Init(FColor::White,Vertices.Num());
        Cloth.CreateMeshSection(0,Vertices,Pen.Indices,TArray<FVector>(),Pen.UV,White,TArray<FProcMeshTangent>(),false);
    }
    else Cloth.UpdateMeshSection(0,Vertices,TArray<FVector>(),TArray<P>(),TArray<FColor>(),TArray<FProcMeshTangent>());
}
}

