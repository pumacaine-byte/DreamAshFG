#include "LudoraDrape.h"
#include "DreamAshFighter.h"
#include "DreamAshSpriteCache.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PaperSpriteComponent.h"

namespace
{
    // The two fighters share immutable weights, never velocities or phases.
    const TArray<uint8>& WaltzWeights()
    {
        static const TArray<uint8> Data=[]()
        {
            TArray<uint8> Result;
            const FString Path=FPaths::ProjectDir()/TEXT("ArtPipeline/WaltzWeightsV2.bin");
            constexpr int32 Size=Waltz::NKeys*Waltz::VertexCount*Waltz::Stride;
            if(!FFileHelper::LoadFileToArray(Result,*Path) || Result.Num()!=Size)
            {
                UE_LOG(LogTemp,Warning,TEXT("Ludora is using the original cels. Rebuild %s with Pipeline/Waltz/bind.cjs."),*Path);
                Result.Reset();
            }
            return Result;
        }();
        return Data;
    }
    int32 WaltzPose(const FString& Bank,int32 Index)
    {
        if(Index<0 || Index>=12 || Bank==TEXT("silk")) return INDEX_NONE;
        for(const Waltz::Lookup& Entry:Waltz::LookupTable)
            if(Bank==ANSI_TO_TCHAR(Entry.Bank)) return Entry.Codes[Index];
        return INDEX_NONE;
    }
}

ULudoraDrape::ULudoraDrape(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryComponentTick.bCanEverTick=false;
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetCanEverAffectNavigation(false);
    SetGenerateOverlapEvents(false);
    SetCastShadow(false);
    SetVisibility(false);
}

void ULudoraDrape::ResetMotion()
{
    if(Duellist.Active)ClearAllMeshSections();
    Duellist=ViardicRig::Track{};
    Motion=Waltz::Motion{};
    Wind=Atelier::Motion{};
    PreviousTexture.Reset();
    LastStep=PreviousPose=PreviousState=PreviousFrame=PreviousCast=INDEX_NONE;
    bLanded=false;
    SetVisibility(false);
}

void ULudoraDrape::AdvanceMotion(const ADreamAshFighter& F,int32 Pose)
{
    using StateType=EFighterState;
    Waltz::Input Load;
    Load.pose=Pose;
    Load.frame=F.StateFrame;
    Load.gaitPhase=F.Footwork.phase;
    Load.gaitAdvance=F.Footwork.advance;
    Load.face=F.bCaught?F.LockFacing:F.FacingSign;
    Load.speed=float(F.VelXZ.X)*Load.face;
    Load.rise=float(F.VelXZ.Y);
    Load.air=F.PosXZ.Y>1;
    Load.conduct=F.bConducting;
    Load.asleep=(F.State==StateType::Knockdown || F.State==StateType::KO) && !Load.air && !F.bCaught;
    Load.gait=F.State==StateType::WalkForward?1:F.State==StateType::WalkBackward?-1:0;
    const bool NewAction=PreviousState!=int32(F.State) || F.StateFrame<PreviousFrame;
    const bool NewCel=PreviousPose!=Pose;
    if(NewAction)
    {
        switch(F.State)
        {
            case StateType::Crouch: case StateType::JumpStartup: Load.impulseY=-104; break;
            case StateType::StandBlockstun: case StateType::CrouchBlockstun:
            case StateType::AirBlockstun: Load.impulseX=87; Load.impulseY=-40; break;
            case StateType::StandHitstun: case StateType::CrouchHitstun:
            case StateType::AirHitstun: Load.impulseX=128; Load.impulseY=63; break;
            case StateType::Wakeup: Load.impulseY=110; break;
            case StateType::KO: case StateType::Knockdown: Load.impulseY=125; break;
            default: break;
        }
    }
    const bool Land=F.VisualLandFrames>0;
    if(Land && !bLanded) Load.impulseY+=83;
    if(NewCel && F.LastShownAnim==TEXT("held"))
    {
        // Use the throw's authored contact. World velocity is zero while
        // captive, and the hand-to-belt constraint belongs to ViceRig.
        const int Index=F.LastShownFrameIdx;
        Load.impulseX=Index<3?-82:63;
        Load.impulseY=Index==5 || Index==6?168:Index==3?-112:60;
    }
    else if(F.State==StateType::Attack)
    {
        // Puppet releases have a separate serial and must not restart the windup.
        const bool Start=NewAction || F.ActiveMove.CastSerial!=PreviousCast;
        const int32 Release=F.ActiveMove.StartupFrames;
        if(F.ActiveMove.Pattern=="Nocturne")
        {
            const bool Low=F.CurrentMoveId=="2L" || F.CurrentMoveId=="2M" || F.CurrentMoveId=="2H";
            const bool Rise=F.CurrentMoveId=="2H" || F.CurrentMoveId=="6H";
            const bool Back=F.CurrentMoveId=="j2H";
            const float Power=F.ActiveMove.Damage<500?.55f:F.ActiveMove.Damage<600?.8f:1.f;
            if(Start){Load.impulseX+=(Back?-76:70)*Power; Load.impulseY+=Low?-117:49;}
            if(NewCel && F.LastShownFrameIdx==1)Load.impulseY+=F.CurrentMoveId=="6M"?105:37;
            if(F.StateFrame>=Release && (Start || PreviousFrame<Release))
            {
                Load.impulseX+=(Back?165:-148)*Power;
                Load.impulseY+=(Rise?155:F.CurrentMoveId=="jH" || F.CurrentMoveId=="6M"?-166:-62)*Power;
            }
            if(NewCel && F.LastShownFrameIdx==3)
            {
                Load.impulseX+=(Back?-78:68)*Power;
                Load.impulseY+=Low?81:-51;
            }
        }
        else if(Start)
        {
            Load.impulseX+=F.CurrentMoveId=="3H"?-111:48;
            Load.impulseY+=F.CurrentMoveId=="2S1" || F.CurrentMoveId=="3H"?-105:73;
        }
        if(F.ActiveMove.Pattern!="Nocturne" && F.StateFrame>=Release && (Start || PreviousFrame<Release))
        {
            Load.impulseX+=F.CurrentMoveId=="6S1" || F.CurrentMoveId=="jS1"?-145:-68;
            Load.impulseY+=F.CurrentMoveId=="2S1"?116:-87;
        }
        if(NewCel && F.CurrentMoveId=="Super")
        {
            Load.impulseX+=F.StateFrame<16?-72:52;
            Load.impulseY+=F.StateFrame<16?72:-96;
        }
    }
    else if(NewCel && (F.bConducting || F.Recall>0))
    {
        Load.impulseX-=36;
        Load.impulseY+=F.Recall>0?71:34;
    }
    Motion.Advance(Load);
    PreviousPose=Pose;
    PreviousState=int32(F.State);
    PreviousCast=F.ActiveMove.CastSerial;
    PreviousFrame=F.StateFrame;
    bLanded=Land;
}

UTexture2D* ULudoraDrape::SurfaceTexture(UTexture2D* Plate) const
{
    return Duellist.Active?RigAtlas.Get():Plate;
}

bool ULudoraDrape::Present(const ADreamAshFighter& Fighter,UPaperSpriteComponent* Sprite,int32 SimulationTick)
{
    UTexture2D* Texture=Fighter.LastShownTex.Get();
    if(!Texture)return false;
    if(!Ink)
    {
        UMaterialInterface* BaseMaterial=LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Paper2D/TranslucentUnlitSpriteMaterial.TranslucentUnlitSpriteMaterial"));
        if(!BaseMaterial) return false;
        Ink=UMaterialInstanceDynamic::Create(BaseMaterial,this);
        if(!Ink) return false;
        SetMaterial(0,Ink);
        Surface.SetNumUninitialized(Waltz::VertexCount);
        Positions.SetNumUninitialized(Waltz::VertexCount);
        Coordinates.SetNumUninitialized(Waltz::VertexCount);
    }
    if(Fighter.Spec.Id==EDreamAshCharacterId::Viardic)
    {
        if(!RigAtlas)
            if(auto* Cache=UDreamAshSpriteCache::Get(this))RigAtlas=Cache->GetUITexture(TEXT("viardic_rig.png"));
        // Throws and prone drawings have their own rotation and floor registration.
        if(!RigAtlas || Fighter.bCaught || Fighter.LastShownAnim==TEXT("held") ||
           (Fighter.LastShownAnim==TEXT("hurt") && Fighter.LastShownFrameIdx>=2))
        {
            if(Duellist.Active)ResetMotion();
            return false;
        }
        if(!Duellist.Active)
        {
            ClearAllMeshSections();
            Ink->SetTextureParameterValue(TEXT("SpriteTexture"),RigAtlas.Get());
            PreviousTexture.Reset();
            UE_LOG(LogTemp,Display,TEXT("Viardic skeletal surface %dx%d"),RigAtlas->GetSizeX(),RigAtlas->GetSizeY());
        }
        if(TranslucencySortPriority!=Sprite->TranslucencySortPriority)
            SetTranslucentSortPriority(Sprite->TranslucencySortPriority);
        Duellist.Present(*this,Fighter,SimulationTick);
        return true;
    }
    if(Duellist.Active)ResetMotion();
    static_assert(Waltz::NX==Atelier::Columns && Waltz::NY==Atelier::Rows);
    const bool Witch=Fighter.Spec.Id==EDreamAshCharacterId::Ludora;
    const bool Advance=SimulationTick!=LastStep;
    const bool Change=PreviousTexture.Get()!=Texture;
    const int32 Pose=Witch?WaltzPose(Fighter.LastShownAnim,Fighter.LastShownFrameIdx):INDEX_NONE;
    Atelier::Force Force;
    if(Witch)
    {
        if(Advance)AdvanceMotion(Fighter,Pose);
        LastStep=SimulationTick;
        if(Pose==INDEX_NONE || WaltzWeights().IsEmpty())return false;
        const auto& Key=Waltz::Keys[Pose];
        if(Texture->GetSizeX()!=Key.W || Texture->GetSizeY()!=Key.H)return false;
    }
    else
    {
        if(Fighter.Spec.Id==EDreamAshCharacterId::Mule &&
           !(Fighter.State==EFighterState::Attack && Fighter.ActiveMove.Pattern=="Plate"))return false;
        Force.role=int(Fighter.Spec.Id);
        Force.frame=Fighter.StateFrame;
        Force.face=Fighter.FacingSign;
        Force.advance=float(Fighter.VelXZ.X)*Force.face;
        Force.lift=float(Fighter.VelXZ.Y);
        Force.eclipse=Fighter.InEclipse();
        if(Advance)
        {
            Force.land=Fighter.VisualLandFrames>0 && !bLanded;
            bLanded=Fighter.VisualLandFrames>0;
            const bool Begin=int(Fighter.State)!=PreviousState || Fighter.StateFrame<PreviousFrame;
            Force.struck=Begin && (Fighter.State==EFighterState::StandHitstun ||
                Fighter.State==EFighterState::AirHitstun || Fighter.State==EFighterState::StandBlockstun);
            Force.cast=Fighter.State==EFighterState::Attack &&
                (Begin || Fighter.CastSerial!=PreviousCast || (Fighter.StateFrame>=Fighter.ActiveMove.StartupFrames &&
                PreviousFrame<Fighter.ActiveMove.StartupFrames));
            Wind.Next(Force);
            LastStep=SimulationTick;
            PreviousCast=Fighter.CastSerial;
            PreviousFrame=Fighter.StateFrame;
            PreviousState=int(Fighter.State);
        }
        if(Change || !Garment)
        {
            Atelier::Binding Bind;
            if(!Bind.Set(Force.role,TCHAR_TO_UTF8(*Fighter.LastShownAnim),Fighter.LastShownFrameIdx))return false;
            if(!Garment)Garment=MakeUnique<Atelier::Surface>();
            Garment->Bind(Bind,Texture->GetSizeX(),Texture->GetSizeY());
        }
    }
    if(TranslucencySortPriority!=Sprite->TranslucencySortPriority)
        SetTranslucentSortPriority(Sprite->TranslucencySortPriority);
    if(Change)
    {
        Ink->SetTextureParameterValue(TEXT("SpriteTexture"),Texture);
        PreviousTexture=Texture;
    }
    if(!Advance && !Change && GetNumSections()) return true;

    const int W=Texture->GetSizeX(),H=Texture->GetSizeY();
    const double XScale=Fighter.LastShownSizeUU.X/W,YScale=Fighter.LastShownSizeUU.Y/H;
    auto Vertex=[&](int I,float U,float V,Waltz::Point P)
    {
        Positions[I]=FVector((P.x-W*.5)*XScale,P.z*.1,(H*.5-P.y)*YScale);
        if(Change)Coordinates[I]=FVector2D(U/W,V/H);
    };
    if(Witch)Waltz::Project(Motion,Pose,WaltzWeights().GetData(),Surface.GetData(),Vertex);
    else Garment->Project(Wind,Force,Vertex);
    // The Paper2D unlit material needs only UV0 and white vertex colour.
    // Keep topology and UVs stable during each exposure.
    if(GetNumSections()==0)
    {
        TArray<int32> Triangles;
        Triangles.Reserve(Waltz::NX*Waltz::NY*6);
        constexpr int Row=Waltz::NX+1;
        for(int Y=0;Y<Waltz::NY;++Y)
            for(int X=0;X<Waltz::NX;++X)
            {
                const int J=Y*Row+X;
                Triangles.Append({J,J+1,J+Row,J+1,J+Row+1,J+Row});
            }
        TArray<FColor> White;
        White.Init(FColor::White,Waltz::VertexCount);
        CreateMeshSection(0,Positions,Triangles,TArray<FVector>(),Coordinates,White,TArray<FProcMeshTangent>(),false);
    }
    else
    {
        static const TArray<FVector2D> NoChange;
        UpdateMeshSection(0,Positions,TArray<FVector>(),Change?Coordinates:NoChange,TArray<FColor>(),TArray<FProcMeshTangent>());
    }
    return true;
}

