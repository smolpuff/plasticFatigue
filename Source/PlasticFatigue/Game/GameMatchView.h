#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/HUD.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameHUDLayout.h"
#include "GameMatchView.generated.h"
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class SWidget;
class SEditableTextBox;
class SButton;
class UCameraComponent;
class UMatchSubsystem;
class AProofMech;
class AStaticMeshActor;
class ALayerTerrainView;
class ACombinedBattleEffects;

UCLASS()
class AGameMatchController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
    virtual void PostProcessInput(float Delta,bool Paused) override;
    virtual void FlushPressedKeys() override;
    struct MouseEvent {FKey Key;EInputEvent Event;FVector2D Point;bool Shift=false;bool DoubleClick=false;};
    TArray<MouseEvent> MouseEvents;
    bool ConsumeMouse(FKey Key,EInputEvent Event,FVector2D& Point,bool& Shift,bool* Double=nullptr);
    bool ConsumeGroupModifier(int32 Index,bool Fallback);
private:
    bool bLeftCtrl=false,bRightCtrl=false,bLeftShift=false,bRightShift=false;
    TArray<bool> GroupModifiers[9];
};

UCLASS()
class AGameMatchPawn : public APawn
{
    GENERATED_BODY()
public:
    AGameMatchPawn();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    UMatchSubsystem* Match() const;
    const TSet<uint32>& Selection() const {return Selected;}
    int32 Layer() const {return ActiveLayer;}
    FVector CameraFocus() const {return Focus;}
    FBox2D MinimapRect() const;
    FBox2D LANButtonRect()const;
    FatigueGame::GameHUDLayout HUDLayout()const;
    FBox2D LayerButtonRect(int Index)const;
    bool CommandVisible(int Index)const;
    bool MoveArmed()const{return bMoveTargeting;}
    AActor* HUDSubject(uint32 Id)const;
    int CommandPage()const{return HUDCommandPage;}
    bool LANMenuOpen()const{return LANMenu.IsValid();}
    FBox2D AttackButtonRect() const;
    FBox2D StopButtonRect() const;
    FBox2D BuildButtonRect() const;
    bool HasWorldGeometry(uint32 Id)const;
    bool AttackArmed()const{return bAttackTargeting;}
    bool ProjectEntity(uint32 Id,FVector2D& Screen) const;
    bool DraggingSelection() const {return bSelecting;}
    FVector2D DragStart() const {return SelectStart;}
    FVector2D Pointer() const;
    const FString& Notification() const {return Status;}
    void SetLayer(int32 Layer);
    bool NavigationVisible()const{return bShowNavigation;}
    struct BaseButton{FString Label;uint8 Action=0;uint32 Type=0;uint8 Slot=0;};
    TArray<BaseButton> BaseButtons()const;FBox2D BaseButtonRect(int Index)const;
    static FString EntityLabel(uint32 Type);
    bool PerformanceVisible()const{return bPerformance;}
    bool HealthBarsVisible(bool Enemy)const{return Enemy?bEnemyHealthBars:bFriendlyHealthBars;}
private:
    TSharedPtr<SWidget> LANMenu;
    TSharedPtr<SEditableTextBox> LANEndpoint,OnlineCodeEntry;
    TSharedPtr<SButton> LANHostButton,LANJoinButton;
    uint8 SetupFactions[2]={0,0};
    void CycleSetupFaction(int Seat);
    void StartLocalFromMenu();
    void ToggleLAN();void CloseLANMenu();void EnterLAN(bool Host,const FString& Endpoint);void EnterOnline(bool Host,const FString& Code);void LeaveLAN();void ResetLANPresentation();void TickLAN();void TestLAN();
    uint8 PresentedPlayer=255;bool bPresentedLAN=false;
    bool bLANSmoke=false,bLANPassed=true;int LANStage=0;float LANAfter=0;uint32 LANUnit=0,LANOther=0,LANTruck=0,LANFactory=0,LANPart=0;int LANShots=0;uint64 LANFinalTick=0,LANFinalHash=0;
    void FinishLANTest(bool Passed);void TestLANConnection();
    bool bFieldSmoke=false,bFieldPassed=true;int FieldStage=0;float FieldAfter=0;uint64 FieldWait=0;uint32 FieldEnemy=0,FieldPart=0;int FieldShots=0,FieldHealth=0;float FieldCondition=0;void TestFieldRecovery();
    bool bRecoverySmoke=false,bRecoveryPassed=true;int RecoveryStage=0;float RecoveryAfter=0;uint64 RecoveryWait=0;uint32 RecoveryBay=0,RecoveryLab=0,RecoveryFactory=0,RecoveryPart=0;FVector RecoveryGoal,RecoveryReturn;void TestRecovery();
    bool bReconSmoke=false,bReconPassed=true;uint64 ReconWaitTick=0;int ReconStage=0;float ReconAfter=0;uint32 ReconPole=0,ReconEnemy=0,ReconBay=0,ReconUnit=0,ReconUnderEnemy=0;FVector ReconGoal;void TestRecon();
    bool bDirectorCapture=false,bDirectorPassed=true;int DirectorStage=0,DirectorStyle=1;float DirectorAfter=0;
    UPROPERTY() TObjectPtr<AProofMech> DirectorSubject;
    UPROPERTY() TObjectPtr<AStaticMeshActor> DirectorGround;
    void TestDirectorModels(float Delta);
    bool bFactionSmoke=false,bFactionPassed=true;int32 FactionStage=0,FactionMotionFrame=0;float FactionAfter=0,FactionMotionNext=0;TArray<uint32> FactionUnits;FIntPoint FactionStart;void TestFactionModels();
    double FactionPerfSeconds=0;int32 FactionPerfSamples=0;uint64 FactionPauseTick=0;FTransform FactionPausedTransform;
    bool bTechnologySmoke=false,bTechnologyPassed=true;int32 TechnologyStage=0,TechnologySiteIndex=0;float TechnologyAfter=0,TechnologyReservedBefore=0;uint32 TechnologyDrill=0,TechnologyAIL=0;TArray<uint32> TechnologySites;FVector TechnologyBuildGoal;void TestTechnology();
    bool bSalvageSmoke=false,bSalvagePassed=true;int32 SalvageStage=0;uint64 SalvageWaitTick=0;uint32 SalvageEnemy=0,SalvageBay=0,SalvagePart=0,SalvageUnit=0;void TestSalvage();
    bool bElevatorSmoke=false,bElevatorPassed=true;int32 ElevatorStage=0;float ElevatorAfter=0;uint32 ElevatorDrill=0,ElevatorRoot=0,ElevatorPeer=0;FVector ElevatorGoal;void TestElevator();
    bool bWeaponsSmoke=false,bWeaponsPassed=true;int32 WeaponsStage=0;uint32 WeaponsEnergy=0,WeaponsGun=0;uint64 WeaponsWaitTick=0;int32 WeaponsBefore=0;void TestPartWeapons();
    bool bAssemblySmoke=false,bAssemblyPassed=true;int32 AssemblyStage=0;uint64 AssemblyWaitTick=0;uint32 AssemblyBay=0,AssemblyUnit=0;FIntPoint AssemblyStart;void TestAssembly();
    bool bWorkshopSmoke=false,bWorkshopPassed=true;int32 WorkshopStage=0;float WorkshopAfter=0;uint32 WorkshopFactory=0,WorkshopBay=0,WorkshopResearch=0,WorkshopPart=0;void TestWorkshop();
    bool bBaseSmoke=false,bBasePassed=true;int32 BaseStage=0;float BaseAfter=0,BaseMoney=0;uint32 BaseFactory=0,BaseSite=0,BaseHangar=0,BaseJet=0;size_t BaseCount=0;void TestBaseSystems();
    enum class BayMenu { Assembly, Inventory, Crew };
    mutable BayMenu BayPanel=BayMenu::Assembly;
    mutable uint32 PendingFieldPart=0;mutable uint32 MenuEntity=0;mutable int32 MenuPage=0,RefitSlot=0;
    TMap<uint32,uint8> WorldObjectOwners;
    TMap<uint32,TWeakObjectPtr<AStaticMeshActor>> CargoActors;void RenderCargo();bool OrderCargoPickup(uint32 Part, bool OnlyIfCompatible);
    uint32 PickCargo(FVector2D Screen)const;
    uint32 PlacementType=0;bool bRazeTargeting=false,bRallyTargeting=false;
    void ChooseBuild(uint32 Type);void BuildBank();void BuildSolar();void BuildCore();void BuildFactory();void ArmRaze();void CancelConstruction();void ToggleStaff();void QueueTruck();void UnqueueTruck();void ArmRally();void RallyAt(FVector2D Point);void ClearRally();void EndPrebuild();void BaseAction(uint8 Action,uint32 Type=0,uint8 Slot=0);
    bool bPerformance=false;void TogglePerformance();
    void EnsureFarmPieces(uint32 Id);void PresentFarmConstruction(uint32 Id,AStaticMeshActor* Body);
    void PresentBuildingBurn(uint32 Id);bool FadeRuin(uint32 Id,AStaticMeshActor* Body);
    bool bFriendlyHealthBars=true,bEnemyHealthBars=true;
    void ToggleFriendlyHealthBars();void ToggleEnemyHealthBars();void StoreHealthBarSettings();
    bool bPlacing=false,bBuildSmoke=false,bBuildPassed=true;uint32 PlacementBuilder=0,BuildSite=0;int32 BuildStage=0,BuildDamageIndex=0,BuildConstructionIndex=0;float BuildAfter=0;FVector BuildGoal;uint64 BuildSavedHash=0;
    TMap<uint32,float> RuinAt,NextDamageSmoke;TMap<uint32,int32> DamageStages;
    TMap<uint32,TArray<TWeakObjectPtr<AStaticMeshActor>>> RuinPieces;
    TMap<AStaticMeshActor*,FVector> RuinVelocity,RuinAngular,RuinRest;TMap<AStaticMeshActor*,float> PieceBreakAt;TSet<AStaticMeshActor*> PausedRuinBodies;
    TArray<AStaticMeshActor*> DestructionBodies(uint32 Id)const;
    void ClearFarmPieces(uint32 Id);void PresentFarmDamage(uint32 Id,AStaticMeshActor* Body,int32 Stage);void SettleRuinPieces(uint32 Id);
    FTransform BuildRuinPose;void SyncRuinPause(bool Paused);void Demolish();
    void BeginBuild();void PlaceBuilding(FVector2D Screen);void TestBuilding();
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    UPROPERTY() TMap<uint32,TObjectPtr<AProofMech>> Models;
    UPROPERTY() TMap<uint32,TObjectPtr<AStaticMeshActor>> WorldObjects;
    TMap<uint64,TWeakObjectPtr<AStaticMeshActor>> WallSectionActors;
    TMap<uint64,TWeakObjectPtr<AStaticMeshActor>> WallTurretActors;
    TMap<uint64,TWeakObjectPtr<AStaticMeshActor>> RailActors;
    TMap<uint32,TWeakObjectPtr<AStaticMeshActor>> UnitWeaponActors;
    void RenderUnitCombat();
    void RenderRailSystems();
    void RenderWallSections();
    int GameplayStage=0;bool bGameplayPassed=true;float GameplayAfter=0;
    uint32 GameplayTruck=0,GameplayWallA=0,GameplayWallB=0,GameplayAttacker=0,GameplayDefender=0;
    std::array<int,4> GameplayInitialHP{};
    int TurretStage=0;bool bTurretPassed=true;float TurretAfter=0;
    TArray<uint32> TurretWalls,TurretTargets,TurretShotCounts;TArray<float> TurretInitialHP;
    int RailStage=0;bool bRailPassed=true;float RailAfter=0;uint32 SmokeRail=0,SmokeDefense=0,SmokeEnemyDefense=0;
    int PayloadStage=0;bool bPayloadPassed=true;float PayloadAfter=0;TArray<uint32> PayloadRails,PayloadTargets;TArray<float> PayloadHP;uint32 PayloadDefense=0,PayloadAircraft=0;
    int UnitStage=0;bool bUnitPassed=true;float UnitAfter=0;uint32 UnitHangar=0,UnitFactory=0;TArray<uint32> SmokeUnits,SmokeUnitTargets;TArray<float> SmokeUnitHP;
    int ComponentStage=0;bool bComponentPassed=true;float ComponentAfter=0;uint32 ComponentUnit=0,ComponentBay=0,ComponentEnemy=0,ComponentAir=0,ComponentFriend=0,ComponentCloak=0,ComponentEnemyBay=0,ComponentEnemyPart=0;FVector2D ComponentFlightGoal=FVector2D::ZeroVector;int ComponentHP=0,ComponentX=0,ComponentArm=0,ComponentShotCount=0,ComponentEnemyHP=0;TArray<uint32> ComponentParts;TArray<float> ComponentTargetHP;
    void TestComponents();void FinishComponents(bool Passed);
    void TestUnitCombat();void FinishUnitCombat(bool Passed);
    void TestRailPayload();void FinishRailPayload(bool Passed);
    void TestRailRecon();void FinishRailRecon(bool Passed);
    void TestWallTurrets();void FinishWallTurrets(bool Passed);
    void TestGameplayFunctions();void FinishGameplayFunctions(bool Passed);

    TMap<uint32,uint32> WorldObjectTypes;
    TMap<uint32,uint8> ModelTeams;
    TMap<uint32,uint8> ModelDamage;
    UPROPERTY() TObjectPtr<ACombinedBattleEffects> BattleEffects;
    UPROPERTY() TObjectPtr<ALayerTerrainView> LayerTerrain;
    TSet<uint32> Inspecting;
    bool bLayerSmoke=false;int32 WorldStage=0;float WorldAfter=0;bool bWorldPassed=true;uint64 WorldSavedHash=0,WorldDigBefore=0;FVector WorldDigGoal;
    bool bInspectWasPaused=false,bShowNavigation=false,bCombinedSmoke=false;
    uint64 BattleRevision=UINT64_MAX;
    int32 CombinedStage=0;float CombinedAfter=0;bool bCombinedPassed=true;
    bool bSampleEnergy=false,bSampleMissile=false,bSampleMelee=false,bNavigationSafe=true;
    FVector CombinedGoal;uint64 CombinedSavedHash=0,CombinedSavedTick=0;

    TArray<TWeakObjectPtr<AActor>> SurfaceActors;
    TArray<bool> SurfaceHidden;
    TSet<uint32> Selected;
    TArray<uint32> Groups[9];
    FVector Focus=FVector(0,0,400);
    float AuditAfter=0;
    float Distance=14000,TargetDistance=14000,Yaw=65,Pitch=55,Elapsed=0;
    int32 ActiveLayer=0;
    bool bSelecting=false,bSelectAdd=false,bSelectSame=false,bRight=false,bRightDragged=false,bMapDrag=false,bMiddle=false,bMiddleOrbit=false;
    bool bCloseFollow=false;
    FVector2D EventPointer(FKey Key,EInputEvent Event,bool* Shift=nullptr,bool* Double=nullptr);
    FVector2D SelectStart,RightStart,RightLast,MiddleLast;
    FString Status;
    bool bSmoke=false,bSmokePassed=true,bTestPointer=false,bTestShift=false,bTestCtrl=false,bTestAlt=false;
    FVector2D TestPointer;
    int32 SmokeStage=0;
    float SmokeAfter=0;
    FVector SmokeFocus;
    uint64 SmokeHistory=0,SmokeSavedHash=0;
    uint64 SmokePausedTick=0;
    FVector2D SmokeUnitStart;
    void LeftDown();void LeftUp();void RightDown();void RightUp();
    void MiddleDown();void MiddleUp();void PollMiddle();
    void RotateLeft();void RotateRight();void RotateView(float Horizontal,float Vertical=0);
    bool bRailTargeting=false,bRailPayload=false;uint32 RailSource=0;int RailTargetLayer=0;
    bool bAttackTargeting=false,bMoveTargeting=false,bServiceTargeting=false;
    enum class ServiceOrder { Repair, Deliver, Harvest, EnterCrew };
    ServiceOrder ArmedService=ServiceOrder::Repair;
    void ArmService(ServiceOrder Service);
    void CancelService();
    void ServiceAt(FVector2D Point);
    mutable int HUDCommandPage=0;
    bool HandleHUDClick(FVector2D Point);void ArmMove();void MoveAt(FVector2D Point);
    void ArmAttack();
    void StopOrders();void ZoomIn();void ZoomOut();void ResetCamera();
    void Surface();void Underground();void Orbit();void Pause();void Save();void Load();void Quit();
    void Group(int32 Index,bool Store);
    void Pan(float DX,float DY);
    void DirectionalPan(float X,float Y,float Delta);
    bool OpaqueUI(FVector2D Point) const;
    void PollPan();
    void RenderEntities(float Delta);
    void RenderFacilityStaff();
    struct FStaffView {
        bool Evacuated=false;
        int32 People=0;
        int32 Walking=0;
        uint64 Started=0;
    };
    TMap<uint32,FStaffView> StaffViews;
    uint64 StaffTick=MAX_uint64;
    int32 StaffLayer=INDEX_NONE;
    UPROPERTY(Transient) TArray<TObjectPtr<class UInstancedStaticMeshComponent>> CrewModules;
    int WalkingStaffCount=0;
    int CrewTestStage=0;
    uint32 CrewTestField=0, CrewTestBuilding=0, CrewTestUnit=0;
    float CrewTestAfter=0;
    FQuat CrewTestJoint=FQuat::Identity;
    void TestCrewPresentation();
    void TestArmEquipment();
    void TestFactionArms();
    struct FArmTrial { uint32 Type=0,Bay=0,Factory=0,Crew=0,Unit=0,Enemy=0,Part=0; };
    TArray<FArmTrial> ArmTrials;
    int FactionArmStage=0,FactionArmIndex=0;
    float FactionArmAfter=0;
    uint64 FactionArmTick=0;
    int ArmTestStage=0;
    uint32 ArmBay[2]{},ArmUnit[2]{},ArmTarget[2]{},ArmCrew[2]{};
    uint64 ArmAfterTick=0;
    float ArmAfter=0;
    void IssueAt(FVector2D Screen);
    uint32 Pick(FVector2D Screen,bool OwnedOnly) const;
    bool Ground(FVector2D Screen,FVector& Point) const;
    FVector MinimapPoint(FVector2D Screen) const;
    FString SavePath() const;
    int MechanicalStage=0;bool bMechanicalPassed=true;float MechanicalAfter=0;uint32 MechanicalUnit=0,MechanicalBuilder=0;uint64 MechanicalTick=0,MechanicalHash=0,MechanicalHistory=0;FVector MechanicalStart,MechanicalGoal;
    void TestMechanicalHUD();void FinishMechanicalHUD(bool Passed);
    void TestControls();
    void TestCheck(const TCHAR* Name,bool Value);
    void TestKey(FKey Key,EInputEvent Event=IE_Pressed,bool Ctrl=false,bool Shift=false,bool Alt=false);
    void Capture(const TCHAR* Name);
    void CreateLayerBackgrounds();
    void ConfigureBattle();void TestCombined();void TestLayerWorld();void AircraftLayer();void PassageMode();
    void SetOutpostMode(int Mode);
    void DesignateReceivingOutpost();
    void DemoAction(uint8 Action,int32 Value=0);void SeverRight();void SeverLeft();void SeverLegs();void RestartFight();
    void BallisticWeapon();void EnergyWeapon();void MissileWeapon();void AllAttacks();void RangedAttacks();void MeleeAttacks();void HoldRed();void InspectAssembly();void ExitInspection();void ToggleNavigation();
};
UCLASS()
class AGameMatchHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    void DrawMechanicalHUD(AGameMatchPawn* Pawn);
    void ResetCombatFeedback(){RefitSamples.Empty();HealthSamples.Empty();FloatingHits.Empty();FeedbackRevision=UINT64_MAX;}
    int32 VisibleEnemyMarkers=0,FogTriangles=0;
    int32 FloatingDamageCount()const{return FloatingHits.Num();}
    uint32 CrewPortraitSubject=0;
    int32 CombatStatsCount()const{return StatsDrawn;}
private:
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> PortraitCamera;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> PortraitTexture;
    UPROPERTY() TObjectPtr<class UTexture2D> CrewPortrait;
    double PortraitNext=0;
    struct HealthSample{float Values[4]={};};
    struct FloatingHit{FVector Position;float Amount=0,Age=0;int32 Layer=0;FString Part;uint32 Entity=0;};
    TMap<uint32,uint32> RefitSamples;TMap<uint32,HealthSample> HealthSamples;TArray<FloatingHit> FloatingHits;
    uint64 FeedbackRevision=UINT64_MAX,FeedbackTick=0;int32 StatsDrawn=0;

};
UCLASS()
class AGameMatchMode : public AGameModeBase
{
    GENERATED_BODY()
public:AGameMatchMode();
};
