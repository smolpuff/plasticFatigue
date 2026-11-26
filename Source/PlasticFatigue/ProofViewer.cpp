#include "ProofViewer.h"
#include "Game/NativeGameData.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InputComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HighResScreenshot.h"
#include "UnrealClient.h"
#include "RHI.h"
#include "DynamicRHI.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/SkyLight.h"
#include "Components/SkyLightComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogVisualProof, Log, All);

AProofMech::AProofMech()
{
    PrimaryActorTick.bCanEverTick = true;
    Assembly = CreateDefaultSubobject<USceneComponent>(TEXT("Assembly"));
    SetRootComponent(Assembly);
    // Coordinates and pivots are shared with Tools/Art/build_mech.py (centimetres).
    Torso = AddPiece(TEXT("Torso"), Assembly, FVector(0,0,470));
    ArmL = AddPiece(TEXT("Arm_L"), Torso, FVector(0,-174,105));
    ArmR = AddPiece(TEXT("Arm_R"), Torso, FVector(0,174,105));
    ForearmL=AddPiece(TEXT("Forearm_L"),ArmL,FVector(12,0,-103));
    ForearmR=AddPiece(TEXT("Forearm_R"),ArmR,FVector(12,0,-103));
    Pelvis = AddPiece(TEXT("Pelvis"), Assembly, FVector(0,0,335));
    auto* TL = AddPiece(TEXT("Thigh_L"), Pelvis, FVector(0,-69,-13));
    auto* TR = AddPiece(TEXT("Thigh_R"), Pelvis, FVector(0,69,-13));
    auto* SL = AddPiece(TEXT("Shin_L"), TL, FVector(10,0,-137));
    auto* SR = AddPiece(TEXT("Shin_R"), TR, FVector(10,0,-137));
    Thighs={TL,TR};Shins={SL,SR};
    AddPiece(TEXT("Foot_L"), SL, FVector(-4,0,-143));
    AddPiece(TEXT("Foot_R"), SR, FVector(-4,0,-143));
    for(int Slot=0;Slot<2;++Slot){
        auto* Piece=CreateDefaultSubobject<UStaticMeshComponent>(Slot?TEXT("Equipment_L"):TEXT("Equipment_R"));
        Piece->SetupAttachment(Slot?ForearmL.Get():ForearmR.Get());
        Piece->SetMobility(EComponentMobility::Movable);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Equipment.Add(Piece);
        auto* Rotor=CreateDefaultSubobject<UStaticMeshComponent>(Slot?TEXT("Rotor_L"):TEXT("Rotor_R"));
        Rotor->SetupAttachment(Piece);Rotor->SetRelativeLocation(FVector(105,0,0));
        Rotor->SetCollisionEnabled(ECollisionEnabled::NoCollision);Rotor->SetMobility(EComponentMobility::Movable);
        EquipmentRotors.Add(Rotor);
    }
    ReferenceShield=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ReferenceShield"));ReferenceShield->SetupAttachment(ForearmL);ReferenceShield->SetMobility(EComponentMobility::Movable);ReferenceShield->SetCollisionEnabled(ECollisionEnabled::NoCollision);ReferenceShield->SetCastShadow(false);ReferenceShield->SetVisibility(false);

}

UStaticMeshComponent* AProofMech::AddPiece(const TCHAR* Name, USceneComponent* Parent, FVector Relative)
{
    auto* Piece = CreateDefaultSubobject<UStaticMeshComponent>(Name);
    Piece->SetupAttachment(Parent);
    Piece->SetRelativeLocation(Relative);
    Piece->SetMobility(EComponentMobility::Movable);
    Piece->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Piece->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Piece->SetGenerateOverlapEvents(false);
    Pieces.Add(Piece);
    RestPositions.Add(FName(Name), Relative);
    return Piece;
}

void AProofMech::BeginPlay()
{
    Super::BeginPlay();
    bRasterForced=FParse::Param(FCommandLine::Get(),TEXT("MechRaster"));bDistantRaster=bRasterForced;
    for (const auto& Piece : Pieces)
    {
        const FString Name = Piece->GetName();
        const FString Path = FString::Printf(TEXT("/Game/VisualProof/Mech/%s.%s"), *Name, *Name);
        Piece->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Path));
        Piece->SetForceDisableNanite(bRasterForced);
        if (!Piece->GetStaticMesh()) UE_LOG(LogVisualProof, Error, TEXT("Missing required mesh %s"), *Path);
    }
    SetFinish(1);
}

uint8_t AProofMech::StyleFor(const UStaticMeshComponent* Piece)const{const FString N=Piece->GetName();return VisualStyles[N==TEXT("Torso")?3:(N==TEXT("Arm_R")||N==TEXT("Forearm_R"))?0:(N==TEXT("Arm_L")||N==TEXT("Forearm_L"))?1:2];}
void AProofMech::SetArtParts(const std::array<uint8_t,4>& Styles)
{
    if(VisualStyles==Styles)return;for(auto Style:Styles)if(Style>3)return;VisualStyles=Styles;
    const TCHAR* Kits[]={TEXT(""),TEXT("RimTech"),TEXT("MilAgro"),TEXT("Neuropa")};
    const bool TorsoNew=Styles[3]!=0,LegsNew=Styles[2]!=0;
    const float Knee=Styles[2]==1?255.f:Styles[2]==2?245.f:230.f;
    RestPositions[TEXT("Arm_L")]=FVector(0,TorsoNew?-140:-174,TorsoNew?100:105);
    RestPositions[TEXT("Arm_R")]=FVector(0,TorsoNew?140:174,TorsoNew?100:105);
    RestPositions[TEXT("Forearm_L")]=Styles[1]?FVector(2,0,-93):FVector(12,0,-103);
    RestPositions[TEXT("Forearm_R")]=Styles[0]?FVector(2,0,-93):FVector(12,0,-103);
    RestPositions[TEXT("Pelvis")]=FVector(0,0,LegsNew?373:335);
    RestPositions[TEXT("Thigh_L")]=FVector(0,LegsNew?-64:-69,-13);RestPositions[TEXT("Thigh_R")]=FVector(0,LegsNew?64:69,-13);
    for(const FName N:{FName(TEXT("Shin_L")),FName(TEXT("Shin_R"))})RestPositions[N]=LegsNew?FVector(5,0,Knee-360):FVector(10,0,-137);
    for(const FName N:{FName(TEXT("Foot_L")),FName(TEXT("Foot_R"))})RestPositions[N]=LegsNew?FVector(8,0,50-Knee):FVector(-4,0,-143);
    for(const auto& Piece:Pieces){
        const uint8 Style=StyleFor(Piece);const FString Name=Piece->GetName();
        const FString Path=Style?FString::Printf(TEXT("/Game/Combots/%s/%s.%s"),Kits[Style],*Name,*Name):FString::Printf(TEXT("/Game/VisualProof/Mech/%s.%s"),*Name,*Name);
        Piece->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));Piece->SetRelativeLocation(RestPositions[Piece->GetFName()]);Piece->SetForceDisableNanite(bDistantRaster);
        if(!Piece->GetStaticMesh())UE_LOG(LogVisualProof,Error,TEXT("Missing director part %s"),*Path);
    }
    RefreshArmMeshes();SetFinish(1);
}
void AProofMech::SetReferenceArt(bool Value){if(bReferenceArt==Value)return;bReferenceArt=Value;RefreshArmMeshes();SetFinish(1);}
namespace {
struct NamedArm { uint32 Type;const TCHAR* Mesh;bool Shield; };
const NamedArm* FindNamedArm(uint32 Type){
    static const NamedArm Arms[]={
        {FatigueGame::SymbolId("CBasicHandArm"),TEXT("RimTechBasic"),false},
        {FatigueGame::SymbolId("CArmorFistArm"),TEXT("ArmorFist"),false},
        {FatigueGame::SymbolId("CEnergyBlasterArm"),TEXT("EnergyBlaster"),false},
        {FatigueGame::SymbolId("CLaserSwordArm"),TEXT("LaserSword"),false},
        {FatigueGame::SymbolId("CLongMissileArm"),TEXT("LongMissile"),false},
        {FatigueGame::SymbolId("CCarpetBombArm"),TEXT("CarpetBomb"),false},
        {FatigueGame::SymbolId("CGattlingGunArm"),TEXT("GattlingGun"),false},
        {FatigueGame::SymbolId("CHammerHandArm"),TEXT("HammerHand"),false},
        {FatigueGame::SymbolId("CBladeFistArm"),TEXT("BladeFist"),false},
        {FatigueGame::SymbolId("CHomingMissilesArm"),TEXT("HomingMissiles"),false},
        {FatigueGame::SymbolId("CPlasmaCannonArm"),TEXT("PlasmaCannon"),false},
        {FatigueGame::SymbolId("CSniperLaserArm"),TEXT("SniperLaser"),false},
        {FatigueGame::SymbolId("CRotaryBladeArm"),TEXT("ElectroBlade"),false},
        {FatigueGame::SymbolId("CElectroGripArm"),TEXT("ElectroGrip"),false},
        {FatigueGame::SymbolId("CPowerFistArm"),TEXT("PowerFist"),false},
        {FatigueGame::SymbolId("CKatanaSwordArm"),TEXT("Katana"),false},
        {FatigueGame::SymbolId("CAxeArm"),TEXT("Axe"),false},
        {FatigueGame::SymbolId("CShieldArm"),TEXT("KShield"),true},
        {FatigueGame::SymbolId("CEnergyShieldArm"),TEXT("EnergyShield"),true}
    };
    for(const auto& Arm:Arms)if(Arm.Type==Type)return &Arm;
    return nullptr;
}
}
FString AProofMech::EquipmentPath(uint32 Type,uint8 Origin){
    const auto* Arm=FindNamedArm(Type);
    if(!Arm)return FString();
    const TCHAR* Basic[]={TEXT("RimTechBasic"),TEXT("MilAgroBasic"),TEXT("NeuropaBasic")};
    const TCHAR* Name=Type==FatigueGame::SymbolId("CBasicHandArm") && Origin<3 ? Basic[Origin] : Arm->Mesh;
    return FString::Printf(TEXT("/Game/Combots/ArmEquipment/%s.%s"),Name,Name);
}
FTransform AProofMech::EquipmentMount(uint32 Type,bool Left,uint8 Style){
    const auto* Arm=FindNamedArm(Type);
    const bool Shield=Arm && Arm->Shield;
    return FTransform(FRotator::ZeroRotator,Shield?FVector(12,0,-45):Style==3?FVector(40,0,-135):FVector(33,0,-127),
        FVector(1,Left?-1:1,1));
}
FString AProofMech::EquipmentForearm(bool Left,uint8 Style){
    const TCHAR* Kits[]={TEXT("RimTech"),TEXT("RimTech"),TEXT("MilAgro"),TEXT("Neuropa")};
    const TCHAR* Name=Left?TEXT("Forearm_L_Basic"):TEXT("Forearm_R_Basic");
    return FString::Printf(TEXT("/Game/Combots/%s/%s.%s"),Kits[Style],Name,Name);
}
void AProofMech::SetArmEquipment(uint32 Right,uint32 Left,uint8 RightOrigin,uint8 LeftOrigin){
    const std::array<uint8,2> Origins={RightOrigin,LeftOrigin};
    if(EquipmentTypes[0]==Right && EquipmentTypes[1]==Left && EquipmentOrigins==Origins)return;
    EquipmentOrigins=Origins;
    EquipmentTypes={Right,Left};
    RefreshArmMeshes();SetFinish(1);
}
void AProofMech::RefreshArmMeshes(){
    if(VisualStyles[1]==1&&!ReferenceShield->GetStaticMesh())ReferenceShield->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Combots/RimTech/Shield.Shield")));
    ReferenceShield->SetVisibility(bReferenceArt&&!FindNamedArm(EquipmentTypes[1])&&VisualStyles[1]==1&&ArmL->IsVisible()&&!bLeftDetached);

    const TCHAR* Kits[]={TEXT(""),TEXT("RimTech"),TEXT("MilAgro"),TEXT("Neuropa")};
    for(int I=0;I<2;++I){
        const uint8 Style=VisualStyles[I];
        auto* Forearm=I?ForearmL.Get():ForearmR.Get();
        const FString Named=EquipmentPath(EquipmentTypes[I],EquipmentOrigins[I]);
        FString Path;
        if(!Named.IsEmpty())Path=EquipmentForearm(I!=0,Style?Style:EquipmentOrigins[I]+1);
        else{
            FString Name=I?TEXT("Forearm_L"):TEXT("Forearm_R");
            if(Style&&!bReferenceArt)Name+=(RangedPresentation&(1<<I))?TEXT("_Ranged"):TEXT("_Basic");
            const FString Folder=Style?FString::Printf(TEXT("/Game/Combots/%s"),Kits[Style]):TEXT("/Game/VisualProof/Mech");
            Path=FString::Printf(TEXT("%s/%s.%s"),*Folder,*Name,*Name);
        }
        Forearm->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
        Forearm->EmptyOverrideMaterials();
        Equipment[I]->SetStaticMesh(Named.IsEmpty()?nullptr:LoadObject<UStaticMesh>(nullptr,*Named));
        EquipmentRotors[I]->SetStaticMesh(EquipmentTypes[I]==FatigueGame::SymbolId("CRotaryBladeArm")?
            LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Combots/ArmEquipment/ElectroBladeRotor.ElectroBladeRotor")):nullptr);
        Equipment[I]->SetRelativeTransform(EquipmentMount(EquipmentTypes[I],I!=0,Style?Style:EquipmentOrigins[I]+1));
    }
}

bool AProofMech::HasAllMeshes() const
{
    for (const auto& Piece : Pieces) if (!Piece->GetStaticMesh()) return false;
    return Pieces.Num() == 12;
}
bool AProofMech::ReferenceStanceValid()const{
    float Left=0,Right=0;for(const auto& Piece:Pieces){const float Y=GetActorTransform().InverseTransformPosition(Piece->GetComponentLocation()).Y;if(Piece->GetFName()==TEXT("Foot_L"))Left=Y;if(Piece->GetFName()==TEXT("Foot_R"))Right=Y;}return Left< -85&&Right>85;
}

bool AProofMech::UsesDetailRendering() const
{
    for(const auto& Piece:Pieces)if(Piece->IsForceDisableNanite())return false;
    return true;
}

bool AProofMech::ExplodedPoseValid() const
{
    return bExploded && !bDetached && Explosion>0.98f &&
        ArmL->GetRelativeLocation().Y < RestPositions[TEXT("Arm_L")].Y-152 && ArmR->GetRelativeLocation().Y > RestPositions[TEXT("Arm_R")].Y+152 &&
        Pelvis->GetRelativeLocation().Equals(RestPositions[TEXT("Pelvis")],1.f) &&
        Torso->GetRelativeLocation().Z>RestPositions[TEXT("Torso")].Z+117.f;
}

bool AProofMech::RestPoseValid() const
{
    return !bExploded && !bDetached && !bLeftDetached && !bLegsDetached && !ArmL->IsSimulatingPhysics() && Pelvis->GetAttachParent()==Assembly && Torso->GetAttachParent()==Assembly && ArmL->GetAttachParent()==Torso && Explosion<0.02f &&
        ArmR->GetAttachParent()==Torso &&
        ArmR->GetRelativeLocation().Equals(RestPositions[TEXT("Arm_R")],1.f);
}

bool AProofMech::DetachedPhysicsValid() const
{
    return PartPhysics(CombatSample::Part::RightArm) &&
        FVector::Distance(ArmR->GetComponentLocation(),DetachPosition)>30;
}

void AProofMech::Tick(float Delta)
{
    Super::Tick(Delta);
    if(auto* PC=GetWorld()->GetFirstPlayerController())if(PC->PlayerCameraManager)
    {
        const float Range2=FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(),GetActorLocation());
        // The measured animated-Nanite army path stalls at tactical distances.
        // Use generated fallback LODs there; retain full Nanite detail nearby.
        const float Threshold=bDistantRaster?2200.f:3000.f;
        const bool Raster=bRasterForced||Range2>Threshold*Threshold;
        if(Raster!=bDistantRaster)
        {
            bDistantRaster=Raster;for(const auto& Piece:Pieces)Piece->SetForceDisableNanite(Raster);
            UE_LOG(LogVisualProof,Display,TEXT("MechDetailRendering=%d range_m=%.2f"),!Raster,FMath::Sqrt(Range2)/100);
        }
    }
    if (bAnimating) AnimationTime += Delta;
    if(bLegsDetached) return; // The detached rigid bodies now own their transforms.
    PoseBudget+=Delta;
    if(auto* PC=GetWorld()->GetFirstPlayerController())
        if(PC->PlayerCameraManager && FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(),GetActorLocation())>3000.f*3000.f && PoseBudget<1.f/30.f) return;
    const float PoseDelta=PoseBudget;PoseBudget=0;
    Explosion = FMath::FInterpTo(Explosion, bExploded ? 1.f : 0.f, PoseDelta, 5.f);
    const float Clock=bCombatPose?PoseTime:AnimationTime;
    const float Sway=FMath::Sin(Clock*1.15f);
    if(!bCombatPose)
    {
        Torso->SetRelativeLocationAndRotation(RestPositions[TEXT("Torso")]+FVector(0,0,120*Explosion),FRotator(0,3*Sway,0));
        if(!bLeftDetached) ArmL->SetRelativeLocationAndRotation(RestPositions[TEXT("Arm_L")]+FVector(0,-155*Explosion,0),FRotator(4*Sway,0,-3));
        if(!bDetached) ArmR->SetRelativeLocationAndRotation(RestPositions[TEXT("Arm_R")]+FVector(0,155*Explosion,0),FRotator(-3*Sway,0,3));
        Pelvis->SetRelativeLocation(RestPositions[TEXT("Pelvis")]);
        return;
    }
    const auto& F=BattleState;
    CombotMotion::Input Input;
    Input.Time=PoseTime;Input.Delta=LastPoseTime<0?0:FMath::Clamp(PoseTime-LastPoseTime,0.f,.1f);LastPoseTime=PoseTime;
    Input.Speed=FVector(F.VX,F.VY,0).Size()*30;
    Input.TravelYaw=Input.Speed>1?FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw,FMath::RadiansToDegrees(FMath::Atan2(float(F.VY),float(F.VX)))):Motion.LegYaw;
    Input.AttackAge=F.AttackAge<0?-1:FMath::Max(0.f,(F.AttackAge+PoseAlpha-1)/30.f);
    Input.AttackStyle=F.AttackStyle;Input.ActiveArm=F.NativeParts?F.ActiveArm:1;Input.FiredArm=F.LastFiredArm;
    if(VisualStyles[2]){const float Knee=VisualStyles[2]==1?255.f:VisualStyles[2]==2?245.f:230.f;Input.UpperLeg=360-Knee;Input.LowerLeg=Knee-50;Input.StanceRoll=12;}
    Input.ShotAge=PoseTime-F.LastShot/30.f;Input.HitAge=PoseTime-F.LastHit/30.f;Input.TorsoStyle=VisualStyles[3];
    auto P=CombotMotion::Evaluate(Motion,Input);
    const float ShockAge=PoseTime-LastElectricHit;
    if(ShockAge>=0 && ShockAge<.48f){
        const float Jolt=FMath::Sin(ShockAge*90.f)*(1-ShockAge/.48f);
        P.Torso.Roll+=7*Jolt;P.Torso.Yaw+=4*Jolt;P.Y+=5*Jolt;
    }
    for(int Slot=0;Slot<2;++Slot)if(const auto* Arm=FindNamedArm(EquipmentTypes[Slot])){
        auto& Limb=P.Arms[Slot];
        if(EquipmentRotors[Slot]->GetStaticMesh())
            EquipmentRotors[Slot]->SetRelativeRotation(FRotator(FMath::Fmod(PoseTime*480,360.f),0,0));
        if(Arm->Shield){
            Limb.Upper.Pitch+=17;Limb.Upper.Roll+=(Slot?-1.f:1.f)*11;Limb.Lower.Pitch+=12;
        }else if(F.AttackAge>=0 && F.ActiveArm==Slot){
            // The axe rises overhead; the sword travels across the target.
            const float Stroke=FMath::Sin(PI*FMath::Clamp(F.AttackAge/43.f,0.f,1.f));
            if(EquipmentTypes[Slot]==FatigueGame::SymbolId("CAxeArm"))Limb.Upper.Pitch+=22*Stroke;
            else if(EquipmentTypes[Slot]==FatigueGame::SymbolId("CKatanaSwordArm")||EquipmentTypes[Slot]==FatigueGame::SymbolId("CLaserSwordArm"))
                Limb.Upper.Yaw+=(Slot?1.f:-1.f)*25*Stroke;
            else {Limb.Upper.Pitch+=10*Stroke;Limb.Lower.Pitch-=16*Stroke;}
        }
    }
    const auto Rot=[](const CombotMotion::Rotation& V){return FRotator(V.Pitch,V.Yaw,V.Roll);};
    Torso->SetRelativeLocationAndRotation(RestPositions[TEXT("Torso")]+FVector(P.X,P.Y,P.Z),Rot(P.Torso));
    Pelvis->SetRelativeLocationAndRotation(RestPositions[TEXT("Pelvis")]+FVector(0,P.Y,P.Z),Rot(P.Pelvis));
    if(!bDetached){ArmR->SetRelativeLocationAndRotation(RestPositions[TEXT("Arm_R")]+FVector(-P.Arms[0].Back,0,0),Rot(P.Arms[0].Upper));ForearmR->SetRelativeRotation(Rot(P.Arms[0].Lower));}
    if(!bLeftDetached){ArmL->SetRelativeLocationAndRotation(RestPositions[TEXT("Arm_L")]+FVector(-P.Arms[1].Back,0,0),Rot(P.Arms[1].Upper));ForearmL->SetRelativeRotation(Rot(P.Arms[1].Lower));}
    for(int I=0;I<2;++I){Thighs[I]->SetRelativeRotation(Rot(P.Legs[I].Hip));Shins[I]->SetRelativeRotation(Rot(P.Legs[I].Knee));const FName Name=I?TEXT("Foot_R"):TEXT("Foot_L");for(const auto& Piece:Pieces)if(Piece->GetFName()==Name)Piece->SetRelativeRotation(Rot(P.Legs[I].Ankle));}

}

void AProofMech::PresentTransform(FVector Position,float Yaw,uint64 Tick,float Alpha)
{
    if(bLegsDetached)return;
    if(!bPresentationReady||Tick<PresentationTick||Tick>PresentationTick+1||FVector::DistSquared(CurrentPosition,Position)>2000.f*2000.f){PreviousPosition=CurrentPosition=Position;PreviousYaw=CurrentYaw=Yaw;bPresentationReady=true;}
    else if(Tick!=PresentationTick){PreviousPosition=CurrentPosition;PreviousYaw=CurrentYaw;CurrentPosition=Position;CurrentYaw=Yaw;}
    PresentationTick=Tick;
    SetActorLocationAndRotation(FMath::Lerp(PreviousPosition,CurrentPosition,Alpha),FRotator(0,PreviousYaw+FMath::FindDeltaAngleDegrees(PreviousYaw,CurrentYaw)*Alpha,0));
}

void AProofMech::CombatPose(float Time,float Walk,float Swing,float AimYaw,float Alpha)
{ bCombatPose=true;PoseTime=Time;WalkAmount=Walk;SwingAmount=Swing;AimAngle=AimYaw;PoseAlpha=FMath::Clamp(Alpha,0.f,1.f); }

void AProofMech::SetUninstalledArms(bool Right,bool Left){ArmR->SetVisibility(!Right,true);ArmL->SetVisibility(!Left,true);ReferenceShield->SetVisibility(!Left&&bReferenceArt&&!FindNamedArm(EquipmentTypes[1])&&VisualStyles[1]==1&&!bLeftDetached);}
void AProofMech::ConcealRecoveredParts(uint8 Mask){
    if(Mask&1){ArmR->SetVisibility(false,true);if(ArmBodies.IsValidIndex(0)&&ArmBodies[0]){ArmBodies[0]->SetSimulatePhysics(false);ArmBodies[0]->SetCollisionEnabled(ECollisionEnabled::NoCollision);}}
    if(Mask&2){ArmL->SetVisibility(false,true);if(ArmBodies.IsValidIndex(1)&&ArmBodies[1]){ArmBodies[1]->SetSimulatePhysics(false);ArmBodies[1]->SetCollisionEnabled(ECollisionEnabled::NoCollision);}}
    Pelvis->SetVisibility(!(Mask&4),true);if((Mask&4)&&LegBody){LegBody->SetSimulatePhysics(false);LegBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);}
}
void AProofMech::BattlePose(const CombatSample::Fighter& F) { BattleState=F;const uint8 Mask=F.NativeParts?uint8((F.Weapons[0].Enabled?1:0)|(F.Weapons[1].Enabled?2:0)):uint8(1);if(Mask!=RangedPresentation){RangedPresentation=Mask;RefreshArmMeshes();SetFinish(1);} }

FBox AProofMech::SelectableBounds() const
{
    FBox Box(ForceInit);for(const auto& Piece:Pieces){if(!Piece->IsVisible())continue;if((bDetached&&(Piece==ArmR||Piece->IsAttachedTo(ArmR)))||(bLeftDetached&&(Piece==ArmL||Piece->IsAttachedTo(ArmL)))||(bLegsDetached&&Piece!=Torso&&!Piece->IsAttachedTo(Torso)))continue;Box+=Piece->Bounds.GetBox();}return Box.IsValid?Box:Torso->Bounds.GetBox();
}
bool AProofMech::TraceSelection(FVector Start,FVector End,FHitResult& Hit) const
{
    bool Found=false;double Best=DBL_MAX;FCollisionQueryParams Params(SCENE_QUERY_STAT(MechSelection),true);
    for(const auto& Piece:Pieces){if(!Piece->IsVisible())continue;if((bDetached&&(Piece==ArmR||Piece->IsAttachedTo(ArmR)))||(bLeftDetached&&(Piece==ArmL||Piece->IsAttachedTo(ArmL)))||(bLegsDetached&&Piece!=Torso&&!Piece->IsAttachedTo(Torso)))continue;FHitResult Candidate;if(Piece->LineTraceComponent(Candidate,Start,End,Params)&&Candidate.Distance<Best){Hit=Candidate;Best=Candidate.Distance;Found=true;}}return Found;
}

bool AProofMech::PartPhysics(CombatSample::Part P) const
{
    if(P==CombatSample::Part::RightArm) return bDetached&&ArmBodies.Num()==2&&ArmBodies[0]&&ArmBodies[0]->IsSimulatingPhysics();
    if(P==CombatSample::Part::LeftArm) return bLeftDetached&&ArmBodies.Num()==2&&ArmBodies[1]&&ArmBodies[1]->IsSimulatingPhysics();
    return bLegsDetached&&LegBody&&TorsoBody&&LegBody->IsSimulatingPhysics()&&TorsoBody->IsSimulatingPhysics()&&Pelvis->GetAttachParent()==LegBody&&Torso->GetAttachParent()==TorsoBody;
}

void AProofMech::ToggleExploded()
{
    if (bDetached) Restore();
    bExploded = !bExploded;
    UE_LOG(LogVisualProof, Display, TEXT("Exploded=%d"), bExploded);
}

void AProofMech::DetachArm() { DetachPart(CombatSample::Part::RightArm); }
void AProofMech::DetachPart(CombatSample::Part Part)
{
    if(Part==CombatSample::Part::RightArm||Part==CombatSample::Part::LeftArm)
    {
        const bool Right=Part==CombatSample::Part::RightArm;
        bool& Detached=Right?bDetached:bLeftDetached;if(Detached)return;Detached=true;
        if(!Right)ReferenceShield->SetVisibility(false);
        auto* Arm=Right?ArmR.Get():ArmL.Get();auto* Forearm=Right?ForearmR.Get():ForearmL.Get();
        DetachPosition=Arm->GetComponentLocation();
        FBox Bounds=Arm->Bounds.GetBox()+Forearm->Bounds.GetBox();
        if(ArmBodies.Num()!=2)ArmBodies.SetNum(2);
        auto* Box=NewObject<UBoxComponent>(this);Box->SetBoxExtent(Bounds.GetExtent());
        Box->SetCollisionProfileName(TEXT("PhysicsActor"));Box->SetCollisionResponseToChannel(ECC_PhysicsBody,ECR_Ignore);Box->RegisterComponent();Box->SetWorldLocation(Bounds.GetCenter());
        Arm->SetCollisionEnabled(ECollisionEnabled::NoCollision);Forearm->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Arm->AttachToComponent(Box,FAttachmentTransformRules::KeepWorldTransform);Box->SetSimulatePhysics(true);Box->SetMassOverrideInKg(NAME_None,650);
        Box->SetPhysicsLinearVelocity(GetActorRotation().RotateVector(FVector(-200,Right?340:-340,240)));
        Box->SetPhysicsAngularVelocityInDegrees(FVector(70,Right?60:-60,45));ArmBodies[Right?0:1]=Box;
        UE_LOG(LogVisualProof,Display,TEXT("%s physics=%d"),Right?TEXT("ArmDetached"):TEXT("LeftArmDetached"),Box->IsSimulatingPhysics());return;
    }
    if(Part!=CombatSample::Part::Legs||bLegsDetached) return;
    bLegsDetached=true;
    auto Body=[&](const TCHAR* Name,FVector Center,FVector Extent,float Mass)
    {
        auto* Box=NewObject<UBoxComponent>(this,MakeUniqueObjectName(this,UBoxComponent::StaticClass(),Name));
        Box->SetBoxExtent(Extent);
        Box->SetCollisionProfileName(TEXT("PhysicsActor"));
        Box->SetCollisionResponseToChannel(ECC_PhysicsBody,ECR_Ignore);
        Box->RegisterComponent();
        Box->SetWorldLocationAndRotation(GetActorTransform().TransformPosition(Center),GetActorRotation());
        Box->SetMassOverrideInKg(NAME_None,Mass);
        return Box;
    };
    LegBody=Body(TEXT("DetachedLegAssemblyBody"),FVector(0,0,205),FVector(125,135,205),2000);
    TorsoBody=Body(TEXT("DetachedTorsoBody"),FVector(0,0,430),FVector(135,225,215),2500);
    Pelvis->AttachToComponent(LegBody,FAttachmentTransformRules::KeepWorldTransform);
    Torso->AttachToComponent(TorsoBody,FAttachmentTransformRules::KeepWorldTransform);
    LegBody->SetSimulatePhysics(true);TorsoBody->SetSimulatePhysics(true);
    LegBody->SetPhysicsLinearVelocity(GetActorRotation().RotateVector(FVector(-300,450,220)));
    LegBody->SetPhysicsAngularVelocityInDegrees(FVector(0,15,25));
    TorsoBody->SetPhysicsLinearVelocity(GetActorRotation().RotateVector(FVector(200,-350,180)));
    UE_LOG(LogVisualProof,Display,TEXT("LegAssemblyDetached legs_physics=%d torso_physics=%d"),LegBody->IsSimulatingPhysics(),TorsoBody->IsSimulatingPhysics());
}

void AProofMech::Restore()
{
    for(auto& B:ArmBodies)if(B)B->SetSimulatePhysics(false);
    if(LegBody) LegBody->SetSimulatePhysics(false);
    if(TorsoBody) TorsoBody->SetSimulatePhysics(false);
    Pelvis->AttachToComponent(Assembly,FAttachmentTransformRules::KeepRelativeTransform);
    Pelvis->SetRelativeLocationAndRotation(RestPositions[TEXT("Pelvis")],FRotator::ZeroRotator);
    Torso->AttachToComponent(Assembly,FAttachmentTransformRules::KeepRelativeTransform);
    Torso->SetRelativeLocationAndRotation(RestPositions[TEXT("Torso")],FRotator::ZeroRotator);
    if(LegBody) { LegBody->DestroyComponent();LegBody=nullptr; }
    if(TorsoBody) { TorsoBody->DestroyComponent();TorsoBody=nullptr; }
    ArmL->SetSimulatePhysics(false);
    ArmL->AttachToComponent(Torso,FAttachmentTransformRules::KeepRelativeTransform);
    ArmL->SetRelativeLocationAndRotation(RestPositions[TEXT("Arm_L")],FRotator::ZeroRotator);
    ArmL->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    ArmL->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    ArmR->SetSimulatePhysics(false);
    ArmR->AttachToComponent(Torso, FAttachmentTransformRules::KeepRelativeTransform);
    ArmR->SetRelativeLocation(RestPositions[TEXT("Arm_R")]);
    ArmR->SetRelativeRotation(FRotator::ZeroRotator);
    ArmR->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    ArmR->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    for(auto& B:ArmBodies)if(B){B->DestroyComponent();B=nullptr;}
    ForearmL->SetCollisionEnabled(ECollisionEnabled::QueryOnly);ForearmR->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    for(const auto& P:Pieces) if(P!=ArmL&&P!=ArmR&&P!=Torso&&P!=Pelvis) P->SetRelativeRotation(FRotator::ZeroRotator);
    for(const auto& Piece:Pieces)Piece->SetVisibility(true);
    Explosion=0;
    bDetached = bExploded = false;
    bLeftDetached=bLegsDetached=bCombatPose=false;
    WalkAmount=SwingAmount=AimAngle=GaitPhase=LegYaw=0;Motion={};LastPoseTime=-1;bPresentationReady=false;
    AnimationTime = 0;
    UE_LOG(LogVisualProof, Display, TEXT("AssemblyRestored"));
}

void AProofMech::ApplyPartFinish(UStaticMeshComponent* Piece, uint8 Style, int32 Team, int32 Finish)
{
    static TMap<FString,TWeakObjectPtr<UMaterialInstanceDynamic>> Shared;
    for (int32 Slot=0; Slot<Piece->GetNumMaterials(); ++Slot)
    {
        auto* Base=Piece->GetStaticMesh()?Piece->GetStaticMesh()->GetMaterial(Slot):nullptr;
        if(!Base) continue;
        const FString Key=Base->GetPathName()+FString::Printf(TEXT("_%d_%d_%d"),Finish,Team,Style);
        auto* Mat=Shared.FindRef(Key).Get();
        if(!Mat)
        {
            Mat=UMaterialInstanceDynamic::Create(Base,GetTransientPackage());
            Shared.Add(Key,Mat);
        }
        if (!Mat) continue;
        Piece->SetMaterial(Slot,Mat);
        Mat->SetScalarParameterValue(TEXT("Wear"), Finish==2 ? 0.65f : 0.12f);
        Mat->SetScalarParameterValue(TEXT("Industrial"), Finish==3 ? 0.7f : 0.f);
        if(Base->GetName()==TEXT("Paint_Blue")) Mat->SetVectorParameterValue(TEXT("PaintColor"),Style==2?FLinearColor(.40f,.025f,.012f):Style==3?FLinearColor(.24f,.105f,.22f):Style==1?FLinearColor(.10f,.19f,.29f):Team==1&&!Style?FLinearColor(.30f,.025f,.018f):FLinearColor(.023f,.105f,.27f));
        if(Style==2&&Base->GetName()==TEXT("Paint_White"))Mat->SetVectorParameterValue(TEXT("PaintColor"),FLinearColor(.39f,.36f,.29f));
        if(Style==3&&(Base->GetName()==TEXT("Paint_Blue")||Base->GetName()==TEXT("Paint_White"))){Mat->SetScalarParameterValue(TEXT("SurfaceMetallic"),.08f);Mat->SetScalarParameterValue(TEXT("SurfaceRoughness"),Base->GetName()==TEXT("Paint_White")?.50f:.34f);Mat->SetScalarParameterValue(TEXT("EdgeWear"),.045f);}
        if(Style==3&&Base->GetName()==TEXT("Paint_White"))Mat->SetVectorParameterValue(TEXT("PaintColor"),FLinearColor(.18f,.25f,.12f));
        if(Style==3&&Base->GetName()==TEXT("Optics"))Mat->SetVectorParameterValue(TEXT("PaintColor"),FLinearColor(.40f,.045f,.055f));
        if(Style==1&&Base->GetName()==TEXT("Paint_White"))Mat->SetVectorParameterValue(TEXT("PaintColor"),FLinearColor(.64f,.69f,.70f));
    }
}

void AProofMech::SetFinish(int32 Finish)
{
    for (const auto& Piece : Pieces)
        ApplyPartFinish(Piece, StyleFor(Piece), Team, Finish);
    UE_LOG(LogVisualProof, Display, TEXT("Finish=%d"), Finish);
}

AProofCamera::AProofCamera()
{
    PrimaryActorTick.bCanEverTick = true;
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    SetRootComponent(Camera);
    Camera->FieldOfView = 50.f;
    auto& P=Camera->PostProcessSettings;
    P.bOverride_AutoExposureMethod=true;P.AutoExposureMethod=AEM_Manual;
    P.bOverride_AutoExposureApplyPhysicalCameraExposure=true;P.AutoExposureApplyPhysicalCameraExposure=true;
    P.bOverride_CameraShutterSpeed=true;P.CameraShutterSpeed=125;
    P.bOverride_CameraISO=true;P.CameraISO=200;
    P.bOverride_DepthOfFieldFstop=true;P.DepthOfFieldFstop=8;
    P.bOverride_AutoExposureBias=true;P.AutoExposureBias=0;
    P.bOverride_BloomIntensity=true;P.BloomIntensity=.15f;
    ShotVisuals=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("BoundedProjectileAndImpactPool"));
    ShotVisuals->SetupAttachment(Camera);
    ShotVisuals->SetAbsolute(true,true,true);
    ShotVisuals->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ShotVisuals->SetCastShadow(false);
    ShotVisuals->SetReceivesDecals(false);
    auto Pool=[&](const TCHAR* Name,UStaticMesh* Mesh)
    {
        auto* C=CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);C->SetupAttachment(Camera);C->SetAbsolute(true,true,true);
        C->SetStaticMesh(Mesh);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCastShadow(false);C->NumCustomDataFloats=1;return C;
    };
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    SparkVisuals=Pool(TEXT("ImpactSparks"),nullptr);
    FireVisuals=Pool(TEXT("ExplosionFire"),Plane.Object);SmokeVisuals=Pool(TEXT("SmokeAndDust"),Plane.Object);EnergyVisuals=Pool(TEXT("EnergyImpacts"),Plane.Object);
    DebrisVisuals=Pool(TEXT("HotDebris"),Cube.Object);MissileVisuals=Pool(TEXT("LiveMissiles"),Cone.Object);
    for(int I=0;I<4;++I)
    {
        auto* Light=CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("BlastLight%d"),I));
        Light->SetupAttachment(Camera);Light->SetAbsolute(true,true,true);Light->SetIntensityUnits(ELightUnits::Lumens);Light->SetIntensity(0);Light->SetAttenuationRadius(900);Light->SetCastShadows(false);BlastLights.Add(Light);
    }
    AutoPossessPlayer = EAutoReceiveInput::Player0;
}

void AProofCamera::BeginPlay()
{
    Super::BeginPlay();
    Hero = GetWorld()->SpawnActor<AProofMech>();
    if (auto* PC = Cast<APlayerController>(GetController()))
    {
        PC->bShowMouseCursor = true;
        FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false);Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);PC->SetInputMode(Mode);
        PC->bEnableClickEvents=false;
    }
    bSmoke = FParse::Param(FCommandLine::Get(), TEXT("ProofSmoke"));
    bCapture = FParse::Param(FCommandLine::Get(), TEXT("ProofCapture"));
    bBenchmark = FParse::Param(FCommandLine::Get(), TEXT("ProofBenchmark"));
    bCameraTest = FParse::Param(FCommandLine::Get(), TEXT("CameraSmoke"));
    bControlTest=FParse::Param(FCommandLine::Get(),TEXT("ControlSmoke"));
    bAutomated=bCameraTest||bSmoke||bCapture||bCombatTest||bControlTest||FParse::Param(FCommandLine::Get(),TEXT("MatchSmoke"))||FParse::Param(FCommandLine::Get(),TEXT("CombatSmoke"))||FParse::Param(FCommandLine::Get(),TEXT("CombatProfile"))||FParse::Param(FCommandLine::Get(),TEXT("CombatImpactCapture"))||FParse::Param(FCommandLine::Get(),TEXT("CombatRecord"));
    HeavyExplosion=LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/VisualProof/Effects/HeavyExplosion.HeavyExplosion"));
    if(HeavyExplosion)for(const auto& V:HeavyExplosion->GetExposedParameters().ReadParameterVariables())UE_LOG(LogVisualProof,Display,TEXT("FluidParameter %s"),*V.GetName().ToString());
    bCombatTest=FParse::Param(FCommandLine::Get(),TEXT("CombatSmoke"));
    ShotVisuals->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
    ShotVisuals->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/Spark.Spark")));
    SparkVisuals->SetStaticMesh(ShotVisuals->GetStaticMesh());SparkVisuals->SetMaterial(0,ShotVisuals->GetMaterial(0));
    if(auto* Bolt=UMaterialInstanceDynamic::Create(ShotVisuals->GetMaterial(0),this)){Bolt->SetVectorParameterValue(TEXT("SparkColor"),FLinearColor(300.f,9000.f,50000.f));ShotVisuals->SetMaterial(0,Bolt);}
    FireVisuals->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/BattleFire.BattleFire")));
    if(auto* Energy=UMaterialInstanceDynamic::Create(FireVisuals->GetMaterial(0),this)) {Energy->SetVectorParameterValue(TEXT("BlastColor"),FLinearColor(300.f,7000.f,40000.f));EnergyVisuals->SetMaterial(0,Energy);}
    MissileVisuals->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/VisualProof/Mech/CombatRocket.CombatRocket")));
    SmokeVisuals->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/BattleSmoke.BattleSmoke")));
    DebrisVisuals->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/Gunmetal.Gunmetal")));
    MissileVisuals->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/Paint_White.Paint_White")));
    for(TActorIterator<ASkyLight> It(GetWorld());It;++It)
    {
        It->GetLightComponent()->SetRealTimeCaptureEnabled(false);
        It->GetLightComponent()->RecaptureSky();
    }
    FParse::Value(FCommandLine::Get(), TEXT("ProofStress="), StressCount);
    StressCount=FMath::Clamp(StressCount,0,100);
    for (int32 I=0; I<StressCount; ++I)
    {
        GetWorld()->SpawnActor<AProofMech>(FVector(1100+(I/8)*700, (I%8-4)*650, 0), FRotator::ZeroRotator);
    }
    if(StressCount>0)
    {
        Focus=FVector(1100+((StressCount-1)/8)*350,0,350);
        TargetDistance=Distance=10500; Pitch=48;
    }
    UE_LOG(LogVisualProof, Display, TEXT("ViewerStarted UE=%s GPU=%s StressExtra=%d"), *FEngineVersion::Current().ToString(), *GRHIAdapterName, StressCount);
    if(bCombatTest || !(bSmoke||bCapture||bBenchmark||bCameraTest||StressCount>0||FParse::Param(FCommandLine::Get(),TEXT("MatchSmoke"))||FParse::Param(FCommandLine::Get(),TEXT("ViewerOnly")))) StartCombat();
    float CaptureDistance=0;if(bAutomated&&FParse::Value(FCommandLine::Get(),TEXT("ProofDistance="),CaptureDistance))TargetDistance=Distance=FMath::Clamp(CaptureDistance,38.f,50000.f);
}

void AProofCamera::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindKey(EKeys::Escape, IE_Pressed, this, &AProofCamera::Quit);
    // Runtime assertions are isolated from physical inputs in the other live window.
    if(bAutomated||FParse::Param(FCommandLine::Get(),TEXT("MatchSmoke"))||FParse::Param(FCommandLine::Get(),TEXT("CameraSmoke"))||FParse::Param(FCommandLine::Get(),TEXT("ControlSmoke"))||FParse::Param(FCommandLine::Get(),TEXT("CombatSmoke"))||FParse::Param(FCommandLine::Get(),TEXT("ProofSmoke")))return;
    Input->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &AProofCamera::ZoomIn);
    Input->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &AProofCamera::ZoomOut);
    Input->BindKey(EKeys::Zero, IE_Pressed, this, &AProofCamera::ResetCamera);
    Input->BindKey(EKeys::E, IE_Pressed, this, &AProofCamera::Explode);
    Input->BindKey(EKeys::X, IE_Pressed, this, &AProofCamera::Detach);
    Input->BindKey(EKeys::Z, IE_Pressed, this, &AProofCamera::DetachLeft);
    Input->BindKey(EKeys::C, IE_Pressed, this, &AProofCamera::DetachLegs);
    Input->BindKey(EKeys::B, IE_Pressed, this, &AProofCamera::StartCombat);
    Input->BindKey(EKeys::V, IE_Pressed, this, &AProofCamera::Inspect);
    Input->BindKey(EKeys::R, IE_Pressed, this, &AProofCamera::ResetRobot);
    Input->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AProofCamera::PauseAnimation);
    Input->BindKey(EKeys::RightMouseButton,IE_Pressed,this,&AProofCamera::BeginRightPan);
    Input->BindKey(EKeys::RightMouseButton,IE_Released,this,&AProofCamera::EndRightPan);
    Input->BindKey(EKeys::P,IE_Pressed,this,&AProofCamera::ToggleRedHold);
    Input->BindKey(EKeys::L,IE_Pressed,this,&AProofCamera::WeaponAll);
    Input->BindKey(EKeys::M,IE_Pressed,this,&AProofCamera::WeaponMelee);
    Input->BindKey(EKeys::T,IE_Pressed,this,&AProofCamera::WeaponRanged);
    Input->BindKey(EKeys::One, IE_Pressed, this, &AProofCamera::Finish1);
    Input->BindKey(EKeys::Two, IE_Pressed, this, &AProofCamera::Finish2);
    Input->BindKey(EKeys::Three, IE_Pressed, this, &AProofCamera::Finish3);
    Input->BindKey(EKeys::F, IE_Pressed, this, &AProofCamera::TogglePerformance);
}

void AProofCamera::ZoomIn()
{
    TargetDistance=FMath::Max(38.f,TargetDistance*.85f);LastInput=TEXT("Wheel Up");LastInputTime=Elapsed;
    if(TargetDistance<1000&&!bSurfaceFocus&&Hero)
    {
        AProofMech* Subject=Hero;
        if(bCombat&&Rival&&FVector::DistSquared(Focus,Rival->GetActorLocation())<FVector::DistSquared(Focus,Hero->GetActorLocation()))Subject=Rival;
        FHitResult Hit;FCollisionQueryParams Params(SCENE_QUERY_STAT(DetailFocus),true,this);
        if(Subject->ActorLineTraceSingle(Hit,GetActorLocation(),Focus,ECC_Visibility,Params))
        {
            TargetDistance=FMath::Max(38.f,TargetDistance-FVector::Distance(Focus,Hit.ImpactPoint));
            Distance=FVector::Distance(GetActorLocation(),Hit.ImpactPoint);Focus=Hit.ImpactPoint;bSurfaceFocus=true;
        }
    }
}
void AProofCamera::ZoomOut() { TargetDistance=FMath::Min(50000.f,TargetDistance/0.85f);LastInput=TEXT("Wheel Down");LastInputTime=Elapsed;if(TargetDistance>1800)bSurfaceFocus=false; }
void AProofCamera::ResetCamera() { bSurfaceFocus=false;Focus=bCombat?FVector(0,0,300):FVector(0,0,390); TargetDistance=14000; Yaw=65; Pitch=55;Camera->SetFieldOfView(50); }
void AProofCamera::Explode() { if(Hero&&!bCombat) Hero->ToggleExploded(); }
void AProofCamera::Detach() { if(bCombat) Duel.SeverCommand(CombatSample::Part::RightArm);else if(Hero) Hero->DetachPart(CombatSample::Part::RightArm); }
void AProofCamera::DetachLeft() { if(bCombat) Duel.SeverCommand(CombatSample::Part::LeftArm);else if(Hero) Hero->DetachPart(CombatSample::Part::LeftArm); }
void AProofCamera::DetachLegs() { if(bCombat) Duel.SeverCommand(CombatSample::Part::Legs);else if(Hero) Hero->DetachPart(CombatSample::Part::Legs); }
void AProofCamera::ResetRobot() { if(bCombat) StartCombat();else if(Hero) Hero->Restore(); }
void AProofCamera::PauseAnimation() { if(bCombat) bCombatPaused=!bCombatPaused;else if(Hero) Hero->ToggleAnimation(); }
void AProofCamera::Finish1() { if(bCombat){Duel.SetWeapon(0,CombatSample::Weapon::Energy);WeaponRanged();UE_LOG(LogVisualProof,Display,TEXT("NativeCommand blue_weapon energy damage=9"));}else if(Hero)Hero->SetFinish(1); }
void AProofCamera::Finish2() { if(bCombat){Duel.SetWeapon(0,CombatSample::Weapon::Missile);WeaponRanged();UE_LOG(LogVisualProof,Display,TEXT("NativeCommand blue_weapon missile damage=18"));}else if(Hero)Hero->SetFinish(2); }
void AProofCamera::Finish3() { if(Hero&&!bCombat) Hero->SetFinish(3); }
void AProofCamera::TogglePerformance() { bPerformance=!bPerformance; }
void AProofCamera::Quit() { if(auto* PC=Cast<APlayerController>(GetController())) PC->ConsoleCommand(TEXT("quit")); }

void AProofCamera::Tick(float Delta)
{
    Super::Tick(Delta);
    Elapsed+=Delta;
    if (auto* PC=Cast<APlayerController>(GetController());PC&&!bAutomated)
    {
        float DX=0,DY=0; PC->GetInputMouseDelta(DX,DY);
        if (PC->IsInputKeyDown(EKeys::MiddleMouseButton)&&PC->IsInputKeyDown(EKeys::LeftAlt))
        {
            Yaw-=DX*0.35f; Pitch=FMath::Clamp(Pitch+DY*0.35f,5.f,85.f);
        }
        if (PC->IsInputKeyDown(EKeys::MiddleMouseButton)&&!PC->IsInputKeyDown(EKeys::LeftAlt))
        {
            PanCamera(DX,DY);
        }
        float MX=0,MY=0;int32 VW=0,VH=0;PC->GetViewportSize(VW,VH);
        if(PC->GetMousePosition(MX,MY))
        {
            if(bRightDown)
            {
                FVector2D Now(MX,MY);if(FVector2D::Distance(Now,RightPress)>5)bRightDragged=true;
                if(bRightDragged)PanCamera(Now.X-RightLast.X,Now.Y-RightLast.Y);RightLast=Now;
            }
            else if(!PC->IsInputKeyDown(EKeys::MiddleMouseButton)&&!PC->IsInputKeyDown(EKeys::LeftMouseButton)&&!PC->IsInputKeyDown(EKeys::LeftAlt)&&GetWorld()->GetGameViewport()&&GetWorld()->GetGameViewport()->Viewport&&GetWorld()->GetGameViewport()->Viewport->HasFocus())EdgeScroll(MX,MY,VW,VH,Delta);
        }
        InputSummary.Empty();
        for(const FKey Key:{EKeys::W,EKeys::A,EKeys::S,EKeys::D,EKeys::One,EKeys::Two,EKeys::P,EKeys::R,EKeys::L,EKeys::M,EKeys::T,EKeys::X,EKeys::Z,EKeys::C,EKeys::B,EKeys::V,EKeys::E,EKeys::F,EKeys::SpaceBar,EKeys::Zero,EKeys::MiddleMouseButton,EKeys::RightMouseButton,EKeys::LeftAlt})
        {
            const FString Label=Key.GetDisplayName().ToString();
            if(PC->IsInputKeyDown(Key)){if(!InputSummary.IsEmpty())InputSummary+=TEXT(" + ");InputSummary+=Label;}
            if(PC->WasInputKeyJustPressed(Key)){LastInput=Label;LastInputTime=Elapsed;}
        }
        if(InputSummary.IsEmpty())InputSummary=Elapsed-LastInputTime<1?LastInput:TEXT("none");
    }
    Distance=FMath::FInterpTo(Distance,TargetDistance,Delta,8.f);
    const FRotator Rotation(-Pitch,Yaw+180.f,0);
    float SafeDistance=Distance;
    FHitResult Hit;
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(ProofCamera),true,this);
    // Trace inward from outside the assembly. A focus point may be inside a part;
    // stop the camera outside its visible surface instead of letting it enter it.
    AProofMech* ZoomSubject=Hero;
    if(bCombat&&Rival&&Hero&&FVector::DistSquared(Focus,Rival->GetActorLocation())<FVector::DistSquared(Focus,Hero->GetActorLocation()))ZoomSubject=Rival;
    if(Distance<1000 && !bSurfaceFocus && ZoomSubject && ZoomSubject->ActorLineTraceSingle(Hit,Focus-Rotation.Vector()*12000,Focus,ECC_Visibility,Params))
        SafeDistance=FMath::Max(SafeDistance,FVector::Distance(Focus,Hit.ImpactPoint)+18.f);
    SetActorLocationAndRotation(Focus-Rotation.Vector()*SafeDistance,Rotation);
    if(bCameraTest)
    {
        if(Elapsed>2&&CameraTestStage==0)
        {
            RecordCheck(TEXT("camera_high_default"),CameraDistance()>13500&&GetActorLocation().Z>10000);
            RecordCheck(TEXT("distant_mech_uses_generated_lods"),!Hero->UsesDetailRendering());
            SaveCapture(TEXT("camera_01_default"));for(int I=0;I<80;++I)ZoomOut();++CameraTestStage;
        }
        else if(Elapsed>4&&CameraTestStage==1)
        {
            RecordCheck(TEXT("camera_far_limit"),TargetDistance==50000&&CameraDistance()>49000);
            SaveCapture(TEXT("camera_02_far"));Focus=FVector(190,174,421);Pitch=12;Yaw=20;++CameraTestStage;
        }
        else if(Elapsed>4.5f&&CameraTestStage==2){for(int I=0;I<80;++I)ZoomIn();++CameraTestStage;}
        else if(Elapsed>8&&CameraTestStage==3)
        {
            RecordCheck(TEXT("camera_detail_limit"),TargetDistance==38&&CameraDistance()<500);
            RecordCheck(TEXT("close_mech_uses_full_detail"),Hero->UsesDetailRendering());
            SaveCapture(TEXT("camera_03_detail"));ResetCamera();++CameraTestStage;
        }
        else if(Elapsed>11&&CameraTestStage==4)
        {
            UE_LOG(LogVisualProof,Display,TEXT("CameraResetState desired=%.1f actual=%.1f height=%.1f"),TargetDistance,CameraDistance(),GetActorLocation().Z);
            RecordCheck(TEXT("camera_reset_high"),TargetDistance==14000&&CameraDistance()>13500);
            FFileHelper::SaveStringToFile(FString::Printf(TEXT("{\"passed\":%s,\"default_cm\":14000,\"maximum_cm\":50000,\"minimum_requested_cm\":38}"),bSmokeChecks?TEXT("true"):TEXT("false")),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("camera-smoke.json")));
            ++CameraTestStage;Quit();
        }
        return;
    }
    if(bCombat) { UpdateCombat(Delta);return; }
    if (!(bSmoke||bCapture)) return;
    if (Elapsed>((bBenchmark||StressCount>0)?10.f:5.f))
    {
        RecordFrame(Delta);
    }
    if(StressCount>0||bBenchmark)
    {
        if(Elapsed>6 && SmokeStage==0) { SaveCapture(StressCount>0?TEXT("06_stress"):TEXT("06_benchmark")); ++SmokeStage; }
        else if(Elapsed>35 && SmokeStage==1) { FinishSmoke(); ++SmokeStage; if(bSmoke) Quit(); }
        return;
    }
    // All scripted actions invoke the same functions as the interactive controls.
    if (Elapsed>6 && SmokeStage==0) { RecordCheck(TEXT("initial_meshes_and_assembly"),Hero&&Hero->HasAllMeshes()&&Hero->RestPoseValid()); SaveCapture(TEXT("01_strategic")); ++SmokeStage; }
    else if (Elapsed>8 && SmokeStage==1) { TargetDistance=1750; Focus.Z=330; Pitch=18; ++SmokeStage; }
    else if (Elapsed>11 && SmokeStage==2) { SaveCapture(TEXT("02_medium")); ++SmokeStage; }
    else if (Elapsed>11.3f && SmokeStage==3) { Explode(); TargetDistance=2100; Focus.Z=360; ++SmokeStage; }
    else if (Elapsed>14 && SmokeStage==4) { RecordCheck(TEXT("exploded_pose"),Hero->ExplodedPoseValid()); SaveCapture(TEXT("03_exploded")); ++SmokeStage; }
    else if (Elapsed>14.3f && SmokeStage==5) { ResetRobot(); TargetDistance=1750; Focus.Z=330; ++SmokeStage; }
    else if (Elapsed>16 && SmokeStage==6) { Detach(); ++SmokeStage; }
    else if (Elapsed>19 && SmokeStage==7) { RecordCheck(TEXT("detached_physics_motion"),Hero->DetachedPhysicsValid()); SaveCapture(TEXT("04_detached")); ++SmokeStage; }
    else if (Elapsed>19.3f && SmokeStage==8) { ResetRobot(); Finish2(); ++SmokeStage; }
    else if (Elapsed>21 && SmokeStage==9) { Focus=FVector(190,174,421); TargetDistance=130; Pitch=12; Yaw=20; ++SmokeStage; }
    else if (Elapsed>24 && SmokeStage==10) { SaveCapture(TEXT("05_macro")); ++SmokeStage; }
    else if (Elapsed>24.3f && SmokeStage==11) { Finish3(); ++SmokeStage; }
    else if (Elapsed>27 && SmokeStage==12) { ResetCamera(); PauseAnimation(); PauseStartTime=Hero->AnimationClock(); ++SmokeStage; }
    else if (Elapsed>29 && SmokeStage==13)
    {
        UE_LOG(LogVisualProof,Display,TEXT("PauseClock start=%.6f observed=%.6f animating=%d"),PauseStartTime,Hero->AnimationClock(),Hero->IsAnimating());
        RecordCheck(TEXT("pause_freezes_clock"),!Hero->IsAnimating()&&FMath::IsNearlyEqual(Hero->AnimationClock(),PauseStartTime,.001f));
        PauseAnimation(); ++SmokeStage;
    }
    else if (Elapsed>30 && SmokeStage==14) { RecordCheck(TEXT("resume_advances_clock"),Hero->AnimationClock()>PauseStartTime); FinishSmoke(); ++SmokeStage; if(bSmoke) Quit(); }
}


void AProofCamera::StartCombat()
{
    ClearHeavyEffects();
    bCombat=true;bCombatPaused=false;CombatAccumulator=0;Duel.Reset();
    BattleParticles.Empty();
    ShotsFired=ProjectileHits=MeleeHits=PartsSevered=0;Flashes.Empty();
    for(int I=0;I<4;++I){LightLife[I]=0;BlastLights[I]->SetIntensity(0);}
    Hero->Restore();Hero->SetTeam(0);
    if(!Rival) Rival=GetWorld()->SpawnActor<AProofMech>();
    Rival->Restore();Rival->SetTeam(1);
    for(int I=0;I<2;++I) PreviousPositions[I]=FVector(Duel.Fighters[I].X,0,0);
    bSurfaceFocus=false;Focus=FVector(0,0,300);TargetDistance=Distance=14000;Camera->SetFieldOfView(50);Pitch=55;Yaw=65;
    UE_LOG(LogVisualProof,Display,TEXT("CombatStarted fixed_tick=30 provisional_rules=1"));
}
void AProofCamera::Inspect()
{
    ClearHeavyEffects();
    bCombat=false;if(Rival) { Rival->Destroy();Rival=nullptr; }
    Hero->Restore();Hero->SetActorLocationAndRotation(FVector::ZeroVector,FRotator::ZeroRotator);
    ShotVisuals->ClearInstances();SparkVisuals->ClearInstances();FireVisuals->ClearInstances();EnergyVisuals->ClearInstances();SmokeVisuals->ClearInstances();DebrisVisuals->ClearInstances();MissileVisuals->ClearInstances();
    BattleParticles.Empty();for(int I=0;I<4;++I){LightLife[I]=0;BlastLights[I]->SetIntensity(0);}
    Flashes.Empty();ResetCamera();
}
void AProofCamera::WeaponAll(){Duel.Fighters[0].Mode=0;Duel.AttackOrder();}
void AProofCamera::WeaponRanged(){Duel.Fighters[0].Mode=1;Duel.AttackOrder();}
void AProofCamera::WeaponMelee(){Duel.Fighters[0].Mode=2;Duel.AttackOrder();}
void AProofCamera::BeginRightPan()
{
    if(auto* PC=Cast<APlayerController>(GetController()))
    {
        float X=0,Y=0;if(PC->GetMousePosition(X,Y)){RightPress=RightLast=FVector2D(X,Y);bRightDown=true;bRightDragged=false;}
    }
}
void AProofCamera::EndRightPan()
{
    if(!bRightDown)return;
    if(auto* PC=Cast<APlayerController>(GetController()))
    {
        float X=0,Y=0;if(PC->GetMousePosition(X,Y))
        {
            const FVector2D Now(X,Y);if(FVector2D::Distance(Now,RightPress)>5)bRightDragged=true;
            if(bRightDragged)PanCamera(Now.X-RightLast.X,Now.Y-RightLast.Y);
        }
    }
    const bool WasDrag=bRightDragged;bRightDown=false;bRightDragged=false;
    if(!WasDrag)MoveOrAttack();
    else UE_LOG(LogVisualProof,Display,TEXT("NativeCommand camera_drag"));
}
void AProofCamera::PanCamera(float DX,float DY)
{
    const FRotationMatrix GroundView(FRotator(0,Yaw+180,0));
    Focus+=(-GroundView.GetUnitAxis(EAxis::Y)*DX+GroundView.GetUnitAxis(EAxis::X)*DY)*FMath::Clamp(Distance,200.f,16000.f)*.0015f;
}
void AProofCamera::EdgeScroll(float X,float Y,float W,float H,float Delta)
{
    if(X<0||Y<0||X>=W||Y>=H||W<100||H<100)return;
    const float Border=18;
    const float Horizontal=X<Border?-(Border-X)/Border:X>W-Border?(X-W+Border)/Border:0;
    const float Vertical=Y<Border?(Border-Y)/Border:Y>H-Border?-(Y-H+Border)/Border:0;
    PanCamera(-Horizontal*320*Delta,Vertical*320*Delta);
}
void AProofCamera::ToggleRedHold()
{
    if(!bCombat)return;Duel.HoldRed(!Duel.Fighters[1].Held);
    UE_LOG(LogVisualProof,Display,TEXT("NativeCommand red_hold=%d"),Duel.Fighters[1].Held);
}
void AProofCamera::MoveOrAttack()
{
    if(!bCombat)return;
    auto* PC=Cast<APlayerController>(GetController());if(!PC)return;
    FVector Origin,Ray;if(!PC->DeprojectMousePositionToWorld(Origin,Ray))return;
    OrderFromRay(Origin,Ray);
}
void AProofCamera::OrderFromRay(FVector Origin,FVector Ray)
{
    if(!bCombat||!Rival)return;
    FHitResult Hit;FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyPick),true,this);
    if(Rival->ActorLineTraceSingle(Hit,Origin,Origin+Ray*200000,ECC_Visibility,Params))
    {Duel.AttackOrder();UE_LOG(LogVisualProof,Display,TEXT("NativeCommand attack mesh_hit=1"));return;}
    if(FMath::Abs(Ray.Z)<.001f)return;
    const FVector Ground=Origin+Ray*(-Origin.Z/Ray.Z);
    if(FVector::Dist2D(Ground,Rival->GetActorLocation())<400) {Duel.AttackOrder();UE_LOG(LogVisualProof,Display,TEXT("NativeCommand attack"));}
    else {Duel.MoveOrder(FMath::RoundToInt(Ground.X),FMath::RoundToInt(Ground.Y));UE_LOG(LogVisualProof,Display,TEXT("NativeCommand move %d %d"),Duel.Fighters[0].GoalX,Duel.Fighters[0].GoalY);}
}
void AProofCamera::CombatEvents()
{
    for(const auto& E:Duel.Events)
    {
        FVector P(E.Position.X,E.Position.Y,E.Position.Z);
        if(E.Type==CombatSample::EventType::Shot) ++ShotsFired;
        if(E.Type==CombatSample::EventType::ProjectileHit) ++ProjectileHits;
        if(E.Type==CombatSample::EventType::MeleeHit) ++MeleeHits;
        if(E.Type==CombatSample::EventType::ArmSevered)
        {
            ++PartsSevered;
            (E.Target==1?Hero:Rival)->DetachPart(E.Component);
        }
        if(E.Type==CombatSample::EventType::AttackStarted) continue;
        if(E.Type==CombatSample::EventType::Shot)
        {
            for(int I=0;I<3&&BattleParticles.Num()<512;++I) BattleParticles.Add({P,FVector::ZeroVector,0,.12f,70.f,E.Damage==9?3:0});
        }
        else Blast(P,E.Type==CombatSample::EventType::ArmSevered?1.5f:E.Type==CombatSample::EventType::MeleeHit?.65f:E.Damage==18?1.2f:.75f,E.Type==CombatSample::EventType::MeleeHit?2:E.Type==CombatSample::EventType::ProjectileHit&&E.Damage==9?1:0);
        if(E.Type==CombatSample::EventType::ProjectileHit&&E.Source==1){if(E.Damage==9)++EnergyTestHits;else if(E.Damage==18)++MissileTestHits;}
        const TCHAR* Sound=E.Type==CombatSample::EventType::Shot?TEXT("/Game/VisualProof/Audio/Weapon.Weapon"):TEXT("/Game/VisualProof/Audio/Impact.Impact");
        if(auto* Wave=LoadObject<USoundBase>(nullptr,Sound)) UGameplayStatics::PlaySoundAtLocation(this,Wave,P,.7f,E.Source==1?1.1f:.85f);
        UE_LOG(LogVisualProof,Display,TEXT("CombatEvent type=%d source=%d target=%d damage=%d part=%d tick=%d"),int(E.Type),E.Source,E.Target,E.Damage,int(E.Component),Duel.Tick);
    }
}
void AProofCamera::UpdateCombat(float Delta)
{
    // Let streamed surfaces and PSOs settle before recording the first impact.
    if(FParse::Param(FCommandLine::Get(),TEXT("CombatImpactCapture")) && Elapsed<8) return;
    if(bControlTest&&ControlStage==0){ToggleRedHold();Finish1();ControlStart=FVector(Duel.Fighters[1].X,Duel.Fighters[1].Y,0);++ControlStage;}
    if(!bAutomated)
    {
        if(auto* PC=Cast<APlayerController>(GetController()))
        {
            const float Forward=float(PC->IsInputKeyDown(EKeys::W))-float(PC->IsInputKeyDown(EKeys::S));
            const float Right=float(PC->IsInputKeyDown(EKeys::D))-float(PC->IsInputKeyDown(EKeys::A));
            const FRotationMatrix View(FRotator(0,Yaw+180,0));
            const FVector Move=(View.GetUnitAxis(EAxis::X)*Forward+View.GetUnitAxis(EAxis::Y)*Right).GetClampedToMaxSize(1);
            if(!Duel.Manual&&!Move.IsNearlyZero()) UE_LOG(LogVisualProof,Display,TEXT("NativeCommand WASD movement"));
            Duel.MoveCommand(FMath::RoundToInt(Move.X*1000),FMath::RoundToInt(Move.Y*1000));
        }
    }
    if(!bCombatPaused) CombatAccumulator+=FMath::Min(Delta,.25f);
    while(CombatAccumulator>=1./CombatSample::TickRate)
    {
        for(int I=0;I<2;++I) PreviousPositions[I]=FVector(Duel.Fighters[I].X,Duel.Fighters[I].Y,0);
        Duel.Step();CombatEvents();CombatAccumulator-=1./CombatSample::TickRate;
    }
    for(int I=0;I<2;++I)
    {
        auto* M=I==0?Hero.Get():Rival.Get();const auto& F=Duel.Fighters[I];
        const FVector Current(F.X,F.Y,0);
        if(F.LegsAttached) M->SetActorLocationAndRotation(FMath::Lerp(PreviousPositions[I],Current,float(CombatAccumulator*30)),FRotator(0,F.YawDegrees,0));
        M->BattlePose(F);
        M->CombatPose((Duel.Tick+CombatAccumulator*30)/30.f,FMath::Clamp(FVector(F.VX,F.VY,0).Size()/14.f,0.f,1.f),Duel.Swing(I),0,float(CombatAccumulator*30));
    }
    RenderBattleEffects(Delta);
    if(bControlTest)
    {
        if(Elapsed>4&&ControlStage==1)
        {
            RecordCheck(TEXT("red_hold_and_energy_damage"),Duel.Fighters[1].Held&&Duel.Fighters[1].Shots==0&&Duel.Fighters[1].X==ControlStart.X&&Duel.Fighters[1].Y==ControlStart.Y&&EnergyTestHits>0);
            SaveCapture(TEXT("controls_01_energy"));Finish2();++ControlStage;
        }
        else if(Elapsed>8&&ControlStage==2)
        {
            RecordCheck(TEXT("blue_missile_damage"),MissileTestHits>0&&Duel.Fighters[0].RangedWeapon==CombatSample::Weapon::Missile);
            SaveCapture(TEXT("controls_02_missile"));Duel.MoveOrder(-2200,600);
            OrderFromRay(Rival->GetActorLocation()+FVector(2500,0,500),FVector(-1,0,0));
            RecordCheck(TEXT("upper_body_enemy_pick"),!Duel.Fighters[0].MoveOrder);Duel.MoveOrder(-2200,600);const FVector Old=Focus;PanCamera(90,-30);
            RecordCheck(TEXT("camera_drag_leaves_unit_order"),!Focus.Equals(Old)&&Duel.Fighters[0].GoalX==-2200);
            const FVector Panned=Focus;EdgeScroll(2559,720,2560,1440,.1f);RecordCheck(TEXT("edge_scroll_moves_camera"),!Focus.Equals(Panned));++ControlStage;
        }
        else if(Elapsed>15&&ControlStage==3)
        {
            RecordCheck(TEXT("independent_blue_move_red_stopped"),Duel.Fighters[0].X<-2100&&Duel.Fighters[1].X==ControlStart.X&&Duel.Fighters[1].Y==ControlStart.Y);
            SaveCapture(TEXT("controls_03_independent"));ToggleRedHold();++ControlStage;
        }
        else if(Elapsed>17&&ControlStage==4)
        {
            RecordCheck(TEXT("red_resumes"),!Duel.Fighters[1].Held&&(Duel.Fighters[1].X!=ControlStart.X||Duel.Fighters[1].Shots>0));
            FFileHelper::SaveStringToFile(FString::Printf(TEXT("{\"passed\":%s,\"energy_hits\":%d,\"missile_hits\":%d}"),bSmokeChecks?TEXT("true"):TEXT("false"),EnergyTestHits,MissileTestHits),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("control-smoke.json")));++ControlStage;Quit();
        }
    }
    if(ImpactCaptureTime>=0 && FParse::Param(FCommandLine::Get(),TEXT("CombatImpactCapture")))
    {
        if(ImpactCaptureStage==0 && Elapsed>ImpactCaptureTime+.12f){SaveCapture(TEXT("impact_01_ignition"));++ImpactCaptureStage;}
        else if(ImpactCaptureStage==1 && Elapsed>ImpactCaptureTime+.4f){SaveCapture(TEXT("impact_02_expansion"));++ImpactCaptureStage;}
        else if(ImpactCaptureStage==2 && Elapsed>ImpactCaptureTime+1.2f){SaveCapture(TEXT("impact_03_dissipation"));++ImpactCaptureStage;}
        else if(ImpactCaptureStage==3 && Elapsed>ImpactCaptureTime+1.5f){Quit();return;}
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("CombatProfile")))
    {
        if(Elapsed>5)RecordFrame(Delta);
        if(Elapsed>25){FinishCombatProfile();Quit();return;}
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("CombatRecord")))
    {
        static int Frame=0;
        if(Elapsed>1+Frame/12.f&&Frame<132) {SaveCapture(FString::Printf(TEXT("film_%04d"),Frame++));}
        if(Elapsed>13)Quit();
    }
    if(!bCombatTest) return;
    if(Elapsed>3 && CombatTestStage==0) { SaveCapture(TEXT("combat_01_ranged"));++CombatTestStage; }
    else if(Elapsed>9.5f && CombatTestStage==1) { SaveCapture(TEXT("combat_02_melee"));++CombatTestStage; }
    else if(Elapsed>12 && CombatTestStage==2) { SaveCapture(TEXT("combat_03_severed"));++CombatTestStage; }
    else if(Elapsed>13 && CombatTestStage==3)
    {
        RecordCheck(TEXT("duel_projectile_melee_severs"),ShotsFired>5&&ProjectileHits>2&&MeleeHits>1&&PartsSevered>0);
        RecordCheck(TEXT("damage_driven_arm_physical"),Hero->PartPhysics(CombatSample::Part::RightArm)||Rival->PartPhysics(CombatSample::Part::RightArm));
        DetachLeft();++CombatTestStage;
    }
    else if(Elapsed>14 && CombatTestStage==4)
    { RecordCheck(TEXT("left_arm_physical"),Hero->PartPhysics(CombatSample::Part::LeftArm));SaveCapture(TEXT("combat_04_both_arms"));DetachLegs();TestStartX=Duel.Fighters[0].X;++CombatTestStage; }
    else if(Elapsed>15 && CombatTestStage==5)
    { RecordCheck(TEXT("legs_torso_separate_physics"),Hero->PartPhysics(CombatSample::Part::Legs));SaveCapture(TEXT("combat_05_legs"));Duel.MoveCommand(1000,0);++CombatTestStage; }
    else if(Elapsed>16 && CombatTestStage==6)
    { RecordCheck(TEXT("no_walking_without_legs"),Duel.Fighters[0].X==TestStartX);Duel.Reset();Hero->Restore();Rival->Restore();Duel.MoveCommand(1000,0);TestStartX=Duel.Fighters[0].X;++CombatTestStage; }
    else if(Elapsed>18 && CombatTestStage==7)
    { RecordCheck(TEXT("movement_command_moves_blue"),Duel.Fighters[0].X>TestStartX+250);SaveCapture(TEXT("combat_06_walk"));++CombatTestStage; }
    else if(Elapsed>19 && CombatTestStage==8) { FinishCombatTest();++CombatTestStage;Quit(); }
}
void AProofCamera::ClearHeavyEffects()
{
    for(auto& Weak:HeavyEffects)if(auto* C=Weak.Get()){C->DeactivateImmediate();C->DestroyComponent();}
    HeavyEffects.Empty();
}
void AProofCamera::Blast(FVector P,float Strength,int Kind)
{
    if(Kind==0&&HeavyExplosion)
    {
        if(ImpactCaptureTime<0)ImpactCaptureTime=Elapsed;
        HeavyEffects.RemoveAll([](const auto& C){return !C.IsValid()||!C->IsActive();});
        if(HeavyEffects.Num()>=2){if(auto* C=HeavyEffects[0].Get()){C->DeactivateImmediate();C->DestroyComponent();}HeavyEffects.RemoveAt(0);}
        if(auto* C=UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,HeavyExplosion,P,FRotator::ZeroRotator,FVector(.7f*Strength),true,false,ENCPoolMethod::None,true))
        {
            for(const auto& Variable:HeavyExplosion->GetExposedParameters().ReadParameterVariables())
            {
                const FString Name=Variable.GetName().ToString();
                if(Name.EndsWith(TEXT("ResolutionMaxAxis"))) C->SetVariableInt(Variable.GetName(),96);
                if(Name.EndsWith(TEXT("WorldSpaceSize"))) C->SetVariableVec3(Variable.GetName(),FVector(500,500,700));
                if(Name.EndsWith(TEXT("DrawBounds"))) C->SetVariableBool(Variable.GetName(),false);
            }
            C->Activate(true);HeavyEffects.Add(C);UE_LOG(LogVisualProof,Display,TEXT("HeavyFluidExplosion active=%d"),HeavyEffects.Num());
        }
    }
    const int Slot=LightCursor++%4;BlastLights[Slot]->SetWorldLocation(P);LightLife[Slot]=(Kind==2?.06f:.22f)*Strength;
    BlastLights[Slot]->SetLightColor(Kind==1?FLinearColor(.03f,.3f,1.f):FLinearColor(1,.28f,.04f));
    for(int I=0;I<(Kind==2?0:Kind==1?5:HeavyExplosion?0:12)&&BattleParticles.Num()<512;++I)
    {
        FVector V=FMath::VRand()*FMath::FRandRange(80.f,230.f)*Strength;V.Z=FMath::Abs(V.Z)+100;
        BattleParticles.Add({P+FMath::VRand()*25,V,-I*.013f,.45f+I*.012f,(100.f+I*8)*Strength,Kind==1?3:0});
    }
    for(int I=0;I<(Kind==2?2:Kind==1?4:HeavyExplosion?0:15)&&BattleParticles.Num()<512;++I)
    {
        FVector V=FMath::VRand()*90*Strength;V.Z=FMath::Abs(V.Z)+100;
        BattleParticles.Add({P,V,-.08f-I*.012f,1.7f+I*.04f,(120.f+I*7)*Strength,1});
    }
    for(int I=0;I<22&&BattleParticles.Num()<512;++I)
    {
        FVector V=FMath::VRand()*FMath::FRandRange(350.f,850.f)*Strength;V.Z=FMath::Abs(V.Z)+100;
        BattleParticles.Add({P,V,0,.5f+I*.025f,FMath::FRandRange(4.f,13.f),2});
    }
}
void AProofCamera::RenderBattleEffects(float Delta)
{
    // Engine fluid templates assume a much lower exposure than our sunlit camera.
    // Adjust only per-instance renderer MIDs; shared engine materials stay intact.
    for(auto& Weak:HeavyEffects)if(auto* C=Weak.Get())
    {
        TArray<UMaterialInterface*> Materials;C->GetUsedMaterials(Materials);
        for(auto* Material:Materials)if(auto* Dynamic=Cast<UMaterialInstanceDynamic>(Material))
        {
            Dynamic->SetScalarParameterValue(TEXT("FireGain"),4096.f);
            Dynamic->SetScalarParameterValue(TEXT("EmissionGain"),4096.f);
            Dynamic->SetScalarParameterValue(TEXT("FireBrightness"),20480.f);
            Dynamic->SetScalarParameterValue(TEXT("DensityGain"),.45f);
        }
    }
    ShotVisuals->ClearInstances();SparkVisuals->ClearInstances();MissileVisuals->ClearInstances();FireVisuals->ClearInstances();EnergyVisuals->ClearInstances();SmokeVisuals->ClearInstances();DebrisVisuals->ClearInstances();
    for(int I=0;I<4;++I){LightLife[I]=FMath::Max(0.f,LightLife[I]-Delta);BlastLights[I]->SetIntensity(LightLife[I]*1500000);}
    static float ExhaustBudget=0;ExhaustBudget+=Delta;const bool Exhaust=ExhaustBudget>=1.f/30.f;if(Exhaust)ExhaustBudget=0;
    for(const auto& P:Duel.Projectiles)
    {
        const FVector Position(P.Position.X,P.Position.Y,P.Position.Z),Previous(P.Previous.X,P.Previous.Y,P.Previous.Z);
        const FVector Dir=(Position-Previous).GetSafeNormal();
        if(P.Missile)
        {
            MissileVisuals->AddInstance(FTransform(Dir.Rotation(),Position,FVector(1)),true);
            for(int I=0;Exhaust&&I<3&&BattleParticles.Num()<512;++I) BattleParticles.Add({Position-Dir*(55+I*25),-Dir*45+FVector(0,0,15),0,.65f,45.f,1});
            if(Exhaust&&BattleParticles.Num()<512) BattleParticles.Add({Position-Dir*65,-Dir*120,0,.10f,60.f,0});
        }
        else
        {
            ShotVisuals->AddInstance(FTransform(Dir.Rotation(),Position,FVector(1.7f,.085f,.085f)),true);
        }
    }
    for(int I=BattleParticles.Num()-1;I>=0;--I)
    {
        auto& P=BattleParticles[I];P.Age+=Delta;
        if(P.Age>=P.Duration){BattleParticles.RemoveAtSwap(I);continue;}if(P.Age<0)continue;
        P.Position+=P.Velocity*Delta;
        if(P.Kind==2)
        {
            P.Velocity.Z-=980*Delta;
            if(P.Position.Z<12){P.Position.Z=12;P.Velocity.Z=FMath::Abs(P.Velocity.Z)*.35f;P.Velocity.X*=.8f;P.Velocity.Y*=.8f;}
            DebrisVisuals->AddInstance(FTransform(FRotator(P.Age*600,I*37,P.Age*390),P.Position,FVector(P.Size*.004f,P.Size*.015f,P.Size*.0015f)),true);
            SparkVisuals->AddInstance(FTransform(P.Velocity.Rotation(),P.Position,FVector(.08f,.025f,.025f)),true);
        }
        else
        {
            const float Age=P.Age/P.Duration;
            auto* Pool=P.Kind==0?FireVisuals.Get():P.Kind==3?EnergyVisuals.Get():SmokeVisuals.Get();
            const float Size=P.Size*(P.Kind!=1?(.6f+Age*1.1f):(1+Age*2.2f));
            const FQuat Facing=FQuat::FindBetweenNormals(FVector::UpVector,(GetActorLocation()-P.Position).GetSafeNormal());
            int Instance=Pool->AddInstance(FTransform(Facing,P.Position,FVector(Size/100)),true);
            Pool->SetCustomDataValue(Instance,0,Age,true);
        }
    }
}

void AProofCamera::FinishCombatProfile()
{
    WriteFrameTrace(TEXT("combat-frames.csv"));
    double Sum=0;for(double V:FrameSamples)Sum+=V;FrameSamples.Sort();const int32 N=FrameSamples.Num(),Slow=FMath::Max(1,FMath::CeilToInt(N*.01));double Tail=0;for(int32 I=FMath::Max(0,N-Slow);I<N;++I)Tail+=FrameSamples[I];
    const FString Result=FString::Printf(TEXT("{\"test\":\"combat_profile\",\"frames\":%d,\"mean_frame_ms\":%.4f,\"average_fps\":%.3f,\"one_percent_low_fps\":%.3f,\"game_ms\":%.4f,\"render_ms\":%.4f,\"gpu_ms\":%.4f,\"shots\":%d,\"hits\":%d,\"melee\":%d,\"severs\":%d,\"scope\":\"2-mech autonomous fight with bounded fluid effects; 5s warmup then20s samples, no screenshot capture. No full-game performance or art acceptance\"}"),N,N?Sum/N:0,Sum>0?N*1000./Sum:0,Tail>0?Slow*1000./Tail:0,N?GameTimeSum/N:0,N?RenderTimeSum/N:0,GPUSampleCount?GPUTimeSum/GPUSampleCount:0,ShotsFired,ProjectileHits,MeleeHits,PartsSevered);
    FFileHelper::SaveStringToFile(Result,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("combat-profile.json")));UE_LOG(LogVisualProof,Display,TEXT("CombatProfile %s"),*Result);
}

void AProofCamera::FinishCombatTest()
{
    const FString Result=FString::Printf(TEXT("{\"test\":\"combat_sample\",\"passed\":%s,\"tick\":%d,\"state_hash\":\"%llu\",\"scope\":\"Provisional two-mech sample; no original parity, network or art approval\"}"),bSmokeChecks?TEXT("true"):TEXT("false"),Duel.Tick,(unsigned long long)Duel.Hash());
    FFileHelper::SaveStringToFile(Result,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("combat-smoke.json")));
    UE_LOG(LogVisualProof,Display,TEXT("CombatResult %s"),*Result);
}

void AProofCamera::RecordCheck(const TCHAR* Name,bool Value)
{
    bSmokeChecks &= Value;
    if(!Value) FailedChecks.Add(Name);
    UE_LOG(LogVisualProof,Display,TEXT("RuntimeCheck %s=%s"),Name,Value?TEXT("PASS"):TEXT("FAIL"));
}

void AProofCamera::SaveCapture(const FString& Name)
{
    const FString Directory=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("ProofCaptures"));
    IFileManager::Get().MakeDirectory(*Directory,true);
    FScreenshotRequest::RequestScreenshot(FPaths::Combine(Directory,Name+TEXT(".png")),true,false);
    UE_LOG(LogVisualProof, Display, TEXT("Capture=%s DistanceCm=%.2f"),*Name,CameraDistance());
}

void AProofCamera::FinishSmoke()
{
    WriteFrameTrace(TEXT("proof-frames.csv"));
    double Sum=0; for(double MS:FrameSamples) Sum+=MS;
    FrameSamples.Sort();
    const int32 Count=FrameSamples.Num();
    double SlowSum=0; const int32 SlowCount=FMath::Max(1,FMath::CeilToInt(Count*0.01));
    for(int32 I=FMath::Max(0,Count-SlowCount); I<Count; ++I) SlowSum+=FrameSamples[I];
    bool Passed=bSmokeChecks&&Hero&&Hero->HasAllMeshes()&&Hero->RestPoseValid();
    UE_LOG(LogVisualProof,Display,TEXT("FinalState mesh=%d rest=%d prior_checks=%d failures=%s"),Hero&&Hero->HasAllMeshes(),Hero&&Hero->RestPoseValid(),bSmokeChecks,*FString::Join(FailedChecks,TEXT(",")));
    int32 MeshActors=0;
    for(TActorIterator<AProofMech> It(GetWorld());It;++It) { ++MeshActors; Passed &= It->HasAllMeshes(); }
    Passed &= MeshActors==StressCount+1;
    const FString GPU=GPUSampleCount?FString::Printf(TEXT("%.4f"),GPUTimeSum/GPUSampleCount):TEXT("null");
    const FString Result=FString::Printf(TEXT("{\"test\":\"runtime_smoke\",\"passed\":%s,\"benchmark\":%s,\"models\":%d,\"frame_count\":%d,\"mean_frame_ms\":%.4f,\"average_fps\":%.3f,\"one_percent_low_fps\":%.3f,\"mean_game_thread_ms\":%.4f,\"mean_render_thread_ms\":%.4f,\"mean_gpu_ms\":%s,\"scope\":\"benchmark: fixed camera, samples after 10s warmup, no capture during sample; smoke: moving camera and screenshot stalls included. Artistic approval, physical input delivery and gameplay parity not tested\"}"),Passed?TEXT("true"):TEXT("false"),(bBenchmark||StressCount>0)?TEXT("true"):TEXT("false"),MeshActors,Count,Count?Sum/Count:0,Sum>0?Count*1000./Sum:0,SlowSum>0?SlowCount*1000./SlowSum:0,Count?GameTimeSum/Count:0,Count?RenderTimeSum/Count:0,*GPU);
    FFileHelper::SaveStringToFile(Result,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("proof-smoke.json")));
    UE_LOG(LogVisualProof,Display,TEXT("SmokeResult %s"),*Result);
}

void AProofCamera::RecordFrame(float Delta)
{
    const double Frame=Delta*1000.,Game=FPlatformTime::ToMilliseconds(GGameThreadTime),Render=FPlatformTime::ToMilliseconds(GRenderThreadTime),GPU=FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
    FrameSamples.Add(Frame);GameTimeSum+=Game;RenderTimeSum+=Render;if(GPU>0){GPUTimeSum+=GPU;++GPUSampleCount;}
    FrameMetrics.Add({Elapsed,Frame,Game,Render,GPU});
    if(Frame>50)UE_LOG(LogVisualProof,Warning,TEXT("ProfileHitch elapsed=%.3f frame=%.3f game=%.3f render=%.3f gpu=%.3f"),Elapsed,Frame,Game,Render,GPU);
}
void AProofCamera::WriteFrameTrace(const TCHAR* Filename)
{
    FString CSV=TEXT("elapsed_s,frame_ms,game_ms,render_ms,gpu_ms\n");
    for(const auto& M:FrameMetrics)CSV+=FString::Printf(TEXT("%.6f,%.4f,%.4f,%.4f,%.4f\n"),M.Time,M.Frame,M.Game,M.Render,M.GPU);
    FFileHelper::SaveStringToFile(CSV,*FPaths::Combine(FPaths::ProjectSavedDir(),Filename));
}

void AProofHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* Viewer=Cast<AProofCamera>(GetOwningPawn());
    if(!Canvas||!Viewer) return;
    const float W=Canvas->SizeX;
    DrawRect(FLinearColor(0.015f,0.025f,0.04f,0.88f),24,24,FMath::Min(710.f,W-48),94);
    DrawText(TEXT("PLASTICFATIGUE / MECHANICAL COMBAT SAMPLE"),FLinearColor(0.83f,0.9f,0.95f),40,36,nullptr,1.15f);
    DrawText(TEXT("UNAPPROVED ART | Provisional combat sample | Original rules UNKNOWN"),FLinearColor(0.65f,0.74f,0.82f),40,65);
    DrawText(TEXT("Wheel zoom | RMB/MMB drag pan | Edge scroll | Alt+MMB orbit | 0 reset view"),FLinearColor::White,40,91);
    DrawRect(FLinearColor(0.015f,0.025f,0.04f,0.9f),24,Canvas->SizeY-120,FMath::Min(1100.f,W-48),96);
    DrawText(TEXT("Right click: move/attack | WASD: blue | P: hold/resume red | R: restart fight"),FLinearColor::White,40,Canvas->SizeY-107);
    DrawText(TEXT("1 Energy (9) / 2 Missile (18) | L all / T ranged / M melee | X/Z arms C legs | Space pause"),FLinearColor(0.7f,0.8f,0.88f),40,Canvas->SizeY-81);
    DrawText(TEXT("INPUT: ")+Viewer->Inputs(),FLinearColor(.3f,.9f,1),40,Canvas->SizeY-55);
    if(Viewer->IsCombat())
    {
        const auto& State=Viewer->CombatState();const auto& Blue=State.Fighters[0];const auto& Red=State.Fighters[1];
        DrawText(FString::Printf(TEXT("BLUE: %s | RED: %s | Demo damage values; original balance unverified"),Blue.RangedWeapon==CombatSample::Weapon::Energy?TEXT("ENERGY / 9"):TEXT("MISSILE / 18"),Red.Held?TEXT("HELD / P to resume"):TEXT("AUTONOMOUS / P to hold")),FLinearColor::White,40,162);
        DrawText(Blue.MoveOrder?TEXT("ORDER: MOVE  | weapons engage automatically"):TEXT("ORDER: ATTACK  | autonomous aim, range, projectiles and melee"),FLinearColor(.7f,.9f,1),40,187);
        const TCHAR* Labels[]={TEXT("R ARM"),TEXT("L ARM"),TEXT("LEGS"),TEXT("HULL")};const int MaxHP[]={150,150,220,350};const int Order[]={3,0,1,2};
        for(int I=0;I<2;++I)
        {
            const auto& Fighter=State.Fighters[I];const FLinearColor Team=I==0?FLinearColor(.12f,.55f,1):FLinearColor(1,.18f,.09f);
            const float X=W>=1450?W-576+I*280:W-296,Y=W>=1450?24:224+I*168;
            DrawRect(FLinearColor(.012f,.02f,.03f,.92f),X,Y,264,152);
            DrawText(I==0?TEXT("BLUE / COMPONENT HEALTH"):TEXT("RED / COMPONENT HEALTH"),Team,X+12,Y+10,nullptr,.95f);
            for(int Row=0;Row<4;++Row)
            {
                const int Part=Order[Row],HP=Fighter.Health[Part];const float RY=Y+39+Row*25;
                DrawText(Labels[Part],FLinearColor(.75f,.82f,.88f),X+12,RY,nullptr,.8f);
                DrawRect(FLinearColor(.07f,.09f,.11f,1),X+72,RY+3,112,10);
                const bool Hit=State.Tick-Fighter.LastHit<7&&int(Fighter.LastDamagedPart)==Part;
                DrawRect(Hit?FLinearColor::White:Team,X+72,RY+3,112*float(HP)/MaxHP[Part],10);
                DrawText(HP>0?FString::Printf(TEXT("%d/%d"),HP,MaxHP[Part]):Part==3?TEXT("DESTROYED"):TEXT("DETACHED"),HP>0?FLinearColor::White:FLinearColor(.95f,.35f,.2f),X+194,RY,nullptr,.75f);
            }
            if(auto* Mech=Viewer->CombatMech(I))
            {
                FVector2D Screen;
                if(PlayerOwner->ProjectWorldLocationToScreen(Mech->GetActorLocation()+FVector(0,0,900),Screen)&&Screen.Y>20&&Screen.Y<Canvas->SizeY-150)
                {
                    DrawRect(FLinearColor(.01f,.015f,.02f,.9f),Screen.X-42,Screen.Y,84,7);DrawRect(Team,Screen.X-40,Screen.Y+2,80*Fighter.HullHealth/350.f,3);
                    if(Fighter.LastDamage>0&&State.Tick-Fighter.LastHit<25)DrawText(FString::Printf(TEXT("-%d %s"),Fighter.LastDamage,Labels[int(Fighter.LastDamagedPart)]),FLinearColor(1,.75f,.15f),Screen.X+(I==0?-100:15),Screen.Y-24,nullptr,.9f);
                }
            }
        }
    }
    if(Viewer->bPerformance)
    {
        const float Frame=FApp::GetDeltaTime()*1000.f;
        const float Game=FPlatformTime::ToMilliseconds(GGameThreadTime);
        const float Render=FPlatformTime::ToMilliseconds(GRenderThreadTime);
        const float GPU=FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
        const FString GPUText=GPU>0 ? FString::Printf(TEXT("%.2f ms"),GPU) : TEXT("N/A");
        DrawText(FString::Printf(TEXT("%.1f FPS  |  Frame %.2f ms  Game %.2f  Render %.2f  GPU %s  |  %.2f m"),Frame>0?1000/Frame:0,Frame,Game,Render,*GPUText,Viewer->CameraDistance()/100),FLinearColor(0.8f,0.95f,0.8f),40,131);
    }
}

AProofGameMode::AProofGameMode()
{
    DefaultPawnClass=AProofCamera::StaticClass();
    HUDClass=AProofHUD::StaticClass();
}

