#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "CombatSampleSim.h"
#include "Game/CombotMotion.h"
#include "ProofViewer.generated.h"

class UStaticMeshComponent;
class UCameraComponent;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UNiagaraComponent;
class UNiagaraSystem;

UCLASS()
class AProofMech : public AActor
{
    GENERATED_BODY()
public:
    AProofMech();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    void ToggleExploded();
    void SetArtParts(const std::array<uint8_t,4>& Styles);
    void SetReferenceArt(bool Value);
    void SetArmEquipment(uint32 Right,uint32 Left,uint8 RightOrigin=0,uint8 LeftOrigin=0);
    static FString EquipmentPath(uint32 Type,uint8 Origin=0);
    static FTransform EquipmentMount(uint32 Type,bool Left,uint8 Style);
    static FString EquipmentForearm(bool Left,uint8 Style);
    UStaticMeshComponent* InstalledEquipment(int Slot)const{return Equipment.IsValidIndex(Slot)?Equipment[Slot].Get():nullptr;}
    const std::array<uint8_t,4>& ArtParts()const{return VisualStyles;}
    void SetUninstalledArms(bool Right,bool Left);
    void ConcealRecoveredParts(uint8 Mask);
    void DetachArm();
    void DetachPart(CombatSample::Part Part);
    void SetTeam(int32 Value) { Team=Value;SetFinish(1); }
    void ElectroShock(float Time){LastElectricHit=Time;}
    void CombatPose(float Time,float Walk,float Swing,float AimYaw,float Alpha=0);
    void BattlePose(const CombatSample::Fighter& Fighter);
    void PresentTransform(FVector Position,float Yaw,uint64 Tick,float Alpha);
    void InspectPose(bool Value){bCombatPose=!Value;SetReferenceArt(Value);}
    FBox SelectableBounds() const;
    bool TraceSelection(FVector Start,FVector End,FHitResult& Hit) const;
    bool PartPhysics(CombatSample::Part Part) const;
    void Restore();
    void SetFinish(int32 Finish);
    static void ApplyPartFinish(UStaticMeshComponent* Piece, uint8 Style, int32 Team, int32 Finish = 1);
    void ToggleAnimation() { bAnimating = !bAnimating; }
    bool IsExploded() const { return bExploded; }
    bool IsDetached() const { return bDetached; }
    bool IsAnimating() const { return bAnimating; }
    float AnimationClock() const { return AnimationTime; }
    bool HasAllMeshes() const;
    bool ReferenceStanceValid() const;
    bool ExplodedPoseValid() const;
    bool RestPoseValid() const;
    bool DetachedPhysicsValid() const;
    bool UsesDetailRendering() const;
private:
    UPROPERTY() TObjectPtr<USceneComponent> Assembly;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Torso;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ArmL;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ArmR;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Pelvis;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ForearmL;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ForearmR;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ReferenceShield;
    CombatSample::Fighter BattleState;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Thighs;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Shins;
    UPROPERTY() TObjectPtr<UBoxComponent> LegBody;
    UPROPERTY() TObjectPtr<UBoxComponent> TorsoBody;
    UPROPERTY() TArray<TObjectPtr<UBoxComponent>> ArmBodies;
    TMap<FName, FVector> RestPositions;
    float AnimationTime = 0;
    float Explosion = 0;
    FVector DetachPosition = FVector::ZeroVector;
    bool bExploded = false, bDetached = false, bAnimating = true;
    bool bDistantRaster=false,bRasterForced=false;
    bool bLeftDetached=false,bLegsDetached=false,bCombatPose=false;
    float PoseTime=0,WalkAmount=0,SwingAmount=0,AimAngle=0,PoseBudget=0,GaitPhase=0,LegYaw=0;
    float LastPoseTime=-1;
    float PoseAlpha=0, LastElectricHit=-1;
    CombotMotion::State Motion;
    bool bPresentationReady=false;
    uint64 PresentationTick=0;
    FVector PreviousPosition=FVector::ZeroVector,CurrentPosition=FVector::ZeroVector;
    float PreviousYaw=0,CurrentYaw=0;
    std::array<uint8_t,4> VisualStyles{};
    uint8_t StyleFor(const UStaticMeshComponent* Piece)const;
    void RefreshArmMeshes();
    bool bReferenceArt=false;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Equipment;
    std::array<uint32,2> EquipmentTypes{};
    std::array<uint8,2> EquipmentOrigins{};
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> EquipmentRotors;
    uint8 RangedPresentation=0;
    int32 Team=0;
    UStaticMeshComponent* AddPiece(const TCHAR* Name, USceneComponent* Parent, FVector Relative);
};

UCLASS()
class AProofCamera : public APawn
{
    GENERATED_BODY()
public:
    AProofCamera();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    void ResetCamera();
    bool bPerformance = true;
    float CameraDistance() const { return FVector::Distance(GetActorLocation(),Focus); }
    AProofMech* Mech() const { return Hero; }
    bool IsCombat() const { return bCombat; }
    const CombatSample::World& CombatState() const { return Duel; }
    AProofMech* CombatMech(int I) const {return I==0?Hero.Get():Rival.Get();}
    const FString& Inputs() const {return InputSummary;}
private:
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    UPROPERTY() TObjectPtr<AProofMech> Hero;
    UPROPERTY() TObjectPtr<AProofMech> Rival;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> ShotVisuals;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> SparkVisuals;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> FireVisuals;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> EnergyVisuals;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> SmokeVisuals;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> DebrisVisuals;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> MissileVisuals;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> BlastLights;
    UPROPERTY() TObjectPtr<UNiagaraSystem> HeavyExplosion;
    TArray<TWeakObjectPtr<UNiagaraComponent>> HeavyEffects;
    void ClearHeavyEffects();
    float LightLife[4]={0,0,0,0};int LightCursor=0;
    struct Particle { FVector Position,Velocity;float Age,Duration,Size;int Kind; };
    TArray<Particle> BattleParticles;
    void Blast(FVector Position,float Strength,int Kind=0);
    void RenderBattleEffects(float Delta);
    CombatSample::World Duel;
    bool bCombat=false,bCombatPaused=false,bCombatTest=false;
    double CombatAccumulator=0;
    int32 ShotsFired=0,ProjectileHits=0,MeleeHits=0,PartsSevered=0;
    FVector PreviousPositions[2];
    int32 CombatTestStage=0;
    float ImpactCaptureTime=-1;
    int32 ImpactCaptureStage=0;
    int32 TestStartX=0;
    struct Flash { FVector Position,Velocity;float Life; };
    TArray<Flash> Flashes;
    FVector Focus = FVector(0,0,390);
    float Distance = 14000, TargetDistance = 14000, Yaw = 65, Pitch = 55;
    float Elapsed = 0;
    bool bSmoke = false, bCapture = false, bBenchmark = false;
    bool bSmokeChecks = true;
    int32 SmokeStage = 0;
    bool bCameraTest=false;
    int32 CameraTestStage=0;
    bool bAutomated=false,bControlTest=false,bRightDown=false,bRightDragged=false,bSurfaceFocus=false;
    FVector2D RightPress,RightLast;
    FString InputSummary=TEXT("none"),LastInput;
    float LastInputTime=-10;
    int32 ControlStage=0,EnergyTestHits=0,MissileTestHits=0;
    FVector ControlStart;
    int32 StressCount = 0;
    double GameTimeSum = 0, RenderTimeSum = 0, GPUTimeSum = 0;
    int32 GPUSampleCount = 0;
    float PauseStartTime = 0;
    TArray<FString> FailedChecks;
    TArray<double> FrameSamples;
    struct FrameMetric { double Time,Frame,Game,Render,GPU; };
    TArray<FrameMetric> FrameMetrics;
    void RecordFrame(float Delta);
    void WriteFrameTrace(const TCHAR* Filename);
    void ZoomIn();
    void ZoomOut();
    void Explode();
    void Detach();
    void ResetRobot();
    void PauseAnimation();
    void Finish1();
    void Finish2();
    void Finish3();
    void TogglePerformance();
    void Quit();
    void SaveCapture(const FString& Name);
    void FinishSmoke();
    void RecordCheck(const TCHAR* Name, bool Value);
    void StartCombat();
    void Inspect();
    void DetachLeft();
    void DetachLegs();
    void UpdateCombat(float Delta);
    void CombatEvents();
    void FinishCombatTest();
    void FinishCombatProfile();
    void MoveOrAttack();
    void OrderFromRay(FVector Origin,FVector Ray);
    void BeginRightPan();
    void EndRightPan();
    void PanCamera(float DX,float DY);
    void EdgeScroll(float X,float Y,float W,float H,float Delta);
    void ToggleRedHold();
    void WeaponAll();
    void WeaponRanged();
    void WeaponMelee();
};

UCLASS()
class AProofHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};

UCLASS()
class AProofGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AProofGameMode();
};
