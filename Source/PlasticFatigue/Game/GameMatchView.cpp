#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "../ProofViewer.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/FileManager.h"
#include "DrawDebugHelpers.h"
#include "HighResScreenshot.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"
#include "GameFramework/PlayerInput.h"
#include "CombinedBattleEffects.h"
#include "LayerTerrainView.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "FarmBreakupOffsets.inl"
#include "BuildingDamage.h"
#include "GameFramework/GameUserSettings.h"
#include "Widgets/SWindow.h"
#include "RHI.h"
#include "CanvasItem.h"
#include "Engine/Texture.h"
#include "DynamicRHI.h"
#include "Misc/App.h"

DEFINE_LOG_CATEGORY_STATIC(LogGameRTS,Log,All);
using namespace FatigueGame;
static constexpr float MapRadius=12000;
static const FKey GroupKeys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
bool AGameMatchController::InputKey(const FInputKeyEventArgs& Params)
{
    if(Params.Key==EKeys::LeftShift)bLeftShift=Params.Event!=IE_Released;if(Params.Key==EKeys::RightShift)bRightShift=Params.Event!=IE_Released;
    if(Params.Viewport&&(Params.Event==IE_Pressed||Params.Event==IE_Released||Params.Event==IE_DoubleClick)&&(Params.Key==EKeys::LeftMouseButton||Params.Key==EKeys::RightMouseButton||Params.Key==EKeys::MiddleMouseButton)){FIntPoint P;Params.Viewport->GetMousePos(P);MouseEvents.Add({Params.Key,Params.Event==IE_DoubleClick?IE_Pressed:Params.Event,FVector2D(P),bLeftShift||bRightShift,Params.Event==IE_DoubleClick});}
    if(Params.Key==EKeys::LeftControl)bLeftCtrl=Params.Event!=IE_Released;
    if(Params.Key==EKeys::RightControl)bRightCtrl=Params.Event!=IE_Released;
    if(Params.Event==IE_Pressed)for(int32 I=0;I<9;++I)if(Params.Key==GroupKeys[I])GroupModifiers[I].Add(bLeftCtrl||bRightCtrl);
    return Super::InputKey(Params);
}
bool AGameMatchController::ConsumeGroupModifier(int32 Index,bool Fallback)
{auto& Queue=GroupModifiers[Index];if(Queue.IsEmpty())return Fallback;const bool Value=Queue[0];Queue.RemoveAt(0);return Value;}
bool AGameMatchController::ConsumeMouse(FKey Key,EInputEvent Event,FVector2D& Point,bool& Shift,bool* Double){for(int I=0;I<MouseEvents.Num();++I)if(MouseEvents[I].Key==Key&&MouseEvents[I].Event==Event){Point=MouseEvents[I].Point;Shift=MouseEvents[I].Shift;if(Double)*Double=MouseEvents[I].DoubleClick;MouseEvents.RemoveAt(I);return true;}return false;}
void AGameMatchController::PostProcessInput(float Delta,bool Paused)
{Super::PostProcessInput(Delta,Paused);for(auto& Queue:GroupModifiers)Queue.Reset();MouseEvents.Reset();}
void AGameMatchController::FlushPressedKeys()
{Super::FlushPressedKeys();bLeftCtrl=bRightCtrl=bLeftShift=bRightShift=false;for(auto& Queue:GroupModifiers)Queue.Reset();MouseEvents.Reset();}
static const TCHAR* FriendlyType(uint32 Type)
{
    if(Type==SymbolId("CRobot"))return TEXT("Combot");
    if(Type==SymbolId("CRobotCrew"))return TEXT("Combot Crew");
    if(Type==SymbolId("CCryoFarm"))return TEXT("Cryo Farm");
    if(Type==SymbolId("CEnergyBank"))return TEXT("Energy Bank");
    if(Type==SymbolId("CSolarPanel"))return TEXT("Solar Panel");
    if(Type==SymbolId("CMatterConverter"))return TEXT("Matter Converter");
    if(Type==SymbolId("CVehicleFactory"))return TEXT("Vehicle Factory");
    if(Type==SymbolId("CHoverTruck"))return TEXT("Hover Truck");
    if(Type==SymbolId("CHoverJet"))return TEXT("Hover Jet");
    if(Type==SymbolId("CHoverBomber"))return TEXT("Hover Bomber");
    if(Type==SymbolId("CMissileCar"))return TEXT("Missile Jeep");
    if(Type==SymbolId("CMobileArtillery"))return TEXT("Mobile Artillery");
    if(Type==SymbolId("CDrillTruck"))return TEXT("Drill Truck");
    if(Type==SymbolId("CSurfaceElevator")||Type==SymbolId("CUndergroundElevator"))return TEXT("Elevator");
    if(Type==SymbolId("COutpost"))return TEXT("Outpost");
    if(const auto* D=BuildingCatalog::Find(Type)){static TMap<uint32,FString> Names;auto& Name=Names.FindOrAdd(Type);if(Name.IsEmpty())Name=UTF8_TO_TCHAR(D->Name);return *Name;}
    return TEXT("Entity");
}
AGameMatchPawn::AGameMatchPawn()
{
    PrimaryActorTick.bCanEverTick=true;
    Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("MatchCamera"));SetRootComponent(Camera);Camera->SetFieldOfView(50);
    // Match the accepted scene's physical lighting; engine default exposure
    // clips its calibrated sun/sky to white without these camera settings.
    auto& P=Camera->PostProcessSettings;
    P.bOverride_AutoExposureMethod=true;P.AutoExposureMethod=AEM_Manual;
    P.bOverride_AutoExposureApplyPhysicalCameraExposure=true;P.AutoExposureApplyPhysicalCameraExposure=true;
    P.bOverride_CameraShutterSpeed=true;P.CameraShutterSpeed=125;
    P.bOverride_CameraISO=true;P.CameraISO=200;
    P.bOverride_DepthOfFieldFstop=true;P.DepthOfFieldFstop=8;
    P.bOverride_AutoExposureBias=true;P.AutoExposureBias=0;
    P.bOverride_BloomIntensity=true;P.BloomIntensity=.15f;
}
UMatchSubsystem* AGameMatchPawn::Match() const {return GetWorld()->GetSubsystem<UMatchSubsystem>();}
void AGameMatchPawn::BeginPlay()
{
    Super::BeginPlay();
    bSmoke=FParse::Param(FCommandLine::Get(),TEXT("RTSControlsSmoke"));
    bDirectorCapture=FParse::Param(FCommandLine::Get(),TEXT("DirectorModelsCapture"));
    if(bDirectorCapture)return;
    if(FParse::Param(FCommandLine::Get(),TEXT("IntegratedMatchSmoke"))||FParse::Param(FCommandLine::Get(),TEXT("ValidateNativeData")))return;
    if(!GIsEditor&&!FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))){auto* Settings=UGameUserSettings::GetGameUserSettings();Settings->SetFullscreenMode(EWindowMode::Windowed);Settings->SetScreenResolution(FIntPoint(1920,1080));Settings->ApplyResolutionSettings(false);}
    GConfig->GetBool(TEXT("PlasticFatigue.HUD"),TEXT("FriendlyHealthBars"),bFriendlyHealthBars,GGameUserSettingsIni);
    GConfig->GetBool(TEXT("PlasticFatigue.HUD"),TEXT("EnemyHealthBars"),bEnemyHealthBars,GGameUserSettingsIni);
    Match()->StartDevelopmentMatch();
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It){SurfaceActors.Add(*It);SurfaceHidden.Add(It->IsHidden());}
    if(auto* PC=Cast<APlayerController>(GetController()))
    {
        PC->bShowMouseCursor=true;FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false);Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);PC->SetInputMode(Mode);
    }
    CreateLayerBackgrounds();Status=TEXT("Development match ready");
    bFactionSmoke=FParse::Param(FCommandLine::Get(),TEXT("FactionModelsCapture"));
    bFieldSmoke=FParse::Param(FCommandLine::Get(),TEXT("FieldRecoveryCapture"));
    bRecoverySmoke=FParse::Param(FCommandLine::Get(),TEXT("RecoveryCapture"));
    bReconSmoke=FParse::Param(FCommandLine::Get(),TEXT("ReconCapture"));
    bTechnologySmoke=FParse::Param(FCommandLine::Get(),TEXT("TechnologyCapture"));
    bSalvageSmoke=FParse::Param(FCommandLine::Get(),TEXT("SalvageCapture"));
    bElevatorSmoke=FParse::Param(FCommandLine::Get(),TEXT("ElevatorCapture"));
    bWeaponsSmoke=FParse::Param(FCommandLine::Get(),TEXT("PartWeaponsCapture"));
    bAssemblySmoke=FParse::Param(FCommandLine::Get(),TEXT("AssemblyCapture"));
    bWorkshopSmoke=FParse::Param(FCommandLine::Get(),TEXT("WorkshopCapture"));
    bBaseSmoke=FParse::Param(FCommandLine::Get(),TEXT("BaseEconomyCapture"));
    bBuildSmoke=FParse::Param(FCommandLine::Get(),TEXT("BuildingSmoke"));
    bLayerSmoke=FParse::Param(FCommandLine::Get(),TEXT("LayerWorldSmoke"));
    bCombinedSmoke=FParse::Param(FCommandLine::Get(),TEXT("CombinedDemoSmoke"));
    if(!bSmoke&&!Match()->IsNetworkMatch())ConfigureBattle();
    bLANSmoke=FParse::Param(FCommandLine::Get(),TEXT("LANGameplaySmoke"));
    if(!FParse::Param(FCommandLine::Get(),TEXT("NetworkMatchSmoke")))
    {
        FString Join;FParse::Value(FCommandLine::Get(),TEXT("MatchJoin="),Join);
        int32 Port=28740;FParse::Value(FCommandLine::Get(),TEXT("MatchPort="),Port);
        FString EOSCode;FParse::Value(FCommandLine::Get(),TEXT("EOSJoin="),EOSCode);
        if(FParse::Param(FCommandLine::Get(),TEXT("EOSHost")))EnterOnline(true,FString());
        else if(!EOSCode.IsEmpty())EnterOnline(false,EOSCode);
        else if(FParse::Param(FCommandLine::Get(),TEXT("MatchListen")))EnterLAN(true,FString::Printf(TEXT("0.0.0.0:%d"),Port));
        else if(!Join.IsEmpty())EnterLAN(false,FString::Printf(TEXT("%s:%d"),*Join,Port));
    }
    UE_LOG(LogGameRTS,Display,TEXT("GameMatchStarted entities=%d"),int(Match()->GameState().Objects().size()));
}
void AGameMatchPawn::SetupPlayerInputComponent(UInputComponent* I)
{
    Super::SetupPlayerInputComponent(I);
    I->BindKey(EKeys::LeftMouseButton,IE_Pressed,this,&AGameMatchPawn::LeftDown);I->BindKey(EKeys::LeftMouseButton,IE_Released,this,&AGameMatchPawn::LeftUp);
    I->BindKey(FInputChord(EKeys::LeftMouseButton,true,false,false,false),IE_Pressed,this,&AGameMatchPawn::LeftDown);
    I->BindKey(FInputChord(EKeys::LeftMouseButton,true,false,false,false),IE_Released,this,&AGameMatchPawn::LeftUp);
    I->BindKey(EKeys::RightMouseButton,IE_Pressed,this,&AGameMatchPawn::RightDown);I->BindKey(EKeys::RightMouseButton,IE_Released,this,&AGameMatchPawn::RightUp);
    I->BindKey(EKeys::MiddleMouseButton,IE_Pressed,this,&AGameMatchPawn::MiddleDown);I->BindKey(EKeys::MiddleMouseButton,IE_Released,this,&AGameMatchPawn::MiddleUp);
    I->BindKey(EKeys::Q,IE_Pressed,this,&AGameMatchPawn::RotateLeft);I->BindKey(EKeys::E,IE_Pressed,this,&AGameMatchPawn::RotateRight);
    I->BindKey(EKeys::MouseScrollUp,IE_Pressed,this,&AGameMatchPawn::ZoomIn);I->BindKey(EKeys::MouseScrollDown,IE_Pressed,this,&AGameMatchPawn::ZoomOut);
    I->BindKey(EKeys::F1,IE_Pressed,this,&AGameMatchPawn::Surface);I->BindKey(EKeys::F2,IE_Pressed,this,&AGameMatchPawn::Underground);I->BindKey(EKeys::F3,IE_Pressed,this,&AGameMatchPawn::Orbit);
    I->BindKey(EKeys::T,IE_Pressed,this,&AGameMatchPawn::StopOrders);I->BindKey(EKeys::SpaceBar,IE_Pressed,this,&AGameMatchPawn::Pause);
    I->BindKey(EKeys::Zero,IE_Pressed,this,&AGameMatchPawn::ResetCamera);I->BindKey(EKeys::F5,IE_Pressed,this,&AGameMatchPawn::Save);I->BindKey(EKeys::F9,IE_Pressed,this,&AGameMatchPawn::Load);
    I->BindKey(EKeys::Escape,IE_Pressed,this,&AGameMatchPawn::Quit);
    I->BindKey(EKeys::F4,IE_Pressed,this,&AGameMatchPawn::ToggleLAN);
    I->BindKey(EKeys::X,IE_Pressed,this,&AGameMatchPawn::SeverRight);I->BindKey(EKeys::Z,IE_Pressed,this,&AGameMatchPawn::SeverLeft);I->BindKey(EKeys::C,IE_Pressed,this,&AGameMatchPawn::SeverLegs);
    I->BindKey(EKeys::R,IE_Pressed,this,&AGameMatchPawn::RestartFight);I->BindKey(EKeys::B,IE_Pressed,this,&AGameMatchPawn::ArmAttack);
    I->BindKey(EKeys::F6,IE_Pressed,this,&AGameMatchPawn::EnergyWeapon);I->BindKey(EKeys::F7,IE_Pressed,this,&AGameMatchPawn::MissileWeapon);
    I->BindKey(EKeys::F8,IE_Pressed,this,&AGameMatchPawn::MeleeAttacks);I->BindKey(EKeys::F10,IE_Pressed,this,&AGameMatchPawn::BallisticWeapon);
    I->BindKey(EKeys::Delete,IE_Pressed,this,&AGameMatchPawn::Demolish);
    I->BindKey(EKeys::K,IE_Pressed,this,&AGameMatchPawn::BeginBuild);I->BindKey(FInputChord(EKeys::C,false,false,true,false),IE_Pressed,this,&AGameMatchPawn::BeginBuild);
    I->BindKey(EKeys::U,IE_Pressed,this,&AGameMatchPawn::AircraftLayer);I->BindKey(EKeys::M,IE_Pressed,this,&AGameMatchPawn::PassageMode);
    I->BindKey(FInputChord(EKeys::E,false,false,true,false),IE_Pressed,this,&AGameMatchPawn::BuildBank);
    I->BindKey(FInputChord(EKeys::V,false,false,true,false),IE_Pressed,this,&AGameMatchPawn::BuildSolar);
    I->BindKey(FInputChord(EKeys::M,false,false,true,false),IE_Pressed,this,&AGameMatchPawn::BuildCore);
    I->BindKey(FInputChord(EKeys::G,false,false,true,false),IE_Pressed,this,&AGameMatchPawn::BuildFactory);
    I->BindKey(EKeys::Y,IE_Pressed,this,&AGameMatchPawn::ArmRaze);I->BindKey(EKeys::BackSpace,IE_Pressed,this,&AGameMatchPawn::CancelConstruction);
    I->BindKey(EKeys::O,IE_Pressed,this,&AGameMatchPawn::ToggleStaff);I->BindKey(EKeys::L,IE_Pressed,this,&AGameMatchPawn::ArmRally);
    I->BindKey(FInputChord(EKeys::H,false,false,true,false),IE_Pressed,this,&AGameMatchPawn::QueueTruck);
    I->BindKey(FInputChord(EKeys::H,true,false,true,false),IE_Pressed,this,&AGameMatchPawn::UnqueueTruck);
    I->BindKey(EKeys::Tab,IE_Pressed,this,&AGameMatchPawn::EndPrebuild);
    I->BindKey(EKeys::F,IE_Pressed,this,&AGameMatchPawn::TogglePerformance);
    I->BindKey(EKeys::H,IE_Pressed,this,&AGameMatchPawn::ToggleFriendlyHealthBars);I->BindKey(EKeys::J,IE_Pressed,this,&AGameMatchPawn::ToggleEnemyHealthBars);
    I->BindKey(EKeys::P,IE_Pressed,this,&AGameMatchPawn::HoldRed);I->BindKey(EKeys::G,IE_Pressed,this,&AGameMatchPawn::InspectAssembly);I->BindKey(EKeys::N,IE_Pressed,this,&AGameMatchPawn::ToggleNavigation);
    for(int32 N=0;N<9;++N)
    {
        FInputKeyBinding B(FInputChord(GroupKeys[N]),IE_Pressed);
        B.KeyDelegate.GetDelegateForManualSet().BindLambda([this,N](){auto* PC=Cast<AGameMatchController>(GetController());Group(N,PC&&PC->ConsumeGroupModifier(N,bTestPointer&&bTestCtrl));});I->KeyBindings.Add(MoveTemp(B));
    }
}
FString AGameMatchPawn::EntityLabel(uint32 Type){return FriendlyType(Type);}
FVector2D AGameMatchPawn::Pointer() const
{if(bTestPointer)return TestPointer;float X=0,Y=0;if(auto* PC=Cast<APlayerController>(GetController()))PC->GetMousePosition(X,Y);return {X,Y};}
void AGameMatchPawn::BeginBuild(){for(uint32 Id:Selected)if(const auto* O=Match()->GameState().Find(Id);O&&O->Native.NativeType()==SymbolId("CDrillTruck")){ChooseBuild(SymbolId(ActiveLayer==1?"CUndergroundElevator":"CSurfaceElevator"));return;}ChooseBuild(SymbolId("CCryoFarm"));}
void AGameMatchPawn::ChooseBuild(uint32 Type){bServiceTargeting=false;bMoveTargeting=false;bRailTargeting=false;ExitInspection();bPlacing=false;bAttackTargeting=false;bRazeTargeting=bRallyTargeting=false;bSelecting=false;bRight=false;const auto& S=Match()->GameState();for(uint32 Id:Selected){const auto* O=S.Find(Id);const auto* P=S.Positions().Find(Id);if(O&&P&&O->Native.Owner()==Match()->LocalPlayer()&&!S.IsDead(Id)&&S.CompatibleBuilder(Id,Type)&&int(P->Battlefield)==ActiveLayer&&(S.BaseState().Enabled||ActiveLayer==0)){PlacementBuilder=Id;PlacementType=Type;bPlacing=true;Status=FString::Printf(TEXT("Place %s: LMB valid site; RMB/Esc cancels"),FriendlyType(Type));return;}}Status=TEXT("Select a compatible builder on this layer first");}
void AGameMatchPawn::BuildBank(){ChooseBuild(SymbolId("CEnergyBank"));}void AGameMatchPawn::BuildSolar(){ChooseBuild(SymbolId("CSolarPanel"));}void AGameMatchPawn::BuildCore(){ChooseBuild(SymbolId("CMatterConverter"));}void AGameMatchPawn::BuildFactory(){ChooseBuild(SymbolId("CVehicleFactory"));}
void AGameMatchPawn::ArmRaze(){bServiceTargeting=false;bRailTargeting=false;if(!Match()->GameState().BaseState().Enabled)return;bPlacing=bAttackTargeting=bRallyTargeting=false;bRazeTargeting=true;Status=TEXT("RAZE: selected Hover Truck(s), then RMB building; T stops");}
void AGameMatchPawn::CancelConstruction(){BaseAction(2);}void AGameMatchPawn::ToggleStaff(){BaseAction(3);}void AGameMatchPawn::QueueTruck(){BaseAction(4);}void AGameMatchPawn::UnqueueTruck(){BaseAction(5);}void AGameMatchPawn::EndPrebuild(){BaseAction(7);}
void AGameMatchPawn::BaseAction(uint8 Action,uint32 Type,uint8 Slot){
    if(Action==55){ArmService(ServiceOrder::EnterCrew);return;}
    if(Action==54){bServiceTargeting=bMoveTargeting=bAttackTargeting=bRailTargeting=bPlacing=bRazeTargeting=bRallyTargeting=false;ExitInspection();const auto& S=Match()->GameState();auto Ids=Selected.Array();Ids.Sort();int Accepted=0;
        for(auto Id:Ids)Accepted+=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Order::EjectCrew})==FatigueMatch::Result::Accepted;
        Status=Accepted?TEXT("Crew ejection ordered. Select the crew on the battlefield to give orders."):TEXT("Cannot eject: select an idle staffed bay with an assigned crew and a clear exit, or a grounded crewed Combot.");return;}
if(Action==45){ArmService(ServiceOrder::Repair);return;}if(Action==46){ClearRally();return;}if(Action==47){SetOutpostMode(int(Type));return;}if(Action==48){DesignateReceivingOutpost();return;}if(Action==49){ArmService(ServiceOrder::Deliver);return;}if(Action==52){ArmService(ServiceOrder::Harvest);return;}
    if(Action==21||Action==50){
        const auto Panel=Action==21?BayMenu::Crew:BayMenu::Inventory;
        BayPanel=BayPanel==Panel?BayMenu::Assembly:Panel;
        HUDCommandPage=0;
        return;
    }
    if(Action==53){
        const auto& State=Match()->GameState();
        const auto Player=Match()->LocalPlayer();
        if(Selected.Contains(MenuEntity)&&Match()->SubmitGameCommand({State.Tick()+1,State.NextSequence(Player),
            Player,MenuEntity,Order::AssignCrew,0,0,Type})==FatigueMatch::Result::Accepted){
            BayPanel=BayMenu::Assembly;
            HUDCommandPage=0;
            Status=Type?TEXT("Crew assignment ordered."):TEXT("Crew release ordered.");
        }else Status=TEXT("Crew assignment is unavailable during assembly.");
        return;
    }
    if(Action==51){
        const auto& State=Match()->GameState();
        const auto Player=Match()->LocalPlayer();
        const auto* Cargo=State.PartsState().Find(Type);
        if(Cargo&&Selected.Contains(Cargo->Bay)&&Match()->SubmitGameCommand({State.Tick()+1,State.NextSequence(Player),
            Player,Cargo->Bay,Order::UnloadStoredPart,0,0,Type})==FatigueMatch::Result::Accepted)
            Status=TEXT("Part unload ordered.");
        else
            Status=TEXT("Unload requires an idle, staffed bay with a clear exit.");
        return;
    }
    bServiceTargeting=false;if(Action==12||Action==13||Action==25||Action==27)HUDCommandPage=0;if(Action==43){DemoAction(uint8(Order::Stance),int32(Type));return;}if(Action==44){DemoAction(uint8(Order::Weapon),int32(Type));return;}if(Action==42){const auto& S=Match()->GameState();auto Ids=Selected.Array();Ids.Sort();int Accepted=0;for(auto Id:Ids)Accepted+=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Order::JetFlight,S.SurfaceJetFlight(Id)?0:1})==FatigueMatch::Result::Accepted;Status=FString::Printf(TEXT("Flight mode ordered: %d"),Accepted);return;}if(Action==41){AircraftLayer();return;}if(Action==40){const auto& S=Match()->GameState();auto Ids=Selected.Array();Ids.Sort();int Accepted=0;for(uint32 Id:Ids)Accepted+=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Order::PowerPulse})==FatigueMatch::Result::Accepted;Status=FString::Printf(TEXT("Power pulse activated: %d"),Accepted);return;}if(Action==38||Action==39){const auto& S=Match()->GameState();auto Ids=Selected.Array();Ids.Sort();if(Action==38){int Accepted=0;for(uint32 Id:Ids)Accepted+=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Order::InstallRailTurret,0,0,Type})==FatigueMatch::Result::Accepted;Status=FString::Printf(TEXT("Rail turret installation ordered: %d"),Accepted);}else {RailSource=0;for(uint32 Id:Ids){auto M=S.RailState().Mounts.find(Id);if(M!=S.RailState().Mounts.end()&&M->second.Progress>=1&&M->second.Kind){RailSource=Id;break;}}if(RailSource){RailTargetLayer=int(Type);bRailPayload=bRailTargeting=true;bAttackTargeting=bPlacing=bRazeTargeting=bRallyTargeting=false;SetLayer(RailTargetLayer);Status=TEXT("RAIL STRIKE: click target area. Nearby friendly units can also be hit; Esc cancels.");}}return;}if(Action==35){bRailPayload=false;RailSource=0;bRailTargeting=true;bAttackTargeting=bPlacing=bRazeTargeting=bRallyTargeting=false;Status=TEXT("RECON SALVO: click destination area; Esc cancels. Minimum range applies.");return;}if(Action==33||Action==34||Action==36||Action==37){const auto& S=Match()->GameState();auto Ids=Selected.Array();Ids.Sort();int Accepted=0;for(uint32 Id:Ids)Accepted+=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Action==33?Order::InstallReconTurret:Action==34?Order::CancelReconTurret:Order::DefenseDisc,Action==36?1:Action==37?-1:0})==FatigueMatch::Result::Accepted;Status=FString::Printf(TEXT("Rail / defense order accepted: %d"),Accepted);return;}if(Action==32)return;if(Action==30||Action==31){const auto& S=Match()->GameState();int Accepted=0;auto Ids=Selected.Array();Ids.Sort();for(uint32 Id:Ids)Accepted+=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Action==30?Order::InstallWallTurret:Order::CancelWallTurret,0,0,Type})==FatigueMatch::Result::Accepted;Status=FString::Printf(TEXT("Wall turret order accepted: %d"),Accepted);return;}if(Action==28||Action==29){const auto& S=Match()->GameState();int Accepted=0;for(uint32 Id:Selected)Accepted+=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Action==28?Order::EjectArm:Order::FieldFit,Action==28?int(Type):int(Slot),0,Action==29?Type:0})==FatigueMatch::Result::Accepted;if(Accepted&&Action==29)PendingFieldPart=0;Status=Accepted?(Action==28?TEXT("Arm ejected onto battlefield. Click a dropped arm to fit it."):TEXT("Recovering selected arm into the chosen empty slot; T cancels")):TEXT("Cannot recover: choose an empty arm slot and a loose arm on this layer");return;}if(Action==25){RefitSlot=int(Type);MenuPage=0;return;}if(Action==26||Action==27){const auto& S=Match()->GameState();int Accepted=0;for(uint32 Id:Selected)Accepted+=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Action==26?Order::Refit:Order::Stop,int(Slot),0,Type})==FatigueMatch::Result::Accepted;Status=Accepted?TEXT("Refit ordered; replaced part returns to the bay inventory"):TEXT("Cannot refit: check bay staffing and the stored part");return;}if(Action>=18){const auto& S=Match()->GameState();int Accepted=0;for(uint32 Id:Selected){const auto* O=S.Find(Id);if(!O)continue;Order Command=Order::Assemble;int X=0;uint32 Target=0;if(Action==24){Command=Order::SelectArm;X=int(Type);}else if(Action==18||Action==19){Command=Order::TrainCrew;X=Action==18?1:-1;}else if(Action==20){Command=Order::FitPart;X=int(Type);std::vector<uint32> Choices{0};const auto B=S.AssemblyState().Bays.find(Id);uint32 Current=B==S.AssemblyState().Bays.end()?0:B->second.Selected[Type];for(const auto& P:S.PartsState().Parts){const auto& C=P.second;if(C.Bay!=Id||C.Owner!=O->Native.Owner()||!PartWeapons::Supported(C.Part.Type)||PartCatalog::Find(C.Part.Type)->Kind!=(Type<2?0:Type==2?1:2))continue;bool Used=false;if(B!=S.AssemblyState().Bays.end())for(int K=0;K<4;++K)if(K!=int(Type)&&B->second.Selected[K]==C.Id)Used=true;if(!Used)Choices.push_back(C.Id);}auto It=std::find(Choices.begin(),Choices.end(),Current);Target=Choices[(It==Choices.end()?0:std::distance(Choices.begin(),It)+1)%Choices.size()];}else X=Action==22?1:0;Accepted+=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Command,X,0,Target})==FatigueMatch::Result::Accepted;}Status=FString::Printf(TEXT("Assembly command accepted: %d"),Accepted);return;}if(Action==12||Action==13){MenuPage=FMath::Max(0,MenuPage+(Action==12?-1:1));return;}if(Action==0){ChooseBuild(Type);return;}if(Action==1){ArmRaze();return;}if(Action==6){ArmRally();return;}const auto& S=Match()->GameState();int Accepted=0;auto Ids=Selected.Array();Ids.Sort();if(Action==7)for(const auto& E:S.Objects())if(E.second.Native.Owner()==Match()->LocalPlayer()){Ids={E.first};break;}for(uint32 Id:Ids){int X=0;Order O=Order::Cancel;uint32 Target=0;if(Action==3){O=Order::Man;const auto F=S.BaseState().Facilities.find(Id);X=F!=S.BaseState().Facilities.end()&&F->second.Evacuated?1:0;}else if(Action==4||Action==5){O=Order::Queue;X=Action==4?1:-1;Target=Type?Type:SymbolId("CHoverTruck");if(Action==5&&!Type){const auto Q=S.BaseState().Factories.find(Id);if(Q!=S.BaseState().Factories.end()&&!Q->second.Queue.empty())Target=Q->second.Queue.back();}}else if(Action==7)O=Order::EndPrebuild;else if(Action==8||Action==9){O=Order::PartQueue;X=Action==8?1:-1;Target=Type;}else if(Action==10||Action==11){O=Order::Research;X=Action==10?1:-1;Target=Type;}else if(Action==14)O=Order::DropCargo;Accepted+=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,O,X,Slot,Target})==FatigueMatch::Result::Accepted;}Status=FString::Printf(TEXT("Base command accepted: %d"),Accepted);}
TArray<AGameMatchPawn::BaseButton> AGameMatchPawn::BaseButtons()const{TArray<BaseButton> R;const auto& S=Match()->GameState();if(!S.BaseState().Enabled)return R;auto Ordered=Selected.Array();Ordered.Sort();for(uint32 Id:Ordered){const auto* O=S.Find(Id);if(!O||O->Native.Owner()!=Match()->LocalPlayer()||S.IsDead(Id))continue;if(MenuEntity!=Id){MenuEntity=Id;BayPanel=BayMenu::Assembly;MenuPage=0;HUDCommandPage=0;RefitSlot=0;PendingFieldPart=0;}if(S.FieldCrew(Id)){R.Add({TEXT("Enter bay / Combot"),55,0});return R;}
    if(O->Native.NativeType()==SymbolId("CRobot")&&S.Battle().Index(Id)>=0){
    if(S.PoweredDown(Id))return R;
    if(S.CanEjectCrew(Id))R.Add({TEXT("Eject crew"),54,0});
    const auto& Fighter=S.Battle().World.Fighters[S.Battle().Index(Id)];if(!S.Airborne(Id))R.Add({TEXT("Melee"),43,2});if(!Fighter.NativeParts){R.Add({TEXT("All attacks"),43,0});R.Add({TEXT("Ranged"),43,1});R.Add({TEXT("Energy"),44,0});R.Add({TEXT("Missiles"),44,1});R.Add({TEXT("Gatling"),44,2});}if(S.HasJetPack(Id)&&S.Positions().Find(Id)->Battlefield==FatigueMatch::Layer::Surface)R.Add({S.SurfaceJetFlight(Id)?(S.CanJetFlight(Id,false)?TEXT("Land here"):TEXT("Landing blocked")):(S.CanJetFlight(Id,true)?TEXT("Take off"):TEXT("Takeoff blocked")),42,0});if(S.HasJetPack(Id)&&S.CanDirectFlight(Id))R.Add({S.Positions().Find(Id)->Battlefield==FatigueMatch::Layer::Orbit?TEXT("Fly to surface [U]"):TEXT("Fly to orbit [U]"),41,0});if(auto U=S.AssemblyState().Units.find(Id);U!=S.AssemblyState().Units.end()&&U->second.Parts[2].Type==SymbolId("CPowerPulseLegs")&&!(O->Detached&4))R.Add({S.Airborne(Id)?TEXT("Power pulse: land first"):S.CanPowerPulse(Id)?TEXT("Power pulse"):TEXT("Power pulse: recharging"),40,0});for(uint32 K=0;K<2;++K)if(S.CanEjectArm(Id,int(K)))R.Add({K?TEXT("Eject left arm"):TEXT("Eject right arm"),28,K});if(PendingFieldPart&&Selected.Num()==1)for(uint8 K=0;K<2;++K)if(S.CanFieldFit(Id,K,PendingFieldPart))R.Add({K?TEXT("Fit dropped: LEFT"):TEXT("Fit dropped: RIGHT"),29,PendingFieldPart,K});if(const auto Bay=S.DockedAt(Id)){const TCHAR* Slots[]={TEXT("Right arm"),TEXT("Left arm"),TEXT("Legs"),TEXT("Torso")};for(uint32 K=0;K<4;++K)R.Add({FString(RefitSlot==int(K)?TEXT("* "):TEXT(""))+Slots[K],25,K});std::vector<uint32> Choices;for(const auto& P:S.PartsState().Parts)if(P.second.Bay==Bay&&S.CanRefit(Id,RefitSlot,P.first))Choices.push_back(P.first);MenuPage=FMath::Clamp(MenuPage,0,FMath::Max(0,(int(Choices.size())-1)/8));for(int I=MenuPage*8;I<FMath::Min(int(Choices.size()),MenuPage*8+8);++I){const auto* C=S.PartsState().Find(Choices[I]);R.Add({FString::Printf(TEXT("#%u%s %s"),C->Id,PartWeapons::SpecialImplemented(C->Part.Type)?TEXT(""):TEXT(" *"),UTF8_TO_TCHAR(PartCatalog::DisplayName(C->Part.Type,C->Part.Slot))).Left(22),26,C->Id,uint8(RefitSlot)});}if(MenuPage>0)R.Add({TEXT("Previous"),12,0});if((MenuPage+1)*8<int(Choices.size()))R.Add({TEXT("Next"),13,0});R.Add({TEXT("Leave refit [T]"),27,0});return R;}if(auto U=S.AssemblyState().Units.find(Id);U!=S.AssemblyState().Units.end())for(int K=0;K<2;++K)if(U->second.Parts[K].Type&&!(O->Detached&(1<<K))){R.Add({FString::Printf(TEXT("%s%s: %s"),S.Battle().World.Fighters[S.Battle().Index(Id)].ActiveArm==K?TEXT("* "):TEXT(""),K?TEXT("L"):TEXT("R"),UTF8_TO_TCHAR(PartCatalog::DisplayName(U->second.Parts[K].Type,U->second.Parts[K].Slot))).Left(20),24,uint32(K)});}return R;}if(O->Native.NativeType()==SymbolId("CRailGun")){if(O->Native.IsUnderConstruction())return {{TEXT("Cancel [Bksp]"),2,0}};auto M=S.RailState().Mounts.find(Id);if(M==S.RailState().Mounts.end())return {{TEXT("Install recon turret"),33,0},{TEXT("Orbital bomb turret"),38,RailSystems::Turret(1)},{TEXT("Tectonic turret"),38,RailSystems::Turret(2)},{TEXT("Evacuate / man [O]"),3,0}};if(M->second.Progress<1)return {{FString::Printf(TEXT("Cancel turret %.0f%%"),M->second.Progress*100),34,0},{TEXT("Evacuate / man [O]"),3,0}};if(M->second.Kind==1)return {{TEXT("Bomb surface"),39,0},{TEXT("Bomb orbit"),39,2},{TEXT("Evacuate / man [O]"),3,0}};if(M->second.Kind==2)return {{TEXT("Torpedo underground"),39,1},{TEXT("Evacuate / man [O]"),3,0}};return {{TEXT("Fire recon salvo"),35,0},{TEXT("Evacuate / man [O]"),3,0}};}if(O->Native.NativeType()==SymbolId("CPointDefenseSystem")){if(O->Native.IsUnderConstruction())return {{TEXT("Cancel [Bksp]"),2,0}};auto D=S.RailState().Defenses.find(Id);return {{FString::Printf(TEXT("Build disc (%d / 6)"),D==S.RailState().Defenses.end()?0:D->second.Discs),36,0},{TEXT("Cancel last disc"),37,0},{TEXT("Evacuate / man [O]"),3,0}};}if(O->Native.NativeType()==SymbolId("CMobileWall")){if(O->Native.IsUnderConstruction())return {{TEXT("Cancel [Bksp]"),2,0}};auto M=S.WallTurretState().Mounts.find(Id);if(M==S.WallTurretState().Mounts.end())return {{TEXT("Gun turret"),30,SymbolId("CMobileWallGunTurret")},{TEXT("Laser turret"),30,SymbolId("CMobileWallLaserTurret")},{TEXT("Anti-air missiles"),30,SymbolId("CMobileWallMissileLauncher")},{TEXT("Evacuate / man [O]"),3,0}};if(M->second.Progress<1)return {{FString::Printf(TEXT("Cancel turret %.0f%%"),M->second.Progress*100),31,0},{TEXT("Evacuate / man [O]"),3,0}};return {{FString(WallTurrets::Air(M->second.Type)?TEXT("AA turret: aircraft only"):WallTurrets::Laser(M->second.Type)?TEXT("Laser: ground targets"):TEXT("Gun: ground targets")),32,0},{TEXT("Evacuate / man [O]"),3,0}};}if(O->Native.NativeType()==SymbolId("CDrillTruck")){const auto L=S.Positions().Find(Id)->Battlefield;if(L==FatigueMatch::Layer::Orbit)return R;return {{TEXT("Elevator [K]"),0,SymbolId(L==FatigueMatch::Layer::Surface?"CSurfaceElevator":"CUndergroundElevator")}};}if(S.Positions().Find(Id)->Type==FatigueMatch::Kind::Aircraft){
    if(S.CanDirectFlight(Id))
        R.Add({S.Positions().Find(Id)->Battlefield==FatigueMatch::Layer::Orbit?TEXT("Fly to surface [U]"):TEXT("Fly to orbit [U]"),41,0});
    R.Add({TEXT("Repair at hangar"),45,0});
    return R;
}if(O->Native.NativeType()==SymbolId("CHoverTruck")&&S.PartsState().Cargo(Id))return {{TEXT("Deliver part"),49,0},{TEXT("Drop carried part"),14,0},{TEXT("Raze [Y]"),1,0},{TEXT("Repair"),45,0},{TEXT("Extract energy"),52,0}};if(O->Native.NativeType()==SymbolId("CHoverTruck"))return {{TEXT("Farm [K]"),0,SymbolId("CCryoFarm")},{TEXT("Bank [Alt+E]"),0,SymbolId("CEnergyBank")},{TEXT("Solar [Alt+V]"),0,SymbolId("CSolarPanel")},{TEXT("Core [Alt+M]"),0,SymbolId("CMatterConverter")},{TEXT("Factory [Alt+G]"),0,SymbolId("CVehicleFactory")},{TEXT("Defense Relay"),0,SymbolId("CDataRelay")},{TEXT("Outpost"),0,SymbolId("COutpost")},{TEXT("Hangar"),0,SymbolId("CAircraftHanger")},{TEXT("Parts factory"),0,SymbolId("CRobotPartFactory")},{TEXT("Combot Bay"),0,SymbolId("CRobotAssemblyBay")},{TEXT("Research"),0,SymbolId("CResearchFacility")},{TEXT("AIL Facility"),0,SymbolId("CAIFacility")},{TEXT("Imaging Pole"),0,SymbolId("CImagingPole")},{TEXT("Mobile Wall"),0,SymbolId("CMobileWall")},{TEXT("Rail gun"),0,SymbolId("CRailGun")},{TEXT("Point defense"),0,SymbolId("CPointDefenseSystem")},{TEXT("Raze [Y]"),1,0},{TEXT("Repair"),45,0},{TEXT("Extract energy"),52,0}};
 if(O->Native.IsUnderConstruction())return {{TEXT("Cancel [Bksp]"),2,0}};if(S.IsBuilding(Id)){
    const auto Facility=S.BaseState().Facilities.find(Id);
    auto AddStaffButton=[&](){
        if(ManpowerRequirement(*O->Native.Parameters(),0)>0)
            R.Add({Facility!=S.BaseState().Facilities.end()&&Facility->second.Evacuated?TEXT("Restaff [O]"):TEXT("Evacuate staff [O]"),3,0});
    };
    if(const auto* Link=S.OutpostPassage(Id)){
        R.Add({Link->Mode==Passage::Launch?TEXT("* Launch mode"):TEXT("Launch mode"),47,uint32(Passage::Launch)});
        R.Add({Link->Mode==Passage::Teleport?TEXT("* Teleport mode"):TEXT("Teleport mode"),47,uint32(Passage::Teleport)});
        R.Add({S.TerrainState().Primary[O->Native.Owner()]==Id?TEXT("* Primary receiver"):TEXT("Set primary receiver"),48,0});
        AddStaffButton();
        return R;
    }
    if(O->Native.NativeType()==SymbolId("CCryoFarm")){R={{TEXT("Train crew"),18,0},{TEXT("Cancel crew"),19,0}};AddStaffButton();return R;}if(O->Native.NativeType()==SymbolId("CRobotAssemblyBay")){
    const auto B=S.AssemblyState().Bays.find(Id);
    if(BayPanel==BayMenu::Inventory){
        R.Add({TEXT("Back to assembly"),50,0});
        if(B==S.AssemblyState().Bays.end()||!B->second.Running)
            for(const auto& Entry:S.PartsState().Parts){
                const auto& Cargo=Entry.second;
                if(Cargo.Bay!=Id||Cargo.Owner!=O->Native.Owner())continue;
                const auto* Part=PartCatalog::Find(Cargo.Part.Type);
                if(Part)R.Add({FString::Printf(TEXT("Unload #%u %s"),Cargo.Id,UTF8_TO_TCHAR(PartCatalog::DisplayName(Cargo.Part.Type,Cargo.Part.Slot))),51,Cargo.Id});
            }
        return R;
    }
    if(BayPanel==BayMenu::Crew){
        R.Add({TEXT("Back to assembly"),21,0});
        if(B==S.AssemblyState().Bays.end()||!B->second.Running){
            const uint32 Assigned=B==S.AssemblyState().Bays.end()?0:B->second.Crew;
            if(Assigned){R.Add({TEXT("Release crew"),53,0});if(S.CanEjectCrew(Id))R.Add({TEXT("Eject crew"),54,0});}
            for(const auto& Crew:S.AssemblyState().Crews)
                if(S.AssemblyState().CrewFree(Crew.first,O->Native.Owner(),Id))
                    R.Add({FString::Printf(TEXT("%s #%u"),Crew.first==Assigned?TEXT("* Crew"):TEXT("Assign crew"),Crew.first),53,Crew.first});
        }
        return R;
    }
    R.Add({TEXT("Stored parts"),50,0});
    if(S.CanEjectCrew(Id))R.Add({TEXT("Eject crew"),54,0});
    const TCHAR* Names[]={TEXT("R arm"),TEXT("L arm"),TEXT("Legs"),TEXT("Torso")};for(uint32 K=0;K<4;++K){const uint32 Part=B==S.AssemblyState().Bays.end()?0:B->second.Selected[K];const auto* Item=S.PartsState().Find(Part);R.Add({Item?FString::Printf(TEXT("%s #%u %s"),Names[K],Part,UTF8_TO_TCHAR(PartCatalog::DisplayName(Item->Part.Type,Item->Part.Slot))).Left(22):FString(Names[K])+TEXT(": none"),20,K});}const uint32 Crew=B==S.AssemblyState().Bays.end()?0:B->second.Crew;R.Add({Crew?FString::Printf(TEXT("Crew #%u"),Crew):FString(TEXT("Choose crew")),21,0});R.Add({TEXT("Assemble"),22,0});R.Add({TEXT("Cancel assembly"),23,0});R.Add({TEXT("Set rally [L]"),6,0});if(auto F=S.BaseState().Factories.find(Id);F!=S.BaseState().Factories.end()&&F->second.Rally)R.Add({TEXT("Clear rally"),46,0});AddStaffButton();return R;}if(O->Native.NativeType()==SymbolId("CRobotPartFactory")||O->Native.NativeType()==SymbolId("CResearchFacility")){const bool Researching=O->Native.NativeType()==SymbolId("CResearchFacility");std::vector<Workshop::Recipe> Items;if(!Researching)Items=S.Recipes(Id);else Items=S.ResearchChoices(Id);MenuPage=FMath::Clamp(MenuPage,0,FMath::Max(0,(int(Items.size())-1)/10));for(int I=MenuPage*10;I<FMath::Min(int(Items.size()),MenuPage*10+10);++I){const auto Recipe=Items[I];R.Add({((Recipe.Slot!=O->Native.FactionSlot()?FString(TEXT("Captured ")):FString())+UTF8_TO_TCHAR(PartCatalog::DisplayName(Recipe.Type,Recipe.Slot))).Left(22),uint8(Researching?10:8),Recipe.Type,Recipe.Slot});}if(MenuPage>0)R.Add({TEXT("Previous"),12,0});if((MenuPage+1)*10<int(Items.size()))R.Add({TEXT("Next"),13,0});AddStaffButton();return R;}if(!BaseSystems::Production(O->Native.NativeType()).empty()){for(auto T:BaseSystems::Production(O->Native.NativeType()))R.Add({FString(FriendlyType(T)),4,T});R.Add({TEXT("Unqueue last"),5,0});R.Add({TEXT("Set rally [L]"),6,0});if(auto Rally=S.BaseState().Factories.find(Id);Rally!=S.BaseState().Factories.end()&&Rally->second.Rally)R.Add({TEXT("Clear rally"),46,0});AddStaffButton();return R;}AddStaffButton();}}return R;}

void AGameMatchPawn::Demolish(){bPlacing=false;int Accepted=0;for(uint32 Id:Selected){const auto& S=Match()->GameState();if(Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Order::Demolish})==FatigueMatch::Result::Accepted)++Accepted;}Status=FString::Printf(TEXT("Demolition ordered: %d owned building(s); no refund in this development action"),Accepted);}
void AGameMatchPawn::PlaceBuilding(FVector2D Screen){FVector P;if(!Ground(Screen,P))return;const auto& S=Match()->GameState();const auto Result=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),PlacementBuilder,Order::Build,int(P.X),int(P.Y),PlacementType});if(Result==FatigueMatch::Result::Accepted){bPlacing=false;Status=FString::Printf(TEXT("%s site ordered; truck will construct"),FriendlyType(PlacementType));}else Status=TEXT("Cannot place: check site, completed core, workforce and Metajoules");}
FVector AGameMatchPawn::MinimapPoint(FVector2D P) const
{const auto R=MinimapRect();const auto UV=(P-R.Min)/R.GetSize();return FVector((FMath::Clamp(UV.X,0.,1.)-.5)*2*MapRadius,(.5-FMath::Clamp(UV.Y,0.,1.))*2*MapRadius,0);}
bool AGameMatchPawn::ProjectEntity(uint32 Id,FVector2D& Screen) const
{
    const auto* P=Match()->GameState().Positions().Find(Id);if(!Match()->GameState().VisibleTo(Match()->LocalPlayer(),Id)||!P||Match()->GameState().IsDead(Id)||Match()->GameState().TerrainState().InTransit(Id)||int(P->Battlefield)!=ActiveLayer)return false;
    if(auto* PC=Cast<APlayerController>(GetController()))return PC->ProjectWorldLocationToScreen(FVector(P->X,P->Y,Match()->GameState().Battle().Index(Id)>=0?Match()->GameState().CombotElevation(Id)+300:P->Type==FatigueMatch::Kind::Crew?180:P->Type==FatigueMatch::Kind::Aircraft&&P->Battlefield==FatigueMatch::Layer::Surface?1550:300),Screen);return false;
}
bool AGameMatchPawn::Ground(FVector2D Screen,FVector& P) const
{
    auto* PC=Cast<APlayerController>(GetController());FVector Origin,Direction;
    if(!PC||!PC->DeprojectScreenPositionToWorld(Screen.X,Screen.Y,Origin,Direction)||FMath::Abs(Direction.Z)<.001)return false;
    if(Match()->GameState().TerrainState().Enabled&&ActiveLayer!=0){FHitResult Hit;FCollisionQueryParams Q(SCENE_QUERY_STAT(LayerGround),true);Q.AddIgnoredActor(this);if(GetWorld()->LineTraceSingleByChannel(Hit,Origin,Origin+Direction*100000,ECC_Visibility,Q)&&Hit.GetActor()==LayerTerrain){P=Hit.ImpactPoint;return true;}}
    const double T=-Origin.Z/Direction.Z;if(T<0)return false;P=Origin+Direction*T;
    P.X=FMath::Clamp(P.X,-double(MapRadius),double(MapRadius));P.Y=FMath::Clamp(P.Y,-double(MapRadius),double(MapRadius));return true;
}
uint32 AGameMatchPawn::Pick(FVector2D Screen,bool OwnedOnly) const
{
    auto* Picker=Cast<APlayerController>(GetController());FVector RayOrigin,RayDirection;uint32 NativePick=0;double NativeDistance=DBL_MAX;
    if(Picker&&Picker->DeprojectScreenPositionToWorld(Screen.X,Screen.Y,RayOrigin,RayDirection))for(const auto& Pair:WorldObjects){const auto* P=Match()->GameState().Positions().Find(Pair.Key);const auto* E=Match()->GameState().Find(Pair.Key);if(!Match()->GameState().VisibleTo(Match()->LocalPlayer(),Pair.Key)||!P||!E||Match()->GameState().IsDead(Pair.Key)||Match()->GameState().TerrainState().InTransit(Pair.Key)||int(P->Battlefield)!=ActiveLayer||(OwnedOnly&&E->Native.Owner()!=Match()->LocalPlayer()))continue;FHitResult Hit;FCollisionQueryParams Query(SCENE_QUERY_STAT(NativeSelection),true);if(Pair.Value->GetStaticMeshComponent()->LineTraceComponent(Hit,RayOrigin,RayOrigin+RayDirection*100000,Query)&&Hit.Distance<NativeDistance){NativePick=Pair.Key;NativeDistance=Hit.Distance;}}
    uint32 LabelPick=0;
    for(const auto& Pair:Match()->GameState().Objects())
    {
        if(Pair.second.Native.NativeType()==SymbolId("CRobot")||(OwnedOnly&&Pair.second.Native.Owner()!=Match()->LocalPlayer()))continue;
        FVector2D P;if(ProjectEntity(Pair.first,P)&&FBox2D(P-FVector2D(65,22),P+FVector2D(65,22)).IsInside(Screen))LabelPick=Pair.first;
    }
    auto* PC=Cast<APlayerController>(GetController());
    uint32 BoundsPick=0;double Nearest=DBL_MAX;
    for(const auto& Pair:Models){const auto* P=Match()->GameState().Positions().Find(Pair.Key);const auto* E=Match()->GameState().Find(Pair.Key);if(!Match()->GameState().VisibleTo(Match()->LocalPlayer(),Pair.Key)||!P||!E||Match()->GameState().IsDead(Pair.Key)||Match()->GameState().TerrainState().InTransit(Pair.Key)||int(P->Battlefield)!=ActiveLayer||(OwnedOnly&&E->Native.Owner()!=Match()->LocalPlayer()))continue;
        const FBox Box=Pair.Value->SelectableBounds();FBox2D Rect(ForceInit);for(int N=0;N<8;++N){FVector2D V;if(PC->ProjectWorldLocationToScreen(FVector(N&1?Box.Max.X:Box.Min.X,N&2?Box.Max.Y:Box.Min.Y,N&4?Box.Max.Z:Box.Min.Z),V))Rect+=V;}
        if(Rect.bIsValid&&Rect.ExpandBy(6).IsInside(Screen)){const double D=FVector::DistSquared(GetActorLocation(),Box.GetCenter());if(D<Nearest){BoundsPick=Pair.Key;Nearest=D;}}
    }
    FVector O,D;
    if(PC&&PC->DeprojectScreenPositionToWorld(Screen.X,Screen.Y,O,D)){uint32 MeshPick=NativePick;double HitDistance=NativeDistance;for(const auto& Pair:Models){const auto* P=Match()->GameState().Positions().Find(Pair.Key);const auto* E=Match()->GameState().Find(Pair.Key);if(!Match()->GameState().VisibleTo(Match()->LocalPlayer(),Pair.Key)||!P||!E||Match()->GameState().IsDead(Pair.Key)||Match()->GameState().TerrainState().InTransit(Pair.Key)||int(P->Battlefield)!=ActiveLayer||(OwnedOnly&&E->Native.Owner()!=Match()->LocalPlayer()))continue;FHitResult Hit;if(Pair.Value->TraceSelection(O,O+D*100000,Hit)&&Hit.Distance<HitDistance){HitDistance=Hit.Distance;MeshPick=Pair.Key;}}if(MeshPick)return MeshPick;}
    if(LabelPick)return LabelPick;
    if(BoundsPick)return BoundsPick;
    if(PC&&PC->DeprojectScreenPositionToWorld(Screen.X,Screen.Y,O,D))
    {
        FHitResult Hit;FCollisionQueryParams Q;Q.AddIgnoredActor(this);
        if(GetWorld()->LineTraceSingleByChannel(Hit,O,O+D*100000,ECC_Visibility,Q))
            for(const auto& Pair:Models)if(Hit.GetActor()==Pair.Value)
            {const auto* E=Match()->GameState().Find(Pair.Key);const auto* P=Match()->GameState().Positions().Find(Pair.Key);if(E&&P&&Match()->GameState().VisibleTo(Match()->LocalPlayer(),Pair.Key)&&int(P->Battlefield)==ActiveLayer&&(!OwnedOnly||E->Native.Owner()==Match()->LocalPlayer()))return Pair.Key;}
    }
    uint32 Result=0;double Best=26*26;
    for(const auto& Pair:Match()->GameState().Objects())
    {
        if(OwnedOnly&&Pair.second.Native.Owner()!=Match()->LocalPlayer())continue;
        FVector2D P;if(ProjectEntity(Pair.first,P))
        {const double Distance2=FVector2D::DistSquared(Screen,P);if(Distance2<Best){Best=Distance2;Result=Pair.first;}}
    }
    return Result;
}
FVector2D AGameMatchPawn::EventPointer(FKey Key,EInputEvent Event,bool* Shift,bool* Double){FVector2D P=Pointer();bool Add=bTestPointer?bTestShift:false;if(auto* PC=Cast<AGameMatchController>(GetController())){Add=bTestPointer?bTestShift:PC->IsInputKeyDown(EKeys::LeftShift)||PC->IsInputKeyDown(EKeys::RightShift);if(Double)*Double=false;PC->ConsumeMouse(Key,Event,P,Add,Double);}if(Shift)*Shift=Add;return P;}
void AGameMatchPawn::LeftDown()
{
    const auto P=EventPointer(EKeys::LeftMouseButton,IE_Pressed,&bSelectAdd,&bSelectSame);
    if(HandleHUDClick(P))return;
    if(LANMenuOpen())return;
    {const auto Buttons=BaseButtons();for(int I=0;I<Buttons.Num();++I)if(CommandVisible(I)&&BaseButtonRect(I).IsInside(P)){BaseAction(Buttons[I].Action,Buttons[I].Type,Buttons[I].Slot);return;}}
    if(BuildButtonRect().IsInside(P)){BeginBuild();return;}
    if(bPlacing&&!OpaqueUI(P)){PlaceBuilding(P);return;}
    if(StopButtonRect().IsInside(P)){StopOrders();return;}
    if(AttackButtonRect().IsInside(P)){ArmAttack();return;}
    if(bRailTargeting&&!OpaqueUI(P)){IssueAt(P);return;}
    if(bAttackTargeting&&!OpaqueUI(P)){const uint32 Id=Pick(P,false);const auto* E=Match()->GameState().Find(Id);if(E&&E->Native.Owner()!=Match()->LocalPlayer()){IssueAt(P);bAttackTargeting=false;}else Status=TEXT("Attack: click an enemy");return;}

    if(MinimapRect().IsInside(P)){bCloseFollow=false;Focus=MinimapPoint(P)+FVector(0,0,400);bMapDrag=true;return;}
    int32 W=0,H=0;if(auto* PC=Cast<APlayerController>(GetController()))PC->GetViewportSize(W,H);
    if(OpaqueUI(P))return;
    if(bRallyTargeting){RallyAt(P);return;}
    if(bServiceTargeting){ServiceAt(P);return;}
    if(bMoveTargeting){MoveAt(P);bMoveTargeting=false;return;}
    bSelecting=true;SelectStart=P;

}
void AGameMatchPawn::LeftUp()
{
    bMapDrag=false;if(!bSelecting)return;bSelecting=false;const auto P=EventPointer(EKeys::LeftMouseButton,IE_Released);
    if (!bSelectAdd && !bSelectSame && FVector2D::Distance(P,SelectStart)<5 && !OpaqueUI(P)
        && !bRazeTargeting && !bRallyTargeting && OrderCargoPickup(PickCargo(P),true))
        return;
    const uint32 Clicked=FVector2D::Distance(P,SelectStart)<5?Pick(P,false):0;const bool WasSelected=Selected.Contains(Clicked);
    if(!bSelectAdd)Selected.Empty();
    if(FVector2D::Distance(P,SelectStart)<5)
    {const uint32 Id=Clicked;if(Id){const auto* E=Match()->GameState().Find(Id);
        if(bSelectSame&&WasSelected&&E&&E->Native.Owner()==Match()->LocalPlayer()&&!(E->Native.Parameters()->PointerCapabilities&1)){int32 W=0,H=0;if(auto* PC=Cast<APlayerController>(GetController()))PC->GetViewportSize(W,H);for(const auto& Pair:Match()->GameState().Objects())if(Pair.second.Native.NativeType()==E->Native.NativeType()&&Pair.second.Native.Owner()==E->Native.Owner()&&!Match()->GameState().IsDead(Pair.first)){FVector2D Q;if(ProjectEntity(Pair.first,Q)&&Q.X>=0&&Q.Y>=0&&Q.X<W&&Q.Y<H)Selected.Add(Pair.first);}}
        else if(bSelectAdd&&Selected.Contains(Id))Selected.Remove(Id);else Selected.Add(Id);}}
    else
    {
        const FBox2D Box(FVector2D(FMath::Min(P.X,SelectStart.X),FMath::Min(P.Y,SelectStart.Y)),FVector2D(FMath::Max(P.X,SelectStart.X),FMath::Max(P.Y,SelectStart.Y)));
        for(const auto& Pair:Match()->GameState().Objects())if(Pair.second.Native.Owner()==Match()->LocalPlayer()&&!(Pair.second.Native.Parameters()->PointerCapabilities&1)&&!Match()->GameState().IsDead(Pair.first))
        {FVector2D Screen;if(ProjectEntity(Pair.first,Screen)&&Box.IsInside(Screen))Selected.Add(Pair.first);}
    }
    UE_LOG(LogGameRTS,Display,TEXT("RTSInput selection count=%d"),Selected.Num());
}
bool AGameMatchPawn::OpaqueUI(FVector2D P)const{return LANMenuOpen()||HUDLayout().BlocksWorld(float(P.X),float(P.Y));}
void AGameMatchPawn::RightDown(){const auto P=EventPointer(EKeys::RightMouseButton,IE_Pressed);if(LANMenuOpen())return;if(bServiceTargeting){CancelService();bRight=false;return;}if(bMoveTargeting){bMoveTargeting=false;bRight=false;return;}if(bPlacing){bPlacing=false;Status=TEXT("Placement cancelled");return;}if(MinimapRect().IsInside(P)){if(bRallyTargeting)RallyAt(P);else MoveAt(P);bRight=false;return;}if(bMoveTargeting){bMoveTargeting=false;bRight=false;return;}{const auto Buttons=BaseButtons();for(int I=0;I<Buttons.Num();++I)if(CommandVisible(I)&&(Buttons[I].Action==4||Buttons[I].Action==8||Buttons[I].Action==10)&&BaseButtonRect(I).IsInside(P)){BaseAction(Buttons[I].Action==4?5:Buttons[I].Action+1,Buttons[I].Type,Buttons[I].Slot);bRight=false;return;}}if(bPlacing){bPlacing=false;Status=TEXT("Placement cancelled");return;}if(OpaqueUI(P)){bRight=false;return;}bRight=true;bRightDragged=false;RightStart=RightLast=P;}
void AGameMatchPawn::PollPan()
{
    if(!bRight)return;const auto P=Pointer();if(FVector2D::Distance(P,RightStart)>5)bRightDragged=true;
    if(bRightDragged)Pan(P.X-RightLast.X,P.Y-RightLast.Y);RightLast=P;
}
void AGameMatchPawn::RightUp(){const auto P=EventPointer(EKeys::RightMouseButton,IE_Released);if(!bRight)return;if(FVector2D::Distance(P,RightStart)>5)bRightDragged=true;if(bRightDragged)Pan(P.X-RightLast.X,P.Y-RightLast.Y);bRight=false;if(!bRightDragged)IssueAt(P);}
void AGameMatchPawn::MiddleDown()
{
    const auto P=EventPointer(EKeys::MiddleMouseButton,IE_Pressed);if(bSelecting||bRight||OpaqueUI(P)||MinimapRect().IsInside(P))return;
    bMiddle=true;MiddleLast=P;bMiddleOrbit=true;
}
void AGameMatchPawn::PollMiddle()
{
    if(!bMiddle)return;const auto P=Pointer(),Delta=P-MiddleLast;MiddleLast=P;
    if(bMiddleOrbit)RotateView(-float(Delta.X)*.3f,float(Delta.Y)*.3f);else Pan(Delta.X,Delta.Y);
}
void AGameMatchPawn::MiddleUp(){const auto P=EventPointer(EKeys::MiddleMouseButton,IE_Released);if(!bMiddle)return;const auto D=P-MiddleLast;RotateView(-float(D.X)*.3f,float(D.Y)*.3f);bMiddle=false;}
void AGameMatchPawn::RotateView(float Horizontal,float Vertical)
{Yaw=FMath::UnwindDegrees(Yaw+Horizontal);Pitch=FMath::Clamp(Pitch+Vertical,10.f,85.f);}
void AGameMatchPawn::RotateLeft(){RotateView(-15);}
void AGameMatchPawn::RotateRight(){RotateView(15);}
void AGameMatchPawn::IssueAt(FVector2D Screen)
{
    if(bRailTargeting){if(OpaqueUI(Screen))return;FVector P;if(MinimapRect().IsInside(Screen))P=MinimapPoint(Screen);else if(!Ground(Screen,P))return;const auto& S=Match()->GameState();auto Ids=Selected.Array();Ids.Sort();int Accepted=0;if(bRailPayload){if(ActiveLayer==RailTargetLayer)Accepted=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),RailSource,Order::RailShot,int(P.X),int(P.Y),uint32(RailTargetLayer)})==FatigueMatch::Result::Accepted;}else for(uint32 Id:Ids){const auto* Position=S.Positions().Find(Id);if(Position&&int(Position->Battlefield)==ActiveLayer)Accepted+=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Order::ReconSalvo,int(P.X),int(P.Y)})==FatigueMatch::Result::Accepted;}if(Accepted)bRailTargeting=false;Status=Accepted?TEXT("Rail payload launched at selected area"):TEXT("Cannot launch: check turret, staffing, cooldown, energy and minimum range");return;}

    if(OpaqueUI(Screen))return;
    if(bRallyTargeting){RallyAt(Screen);return;}
    ExitInspection();FVector Point=FVector::ZeroVector;uint32 Target=0;
    if(MinimapRect().IsInside(Screen))Point=MinimapPoint(Screen);
    else {Target=Pick(Screen,false);if(!Target&&!Ground(Screen,Point)&&!PickCargo(Screen))return;}
    if(!bAttackTargeting&&!bRazeTargeting&&!bRallyTargeting&&!MinimapRect().IsInside(Screen)
        &&OrderCargoPickup(PickCargo(Screen),false))
        return;

    if(bRazeTargeting){int Accepted=0;const auto& S=Match()->GameState();if(Target)if(const auto* P=S.Positions().Find(Target))Point=FVector(P->X,P->Y,0);for(uint32 Id:Selected){const MatchCommand C{S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Order::Raze,int(Point.X),int(Point.Y),Target};Accepted+=Match()->SubmitGameCommand(C)==FatigueMatch::Result::Accepted;}if(Accepted)bRazeTargeting=bRallyTargeting=false;Status=FString::Printf(TEXT("Utility order accepted: %d"),Accepted);return;}
    const auto& Base=Match()->GameState().BaseState();
    const auto& LocalState=Match()->GameState();
    const BaseSystems::Deposit* Deposit=!Target&&Base.Enabled?Base.At(FatigueMatch::Layer(ActiveLayer),int(Point.X),int(Point.Y)):nullptr;
    if(Deposit&&!LocalState.VisibleAt(Match()->LocalPlayer(),Deposit->Layer,Deposit->X,Deposit->Y))
        Deposit=nullptr;
    const uint32 FriendlyTarget=Target&&Match()->GameState().Find(Target)&&Match()->GameState().Find(Target)->Native.Owner()==Match()->LocalPlayer()?Target:0;
    uint32 Site=0;if(const auto* O=Match()->GameState().Find(Target);O&&O->Native.Owner()==Match()->LocalPlayer()&&O->Native.IsUnderConstruction())Site=Target;
    uint32 Link=0;if(Target&&!Site&&Match()->GameState().TerrainState().Enabled)for(const auto& L:Match()->GameState().TerrainState().Links)if(L.Source==Target&&(L.Mode==Passage::Elevator||L.Owner==Match()->LocalPlayer())){Link=L.Id;Point=FVector(L.Entry.X,L.Entry.Y,0);break;}
    if(Target){const auto* E=Match()->GameState().Find(Target);if(E&&E->Native.Owner()==Match()->LocalPlayer()&&!Match()->GameState().NeutralStructure(Target)){const auto* P=Match()->GameState().Positions().Find(Target);Point=FVector(P->X,P->Y,0);Target=0;}}
    auto Ids=Selected.Array();Ids.Sort();int32 Accepted=0,Index=0;bool CaptureOrder=false,DockOrder=false,DeliverOrder=false,RepairOrder=false,HarvestOrder=false,CrewOrder=false;
    for(uint32 Id:Ids)
    {
        const auto& State=Match()->GameState();
        // Temporary spacing for development controls; native formations/pathing
        // are still unverified and are not claimed as original behavior.
        const int32 Offset=Ids.Num()>1?(Index++-(Ids.Num()-1)/2)*340:0;
        const auto* Entity=State.Find(Id);const bool Dig=State.TerrainState().Enabled&&Entity&&Entity->Native.NativeType()==SymbolId("CDrillTruck")&&ActiveLayer==1&&State.TerrainState().At(FatigueMatch::Layer::Underground,int(Point.X),int(Point.Y))==Ground::Rock;
        const bool Capture=Target&&State.CanCapture(Id,Target);CaptureOrder|=Capture;
        const bool Assist=Site&&Entity&&State.CompatibleBuilder(Id,State.Find(Site)->Native.NativeType());
        const bool Harvest=Deposit&&State.CanHarvest(Id,Deposit->Id);
        const bool EnterCrew=FriendlyTarget&&State.CanEnterCrew(Id,FriendlyTarget);CrewOrder|=EnterCrew;
        const bool Deliver=FriendlyTarget&&State.CanDeliverPart(Id,FriendlyTarget);
        const bool Dock=FriendlyTarget&&State.CanDock(Id,FriendlyTarget);DockOrder|=Dock;DeliverOrder|=Deliver;
        const bool Repair=FriendlyTarget&&!Site&&!Link&&State.CanOrderRepair(Id,FriendlyTarget);
        MatchCommand C{State.Tick()+1,State.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,EnterCrew?Order::EnterCrew:Capture?Order::Capture:Deliver?Order::Deliver:Dock?Order::Dock:Repair?Order::Repair:Harvest?Order::Harvest:Link?Order::Travel:Assist?Order::Assist:Target?Order::Target:Dig?Order::Dig:Order::MoveOnly,EnterCrew?0:int32(Point.X),EnterCrew?0:int32(FMath::Clamp(Point.Y+Offset,-double(MapRadius),double(MapRadius))),EnterCrew?FriendlyTarget:Deliver?FriendlyTarget:Dock?FriendlyTarget:Repair?FriendlyTarget:Harvest?Deposit->Id:Link?Link:Assist?Site:Target};
        if(Match()->SubmitGameCommand(C)==FatigueMatch::Result::Accepted){++Accepted;RepairOrder|=Repair;HarvestOrder|=C.Action==Order::Harvest;}
    }
    if(Accepted)bAttackTargeting=false;Status=FString::Printf(TEXT("%s order: %d unit(s)"),CrewOrder?TEXT("Crew re-entry"):DeliverOrder?TEXT("Deliver part to Assembly Bay"):DockOrder?TEXT("Return to Assembly Bay for refit"):CaptureOrder?TEXT("Capture"):RepairOrder?TEXT("Repair"):HarvestOrder?TEXT("Extract energy"):Link?TEXT("Transfer"):Target?TEXT("Target"):TEXT("Move / dig"),Accepted);
    UE_LOG(LogGameRTS,Display,TEXT("RTSInput order accepted=%d target=%u"),Accepted,Target);
}
void AGameMatchPawn::ArmAttack(){bServiceTargeting=false;bMoveTargeting=false;bRailTargeting=false;bRazeTargeting=bRallyTargeting=false;bPlacing=false;bool Own=false;for(uint32 Id:Selected)if(const auto* O=Match()->GameState().Find(Id);O&&O->Native.Owner()==Match()->LocalPlayer())Own=true;if(!Own){bAttackTargeting=false;Status=TEXT("Select your troops first");return;}bAttackTargeting=true;Status=TEXT("ATTACK: left-click an enemy (or RMB enemy directly); Esc cancels");}
void AGameMatchPawn::StopOrders()
{
    bServiceTargeting=bMoveTargeting=false;bPlacing=bRazeTargeting=bRallyTargeting=false;ExitInspection();auto Ids=Selected.Array();Ids.Sort();for(uint32 Id:Ids){const auto& S=Match()->GameState();Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Order::Stop,0,0,0});}
    bRailTargeting=false;bAttackTargeting=false;Status=TEXT("Stop requested");
}
void AGameMatchPawn::Group(int32 Index,bool Store)
{
    if(Store){Groups[Index]=Selected.Array();Groups[Index].Sort();Status=FString::Printf(TEXT("Group %d saved"),Index+1);}
    else
    {
        Selected.Empty();for(uint32 Id:Groups[Index])if(const auto* P=Match()->GameState().Positions().Find(Id))
            if(int(P->Battlefield)==ActiveLayer)Selected.Add(Id);
    }
    UE_LOG(LogGameRTS,Display,TEXT("RTSInput group=%d store=%d selected=%d"),Index+1,Store,Selected.Num());
}
void AGameMatchPawn::SetLayer(int32 Value)
{
    bServiceTargeting=bRallyTargeting=false;
    const bool KeepRail=bRailTargeting&&bRailPayload;ExitInspection();if(!KeepRail)bRailTargeting=false;bPlacing=false;ActiveLayer=FMath::Clamp(Value,0,2);if(!KeepRail)Selected.Empty();bAttackTargeting=false;bMoveTargeting=false;bSelecting=false;bRight=false;bMiddle=false;bMapDrag=false;bCloseFollow=false;
    for(int32 I=0;I<SurfaceActors.Num();++I)if(SurfaceActors[I].IsValid())SurfaceActors[I]->SetActorHiddenInGame(ActiveLayer!=0||SurfaceHidden[I]);
    for(auto& Pair:Models)if(const auto* P=Match()->GameState().Positions().Find(Pair.Key))
    {const bool Show=int(P->Battlefield)==ActiveLayer&&!Match()->GameState().TerrainState().InTransit(Pair.Key);Pair.Value->SetActorHiddenInGame(!Show);Pair.Value->SetActorEnableCollision(Show);}
    for(auto& Pair:WorldObjects)if(const auto* P=Match()->GameState().Positions().Find(Pair.Key)){const bool Show=int(P->Battlefield)==ActiveLayer&&!Match()->GameState().TerrainState().InTransit(Pair.Key);Pair.Value->SetActorHiddenInGame(!Show);Pair.Value->SetActorEnableCollision(Show);}
    for(TActorIterator<AActor> It(GetWorld());It;++It){if(It->ActorHasTag(TEXT("PFUnderground")))It->SetActorHiddenInGame(ActiveLayer!=1);if(It->ActorHasTag(TEXT("PFOrbit")))It->SetActorHiddenInGame(ActiveLayer!=2);
        const FString Type=It->GetClass()->GetName();if(Type.Contains(TEXT("SkyAtmosphere"))||Type.Contains(TEXT("ExponentialHeightFog"))||Type.Contains(TEXT("VolumetricCloud")))It->SetActorHiddenInGame(ActiveLayer!=0);}
    UE_LOG(LogGameRTS,Display,TEXT("RTSInput layer=%d tick=%llu"),ActiveLayer,(unsigned long long)Match()->GameState().Tick());
}
void AGameMatchPawn::Surface(){SetLayer(0);}void AGameMatchPawn::Underground(){SetLayer(1);}void AGameMatchPawn::Orbit(){SetLayer(2);}
void AGameMatchPawn::Pan(float DX,float DY)
{
    bCloseFollow=false;
    const FVector Right=FRotationMatrix(FRotator(0,Yaw,0)).GetUnitAxis(EAxis::Y),Forward=FRotationMatrix(FRotator(0,Yaw,0)).GetUnitAxis(EAxis::X);
    const float Scale=Distance*.0012f;Focus+=(-Right*DX+Forward*DY)*Scale;
    Focus.X=FMath::Clamp(Focus.X,-double(MapRadius),double(MapRadius));Focus.Y=FMath::Clamp(Focus.Y,-double(MapRadius),double(MapRadius));
}
void AGameMatchPawn::DirectionalPan(float X,float Y,float Delta){Pan(-X*Delta*500,-Y*Delta*500);}
void AGameMatchPawn::ZoomIn()
{
    const float Next=FMath::Max(38.f,TargetDistance*.8f);
    if(TargetDistance>=2000&&Next<2000&&Selected.Num()==1)
    {const uint32 Id=*Selected.CreateConstIterator();if(const auto* Model=Models.Find(Id);Model&&*Model){Focus=(*Model)->SelectableBounds().GetCenter();bCloseFollow=true;}}
    TargetDistance=Next;
}
void AGameMatchPawn::ZoomOut(){TargetDistance=FMath::Min(50000.f,TargetDistance/ .8f);}
void AGameMatchPawn::ResetCamera(){bCloseFollow=false;Focus=FVector(0,0,400);TargetDistance=14000;Yaw=65;Pitch=55;}
TArray<AStaticMeshActor*> AGameMatchPawn::DestructionBodies(uint32 Id)const {TArray<AStaticMeshActor*> Bodies;if(const auto* Pieces=RuinPieces.Find(Id)){for(const auto& Weak:*Pieces)if(Weak.IsValid())Bodies.Add(Weak.Get());}else if(const auto* Body=WorldObjects.Find(Id);Body&&*Body)Bodies.Add(Body->Get());return Bodies;}
void AGameMatchPawn::SyncRuinPause(bool Paused){for(const auto& Pair:PieceBreakAt){auto* Body=Pair.Key;if(!IsValid(Body)||Elapsed-Pair.Value>2.5f)continue;auto* Mesh=Body->GetStaticMeshComponent();if(Paused&&!PausedRuinBodies.Contains(Body)&&Mesh->IsSimulatingPhysics()){RuinVelocity.Add(Body,Mesh->GetPhysicsLinearVelocity());RuinAngular.Add(Body,Mesh->GetPhysicsAngularVelocityInDegrees());Mesh->SetSimulatePhysics(false);PausedRuinBodies.Add(Body);}else if(!Paused&&PausedRuinBodies.Remove(Body)){Mesh->SetSimulatePhysics(true);Mesh->SetPhysicsLinearVelocity(RuinVelocity.FindRef(Body));Mesh->SetPhysicsAngularVelocityInDegrees(RuinAngular.FindRef(Body));}}}
void AGameMatchPawn::ClearFarmPieces(uint32 Id){if(auto* Pieces=RuinPieces.Find(Id))for(auto& Weak:*Pieces)if(Weak.IsValid()){auto* Body=Weak.Get();PieceBreakAt.Remove(Body);PausedRuinBodies.Remove(Body);RuinRest.Remove(Body);RuinVelocity.Remove(Body);RuinAngular.Remove(Body);Body->Destroy();}RuinPieces.Remove(Id);DamageStages.Remove(Id);NextDamageSmoke.Remove(Id);}
void AGameMatchPawn::SettleRuinPieces(uint32 Id){const auto* P=Match()->GameState().Positions().Find(Id);if(!P)return;for(auto* Body:DestructionBodies(Id)){auto* Mesh=Body->GetStaticMeshComponent();if(const auto* At=PieceBreakAt.Find(Body);At&&Elapsed-*At>2.5f){Mesh->SetSimulatePhysics(false);Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);}Body->SetActorHiddenInGame(int(P->Battlefield)!=ActiveLayer);}}
void AGameMatchPawn::TogglePerformance(){bPerformance=!bPerformance;}
void AGameMatchPawn::EnsureFarmPieces(uint32 Id){if(RuinPieces.Contains(Id))return;const auto* P=Match()->GameState().Positions().Find(Id);if(!P)return;auto& Pieces=RuinPieces.FindOrAdd(Id);
 for(int I=0;I<int(UE_ARRAY_COUNT(FarmPieceOffsets));++I){auto* Piece=GetWorld()->SpawnActor<AStaticMeshActor>();auto* Mesh=Piece->GetStaticMeshComponent();Mesh->SetMobility(EComponentMobility::Movable);Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/VisualProof/WorldFixtures/CryoFarm_Break%d.CryoFarm_Break%d"),I,I)));Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);Piece->SetActorLocation(FVector(P->X,P->Y,0)+FarmPieceOffsets[I]);RuinRest.Add(Piece,Piece->GetActorLocation());Pieces.Add(Piece);}}
void AGameMatchPawn::PresentFarmConstruction(uint32 Id,AStaticMeshActor* Body){EnsureFarmPieces(Id);const auto& S=Match()->GameState();const auto* P=S.Positions().Find(Id);const float Progress=S.Find(Id)->Native.ConstructionPercentage();auto& Pieces=RuinPieces.FindChecked(Id);
 for(int I=0;I<Pieces.Num();++I)if(auto* Piece=Pieces[I].Get()){const float Start=I==0?0:I==1?20:I==8?85:35+(I-2)*8;const float Scale=FMath::Clamp((Progress-Start)/12.f,0.f,1.f);Piece->SetActorHiddenInGame(int(P->Battlefield)!=ActiveLayer||Scale<=0);Piece->SetActorScale3D(FVector(1,1,FMath::Max(.01f,Scale)));Piece->SetActorLocation(FVector(P->X,P->Y,0)+FarmPieceOffsets[I]*FVector(1,1,FMath::Max(.01f,Scale)));}
 Body->SetActorHiddenInGame(true);Body->SetActorEnableCollision(int(P->Battlefield)==ActiveLayer);}
void AGameMatchPawn::PresentBuildingBurn(uint32 Id){const auto& S=Match()->GameState();const auto* O=S.Find(Id);const auto* P=S.Positions().Find(Id);if(!O||!P||!S.VisibleTo(Match()->LocalPlayer(),Id)||!S.IsBuilding(Id)||O->Native.IsUnderConstruction()||int(P->Battlefield)!=ActiveLayer||S.IsPaused()||!BattleEffects)return;const auto& H=O->Native.HealthState();if(H.Health>=H.MaximumHealth)return;
 const bool Dead=S.IsDead(Id);if(Dead&&!RuinAt.Contains(Id))RuinAt.Add(Id,Elapsed);const float Age=Dead?Elapsed-RuinAt[Id]:0;if(Age>10)return;const int Severity=Dead?FMath::Max(1,4-int(Age/3)):FMath::Clamp(FMath::CeilToInt(4*(1-H.Health/FMath::Max(1.f,H.MaximumHealth))),1,4);
 if(Elapsed>=NextDamageSmoke.FindRef(Id)){BattleEffects->EmitBuildingDamage(FVector(P->X,P->Y,Dead?75:180),Severity);NextDamageSmoke.Add(Id,Elapsed+.22f);}}
bool AGameMatchPawn::FadeRuin(uint32 Id,AStaticMeshActor* Body){if(!RuinAt.Contains(Id))RuinAt.Add(Id,Elapsed);const float Age=Elapsed-RuinAt[Id];auto* Mesh=Body->GetStaticMeshComponent();auto* MID=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
 if(!MID||!MID->GetName().StartsWith(TEXT("RuinFadeDynamic"))){auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/RuinFade.RuinFade"));MID=Base?UMaterialInstanceDynamic::Create(Base,this,TEXT("RuinFadeDynamic")):nullptr;if(MID)for(int M=0;M<Mesh->GetNumMaterials();++M)Mesh->SetMaterial(M,MID);}
 if(MID)MID->SetScalarParameterValue(TEXT("RuinOpacity"),1-FMath::Clamp((Age-8)/6.f,0.f,1.f));if(Age>=14){Body->SetActorHiddenInGame(true);Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);Mesh->SetSimulatePhysics(false);return true;}return false;}
void AGameMatchPawn::PresentFarmDamage(uint32 Id,AStaticMeshActor* Body,int32 Stage){const auto& S=Match()->GameState();const auto* P=S.Positions().Find(Id);if(!P)return;const int Previous=DamageStages.FindRef(Id);if(Stage<Previous)ClearFarmPieces(Id);if(Stage==0){if(RuinPieces.Contains(Id))ClearFarmPieces(Id);return;}
 if(Stage==4){if(!RuinAt.Contains(Id))RuinAt.Add(Id,Elapsed);if(Elapsed-RuinAt[Id]>=14){ClearFarmPieces(Id);Body->SetActorHiddenInGame(true);Body->SetActorEnableCollision(false);return;}}
 const bool Restoring=!DamageStages.Contains(Id)&&RuinAt.Contains(Id)&&Elapsed-RuinAt[Id]>2.5f;EnsureFarmPieces(Id);auto& Pieces=RuinPieces.FindChecked(Id);
 for(int I=0;I<Pieces.Num();++I)if(auto* Piece=Pieces[I].Get()){auto* Mesh=Piece->GetStaticMeshComponent();const bool Detached=FarmPieceDetached(Stage,I);Piece->SetActorScale3D(FVector(1));const bool NewBreak=Detached&&(!PieceBreakAt.Contains(Piece)||(Stage==4&&Previous!=4));
  if(NewBreak){PieceBreakAt.Add(Piece,Restoring?Elapsed-3:Elapsed);if(Restoring){Piece->SetActorLocation(FVector(P->X+FarmPieceOffsets[I].X*1.4,P->Y+FarmPieceOffsets[I].Y*1.4,I==0?10:70));Piece->SetActorRotation(FRotator(12+I*7,35,I*37));}
   else {Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);Mesh->SetSimulatePhysics(true);Mesh->SetMassOverrideInKg(NAME_None,I==0?1100.f:350.f,true);Mesh->SetPhysicsLinearVelocity(FVector(FarmPieceOffsets[I].X*.5+(I%2?80:-80),FarmPieceOffsets[I].Y*.8,180+I*18));Mesh->SetPhysicsAngularVelocityInDegrees(FVector((I%3-1)*50,I%2?75:-75,I*8));}}
  if(!Detached&&Stage>=3&&I==1)Piece->SetActorRotation(FRotator(0,12,0));
  if(Stage<4)for(int M=0;M<Mesh->GetNumMaterials();++M)if(auto* Base=Mesh->GetStaticMesh()->GetMaterial(M);Base&&Base->GetName().StartsWith(TEXT("Paint_"))){auto* MID=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(M));if(!MID)MID=Mesh->CreateDynamicMaterialInstance(M);const bool Blue=Base->GetName()==TEXT("Paint_Blue");const FLinearColor Color=Blue?(S.Find(Id)->Native.Owner()==Match()->LocalPlayer()?FLinearColor(.023f,.105f,.27f):FLinearColor(.3f,.025f,.018f)):FLinearColor(.7f,.76f,.8f);MID->SetVectorParameterValue(TEXT("PaintColor"),Color*FMath::Max(.12f,1.f-Stage*.22f));}}
 DamageStages.Add(Id,Stage);Body->SetActorLocation(FVector(P->X,P->Y,0));Body->SetActorHiddenInGame(true);Body->SetActorEnableCollision(Stage<4&&int(P->Battlefield)==ActiveLayer);Body->GetStaticMeshComponent()->SetSimulatePhysics(false);Body->GetStaticMeshComponent()->SetCollisionEnabled(Stage<4?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);SettleRuinPieces(Id);
 if(Stage==4)for(auto* Piece:DestructionBodies(Id))FadeRuin(Id,Piece);
}
void AGameMatchPawn::Pause(){if(Match()->IsNetworkMatch()){Status=TEXT("LAN match keeps running; shared pause is pending");return;}Match()->PauseMatch(!Match()->GameState().IsPaused());SyncRuinPause(Match()->GameState().IsPaused());}
FString AGameMatchPawn::SavePath() const {return FPaths::Combine(FPaths::ProjectSavedDir(),FParse::Param(FCommandLine::Get(),TEXT("MechanicalHUDSmoke"))?TEXT("automation-mechanical-hud.pfm"):bWorkshopSmoke?TEXT("automation-workshop.pfm"):bBaseSmoke?TEXT("automation-base.pfm"):bBuildSmoke?TEXT("automation-building.pfm"):bLayerSmoke?TEXT("automation-world.pfm"):bCombinedSmoke?TEXT("automation-combined.pfm"):bSmoke?TEXT("automation-controls.pfm"):TEXT("quick-match.pfm"));}
void AGameMatchPawn::Save(){Status=Match()->SaveMatch(SavePath())?TEXT("Match saved"):TEXT("Save failed");UE_LOG(LogGameRTS,Display,TEXT("RTSInput %s"),*Status);}
void AGameMatchPawn::Load(){BayPanel=BayMenu::Assembly;bServiceTargeting=false;PendingFieldPart=0;bPlacing=false;ExitInspection();const bool Loaded=Match()->LoadMatch(SavePath());if(Loaded){StaffViews.Reset();StaffTick=MAX_uint64;}Status=Loaded?TEXT("Match loaded"):TEXT("Load failed");Selected.Empty();if(Loaded){for(auto& C:CargoActors)if(C.Value.IsValid())C.Value->Destroy();CargoActors.Empty();WorldObjectTypes.Empty();if(auto* PC=Cast<APlayerController>(GetController()))if(auto* HUD=Cast<AGameMatchHUD>(PC->GetHUD()))HUD->ResetCombatFeedback();for(auto& Pair:RuinPieces)for(auto& Weak:Pair.Value)if(Weak.IsValid())Weak->Destroy();RuinPieces.Empty();RuinRest.Empty();RuinAt.Empty();DamageStages.Empty();NextDamageSmoke.Empty();PieceBreakAt.Empty();PausedRuinBodies.Empty();RuinVelocity.Empty();RuinAngular.Empty();for(auto& Pair:WorldObjects){auto* Body=Pair.Value.Get();auto* Mesh=Body->GetStaticMeshComponent();if(UStaticMesh* SourceMesh=Mesh->GetStaticMesh())for(int M=0;M<SourceMesh->GetStaticMaterials().Num();++M)Mesh->SetMaterial(M,SourceMesh->GetMaterial(M));Mesh->SetSimulatePhysics(false);Body->SetActorScale3D(FVector(1));Body->SetActorRotation(FRotator::ZeroRotator);if(const auto* P=Match()->GameState().Positions().Find(Pair.Key)){Body->SetActorLocation(FVector(P->X,P->Y,0));if(Match()->GameState().IsDead(Pair.Key)){RuinAt.Add(Pair.Key,Elapsed-3);Body->SetActorRotation(FRotator(12,25,0));Body->AddActorWorldOffset(FVector(0,0,-70));Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);}else {Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);const auto* O=Match()->GameState().Find(Pair.Key);if(O&&O->Native.NativeType()==SymbolId("CCryoFarm")&&BuildingDamageStage(O->Native.HealthState().Health,O->Native.HealthState().MaximumHealth,O->Native.IsUnderConstruction())>0)RuinAt.Add(Pair.Key,Elapsed-3);}}}for(auto& Pair:Models)if(Pair.Value)Pair.Value->Restore();ModelDamage.Empty();if(BattleEffects)BattleEffects->Synchronize(Match()->GameState().Battle());if(LayerTerrain)LayerTerrain->Invalidate();}UE_LOG(LogGameRTS,Display,TEXT("RTSInput %s"),*Status);}
void AGameMatchPawn::Quit(){if(bMoveTargeting){bMoveTargeting=false;Status=TEXT("Move cancelled");return;}if(bRailTargeting){bRailTargeting=false;Status=TEXT("Rail targeting cancelled");return;}if(LANMenuOpen()){CloseLANMenu();return;}if(bServiceTargeting){CancelService();return;}if(bRazeTargeting||bRallyTargeting){bRazeTargeting=bRallyTargeting=false;Status=TEXT("Utility targeting cancelled");return;}if(bPlacing){bPlacing=false;Status=TEXT("Placement cancelled");return;}if(bAttackTargeting){bAttackTargeting=false;Status=TEXT("Attack cancelled");return;}if(auto* PC=Cast<APlayerController>(GetController()))PC->ConsoleCommand(TEXT("quit"));}
void AGameMatchPawn::CreateLayerBackgrounds()
{
    auto Add=[&](const TCHAR* Tag,const TCHAR* Mesh,const TCHAR* Material,FVector Location,FVector Scale,FRotator Rotation=FRotator::ZeroRotator){auto* A=GetWorld()->SpawnActor<AStaticMeshActor>(Location,Rotation);A->Tags.Add(Tag);auto* C=A->GetStaticMeshComponent();C->SetMobility(EComponentMobility::Movable);C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Mesh));if(Material)C->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,Material));C->SetCollisionEnabled(ECollisionEnabled::NoCollision);if(FString(Mesh).Contains(TEXT("OrbitalPlanet"))&&C->GetStaticMesh()){const double Radius=C->GetStaticMesh()->GetBounds().BoxExtent.GetMax();Scale*=50./FMath::Max(.001,Radius);UE_LOG(LogGameRTS,Display,TEXT("OrbitPlanet imported_radius=%.3f runtime_radius_cm=60000"),Radius);}A->SetActorScale3D(Scale);A->SetActorHiddenInGame(true);return A;};
    Add(TEXT("PFUnderground"),TEXT("/Engine/BasicShapes/Cube.Cube"),TEXT("/Game/VisualProof/Layers/EarthFloor.EarthFloor"),FVector(0,0,-180),FVector(260,260,3));
    FRandomStream Random(9147);
    for(int I=0;I<110;++I){const float A=I*2*PI/110;const float Radius=Random.FRandRange(9300,12000);Add(TEXT("PFUnderground"),TEXT("/Game/VisualProof/Mech/Rock.Rock"),TEXT("/Game/VisualProof/Layers/EarthFloor.EarthFloor"),FVector(FMath::Cos(A)*Radius,FMath::Sin(A)*Radius,-250),FVector(Random.FRandRange(8,16),Random.FRandRange(8,16),Random.FRandRange(10,22)),FRotator(0,Random.FRandRange(0,360),0));}
    Add(TEXT("PFOrbit"),TEXT("/Engine/BasicShapes/Sphere.Sphere"),TEXT("/Game/VisualProof/Layers/Space.Space"),FVector::ZeroVector,FVector(15000));
    Add(TEXT("PFOrbit"),TEXT("/Game/VisualProof/Layers/OrbitalPlanet.OrbitalPlanet"),TEXT("/Game/VisualProof/Layers/Planet.Planet"),FVector(0,0,-85000),FVector(1200),FRotator(20,30,0));
    for(int I=0;I<240;++I){const FVector Direction=Random.VRand();Add(TEXT("PFOrbit"),TEXT("/Engine/BasicShapes/Sphere.Sphere"),TEXT("/Game/VisualProof/Layers/Star.Star"),Direction*500000,FVector(Random.FRandRange(3,9)));}
}
void AGameMatchPawn::ConfigureBattle()
{
    GridNavigation Grid;Grid.Width=160;Grid.Cell=150;Grid.Blocked.resize(25600);Grid.Occluded.resize(25600);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(DevelopmentNavigation),true);Params.AddIgnoredActor(this);
    for(TActorIterator<AActor> It(GetWorld());It;++It)if(It->IsHidden()||It->IsA<AProofMech>())Params.AddIgnoredActor(*It);
    int Blocked=0;for(int I=0;I<25600;++I){const auto P=Grid.Center(I);const bool Hit=GetWorld()->OverlapBlockingTestByChannel(FVector(P.X,P.Y,280),FQuat::Identity,ECC_WorldStatic,FCollisionShape::MakeBox(FVector(74,74,220)),Params);Grid.Blocked[I]=Hit?1:0;Blocked+=Hit?1:0;Grid.Occluded[I]=GetWorld()->OverlapBlockingTestByChannel(FVector(P.X,P.Y,420),FQuat::Identity,ECC_WorldStatic,FCollisionShape::MakeBox(FVector(74,74,80)),Params)?1:0;}
    // A clear battlefield is valid. Scenery must never be a prerequisite for
    // initializing movement, combat, buildings and the three-layer world.
    const bool Valid=Blocked<23040&&Match()->ConfigureDevelopmentBattle(std::move(Grid),!bCombinedSmoke,!bCombinedSmoke&&!bLayerSmoke,!bBuildSmoke&&!bLayerSmoke&&!bCombinedSmoke&&!FParse::Param(FCommandLine::Get(),TEXT("CombatHUDCapture")),bBaseSmoke,bWorkshopSmoke,bAssemblySmoke,bWeaponsSmoke,bElevatorSmoke,bSalvageSmoke,bTechnologySmoke,bReconSmoke,bRecoverySmoke,bFieldSmoke);
    UE_LOG(LogGameRTS,Display,TEXT("CombinedNavigation %s cells=25600 blocked=%d agent_radius_cm=140"),Valid?TEXT("PASS"):TEXT("FAIL"),Blocked);
    if(!Valid){Status=TEXT("Development navigation setup failed; see runtime log");bCombinedPassed=false;return;}
    if(Match()->GameState().TerrainState().Enabled)LayerTerrain=GetWorld()->SpawnActor<ALayerTerrainView>();
    BattleEffects=GetWorld()->SpawnActor<ACombinedBattleEffects>();Selected={1};Status=TEXT("Combined development build / provisional sample combat");
}
void AGameMatchPawn::DemoAction(uint8 Action,int32 Value)
{
    if(Match()->IsNetworkMatch()&&(Action==uint8(Order::Sever)||Action==uint8(Order::Hold)||Action==uint8(Order::Restart))){Status=TEXT("Sample debug actions are disabled in LAN matches");return;}
    const auto& State=Match()->GameState();if(!State.Battle().Enabled){Status=TEXT("Sample combat tools require the local combined development match");return;}
    ExitInspection();auto Ids=Selected.Array();Ids.Sort();if(Action==uint8(Order::Restart)||Action==uint8(Order::Hold))Ids={State.Battle().Blue};
    int Accepted=0;for(uint32 Id:Ids)if(Match()->SubmitGameCommand({State.Tick()+1,State.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Order(Action),Value,0,0})==FatigueMatch::Result::Accepted)++Accepted;
    Status=FString::Printf(TEXT("Sample action queued: %d unit(s)"),Accepted);
}
void AGameMatchPawn::SeverRight(){DemoAction(uint8(Order::Sever),0);}void AGameMatchPawn::SeverLeft(){DemoAction(uint8(Order::Sever),1);}void AGameMatchPawn::SeverLegs(){DemoAction(uint8(Order::Sever),2);}
void AGameMatchPawn::RestartFight(){DemoAction(uint8(Order::Restart));}
void AGameMatchPawn::BallisticWeapon(){DemoAction(uint8(Order::Weapon),2);}
void AGameMatchPawn::EnergyWeapon(){DemoAction(uint8(Order::Weapon),0);}void AGameMatchPawn::MissileWeapon(){DemoAction(uint8(Order::Weapon),1);}
void AGameMatchPawn::AllAttacks(){DemoAction(uint8(Order::Stance),0);}void AGameMatchPawn::RangedAttacks(){DemoAction(uint8(Order::Stance),1);}void AGameMatchPawn::MeleeAttacks(){DemoAction(uint8(Order::Stance),2);}
void AGameMatchPawn::HoldRed()
{
    const auto& State=Match()->GameState();
    for (const uint32 Id : Selected)
        if (const auto* Object=State.Find(Id); Object&&Object->Native.NativeType()==SymbolId("COutpost"))
        {
            DesignateReceivingOutpost();
            return;
        }
    if (State.Battle().World.ActiveCount>1)
        DemoAction(uint8(Order::Hold),State.Battle().World.Fighters[1].Held?0:1);
}
void AGameMatchPawn::ToggleNavigation(){bShowNavigation=!bShowNavigation;}
void AGameMatchPawn::StoreHealthBarSettings(){if(bSmoke||bCombinedSmoke||bLayerSmoke||bBuildSmoke)return;GConfig->SetBool(TEXT("PlasticFatigue.HUD"),TEXT("FriendlyHealthBars"),bFriendlyHealthBars,GGameUserSettingsIni);GConfig->SetBool(TEXT("PlasticFatigue.HUD"),TEXT("EnemyHealthBars"),bEnemyHealthBars,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);}
void AGameMatchPawn::ToggleFriendlyHealthBars(){bFriendlyHealthBars=!bFriendlyHealthBars;StoreHealthBarSettings();Status=FString::Printf(TEXT("Friendly health bars %s"),bFriendlyHealthBars?TEXT("ON"):TEXT("OFF"));}
void AGameMatchPawn::ToggleEnemyHealthBars(){bEnemyHealthBars=!bEnemyHealthBars;StoreHealthBarSettings();Status=FString::Printf(TEXT("Enemy health bars %s"),bEnemyHealthBars?TEXT("ON"):TEXT("OFF"));}
void AGameMatchPawn::ExitInspection()
{if(Inspecting.IsEmpty())return;for(uint32 Id:Inspecting)if(auto* Model=Models.Find(Id);Model&&*Model){(*Model)->Restore();(*Model)->InspectPose(false);}Inspecting.Empty();Match()->PauseMatch(bInspectWasPaused);}
void AGameMatchPawn::InspectAssembly()
{
    if(Match()->IsNetworkMatch()){Status=TEXT("Assembly inspection is available in the local demo");return;}
    if(!Inspecting.IsEmpty()){ExitInspection();return;}
    for(uint32 Id:Selected)if(const auto* O=Match()->GameState().Find(Id);O&&!O->Detached)if(auto* Model=Models.Find(Id);Model&&*Model){(*Model)->InspectPose(true);(*Model)->ToggleExploded();Inspecting.Add(Id);}
    if(!Inspecting.IsEmpty()){bInspectWasPaused=Match()->GameState().IsPaused();Match()->PauseMatch(true);Status=TEXT("Exploded assembly inspection / G restores and resumes");}
}
bool AGameMatchPawn::HasWorldGeometry(uint32 Id)const {if(const auto* M=Models.Find(Id);M&&*M)return (*M)->HasAllMeshes();if(const auto* M=WorldObjects.Find(Id);M&&*M)return (*M)->GetStaticMeshComponent()->GetStaticMesh()!=nullptr;return false;}
uint32 AGameMatchPawn::PickCargo(FVector2D Screen) const
{
    const auto* PC = Cast<APlayerController>(GetController());
    FVector Origin, Direction;
    if (!PC || !PC->DeprojectScreenPositionToWorld(Screen.X, Screen.Y, Origin, Direction))
        return 0;
    const FVector Ray = Direction * 100000;
    uint32 Best = 0;
    double Nearest = 100000;
    for (const auto& Entry : Match()->GameState().PartsState().Parts)
    {
        const auto& Cargo = Entry.second;
        if (Cargo.Carrier || Cargo.Bay)
            continue;
        const auto* Actor = CargoActors.Find(Cargo.Id);
        const auto* Body = Actor ? Actor->Get() : nullptr;
        if (!Body || Body->IsHidden())
            continue;
        const FBox Bounds = Body->GetComponentsBoundingBox(true).ExpandBy(24);
        const double Depth = FVector::DotProduct(Bounds.GetCenter()-Origin, Direction);
        if (Depth > 0 && Depth < Nearest && FMath::LineBoxIntersection(Bounds, Origin, Origin+Ray, Ray))
        {
            Best = Cargo.Id;
            Nearest = Depth;
        }
    }
    return Best;
}

bool AGameMatchPawn::OrderCargoPickup(uint32 Part, bool OnlyIfCompatible)
{
    if (!Part || Selected.IsEmpty())
        return false;
    const auto& State = Match()->GameState();
    const auto Player = Match()->LocalPlayer();
    const auto* Cargo = State.PartsState().Find(Part);
    if (!Cargo || Cargo->Carrier || Cargo->Bay)
        return false;

    if (Selected.Num() == 1)
    {
        const uint32 Unit = *Selected.CreateConstIterator();
        const auto* Entity = State.Find(Unit);
        if (Entity && Entity->Native.Owner() == Player && State.Battle().Index(Unit) >= 0)
        {
            const bool Right = State.CanFieldFit(Unit, 0, Part);
            const bool Left = State.CanFieldFit(Unit, 1, Part);
            if (!Right && !Left)
            {
                if (OnlyIfCompatible)
                    return false;
                const bool IsArm = PartCatalog::Find(Cargo->Part.Type)->Kind == 0;
                Status = IsArm
                    ? TEXT("Arm recovery requires a landed Combot with an empty arm slot.")
                    : TEXT("Use a Hover Truck to collect this part.");
                return true;
            }
            MenuEntity = Unit;
            MenuPage = HUDCommandPage = 0;
            PendingFieldPart = Part;
            if (Right && Left)
            {
                Status = TEXT("Choose Fit dropped: RIGHT or LEFT.");
                return true;
            }
            const auto Result = Match()->SubmitGameCommand({State.Tick()+1, State.NextSequence(Player),
                Player, Unit, Order::FieldFit, Left ? 1 : 0, 0, Part});
            if (Result == FatigueMatch::Result::Accepted)
                PendingFieldPart = 0;
            Status = Result == FatigueMatch::Result::Accepted
                ? TEXT("Recovering dropped arm. T cancels.")
                : TEXT("Cannot recover this arm.");
            return true;
        }
    }

    auto Ids = Selected.Array();
    Ids.Sort();
    int Accepted = 0;
    for (const uint32 Id : Ids)
    {
        if (!State.CanPickupPart(Id, Part))
            continue;
        Accepted += Match()->SubmitGameCommand({State.Tick()+1, State.NextSequence(Player),
            Player, Id, Order::Pickup, 0, 0, Part}) == FatigueMatch::Result::Accepted;
    }
    if (!Accepted && OnlyIfCompatible)
        return false;
    Status = Accepted ? FString::Printf(TEXT("Part pickup ordered: %d truck(s)"), Accepted)
                      : FString(TEXT("Select an available Hover Truck to collect this part."));
    return true;
}
void AGameMatchPawn::RenderCargo()
{
    const auto& State = Match()->GameState();
    for (auto It = CargoActors.CreateIterator(); It; ++It)
    {
        if (State.PartsState().Find(It.Key()))
            continue;
        if (It.Value().IsValid())
            It.Value()->Destroy();
        It.RemoveCurrent();
    }

    for (const auto& Entry : State.PartsState().Parts)
    {
        const auto& Cargo = Entry.second;
        auto& ActorRef = CargoActors.FindOrAdd(Cargo.Id);
        auto* Body = ActorRef.Get();
        if (!Body)
        {
            Body = GetWorld()->SpawnActor<AStaticMeshActor>();
            if (!Body)
                continue;
            ActorRef = Body;
            const auto* Definition = PartCatalog::Find(Cargo.Part.Type);
            const uint8 Style = State.VisualState().Part(Cargo.Id);
            const auto* Origin = State.Find(Cargo.SourceUnit);
            const uint8 Appearance = State.VisualState().CargoAppearance(Cargo.Id);
            const bool HasSalvageLook = (Appearance & CombotVisuals::SalvageLook) != 0;
            const uint8 PaintOwner = HasSalvageLook
                ? uint8(Appearance >> 4)
                : Origin ? Origin->Native.Owner() : Cargo.Owner;
            const int32 Team = PaintOwner == Match()->LocalPlayer() ? 0 : 1;
            const FString Folder = Style
                ? FString::Printf(TEXT("/Game/Combots/%s"), UTF8_TO_TCHAR(CombotVisuals::Name(Style)))
                : TEXT("/Game/VisualProof/Mech");
            auto SetPiece = [&](UStaticMeshComponent* Piece, const FString& Name)
            {
                Piece->SetMobility(EComponentMobility::Movable);
                Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Piece->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), *Folder, *Name, *Name)));
                AProofMech::ApplyPartFinish(Piece, Style, Team);
            };

            auto* Root = Body->GetStaticMeshComponent();
            auto AddPiece = [&](USceneComponent* Parent, const FString& Name, FVector Offset)
            {
                auto* Piece = NewObject<UStaticMeshComponent>(Body);
                Body->AddInstanceComponent(Piece);
                Piece->SetupAttachment(Parent);
                SetPiece(Piece, Name);
                Piece->SetRelativeLocation(Offset);
                Piece->RegisterComponent();
                return Piece;
            };
            if (Definition && Definition->Kind == 0)
            {
                const bool Left = HasSalvageLook ? (Appearance & CombotVisuals::LeftArm) != 0 : Cargo.SourcePart == 1;
                SetPiece(Root, Left ? TEXT("Arm_L") : TEXT("Arm_R"));
                FString Forearm = Left ? TEXT("Forearm_L") : TEXT("Forearm_R");
                if (Style)
                    Forearm += PartWeapons::Get(Cargo.Part.Type, Cargo.Part.Slot).Enabled ? TEXT("_Ranged") : TEXT("_Basic");
                auto* Lower=AddPiece(Root, Forearm, Style ? FVector(2,0,-93) : FVector(12,0,-103));
                const FString Equipment=AProofMech::EquipmentPath(Cargo.Part.Type,Cargo.Part.Slot);
                if(!Equipment.IsEmpty()){
                    Lower->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*AProofMech::EquipmentForearm(Left,Style?Style:Cargo.Part.Slot+1)));
                    Lower->EmptyOverrideMaterials();
                    AProofMech::ApplyPartFinish(Lower,Style,Team);
                    auto* Mount=NewObject<UStaticMeshComponent>(Body);
                    Body->AddInstanceComponent(Mount);
                    Mount->SetupAttachment(Lower);
                    Mount->SetMobility(EComponentMobility::Movable);
                    Mount->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    Mount->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Equipment));
                    Mount->SetRelativeTransform(AProofMech::EquipmentMount(Cargo.Part.Type,Left,Style?Style:Cargo.Part.Slot+1));
                    Mount->RegisterComponent();
                    if(Cargo.Part.Type==SymbolId("CRotaryBladeArm")){
                        auto* Rotor=NewObject<UStaticMeshComponent>(Body);
                        Body->AddInstanceComponent(Rotor);Rotor->SetupAttachment(Mount);
                        Rotor->SetMobility(EComponentMobility::Movable);Rotor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                        Rotor->SetRelativeLocation(FVector(105,0,0));
                        Rotor->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Combots/ArmEquipment/ElectroBladeRotor.ElectroBladeRotor")));
                        Rotor->RegisterComponent();
                    }
                }
                Body->SetActorRotation(FRotator(0,45,90));
            }
            else if (Definition && Definition->Kind == 1)
            {
                SetPiece(Root, TEXT("Pelvis"));
                const float Knee = Style == 1 ? 255.f : Style == 2 ? 245.f : 230.f;
                for (const bool Left : {true, false})
                {
                    const TCHAR* Side = Left ? TEXT("_L") : TEXT("_R");
                    auto* Thigh = AddPiece(Root, FString(TEXT("Thigh"))+Side, FVector(0,(Left?-1:1)*(Style?64:69),-13));
                    auto* Shin = AddPiece(Thigh, FString(TEXT("Shin"))+Side, Style ? FVector(5,0,Knee-360) : FVector(10,0,-137));
                    AddPiece(Shin, FString(TEXT("Foot"))+Side, Style ? FVector(8,0,50-Knee) : FVector(-4,0,-143));
                }
                Body->SetActorRotation(FRotator(0,45,90));
            }
            else
            {
                SetPiece(Root, TEXT("Torso"));
            }
            Body->SetActorEnableCollision(false);
        }

        const bool Hidden = Cargo.Layer != ActiveLayer
            || !State.VisibleAt(Match()->LocalPlayer(), FatigueMatch::Layer(Cargo.Layer), Cargo.X, Cargo.Y)
            || (Cargo.Carrier && (State.TerrainState().InTransit(Cargo.Carrier) || !State.VisibleTo(Match()->LocalPlayer(), Cargo.Carrier)))
            || (Cargo.Bay && !State.VisibleTo(Match()->LocalPlayer(), Cargo.Bay));
        Body->SetActorHiddenInGame(Hidden);
        FVector Center(Cargo.X, Cargo.Y, 0);
        if (Cargo.Bay)
            Center += FVector(550+(Cargo.Id%3)*220, int(Cargo.Id%5)*200-400, 120);
        if (Cargo.Carrier)
            if (const auto* Position = State.Positions().Find(Cargo.Carrier))
                Center = FVector(Position->X, Position->Y, 420);
        FVector BoundsCenter, Extent;
        Body->GetActorBounds(false, BoundsCenter, Extent);
        const FVector CargoPivotOffset = BoundsCenter - Body->GetActorLocation();
        if (!Cargo.Bay && !Cargo.Carrier)
            Center.Z = Extent.Z + 8;
        Body->SetActorLocation(Center - CargoPivotOffset);
    }
}
void AGameMatchPawn::RenderEntities(float Delta)
{
    const auto& State=Match()->GameState();
    const auto& Battle=State.Battle();
    if(BattleRevision!=Battle.Revision){ExitInspection();for(auto& Pair:Models)if(Pair.Value)Pair.Value->Restore();ModelDamage.Empty();BattleRevision=Battle.Revision;}
    for(auto It=Models.CreateIterator();It;++It)
    {const auto* E=State.Find(It.Key());if(!E||E->Native.NativeType()!=SymbolId("CRobot")){if(It.Value())It.Value()->Destroy();ModelTeams.Remove(It.Key());It.RemoveCurrent();}}
    for(auto It=WorldObjects.CreateIterator();It;++It){const auto* E=State.Find(It.Key());if(!E||E->Native.NativeType()==SymbolId("CRobot")){if(It.Value())It.Value()->Destroy();ClearFarmPieces(It.Key());WorldObjectTypes.Remove(It.Key());It.RemoveCurrent();}}
    for(const auto& Pair:State.Objects())
    {
        const auto* P=State.Positions().Find(Pair.first);if(!P)continue;
        if(Pair.second.Native.NativeType()==SymbolId("CRobot"))
        {
            auto& Model=Models.FindOrAdd(Pair.first);
            if(!Model)Model=GetWorld()->SpawnActor<AProofMech>();
            const uint8 Team=Pair.second.Native.Owner()==Match()->LocalPlayer()?0:1;
            if(!ModelTeams.Contains(Pair.first)||ModelTeams[Pair.first]!=Team){Model->SetTeam(Team);ModelTeams.Add(Pair.first,Team);}
            Model->SetActorHiddenInGame(!State.VisibleTo(Match()->LocalPlayer(),Pair.first)||int(P->Battlefield)!=ActiveLayer||State.TerrainState().InTransit(Pair.first));Model->SetActorEnableCollision(State.VisibleTo(Match()->LocalPlayer(),Pair.first)&&int(P->Battlefield)==ActiveLayer&&!State.TerrainState().InTransit(Pair.first));
            Model->SetArtParts(State.VisualState().For(Pair.first));
            const uint8 Mask=Pair.second.Detached;uint8 Old=ModelDamage.FindRef(Pair.first);
            if(Old&~Mask){Model->Restore();Old=0;}
            if(!Mask||!(Mask&4))Model->SetActorLocation(FVector(P->X,P->Y,State.CombotElevation(Pair.first)));
            uint8 Uninstalled = 0;
            if (const auto Unit = State.AssemblyState().Units.find(Pair.first); Unit != State.AssemblyState().Units.end())
            {
                Model->SetArmEquipment(Unit->second.Parts[0].Type,Unit->second.Parts[1].Type,Unit->second.Parts[0].Slot,Unit->second.Parts[1].Slot);
                if (!Unit->second.Parts[0].Type) Uninstalled |= 1;
                if (!Unit->second.Parts[1].Type) Uninstalled |= 2;
            }
            else Model->SetArmEquipment(0,0);
            // The gameplay salvage owns its pose from the first frame. A physics
            // proxy on the parent mech must not later jump to that pickup anchor.
            const uint8 Loose = State.BaseState().Enabled ? uint8(Mask & 7) : 0;
            Model->SetUninstalledArms(((Uninstalled | Loose)&1)!=0, ((Uninstalled | Loose)&2)!=0);
            for (int Part=0; Part<3; ++Part)
                if ((Mask&(1<<Part)) && !(Old&(1<<Part)) && !(Uninstalled&(1<<Part)) && (Part==2 || !(Loose&(1<<Part))))
                    Model->DetachPart(CombatSample::Part(Part));
            Model->ConcealRecoveredParts(Loose);
            ModelDamage.Add(Pair.first, Mask);
            if(!Inspecting.Contains(Pair.first))
            {
                const int Fighter=Battle.Index(Pair.first);
                if(Fighter>=0){const auto& F=Battle.World.Fighters[Fighter];if(F.LegsAttached)Model->PresentTransform(FVector(P->X,P->Y,State.CombotElevation(Pair.first)),F.YawDegrees,State.Tick(),Match()->PresentationAlpha());Model->BattlePose(F);Model->CombatPose((float(Battle.World.Tick)+Match()->PresentationAlpha())/30.f,State.Airborne(Pair.first)?0.f:FMath::Clamp(FVector(F.VX,F.VY,0).Size()/14.f,0.f,1.f),Battle.World.Swing(Fighter),0,Match()->PresentationAlpha());}
                else{if(P->Moving){const float Angle=FMath::RadiansToDegrees(FMath::Atan2(float(P->GoalY-P->Y),float(P->GoalX-P->X)));Model->SetActorRotation(FRotator(0,FMath::FixedTurn(Model->GetActorRotation().Yaw,Angle,Delta*150),0));}Model->CombatPose(Elapsed,P->Moving?.8f:0,0,0);}
            }
        }
        else {
            const uint32 Type=Pair.second.Native.NativeType();const TCHAR* Name=Type==SymbolId("CRobotCrew")?TEXT("Crew"):Type==SymbolId("CHoverTruck")?TEXT("HoverTruck"):(Type==SymbolId("CHoverJet")||Type==SymbolId("CHoverBomber"))?TEXT("HoverJet"):Type==SymbolId("CCryoFarm")?TEXT("CryoFarm"):Type==SymbolId("CDrillTruck")?TEXT("DrillTruck"):(Type==SymbolId("CSurfaceElevator")||Type==SymbolId("CUndergroundElevator")||Type==SymbolId("CEnergyBank"))?TEXT("Elevator"):(Type==SymbolId("COutpost")||Type==SymbolId("CMatterConverter")||Type==SymbolId("CSolarPanel"))?TEXT("Outpost"):Type==SymbolId("CVehicleFactory")?TEXT("CryoFarm"):(BuildingCatalog::Find(Type)||Type==SymbolId("CMissileCar")||Type==SymbolId("CMobileArtillery"))?TEXT("Outpost"):nullptr;
            if(Name){auto& Body=WorldObjects.FindOrAdd(Pair.first);if(!Body){Body=GetWorld()->SpawnActor<AStaticMeshActor>();Body->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);Body->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAllDynamic"));Body->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);}
                const uint8 DisplayOwner=State.NeutralStructure(Pair.first)?8:Pair.second.Native.Owner();if(WorldObjectTypes.FindRef(Pair.first)!=Type||!WorldObjectOwners.Contains(Pair.first)||WorldObjectOwners[Pair.first]!=DisplayOwner){Body->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,(Type==SymbolId("CRobotCrew")||Type==SymbolId("CMobileWall")||Type==SymbolId("CRailGun")||Type==SymbolId("CPointDefenseSystem")||Type==SymbolId("CMissileCar")||Type==SymbolId("CMobileArtillery"))?TEXT("/Engine/BasicShapes/Cube.Cube"):*FString::Printf(TEXT("/Game/VisualProof/WorldFixtures/%s.%s"),Name,Name)));WorldObjectTypes.Add(Pair.first,Type);WorldObjectOwners.Add(Pair.first,DisplayOwner);UStaticMesh* SourceMesh=Body->GetStaticMeshComponent()->GetStaticMesh();if(SourceMesh)for(int M=0;M<SourceMesh->GetStaticMaterials().Num();++M)Body->GetStaticMeshComponent()->SetMaterial(M,SourceMesh->GetMaterial(M));if(DisplayOwner!=Match()->LocalPlayer())for(int I=0;I<Body->GetStaticMeshComponent()->GetNumMaterials();++I)if(auto* Base=Body->GetStaticMeshComponent()->GetMaterial(I);Base&&Base->GetName()==TEXT("Paint_Blue")){auto* MID=Body->GetStaticMeshComponent()->CreateDynamicMaterialInstance(I);MID->SetVectorParameterValue(TEXT("PaintColor"),DisplayOwner==8?FLinearColor(.35f,.3f,.06f):FLinearColor(.3f,.025f,.018f));}}
                if(Type==SymbolId("CRobotCrew")){
                    Body->SetActorHiddenInGame(State.IsDead(Pair.first)||!State.VisibleTo(Match()->LocalPlayer(),Pair.first)||int(P->Battlefield)!=ActiveLayer||State.TerrainState().InTransit(Pair.first));
                    Body->SetActorEnableCollision(!Body->IsHidden());
                    if(Selected.Contains(Pair.first)&&!Body->IsHidden())DrawDebugCircle(GetWorld(),FVector(P->X,P->Y,12),120,24,FColor::Cyan,false,-1,0,3,FVector(1,0,0),FVector(0,1,0),false);
                    // A single invisible, query-only volume covers all three articulated members.
                    Body->GetStaticMeshComponent()->SetVisibility(false);
                    if(P->Moving) Body->SetActorRotation(FRotator(0,FMath::RadiansToDegrees(FMath::Atan2(float(P->GoalY-P->Y),float(P->GoalX-P->X))),0));
                    Body->SetActorLocation(FVector(P->X,P->Y,90)+Body->GetActorRotation().RotateVector(FVector(-27,0,0)));
                    Body->SetActorScale3D(FVector(1.25,2,1.8));
                    continue;
                }
                Body->GetStaticMeshComponent()->SetVisibility(true);
                const int Stage=BuildingDamageStage(Pair.second.Native.HealthState().Health,Pair.second.Native.HealthState().MaximumHealth,Pair.second.Native.IsUnderConstruction());
                PresentBuildingBurn(Pair.first);
                if(Type==SymbolId("CCryoFarm")&&Pair.second.Native.IsUnderConstruction()&&!State.IsDead(Pair.first)){PresentFarmConstruction(Pair.first,Body);continue;}
                if(Type==SymbolId("CCryoFarm")){PresentFarmDamage(Pair.first,Body,Stage);if(Stage>0)continue;}
                if(State.IsDead(Pair.first)){auto* Mesh=Body->GetStaticMeshComponent();if(!PieceBreakAt.Contains(Body)){RuinAt.Add(Pair.first,Elapsed);PieceBreakAt.Add(Body,Elapsed);RuinRest.Add(Body,Body->GetActorLocation());Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);Mesh->SetSimulatePhysics(true);Mesh->SetMassOverrideInKg(NAME_None,3500,true);Mesh->AddImpulse(FVector(450000,200000,1600000));Mesh->AddAngularImpulseInDegrees(FVector(35000,65000,14000));}SettleRuinPieces(Pair.first);FadeRuin(Pair.first,Body);continue;}
                if(RuinAt.Remove(Pair.first)){Body->GetStaticMeshComponent()->SetSimulatePhysics(false);Body->SetActorRotation(FRotator::ZeroRotator);Body->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);}
                if(State.IsBuilding(Pair.first))Body->SetActorScale3D(FVector(1,1,Pair.second.Native.IsUnderConstruction()?FMath::Clamp(Pair.second.Native.ConstructionPercentage()/100.f,.05f,1.f):1.f));Body->SetActorHiddenInGame(!State.VisibleTo(Match()->LocalPlayer(),Pair.first)||int(P->Battlefield)!=ActiveLayer||State.TerrainState().InTransit(Pair.first));Body->SetActorEnableCollision(State.VisibleTo(Match()->LocalPlayer(),Pair.first)&&int(P->Battlefield)==ActiveLayer&&!State.TerrainState().InTransit(Pair.first));Body->SetActorLocation(FVector(P->X,P->Y,(Type==SymbolId("CHoverJet")||Type==SymbolId("CHoverBomber"))?(P->Battlefield==FatigueMatch::Layer::Surface?1400:80)+FMath::Sin(Elapsed*2)*5:Type==SymbolId("CHoverTruck")?FMath::Sin(Elapsed*2)*3:0));
                if(Type==SymbolId("CMobileWall")){
                    const float Built=Pair.second.Native.IsUnderConstruction()?FMath::Clamp(Pair.second.Native.ConstructionPercentage()/100.f,.05f,1.f):1.f;
                    Body->SetActorScale3D(FVector(8.6,8.6,7*Built));Body->SetActorRotation(FRotator::ZeroRotator);Body->SetActorLocation(FVector(P->X,P->Y,350*Built));
                }
                if(Type==SymbolId("CRailGun")||Type==SymbolId("CPointDefenseSystem")){const float Built=Pair.second.Native.IsUnderConstruction()?FMath::Clamp(Pair.second.Native.ConstructionPercentage()/100.f,.05f,1.f):1.f;Body->SetActorScale3D(FVector(8.6,8.6,4*Built));Body->SetActorLocation(FVector(P->X,P->Y,200*Built));}
                if(Type==SymbolId("CHoverBomber"))Body->SetActorScale3D(FVector(1.3,1.3,1.1));
                if(Type==SymbolId("CMissileCar")||Type==SymbolId("CMobileArtillery")){Body->SetActorScale3D(Type==SymbolId("CMissileCar")?FVector(3.4,2.6,1.5):FVector(4.4,3,1.8));Body->SetActorLocation(FVector(P->X,P->Y,90));}
                if(auto Aim=State.UnitCombatState().Shooters.find(Pair.first);Aim!=State.UnitCombatState().Shooters.end()&&Pair.second.Target)Body->SetActorRotation(FRotator(0,Aim->second.Yaw,0));
                if(P->Moving&&Type!=SymbolId("CMobileWall")){const float Heading=FMath::RadiansToDegrees(FMath::Atan2(float(P->GoalY-P->Y),float(P->GoalX-P->X)));Body->SetActorRotation(FRotator(0,FMath::FixedTurn(Body->GetActorRotation().Yaw,Heading,Delta*150),0));}
            }
        }
        if(!State.VisibleTo(Match()->LocalPlayer(),Pair.first)||int(P->Battlefield)!=ActiveLayer||State.TerrainState().InTransit(Pair.first))continue;
        if(Selected.Contains(Pair.first))DrawDebugCircle(GetWorld(),FVector(P->X,P->Y,12),310,36,FColor(0,255,255),false,-1,0,3,FVector(1,0,0),FVector(0,1,0),false);
        if(Selected.Contains(Pair.first)&&State.VisionRadius(Pair.first,P->Battlefield)>ReconVision::MobileRadius)DrawDebugCircle(GetWorld(),FVector(P->X,P->Y,26),State.VisionRadius(Pair.first,P->Battlefield),80,FColor(60,180,255),false,-1,0,4,FVector(1,0,0),FVector(0,1,0),false);
        if(State.BaseState().Enabled&&Selected.Contains(Pair.first)&&State.DefenseRadius(Pair.first)>0)DrawDebugCircle(GetWorld(),FVector(P->X,P->Y,24),State.DefenseRadius(Pair.first),80,State.ShieldSourcePowered(Pair.first)?FColor::Green:FColor::Yellow,false,-1,0,6,FVector(1,0,0),FVector(0,1,0),false);
        if(P->Moving&&Selected.Contains(Pair.first)){DrawDebugLine(GetWorld(),FVector(P->X,P->Y,15),FVector(P->GoalX,P->GoalY,15),FColor(30,150,220),false,-1,0,2);}
        if(Selected.Contains(Pair.first)&&Pair.second.Native.NativeType()==SymbolId("CMobileWall")&&!Pair.second.Native.IsUnderConstruction())
            for(const FVector Offset:{FVector(1400,0,0),FVector(-1400,0,0),FVector(0,1400,0),FVector(0,-1400,0)})DrawDebugBox(GetWorld(),FVector(P->X,P->Y,20)+Offset,FVector(430,430,15),FColor::Green,false,-1,0,3);
        if(bShowNavigation&&Selected.Contains(Pair.first)){FVector A(P->X,P->Y,25);for(const auto& Waypoint:Pair.second.Route){const FVector B(Waypoint.X,Waypoint.Y,25);DrawDebugLine(GetWorld(),A,B,FColor::Green,false,-1,0,4);A=B;}}
    }
}
void AGameMatchPawn::Tick(float Delta)
{
    Super::Tick(Delta);Elapsed+=Delta;
    if(FParse::Param(FCommandLine::Get(),TEXT("IntegratedMatchSmoke"))||FParse::Param(FCommandLine::Get(),TEXT("ValidateNativeData")))return;
    auto* PC=Cast<APlayerController>(GetController());if(!PC)return;
    TickLAN();
    if(bDirectorCapture){TestDirectorModels(Delta);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("Window1080Smoke"))&&Elapsed>3){int W=0,H=0;PC->GetViewportSize(W,H);const auto Window=GetWorld()->GetGameViewport()->GetWindow();const bool Passed=W==1920&&H==1080&&Window.IsValid()&&Window->GetWindowMode()==EWindowMode::Windowed;const FString R=FString::Printf(TEXT("{\"passed\":%s,\"width\":%d,\"height\":%d,\"windowed\":%s,\"explicit_resolution_flags\":false}"),Passed?TEXT("true"):TEXT("false"),W,H,Passed?TEXT("true"):TEXT("false"));FFileHelper::SaveStringToFile(R,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("window1080.json")));FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("CombatHUDCapture"))){auto* HUD=Cast<AGameMatchHUD>(PC->GetHUD());if(CombinedStage==0&&Elapsed>4){Selected={1};ProjectEntity(4,TestPointer);bTestPointer=true;TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);CombinedStage=1;}
     else if(CombinedStage==1&&HUD&&HUD->FloatingDamageCount()>0){TestKey(EKeys::SpaceBar);CombinedAfter=Elapsed+.25f;CombinedStage=2;}
     else if(CombinedStage==2&&Elapsed>CombinedAfter){Capture(TEXT("combat_hud_feedback"));CombinedAfter=Elapsed+.4f;CombinedStage=3;}
     else if((CombinedStage==3&&Elapsed>CombinedAfter)||Elapsed>45){const bool Passed=CombinedStage==3&&HUD&&HUD->FloatingDamageCount()>0&&HUD->CombatStatsCount()==2;FFileHelper::SaveStringToFile(Passed?TEXT("{\"passed\":true,\"actual_health_loss_numbers\":true,\"friendly_and_target_stats\":true}"):TEXT("{\"passed\":false}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("combat-hud.json")));FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);} }
    if(!bSmoke&&!LANMenuOpen())
    {
        if(!bTestPointer){if(bSelecting&&!PC->IsInputKeyDown(EKeys::LeftMouseButton))bSelecting=false;if(bRight&&!PC->IsInputKeyDown(EKeys::RightMouseButton))bRight=false;}
        if(bMiddle&&!PC->IsInputKeyDown(EKeys::MiddleMouseButton))bMiddle=false;
        PollPan();PollMiddle();
        if(bMapDrag)Focus=MinimapPoint(Pointer())+FVector(0,0,400);
        if(!bSelecting&&!bRight&&!bMapDrag&&!bMiddle&&GetWorld()->GetGameViewport()&&GetWorld()->GetGameViewport()->Viewport&&GetWorld()->GetGameViewport()->Viewport->HasFocus())
        {
            int32 W=0,H=0;PC->GetViewportSize(W,H);const auto P=Pointer();float X=0,Y=0;
            if(P.X>0&&P.X<W&&P.Y>0&&P.Y<H)
            {if(P.X<18)X=-1;if(P.X>W-18)X=1;if(P.Y<18)Y=-1;if(P.Y>H-18)Y=1;}
            X+=(PC->IsInputKeyDown(EKeys::Right)||PC->IsInputKeyDown(EKeys::D))?1:0;
            X-=(PC->IsInputKeyDown(EKeys::Left)||PC->IsInputKeyDown(EKeys::A))?1:0;
            Y+=(PC->IsInputKeyDown(EKeys::Down)||PC->IsInputKeyDown(EKeys::S))?1:0;
            Y-=(PC->IsInputKeyDown(EKeys::Up)||PC->IsInputKeyDown(EKeys::W))?1:0;
            if(X!=0||Y!=0)DirectionalPan(X,Y,Delta);
        }
    }
    Distance=FMath::FInterpTo(Distance,TargetDistance,Delta,8);
    const FVector Direction=FRotator(-Pitch,Yaw,0).Vector();double SurfaceOffset=0;
    if(Distance<2000&&Selected.Num()==1)
    {
        const uint32 Id=*Selected.CreateConstIterator();if(const auto* Model=Models.Find(Id);Model&&*Model)
        {
            const auto Box=(*Model)->SelectableBounds();if(bCloseFollow)Focus=Box.GetCenter();const FVector E=Box.GetExtent();const FVector D=-Direction;
            const double Exit=FMath::Min3(E.X/FMath::Max(.001,FMath::Abs(D.X)),E.Y/FMath::Max(.001,FMath::Abs(D.Y)),E.Z/FMath::Max(.001,FMath::Abs(D.Z)));
            if(Box.IsInsideOrOn(Focus))SurfaceOffset=Exit*FMath::Clamp((2000.-Distance)/1000.,0.,1.);
        }
    }
    SetActorLocation(Focus-Direction*(Distance+SurfaceOffset));SetActorRotation(Direction.Rotation());
    if(FParse::Param(FCommandLine::Get(),TEXT("InputAudit"))&&Elapsed>AuditAfter){AuditAfter=Elapsed+1;for(const auto& Pair:Match()->GameState().Objects()){const auto* P=Match()->GameState().Positions().Find(Pair.first);const int I=Match()->GameState().Battle().Index(Pair.first);UE_LOG(LogGameRTS,Display,TEXT("InputAudit id=%u xy=%d,%d moving=%d selected=%d target=%u weapon=%d mode=%d shots=%d yaw=%.1f pitch=%.1f"),Pair.first,P->X,P->Y,P->Moving,Selected.Contains(Pair.first),Pair.second.Target,I<0?-1:int(Match()->GameState().Battle().World.Fighters[I].RangedWeapon),I<0?-1:Match()->GameState().Battle().World.Fighters[I].Mode,I<0?0:Match()->GameState().Battle().World.Fighters[I].Shots,Yaw,Pitch);}}
    if(Match()->GameState().IsPaused()){for(auto& Pair:RuinAt)Pair.Value+=Delta;for(auto& Pair:PieceBreakAt)Pair.Value+=Delta;}SyncRuinPause(Match()->GameState().IsPaused());
    if(LayerTerrain)LayerTerrain->Present(Match()->GameState().TerrainState(),ActiveLayer,Match()->GameState().ExplorationData().Revision,[this](int X,int Y){return Match()->GameState().TerrainKnown(Match()->LocalPlayer(),FatigueMatch::Layer::Underground,X,Y);});RenderEntities(Delta);RenderFacilityStaff();RenderCargo();RenderWallSections();RenderRailSystems();RenderUnitCombat();
    const auto& VisionState=Match()->GameState();
    for(const auto& E:VisionState.Objects())if(!VisionState.VisibleTo(Match()->LocalPlayer(),E.first)){
        if(auto* Model=Models.Find(E.first);Model&&*Model){(*Model)->SetActorHiddenInGame(true);(*Model)->SetActorEnableCollision(false);}
        if(auto* Body=WorldObjects.Find(E.first);Body&&*Body){(*Body)->SetActorHiddenInGame(true);(*Body)->SetActorEnableCollision(false);}
        for(auto* Piece:DestructionBodies(E.first)){Piece->SetActorHiddenInGame(true);}
        Selected.Remove(E.first);
    }
    if(BattleEffects){BattleEffects->ElectroImpact=[this](uint32 Id,float Time){
        if(const auto* Ref=Models.Find(Id);Ref&&*Ref)(*Ref)->ElectroShock(Time);
    };BattleEffects->VisiblePoint=[this](FVector P){return Match()->GameState().VisibleAt(Match()->LocalPlayer(),FatigueMatch::Layer(ActiveLayer),int(P.X),int(P.Y));};BattleEffects->Present(Match()->GameState().Battle(),GetActorLocation(),Delta,Match()->GameState().IsPaused(),ActiveLayer);}if(bPlacing){FVector P;if(Ground(Pointer(),P)){const bool Valid=Match()->GameState().CanPlace(PlacementBuilder,PlacementType,int(P.X),int(P.Y));DrawDebugBox(GetWorld(),FVector(P.X,P.Y,150),FVector(430,430,150),Valid?FColor::Green:FColor::Red,false,-1,0,4);}}
    if(Match()->GameState().BaseState().Enabled)for(const auto& D:Match()->GameState().BaseState().Deposits)if(int(D.Layer)==ActiveLayer&&Match()->GameState().VisibleAt(Match()->LocalPlayer(),D.Layer,D.X,D.Y)){DrawDebugCircle(GetWorld(),FVector(D.X,D.Y,15),350,40,FColor(255,90,15),false,-1,0,8,FVector(1,0,0),FVector(0,1,0),false);}
    for(const auto& Job:Match()->GameState().BaseState().Jobs)if(Job.second.Kind>=2){const auto* A=Match()->GameState().Positions().Find(Job.first);const auto* B=Match()->GameState().Positions().Find(Job.second.Target);if(A&&B&&int(A->Battlefield)==ActiveLayer&&FMath::Square(double(A->X-B->X))+FMath::Square(double(A->Y-B->Y))<=810000)DrawDebugLine(GetWorld(),FVector(A->X,A->Y,A->Type==FatigueMatch::Kind::Aircraft?1450:130),FVector(B->X,B->Y,250),FColor(40,230,180),false,-1,0,4);}
    if(FString(FCommandLine::Get()).Contains(TEXT("-FactionArmSmoke=")))TestFactionArms();else if(FParse::Param(FCommandLine::Get(),TEXT("ArmEquipmentSmoke")))TestArmEquipment();else if(FParse::Param(FCommandLine::Get(),TEXT("CrewPresentationSmoke")))TestCrewPresentation();else if(FParse::Param(FCommandLine::Get(),TEXT("MechanicalHUDSmoke")))TestMechanicalHUD();else if(FParse::Param(FCommandLine::Get(),TEXT("ComponentsSmoke")))TestComponents();else if(FParse::Param(FCommandLine::Get(),TEXT("UnitCombatSmoke")))TestUnitCombat();else if(FParse::Param(FCommandLine::Get(),TEXT("RailPayloadSmoke")))TestRailPayload();else if(FParse::Param(FCommandLine::Get(),TEXT("RailReconSmoke")))TestRailRecon();else if(FParse::Param(FCommandLine::Get(),TEXT("WallTurretSmoke")))TestWallTurrets();else if(FParse::Param(FCommandLine::Get(),TEXT("GameplayFunctionSmoke")))TestGameplayFunctions();
    if(bLANSmoke)TestLAN();
    if(bFactionSmoke)TestFactionModels();
    if(bFieldSmoke)TestFieldRecovery();
    if(bRecoverySmoke)TestRecovery();
    if(bReconSmoke)TestRecon();
    if(bTechnologySmoke)TestTechnology();
    if(bSalvageSmoke)TestSalvage();
    if(bElevatorSmoke)TestElevator();
    if(bWeaponsSmoke)TestPartWeapons();
    if(bAssemblySmoke)TestAssembly();
    if(bWorkshopSmoke)TestWorkshop();
    if(bBaseSmoke)TestBaseSystems();
    if(bBuildSmoke)TestBuilding();if(bLayerSmoke)TestLayerWorld();if(bSmoke)TestControls();if(bCombinedSmoke)TestCombined();
}
AGameMatchMode::AGameMatchMode(){DefaultPawnClass=AGameMatchPawn::StaticClass();HUDClass=AGameMatchHUD::StaticClass();PlayerControllerClass=AGameMatchController::StaticClass();}

void AGameMatchHUD::DrawHUD()
{
    Super::DrawHUD();auto* Pawn=Cast<AGameMatchPawn>(GetOwningPawn());if(!Canvas||!Pawn)return;
    const auto& State=Pawn->Match()->GameState();
    FogTriangles=0;VisibleEnemyMarkers=0;
    if(State.FogEnabled()&&Pawn->Layer()!=2){
        const auto Sources=State.VisionSources(Pawn->Match()->LocalPlayer(),FatigueMatch::Layer(Pawn->Layer()));TArray<FCanvasUVTri> Triangles;
        constexpr int Cell=400;
        auto FogClass=[&](int X,int Y){return ReconVision::Covers(Sources,X,Y)||State.ExplorationData(FatigueMatch::Layer(Pawn->Layer())).Seen(Pawn->Match()->LocalPlayer(),X,Y)?0:Pawn->Layer()==1?2:1;};
        // Merge equally fogged cells into row runs; avoid thousands of repeated
        // world projections and Canvas items while retaining the same mask.
        for(int Y=-12000;Y<12000;Y+=Cell)for(int X=-12000;X<12000;){const int Kind=FogClass(X+Cell/2,Y+Cell/2);if(!Kind){X+=Cell;continue;}const int Start=X;do{X+=Cell;}while(X<12000&&FogClass(X+Cell/2,Y+Cell/2)==Kind);
            FVector2D Q[4];bool Projected=true;for(int K=0;K<4;++K)Projected&=PlayerOwner->ProjectWorldLocationToScreen(FVector((K==1||K==2)?X:Start,Y+(K>=2?Cell:0),20),Q[K]);if(!Projected)continue;
            for(int K=0;K<2;++K){FCanvasUVTri T;T.V0_Pos=Q[0];T.V1_Pos=Q[K+1];T.V2_Pos=Q[K+2];T.V0_UV=T.V1_UV=T.V2_UV=FVector2D::ZeroVector;T.V0_Color=T.V1_Color=T.V2_Color=Kind==1?FLinearColor(.06f,.075f,.085f,.55f):FLinearColor(0,0,0,1);Triangles.Add(T);}}
        FogTriangles=Triangles.Num();if(Triangles.Num()){FCanvasTriangleItem Fog(Triangles,GWhiteTexture);Fog.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(Fog);}
    }
    const auto& Battle=State.Battle();
    if(FeedbackRevision!=Battle.Revision||State.Tick()<FeedbackTick){RefitSamples.Empty();HealthSamples.Empty();FloatingHits.Empty();FeedbackRevision=Battle.Revision;}FeedbackTick=State.Tick();
    for(auto It=HealthSamples.CreateIterator();It;++It)if(!State.Find(It.Key()))It.RemoveCurrent();
    for(const auto& Pair:State.Objects()){const auto Refit=State.RefitGeneration(Pair.first);if(RefitSamples.FindRef(Pair.first)!=Refit){RefitSamples.Add(Pair.first,Refit);HealthSamples.Remove(Pair.first);}if(!State.VisibleTo(Pawn->Match()->LocalPlayer(),Pair.first)){HealthSamples.Remove(Pair.first);continue;}const auto* P=State.Positions().Find(Pair.first);if(!P)continue;const int Fighter=Battle.Index(Pair.first);HealthSample Current;
     for(int Part=0;Part<4;++Part)Current.Values[Part]=Fighter>=0?float(Battle.World.Fighters[Fighter].Health[Part]):Part==3?Pair.second.Native.HealthState().Health:0;
     if(const auto* Previous=HealthSamples.Find(Pair.first);Previous&&int(P->Battlefield)==Pawn->Layer())for(int Part=0;Part<4;++Part){const float Loss=Previous->Values[Part]-Current.Values[Part];if(Loss<=.01f)continue;FVector Position(P->X,P->Y,360);if(Fighter>=0){const auto Q=Battle.World.TargetPoint(Fighter,CombatSample::Part(Part));Position=FVector(Q.X,Q.Y,Q.Z+100);}const TCHAR* Names[]={TEXT("R arm"),TEXT("L arm"),TEXT("Legs"),TEXT("Hull")};if(FloatingHits.Num()>=64)FloatingHits.RemoveAt(0);FloatingHits.Add({Position,Loss,0,int(P->Battlefield),Fighter>=0?Names[Part]:TEXT(""),Pair.first});}
     HealthSamples.Add(Pair.first,Current);}
    for(int I=FloatingHits.Num()-1;I>=0;--I){auto& Hit=FloatingHits[I];Hit.Age+=State.IsPaused()?0:GetWorld()->GetDeltaSeconds();if(Hit.Age>1.15f){FloatingHits.RemoveAt(I);continue;}if((Hit.Entity&&!State.VisibleTo(Pawn->Match()->LocalPlayer(),Hit.Entity))||Hit.Layer!=Pawn->Layer()||!State.VisibleAt(Pawn->Match()->LocalPlayer(),FatigueMatch::Layer(Hit.Layer),int(Hit.Position.X),int(Hit.Position.Y)))continue;FVector2D Screen;if(!PlayerOwner->ProjectWorldLocationToScreen(Hit.Position,Screen))continue;Screen+=FVector2D((I%3-1)*20,-Hit.Age*45);const FString Number=FMath::IsNearlyEqual(Hit.Amount,FMath::RoundToFloat(Hit.Amount),.01f)?FString::Printf(TEXT("-%.0f"),Hit.Amount):FString::Printf(TEXT("-%.1f"),Hit.Amount);const FString Text=Number+(Hit.Part.IsEmpty()?TEXT(""):TEXT(" ")+Hit.Part);const float Alpha=FMath::Clamp((1.15f-Hit.Age)*4,0.f,1.f);DrawText(Text,FLinearColor(0,0,0,Alpha),Screen.X+1,Screen.Y+1,nullptr,.95f);DrawText(Text,FLinearColor(1,.72f,.12f,Alpha),Screen.X,Screen.Y,nullptr,.95f);}
    for(const auto& U:State.VisualState().Units){const auto* P=State.Positions().Find(U.first);if(!P||int(P->Battlefield)!=Pawn->Layer()||State.IsDead(U.first)||!U.second[3])continue;FVector2D Q;if(PlayerOwner->ProjectWorldLocationToScreen(FVector(P->X,P->Y,750),Q))DrawText(FString::Printf(TEXT("%s frame"),UTF8_TO_TCHAR(CombotVisuals::Name(U.second[3]))),FLinearColor(.85f,.94f,1),Q.X-40,Q.Y,nullptr,.7f);}
    for(const auto& P:State.PartsState().Parts){const auto& C=P.second;if(C.Layer!=Pawn->Layer()||C.Carrier||C.Bay||!State.VisibleAt(Pawn->Match()->LocalPlayer(),FatigueMatch::Layer(C.Layer),C.X,C.Y))continue;FVector2D Q;if(PlayerOwner->ProjectWorldLocationToScreen(FVector(C.X,C.Y,120),Q))DrawText(FString::Printf(TEXT("%s #%u | Click to recover"),UTF8_TO_TCHAR(PartCatalog::DisplayName(C.Part.Type,C.Part.Slot)),C.Id),FLinearColor(.9f,.8f,.4f),Q.X-50,Q.Y-12,nullptr,.65f);}
    const auto Map=Pawn->MinimapRect();DrawRect(FLinearColor(.015f,.035f,.045f,.95f),Map.Min.X,Map.Min.Y,Map.GetSize().X,Map.GetSize().Y);
    if(State.TerrainState().Enabled){const auto Layer=FatigueMatch::Layer(Pawn->Layer());const auto Sources=State.VisionSources(Pawn->Match()->LocalPlayer(),Layer);auto Tile=[&](int X,int Y){const int WX=-11800+X*400,WY=11800-Y*400;if(Pawn->Layer()!=2&&!State.ExplorationData(Layer).Seen(Pawn->Match()->LocalPlayer(),WX,WY)&&!ReconVision::Covers(Sources,WX,WY))return -1;return int(State.TerrainState().At(Layer,WX,WY));};for(int Y=0;Y<60;++Y)for(int X=0;X<60;){const int K=Tile(X,Y),Start=X;do{++X;}while(X<60&&Tile(X,Y)==K);if(K<0)continue;const FLinearColor Color=K==int(Ground::Void)?FLinearColor(.004f,.006f,.007f,1):K==int(Ground::Asteroid)?FLinearColor(.15f,.14f,.11f,1):K==int(Ground::Bedrock)?FLinearColor(.10f,.11f,.10f,1):K==int(Ground::Rock)?FLinearColor(.08f,.065f,.045f,1):FLinearColor(.035f,.05f,.035f,1);DrawRect(Color,Map.Min.X+Start*Map.GetSize().X/60,Map.Min.Y+Y*Map.GetSize().Y/60,(X-Start)*Map.GetSize().X/60+.1f,Map.GetSize().Y/60+.1f);}}
    for(int I=0;I<=4;++I){const float T=I/4.f;DrawLine(Map.Min.X+T*Map.GetSize().X,Map.Min.Y,Map.Min.X+T*Map.GetSize().X,Map.Max.Y,FLinearColor(.08f,.16f,.18f));DrawLine(Map.Min.X,Map.Min.Y+T*Map.GetSize().X,Map.Max.X,Map.Min.Y+T*Map.GetSize().X,FLinearColor(.08f,.16f,.18f));}
    if(State.FogEnabled()&&Pawn->Layer()!=2){const auto Sources=State.VisionSources(Pawn->Match()->LocalPlayer(),FatigueMatch::Layer(Pawn->Layer()));auto Kind=[&](int X,int Y){return ReconVision::Covers(Sources,-11800+X*400,11800-Y*400)||State.ExplorationData(FatigueMatch::Layer(Pawn->Layer())).Seen(Pawn->Match()->LocalPlayer(),-11800+X*400,11800-Y*400)?0:Pawn->Layer()==1?2:1;};for(int Y=0;Y<60;++Y)for(int X=0;X<60;){const int K=Kind(X,Y);if(!K){++X;continue;}const int Start=X;do{++X;}while(X<60&&Kind(X,Y)==K);DrawRect(K==1?FLinearColor(.025f,.03f,.03f,.96f):FLinearColor::Black,Map.Min.X+Start*float(Map.GetSize().X)/60,Map.Min.Y+Y*float(Map.GetSize().X)/60,(X-Start)*float(Map.GetSize().X)/60+.1f,float(Map.GetSize().X)/60+.1f);}}

    for(const auto& Pair:State.Objects())
    {
        const auto* P=State.Positions().Find(Pair.first);if(!P||!State.VisibleTo(Pawn->Match()->LocalPlayer(),Pair.first)||State.IsDead(Pair.first)||State.TerrainState().InTransit(Pair.first)||int(P->Battlefield)!=Pawn->Layer())continue;
        if(P->Owner!=Pawn->Match()->LocalPlayer())++VisibleEnemyMarkers;
        const FLinearColor Color=P->Owner==Pawn->Match()->LocalPlayer()?FLinearColor(.1f,.7f,1):FLinearColor(1,.2f,.1f);
        const FVector2D Dot=Map.Min+FVector2D((P->X/MapRadius*.5+.5)*Map.GetSize().X,(.5-P->Y/MapRadius*.5)*Map.GetSize().X);
        DrawRect(Pawn->Selection().Contains(Pair.first)?FLinearColor::White:Color,Dot.X-3,Dot.Y-3,6,6);
        FVector2D Screen;
        if(Pawn->ProjectEntity(Pair.first,Screen)&&!Pawn->HUDLayout().BlocksWorld(float(Screen.X),float(Screen.Y)))
        {
            if(Pair.second.Native.NativeType()==SymbolId("CRobot")){
                const int Fighter=State.Battle().Index(Pair.first);
                if(Fighter>=0&&Pawn->HealthBarsVisible(P->Owner!=Pawn->Match()->LocalPlayer())){const float Ratio=State.Battle().World.Fighters[Fighter].HealthFraction();DrawRect(FLinearColor(.02f,.03f,.04f,.9f),Screen.X-29,Screen.Y-18,58,5);DrawRect(Color,Screen.X-28,Screen.Y-17,56*Ratio,3);}
            }
            else
            {
                FString Label=FriendlyType(Pair.second.Native.NativeType());
                if(const auto* Crew=State.FieldCrew(Pair.first))Label+=FString::Printf(TEXT(" #%u"),Crew->Id);
                if(Pair.second.Native.IsUnderConstruction())Label+=FString::Printf(TEXT(" | %.0f%% built"),Pair.second.Native.ConstructionPercentage());
                else if(State.IsBuilding(Pair.first)&&Pair.second.Native.HealthState().Health<Pair.second.Native.HealthState().MaximumHealth)Label+=FString::Printf(TEXT(" | %.0f%% left"),100.f*Pair.second.Native.HealthState().Health/Pair.second.Native.HealthState().MaximumHealth);
                float TextW=0,TextH=0;GetTextSize(Label,TextW,TextH,nullptr,.75f);
                const float Width=FMath::Max(48.f,TextW+8),Left=Screen.X-Width*.5f,Top=Screen.Y-TextH-8;
                DrawRect(FLinearColor(.02f,.04f,.07f,.8f),Left,Top,Width,TextH+9);
                DrawText(Label,Color,Left+4,Top+2,nullptr,.75f);
                if(Pawn->HealthBarsVisible(P->Owner!=Pawn->Match()->LocalPlayer())){DrawRect(FLinearColor(.04f,.04f,.04f,1),Left+3,Top+TextH+4,Width-6,3);
                DrawRect(Color,Left+3,Top+TextH+4,(Width-6)*FMath::Clamp(Pair.second.Native.HealthState().Health/FMath::Max(1.f,Pair.second.Native.HealthState().MaximumHealth),0.f,1.f),3);}
            }
        }
    }
    const FVector F=Pawn->CameraFocus();const FVector2D CameraDot=Map.Min+FVector2D((F.X/MapRadius*.5+.5)*Map.GetSize().X,(.5-F.Y/MapRadius*.5)*Map.GetSize().X);
    DrawLine(CameraDot.X-8,CameraDot.Y,CameraDot.X+8,CameraDot.Y,FLinearColor::White,1);DrawLine(CameraDot.X,CameraDot.Y-8,CameraDot.X,CameraDot.Y+8,FLinearColor::White,1);
    if(Pawn->DraggingSelection())
    {
        const auto A=Pawn->DragStart(),B=Pawn->Pointer();const FLinearColor Cyan(0,1,1);DrawLine(A.X,A.Y,B.X,A.Y,Cyan);DrawLine(B.X,A.Y,B.X,B.Y,Cyan);DrawLine(B.X,B.Y,A.X,B.Y,Cyan);DrawLine(A.X,B.Y,A.X,A.Y,Cyan);
    }
    DrawMechanicalHUD(Pawn);
}
void AGameMatchPawn::TestCheck(const TCHAR* Name,bool Value)
{bSmokePassed &= Value;UE_LOG(LogGameRTS,Display,TEXT("RTSCheck %s %s"),Name,Value?TEXT("PASS"):TEXT("FAIL"));}
void AGameMatchPawn::TestKey(FKey Key,EInputEvent Event,bool Ctrl,bool Shift,bool Alt)
{
    bTestShift=Shift;bTestCtrl=Ctrl;bTestAlt=Alt;bool Found=false;
    for(const auto& Binding:InputComponent->KeyBindings)
        if(Binding.Chord.Key==Key&&Binding.KeyEvent==Event&&(bool(Binding.Chord.bCtrl)==Ctrl||Key==EKeys::One)&&bool(Binding.Chord.bShift)==Shift&&!Binding.Chord.bAlt)
        {Found=true;Binding.KeyDelegate.Execute(Key);}
    TestCheck(TEXT("input_binding_present"),Found);
}
void AGameMatchPawn::Capture(const TCHAR* Name)
{
    const auto Directory=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("GameCaptures"));IFileManager::Get().MakeDirectory(*Directory,true);
    FScreenshotRequest::RequestScreenshot(FPaths::Combine(Directory,FString(Name)+TEXT(".png")),true,false);
}
void AGameMatchPawn::TestControls()
{
    if(Elapsed<SmokeAfter)return;
    auto* PC=Cast<APlayerController>(GetController());if(!PC)return;
    bTestPointer=true;
    if(SmokeStage==0&&Elapsed>3)
    {
        const bool FriendlyBefore=bFriendlyHealthBars,EnemyBefore=bEnemyHealthBars;const auto CommandsBefore=Match()->GameState().CommandHistory().size();
        TestKey(EKeys::H);TestCheck(TEXT("friendly_health_toggle_independent"),bFriendlyHealthBars!=FriendlyBefore&&bEnemyHealthBars==EnemyBefore);TestKey(EKeys::J);TestCheck(TEXT("enemy_health_toggle_independent"),bFriendlyHealthBars!=FriendlyBefore&&bEnemyHealthBars!=EnemyBefore);TestKey(EKeys::H);TestKey(EKeys::J);TestCheck(TEXT("health_toggles_restore_without_orders"),bFriendlyHealthBars==FriendlyBefore&&bEnemyHealthBars==EnemyBefore&&Match()->GameState().CommandHistory().size()==CommandsBefore);
        for(uint32 Id=1;Id<=7;++Id)TestCheck(TEXT("fixture_entity_has_world_geometry"),HasWorldGeometry(Id));
        FVector2D P;TestCheck(TEXT("project_native_entity"),ProjectEntity(1,P));TestPointer=P;
        TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);TestCheck(TEXT("click_select"),Selected.Contains(1));
        ProjectEntity(2,TestPointer);TestKey(EKeys::LeftMouseButton,IE_Pressed,false,true);TestKey(EKeys::LeftMouseButton,IE_Released,false,true);
        TestCheck(TEXT("shift_multiselect"),Selected.Contains(1)&&Selected.Contains(2));
        TestKey(EKeys::One,IE_Pressed,true);Selected.Empty();TestKey(EKeys::One);TestCheck(TEXT("control_group_store_recall"),Selected.Contains(1)&&Selected.Contains(2));
        FVector2D Min(1e8,1e8),Max(-1e8,-1e8);
        for(uint32 Id:{1u,2u,3u}){ProjectEntity(Id,P);Min.X=FMath::Min(Min.X,P.X);Min.Y=FMath::Min(Min.Y,P.Y);Max.X=FMath::Max(Max.X,P.X);Max.Y=FMath::Max(Max.Y,P.Y);}
        TestPointer=Min-FVector2D(15,15);TestKey(EKeys::LeftMouseButton);TestPointer=Max+FVector2D(15,15);TestKey(EKeys::LeftMouseButton,IE_Released);
        TestCheck(TEXT("drag_multiselect"),Selected.Contains(1)&&Selected.Contains(2)&&Selected.Contains(3));
        ProjectEntity(7,P);Min.X=FMath::Min(Min.X,P.X);Min.Y=FMath::Min(Min.Y,P.Y);Max.X=FMath::Max(Max.X,P.X);Max.Y=FMath::Max(Max.Y,P.Y);TestPointer=Min-FVector2D(15,15);TestKey(EKeys::LeftMouseButton);TestPointer=Max+FVector2D(15,15);TestKey(EKeys::LeftMouseButton,IE_Released);TestCheck(TEXT("box_excludes_structures"),Selected.Contains(1)&&Selected.Contains(2)&&Selected.Contains(3)&&!Selected.Contains(7));
        Selected={1,2,3};Capture(TEXT("rts_surface"));SmokeUnitStart=FVector2D(Match()->GameState().Positions().Find(1)->X,Match()->GameState().Positions().Find(1)->Y);
        int32 VW=0,VH=0;PC->GetViewportSize(VW,VH);bool EmptyGround=false;
        for(const FVector2D UV:{FVector2D(.55,.55),FVector2D(.65,.5),FVector2D(.4,.5),FVector2D(.6,.65)})
        {
            const FVector2D Candidate(UV.X*VW,UV.Y*VH);FVector GroundPoint;
            if(!OpaqueUI(Candidate)&&!MinimapRect().IsInside(Candidate)&&Ground(Candidate,GroundPoint)&&Pick(Candidate,false)==0)
            {TestPointer=Candidate;EmptyGround=true;break;}
        }
        TestCheck(TEXT("interactive_empty_ground_destination"),EmptyGround);
        TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);
        TestCheck(TEXT("group_commands_enter_authoritative_match"),Match()->GameState().CommandHistory().size()==3);
        SmokeAfter=Elapsed+2;SmokeStage=1;
    }
    else if(SmokeStage==1)
    {
        const auto* P=Match()->GameState().Positions().Find(1);
        TestCheck(TEXT("selected_native_units_move"),FVector2D::Distance(SmokeUnitStart,FVector2D(P->X,P->Y))>200);
        TestPointer=StopButtonRect().GetCenter();TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);SmokeAfter=Elapsed+.3f;SmokeStage=2;
    }
    else if(SmokeStage==2)
    {
        TestCheck(TEXT("stop_order_applies"),!Match()->GameState().Positions().Find(1)->Moving&&!Match()->GameState().Positions().Find(2)->Moving);
        SmokeHistory=Match()->GameState().CommandHistory().size();SmokeFocus=Focus;
        TestPointer=FVector2D(600,300);TestKey(EKeys::RightMouseButton);TestPointer+=FVector2D(80,40);TestKey(EKeys::RightMouseButton,IE_Released);
        TestCheck(TEXT("right_drag_pans_without_order"),!Focus.Equals(SmokeFocus)&&Match()->GameState().CommandHistory().size()==SmokeHistory);
        int32 VW=0,VH=0;PC->GetViewportSize(VW,VH);
        TestPointer=FVector2D(40,VH-80);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);
        TestPointer=FVector2D(40,40);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);
        TestCheck(TEXT("opaque_ui_blocks_world_orders"),Match()->GameState().CommandHistory().size()==SmokeHistory);
        SmokeFocus=Focus;DirectionalPan(1,0,.1f);const FVector Right=FRotationMatrix(FRotator(0,Yaw,0)).GetUnitAxis(EAxis::Y);
        TestCheck(TEXT("right_scroll_direction"),FVector::DotProduct(Focus-SmokeFocus,Right)>0);
        SmokeFocus=Focus;DirectionalPan(0,-1,.1f);const FVector Forward=FRotationMatrix(FRotator(0,Yaw,0)).GetUnitAxis(EAxis::X);
        TestCheck(TEXT("up_scroll_direction"),FVector::DotProduct(Focus-SmokeFocus,Forward)>0);
        TestPointer=MinimapRect().Min+FVector2D(120,90);const auto Goal=MinimapPoint(TestPointer);
        TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);
        TestCheck(TEXT("minimap_camera"),FMath::Abs(Focus.X-Goal.X)<1&&FMath::Abs(Focus.Y-Goal.Y)<1);
        TestKey(EKeys::F2);TestCheck(TEXT("underground_layer"),ActiveLayer==1&&Selected.IsEmpty());
        ProjectEntity(5,TestPointer);TestPointer+=FVector2D(58,0);TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);TestCheck(TEXT("underground_label_edge_select"),Selected.Contains(5));
        TestPointer=MinimapRect().Min+FVector2D(150,106);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);
        TestKey(EKeys::F3);ProjectEntity(6,TestPointer);TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);TestCheck(TEXT("orbit_select"),Selected.Contains(6));
        TestPointer=MinimapRect().Min+FVector2D(145,80);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);
        TestKey(EKeys::F1);SmokeAfter=Elapsed+1.5f;SmokeStage=3;
    }
    else if(SmokeStage==3)
    {
        TestCheck(TEXT("offscreen_layers_keep_moving"),Match()->GameState().Positions().Find(5)->X>0&&Match()->GameState().Positions().Find(6)->X>0);
        TestKey(EKeys::F2);SmokeAfter=Elapsed+.3f;SmokeStage=4;
    }
    else if(SmokeStage==4){Capture(TEXT("rts_underground"));SmokeAfter=Elapsed+.3f;SmokeStage=5;}
    else if(SmokeStage==5){TestKey(EKeys::F3);SmokeAfter=Elapsed+.3f;SmokeStage=6;}
    else if(SmokeStage==6){Capture(TEXT("rts_orbit"));SmokeAfter=Elapsed+.3f;SmokeStage=7;}
    else if(SmokeStage==7)
    {
        TestKey(EKeys::F1);Selected={1};TestKey(EKeys::SpaceBar);
        SmokeSavedHash=Match()->GameState().Hash();TestKey(EKeys::F5);TestCheck(TEXT("save_match_disk"),Status==TEXT("Match saved"));
        TestPointer=MinimapRect().Min+FVector2D(160,120);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);
        TestCheck(TEXT("pending_order_changes_state"),Match()->GameState().Hash()!=SmokeSavedHash);
        TestKey(EKeys::F9);TestCheck(TEXT("load_restores_complete_match"),Status==TEXT("Match loaded")&&Match()->GameState().Hash()==SmokeSavedHash);
        TestKey(EKeys::SpaceBar);TestKey(EKeys::Zero);Selected={1};
        for(int I=0;I<60;++I)TestKey(EKeys::MouseScrollUp);
        TestCheck(TEXT("close_zoom_range"),TargetDistance==38);SmokeAfter=Elapsed+3;SmokeStage=8;
    }
    else if(SmokeStage==8)
    {
        bool CameraValid=false;
        if(auto* Model=Models.FindRef(1).Get())
        {
            const auto Box=Model->SelectableBounds();const FVector Extent=Box.GetExtent(),Out=(GetActorLocation()-Focus).GetSafeNormal();
            const double Exit=FMath::Min3(Extent.X/FMath::Max(.001,FMath::Abs(Out.X)),Extent.Y/FMath::Max(.001,FMath::Abs(Out.Y)),Extent.Z/FMath::Max(.001,FMath::Abs(Out.Z)));
            const double Clearance=FVector::Distance(GetActorLocation(),Focus)-Exit;
            CameraValid=Distance<45&&Model->HasAllMeshes()&&!Box.IsInside(GetActorLocation())&&FMath::Abs(Clearance-Distance)<2&&FVector::DotProduct(GetActorForwardVector(),-Out)>.999;
        }
        TestCheck(TEXT("actual_camera_transform_and_surface_clearance"),CameraValid);Capture(TEXT("rts_close"));
        SmokeAfter=Elapsed+.4f;SmokeStage=9;
    }
    else if(SmokeStage==9)
    {
        TestPointer=FVector2D(600,300);TestKey(EKeys::RightMouseButton);TestPointer+=FVector2D(70,35);TestKey(EKeys::RightMouseButton,IE_Released);
        SmokeFocus=Focus;SmokeAfter=Elapsed+.3f;SmokeStage=10;
    }
    else if(SmokeStage==10)
    {
        TestCheck(TEXT("close_pan_persists"),Focus.Equals(SmokeFocus,.1));
        TestPointer=MinimapRect().Min+FVector2D(100,100);TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);
        SmokeFocus=Focus;SmokeAfter=Elapsed+.3f;SmokeStage=11;
    }
    else if(SmokeStage==11)
    {
        TestCheck(TEXT("close_minimap_pan_persists"),Focus.Equals(SmokeFocus,.1));TestKey(EKeys::SpaceBar);
        SmokePausedTick=Match()->GameState().Tick();SmokeAfter=Elapsed+.5f;SmokeStage=12;
    }
    else if(SmokeStage==12)
    {
        TestCheck(TEXT("space_pauses_actual_match_ticks"),Match()->GameState().Tick()==SmokePausedTick);
        TestKey(EKeys::SpaceBar);SmokeAfter=Elapsed+.5f;SmokeStage=13;
    }
    else if(SmokeStage==13)
    {
        TestCheck(TEXT("space_resumes_actual_match_ticks"),Match()->GameState().Tick()>SmokePausedTick);
        for(int I=0;I<70;++I)TestKey(EKeys::MouseScrollDown);
        TestCheck(TEXT("strategic_zoom_range"),TargetDistance==50000);
        TestKey(EKeys::Zero);SmokeAfter=Elapsed+.3f;SmokeStage=14;
    }
    else if(SmokeStage==14)
    {
        TestCheck(TEXT("camera_reset_persists"),Focus.Equals(FVector(0,0,400),.1));
        TestCheck(TEXT("all_ui_mutations_replay_from_authoritative_journal"),Match()->CheckGameReplay());
        TestKey(EKeys::Zero);
        Selected={1,2};
        for(const auto& B:PC->PlayerInput->DebugExecBindings)TestCheck(TEXT("no_debug_function_key_collision"),B.Key!=EKeys::F1&&B.Key!=EKeys::F2&&B.Key!=EKeys::F3&&B.Key!=EKeys::F5&&B.Key!=EKeys::F9);
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftControl,IE_Pressed,1));
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::One,IE_Pressed,1));PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::One,IE_Released,0));
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftControl,IE_Released,0));SmokeAfter=Elapsed+.2f;SmokeStage=15;
    }
    else if(SmokeStage==15)
    {
        TestCheck(TEXT("batched_ctrl_group_store"),Groups[0].Num()==2&&Selected.Num()==2);Selected.Empty();
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::One,IE_Pressed,1));PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::One,IE_Released,0));SmokeAfter=Elapsed+.2f;SmokeStage=16;
    }
    else if(SmokeStage==16)
    {
        TestCheck(TEXT("batched_group_recall"),Selected.Contains(1)&&Selected.Contains(2));Selected={3};
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::RightControl,IE_Pressed,1));PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Two,IE_Pressed,1));PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Two,IE_Released,0));PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::RightControl,IE_Released,0));SmokeAfter=Elapsed+.2f;SmokeStage=17;
    }
    else if(SmokeStage==17)
    {
        TestCheck(TEXT("batched_right_ctrl_group_store"),Groups[1].Num()==1&&Groups[1][0]==3);Selected.Empty();PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Two,IE_Pressed,1));PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Two,IE_Released,0));SmokeAfter=Elapsed+.2f;SmokeStage=18;
    }
    else if(SmokeStage==18)
    {
        TestCheck(TEXT("right_ctrl_group_recall"),Selected.Contains(3));
        TestKey(EKeys::Zero);TestKey(EKeys::Q);TestCheck(TEXT("rotate_left_key"),FMath::IsNearlyEqual(Yaw,50.f));TestKey(EKeys::E);TestCheck(TEXT("rotate_right_key"),FMath::IsNearlyEqual(Yaw,65.f));
        SmokeHistory=Match()->GameState().CommandHistory().size();SmokeFocus=Focus;
        TestPointer=FVector2D(600,300);TestKey(EKeys::MiddleMouseButton,IE_Pressed,false,false,true);TestPointer+=FVector2D(300,80);TestKey(EKeys::MiddleMouseButton,IE_Released,false,false,true);
        TestCheck(TEXT("mouse_orbit_keeps_pivot_and_orders"),Focus.Equals(SmokeFocus)&&FMath::IsNearlyEqual(Yaw,-25.f)&&FMath::IsNearlyEqual(Pitch,79.f)&&Match()->GameState().CommandHistory().size()==SmokeHistory);
        SmokeAfter=Elapsed+.3f;SmokeStage=19;
    }
    else if(SmokeStage==19)
    {
        TestCheck(TEXT("actual_camera_rotated"),GetActorForwardVector().Equals(FRotator(-79,-25,0).Vector(),.001));
        ProjectEntity(1,TestPointer);TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);TestCheck(TEXT("rotated_camera_selection"),Selected.Contains(1));
        TestKey(EKeys::F2);TestCheck(TEXT("underground_preserves_rotation"),FMath::IsNearlyEqual(Yaw,-25.f));TestKey(EKeys::F3);TestCheck(TEXT("orbit_preserves_rotation"),FMath::IsNearlyEqual(Yaw,-25.f));TestKey(EKeys::F1);
        const FVector Pivot=Focus;RotateView(720,1000);TestCheck(TEXT("orbit_wrap_and_pitch_limit"),FMath::IsNearlyEqual(Yaw,-25.f)&&FMath::IsNearlyEqual(Pitch,85.f)&&Focus.Equals(Pivot));RotateView(0,-1000);TestCheck(TEXT("orbit_lower_pitch_limit"),FMath::IsNearlyEqual(Pitch,10.f));
        SmokeFocus=Focus;TestPointer=FVector2D(600,300);TestKey(EKeys::MiddleMouseButton);TestPointer+=FVector2D(80,40);TestKey(EKeys::MiddleMouseButton,IE_Released);
        TestCheck(TEXT("plain_middle_rotates"),Focus.Equals(SmokeFocus)&&FMath::IsNearlyEqual(Yaw,-49.f));TestKey(EKeys::Zero);SmokeAfter=Elapsed+.3f;SmokeStage=20;
    }
    else if(SmokeStage==20)
    {
        TestCheck(TEXT("reset_restores_camera_orientation"),FMath::IsNearlyEqual(GetActorRotation().Yaw,65.f)&&FMath::IsNearlyEqual(GetActorRotation().Pitch,-55.f)&&Focus.Equals(FVector(0,0,400),.1));
        SmokeFocus=Focus;auto* InputController=Cast<AGameMatchController>(PC);
        InputController->MouseEvents.Add({EKeys::MiddleMouseButton,IE_Pressed,FVector2D(600,300),false});InputController->MouseEvents.Add({EKeys::MiddleMouseButton,IE_Released,FVector2D(720,330),false});
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MiddleMouseButton,IE_Pressed,1));PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MiddleMouseButton,IE_Released,0));SmokeAfter=Elapsed+.3f;SmokeStage=21;
    }
    else if(SmokeStage==21)
    {
        TestCheck(TEXT("batched_middle_drag_event_positions"),Focus.Equals(SmokeFocus)&&FMath::IsNearlyEqual(Yaw,29.f)&&FMath::IsNearlyEqual(Pitch,64.f));

        Selected={1,2,3};TestPointer=AttackButtonRect().GetCenter();TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);TestCheck(TEXT("visible_attack_button_arms_target_click"),bAttackTargeting);ProjectEntity(4,TestPointer);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);const auto& TargetCommand=Match()->GameState().CommandHistory().back();TestCheck(TEXT("enemy_right_click_targets_selected_group"),TargetCommand.Action==Order::Target&&TargetCommand.Target==4&&Selected.Num()==3);
        Selected={1};FVector2D Friend;ProjectEntity(3,Friend);const auto* P=Match()->GameState().Positions().Find(3);IssueAt(Friend);const auto& C=Match()->GameState().CommandHistory().back();TestCheck(TEXT("friendly_click_does_not_move_to_origin"),C.Action==Order::MoveOnly&&C.X==P->X&&C.Y==P->Y);
        SmokeFocus=Focus;PC->ProjectWorldLocationToScreen(SmokeFocus,SmokeUnitStart);DirectionalPan(1,0,.1f);SmokeAfter=Elapsed+.4f;SmokeStage=22;
    }
    else if(SmokeStage==22)
    {
        FVector2D After;PC->ProjectWorldLocationToScreen(SmokeFocus,After);TestCheck(TEXT("rotated_pan_screen_direction"),After.X<SmokeUnitStart.X&&FMath::Abs(After.Y-SmokeUnitStart.Y)<1);
        Selected={1};FVector2D Q;ProjectEntity(1,Q);auto* InputController=Cast<AGameMatchController>(PC);InputController->MouseEvents.Add({EKeys::LeftMouseButton,IE_Pressed,Q,false,true});InputController->MouseEvents.Add({EKeys::LeftMouseButton,IE_Released,Q,false,false});PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton,IE_DoubleClick,1));PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton,IE_Released,0));SmokeAfter=Elapsed+.3f;SmokeStage=23;
    }
    else if(SmokeStage==23)
    {
        TestCheck(TEXT("double_click_selects_visible_same_type"),Selected.Contains(1)&&Selected.Contains(2)&&Selected.Contains(3)&&Selected.Num()==3);
        const FString Report=FString::Printf(TEXT("{\"passed\":%s,\"selection\":true,\"orders\":true,\"layers\":3,\"save_load\":true,\"batched_modifiers\":true,\"camera_rotation\":true,\"world_objects\":7,\"same_type_selection\":true,\"stop_button\":true,\"scope\":\"Packaged input handlers and PlayerController event-stack checks; OS mouse orbit delivery separate; native gameplay/art fidelity remains incomplete\"}"),bSmokePassed?TEXT("true"):TEXT("false"));
        bSmokePassed &= FFileHelper::SaveStringToFile(Report,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("rts-controls.json")));
        SmokeStage=24;FPlatformMisc::RequestExitWithStatus(false,bSmokePassed?0:1);
    }
}

void AGameMatchPawn::TestCombined()
{
    bTestPointer=true;const auto& S=Match()->GameState();const auto& B=S.Battle();
    auto Check=[&](bool V,const TCHAR* Name){bCombinedPassed&=V;UE_LOG(LogGameRTS,Display,TEXT("CombinedCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
    for(const auto& C:B.Cues){const auto& E=C.Event;if(E.Type==CombatSample::EventType::Shot){bSampleEnergy|=E.Damage==9;bSampleMissile|=E.Damage==18;}bSampleMelee|=E.Type==CombatSample::EventType::MeleeHit;}
    if(B.Enabled)for(uint32 Id:{1u,2u,3u,4u}){const auto* P=S.Positions().Find(Id);if(P&&!S.Navigation().Free(P->X,P->Y))bNavigationSafe=false;}
    if(Elapsed>150){Check(false,TEXT("combined_timeout"));CombinedStage=99;}
    if(Elapsed<CombinedAfter)return;
    if(CombinedStage==0&&Elapsed>4){Check(B.Enabled&&S.Navigation().Enabled(),TEXT("shared_battle_and_city_navigation"));Check(B.World.Fighters[0].Shots==0&&B.World.Fighters[1].Shots==0&&B.World.Fighters[2].Shots==0&&B.World.Fighters[3].Shots==0,TEXT("no_spontaneous_combat_before_order"));Capture(TEXT("combined_01_city"));Selected={1};ProjectEntity(4,TestPointer);TestKey(EKeys::B);TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);Check(!S.CommandHistory().empty()&&S.CommandHistory().back().Action==Order::Target&&S.CommandHistory().back().Target==4,TEXT("attack_key_click_issues_explicit_target"));CombinedStage=1;}
    else if(CombinedStage==1&&((BattleEffects&&BattleEffects->Hits>1&&bSampleEnergy&&bSampleMissile&&bSampleMelee)||Elapsed>45))
    {
        UE_LOG(LogGameRTS,Display,TEXT("CombinedCombatCounts shots=%d hits=%d energy=%d missile=%d melee=%d"),BattleEffects?BattleEffects->Shots:0,BattleEffects?BattleEffects->Hits:0,bSampleEnergy,bSampleMissile,bSampleMelee);
        Check(BattleEffects&&BattleEffects->Shots>3&&BattleEffects->Hits>1&&bSampleEnergy&&bSampleMissile,TEXT("real_projectiles_two_weapons_and_impacts"));Check(bSampleMelee,TEXT("autonomous_melee"));Capture(TEXT("combined_02_combat"));Selected={1};TestKey(EKeys::R);CombinedAfter=Elapsed+.5f;CombinedStage=2;
    }
    else if(CombinedStage==2){TestKey(EKeys::P);TestKey(EKeys::G);CombinedAfter=Elapsed+1.3f;CombinedStage=3;}
    else if(CombinedStage==3){Check(S.IsPaused()&&Models[1]->IsExploded()&&Models[1]->ExplodedPoseValid(),TEXT("assembly_inspection_pauses_shared_match"));Capture(TEXT("combined_03_assembly"));CombinedAfter=Elapsed+.3f;CombinedStage=30;}
    else if(CombinedStage==30){TestKey(EKeys::G);TestKey(EKeys::X);CombinedAfter=Elapsed+.7f;CombinedStage=4;}
    else if(CombinedStage==4){Check((S.Find(1)->Detached&1)&&(S.BaseState().Enabled||Models[1]->PartPhysics(CombatSample::Part::RightArm)),TEXT("right_arm_real_physics"));TestKey(EKeys::Z);CombinedAfter=Elapsed+.5f;CombinedStage=5;}
    else if(CombinedStage==5){Check((S.Find(1)->Detached&2)&&(S.BaseState().Enabled||Models[1]->PartPhysics(CombatSample::Part::LeftArm)),TEXT("left_arm_real_physics"));TestKey(EKeys::C);CombinedAfter=Elapsed+.7f;CombinedStage=6;}
    else if(CombinedStage==6)
    {
        Check((S.Find(1)->Detached&4)&&(S.BaseState().Enabled||Models[1]->PartPhysics(CombatSample::Part::Legs)),TEXT("whole_legs_and_torso_physics"));
        Check(Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(0),0,1,Order::Move,1000,1000,0})==FatigueMatch::Result::InvalidOrder,TEXT("legless_move_rejected"));Capture(TEXT("combined_04_severed"));CombinedAfter=Elapsed+.3f;CombinedStage=60;
    }
    else if(CombinedStage==60){TestKey(EKeys::R);CombinedAfter=Elapsed+.5f;CombinedStage=7;
    }
    else if(CombinedStage==7)
    {
        Check(S.Find(1)->Detached==0&&Models[1]->RestPoseValid(),TEXT("restart_restores_mech"));TestKey(EKeys::P);Selected={2};const auto* P=S.Positions().Find(2);bool Found=false;
        for(int Y=-18;Y<=18&&!Found;Y+=2)for(int X=-18;X<=18&&!Found;X+=2){NavPoint Goal{P->X+X*300,P->Y+Y*300};if(!S.Navigation().Free(Goal.X,Goal.Y)||S.Navigation().Clear({P->X,P->Y},Goal))continue;const auto Path=S.Navigation().Inflated(140).Path({P->X,P->Y},Goal);if(Path.size()>=2&&Path.size()<70&&Path.back().X==Goal.X&&Path.back().Y==Goal.Y){CombinedGoal=FVector(Goal.X,Goal.Y,0);Found=true;}}
        Check(Found,TEXT("reachable_route_around_actual_city_obstacle"));
        if(Found)Check(Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(0),0,2,Order::Move,int32(CombinedGoal.X),int32(CombinedGoal.Y),0})==FatigueMatch::Result::Accepted,TEXT("path_order_accepted"));
        bShowNavigation=true;CombinedAfter=Elapsed+.5f;CombinedStage=8;
    }
    else if(CombinedStage==8){Check(!S.Find(2)->Route.empty(),TEXT("authoritative_waypoints_present"));Capture(TEXT("combined_05_route"));TestKey(EKeys::SpaceBar);CombinedSavedHash=S.Hash();CombinedSavedTick=S.Tick();TestKey(EKeys::F5);CombinedAfter=Elapsed+.5f;CombinedStage=9;}
    else if(CombinedStage==9){Check(S.IsPaused()&&S.Tick()==CombinedSavedTick,TEXT("pause_stops_combat_and_navigation_clock"));TestKey(EKeys::SpaceBar);CombinedAfter=Elapsed+1;CombinedStage=10;}
    else if(CombinedStage==10){TestKey(EKeys::F9);Check(Match()->GameState().Hash()==CombinedSavedHash,TEXT("save_load_restores_routes_parts_projectiles_and_economy"));TestKey(EKeys::SpaceBar);TestKey(EKeys::F2);CombinedAfter=Elapsed+.5f;CombinedStage=11;}
    else if(CombinedStage==11){Check(S.Tick()>CombinedSavedTick&&S.Battle().World.Tick>0,TEXT("combat_advances_offscreen"));TestKey(EKeys::F1);CombinedAfter=Elapsed+2;CombinedStage=12;}
    else if(CombinedStage==12&&(FVector::Dist2D(FVector(S.Positions().Find(2)->X,S.Positions().Find(2)->Y,0),CombinedGoal)<60||Elapsed>145))
    {
        Check(FVector::Dist2D(FVector(S.Positions().Find(2)->X,S.Positions().Find(2)->Y,0),CombinedGoal)<60,TEXT("actual_city_destination_reached"));
        Check(bNavigationSafe,TEXT("ground_units_never_enter_static_blocked_cells"));Check(Match()->CheckGameReplay(),TEXT("combined_authoritative_replay"));
        const FString Report=FString::Printf(TEXT("{\"passed\":%s,\"shared_clock\":true,\"sample_combat\":true,\"parts_physics\":true,\"navigation\":true,\"save_load\":true,\"scope\":\"Combined development fixture with provisional combat and grid navigation; not native parity, final catalogs or multiplayer qualification\"}"),bCombinedPassed?TEXT("true"):TEXT("false"));
        bCombinedPassed&=FFileHelper::SaveStringToFile(Report,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("combined-demo.json")));CombinedStage=100;FPlatformMisc::RequestExitWithStatus(false,bCombinedPassed?0:1);
    }
    if(CombinedStage==99){FFileHelper::SaveStringToFile(TEXT("{\"passed\":false,\"reason\":\"timeout\"}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("combined-demo.json")));CombinedStage=100;FPlatformMisc::RequestExitWithStatus(false,1);}
}

// One end-of-phase runtime sequence for the complete implemented world slice.
void AGameMatchPawn::TestLayerWorld()
{
    bTestPointer=true;const auto& S=Match()->GameState();const auto& W=S.TerrainState();
    auto Check=[&](bool V,const TCHAR* Name){bWorldPassed&=V;UE_LOG(LogGameRTS,Display,TEXT("LayerWorldCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
    auto Command=[&](uint32 Id,Order Action,int X=0,int Y=0,uint32 Target=0){return Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(0),0,Id,Action,X,Y,Target})==FatigueMatch::Result::Accepted;};
    if(Elapsed>160&&WorldStage<99){Check(false,TEXT("world_timeout"));WorldStage=99;}
    if(Elapsed<WorldAfter)return;
    auto* PC=Cast<APlayerController>(GetController());if(!PC)return;
    if(WorldStage==0&&Elapsed>4){Check(W.Enabled&&W.Valid()&&S.Objects().size()==12,TEXT("three_layer_world_ready"));for(uint32 Id=1;Id<=12;++Id)Check(HasWorldGeometry(Id),TEXT("world_entity_mesh_loaded"));SetLayer(1);Selected={8};WorldDigGoal=FVector(2200,2200,400);WorldDigBefore=W.Excavations;WorldAfter=Elapsed+.5f;WorldStage=1;}
    else if(WorldStage==1){PC->ProjectWorldLocationToScreen(WorldDigGoal,TestPointer);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(!S.CommandHistory().empty()&&S.CommandHistory().back().Action==Order::Dig,TEXT("context_click_orders_excavation"));Check(Command(5,Order::Move,4000,-3000),TEXT("underground_vehicle_move"));Check(Command(6,Order::Travel,0),TEXT("aircraft_descend_order"));WorldAfter=Elapsed+.5f;WorldStage=2;}
    else if(WorldStage==2){Check(!W.Work.empty(),TEXT("jobs_share_clock"));TestKey(EKeys::SpaceBar);WorldSavedHash=S.Hash();TestKey(EKeys::F5);TestKey(EKeys::SpaceBar);WorldAfter=Elapsed+.5f;WorldStage=3;}
    else if(WorldStage==3){TestKey(EKeys::F9);Check(S.Hash()==WorldSavedHash,TEXT("save_restores_terrain_and_pending_journeys"));TestKey(EKeys::SpaceBar);SetLayer(2);WorldStage=4;}
    else if(WorldStage==4&&W.At(FatigueMatch::Layer::Underground,2200,2200)==Ground::Open){Check(W.Excavations>WorldDigBefore&&S.Positions().Find(6)->Battlefield==FatigueMatch::Layer::Surface,TEXT("offscreen_excavation_and_flight_complete"));Check(S.Positions().Find(5)->X>1000,TEXT("offscreen_ground_motion"));SetLayer(1);Focus=WorldDigGoal;WorldAfter=Elapsed+.3f;WorldStage=40;}
    else if(WorldStage==40){Capture(TEXT("world_01_excavated"));Check(Command(5,Order::Travel,0,0,2),TEXT("elevator_ascent_order"));Check(Command(1,Order::Travel,0,0,3),TEXT("outpost_launch_order"));Check(!Command(2,Order::Travel,0,0,1),TEXT("combot_underground_rejected"));WorldStage=5;}
    else if(WorldStage==5&&S.Positions().Find(5)->Battlefield==FatigueMatch::Layer::Surface&&S.Positions().Find(1)->Battlefield==FatigueMatch::Layer::Orbit){Check(W.Transfers>=3,TEXT("elevator_flight_and_launch_completed"));Check(!Command(1,Order::Target,0,0,4),TEXT("cross_layer_sample_attack_rejected"));SetLayer(2);Focus=FVector(-6000,6000,400);WorldAfter=Elapsed+.3f;WorldStage=50;}
    else if(WorldStage==50){Capture(TEXT("world_02_orbit"));Check(Command(12,Order::PassageMode,2)&&Command(11,Order::PassageMode,2),TEXT("teleport_mode_order"));WorldAfter=Elapsed+.2f;WorldStage=6;}
    else if(WorldStage==6){Check(Command(1,Order::Travel,0,0,4),TEXT("teleport_return_order"));WorldAfter=Elapsed+.5f;WorldStage=7;}
    else if(WorldStage==7&&S.Positions().Find(1)->Battlefield==FatigueMatch::Layer::Surface){Check(W.Transfers>=4,TEXT("teleport_return_completed"));SetLayer(0);Focus=FVector(-6000,6000,400);WorldAfter=Elapsed+.3f;WorldStage=70;}
    else if(WorldStage==70){Capture(TEXT("world_03_surface"));WorldAfter=Elapsed+1.f;WorldStage=8;}
    else if(WorldStage==8){Check(Match()->CheckGameReplay(),TEXT("world_commands_terrain_and_transfer_replay"));const FString Report=FString::Printf(TEXT("{\"passed\":%s,\"three_layer_map\":true,\"excavation\":true,\"per_layer_navigation\":true,\"aircraft_transfer\":true,\"elevators\":true,\"outposts\":true,\"save_replay\":true,\"scope\":\"Implemented development world mechanics; native numeric/layout/source parity remains unverified\"}"),bWorldPassed?TEXT("true"):TEXT("false"));FFileHelper::SaveStringToFile(Report,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("layer-world.json")));WorldStage=100;FPlatformMisc::RequestExitWithStatus(false,bWorldPassed?0:1);}
    if(WorldStage==99){FFileHelper::SaveStringToFile(TEXT("{\"passed\":false,\"reason\":\"timeout\"}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("layer-world.json")));WorldStage=100;FPlatformMisc::RequestExitWithStatus(false,1);}
}

void AGameMatchPawn::TestBuilding(){bTestPointer=true;const auto& S=Match()->GameState();auto Check=[&](bool V,const TCHAR* N){bBuildPassed&=V;UE_LOG(LogGameRTS,Display,TEXT("BuildingCheck %s %s"),N,V?TEXT("PASS"):TEXT("FAIL"));};if(Elapsed>260&&BuildStage<99)BuildStage=99;if(Elapsed<BuildAfter)return;auto* PC=Cast<APlayerController>(GetController());if(!PC)return;
 if(BuildStage==0&&Elapsed>4){int W=0,H=0;PC->GetViewportSize(W,H);Check(W==1920&&H==1080,TEXT("building_test_1080p_viewport"));const bool Perf=bPerformance;TestKey(EKeys::F);Check(bPerformance!=Perf,TEXT("compact_performance_panel_toggle"));TestKey(EKeys::F);Check(S.Objects().size()==14&&HasWorldGeometry(13)&&HasWorldGeometry(14),TEXT("surface_builder_ready"));Selected={13};const auto* B=S.Positions().Find(13);bool Found=false;for(int Y=-6;Y<=6&&!Found;++Y)for(int X=-6;X<=6&&!Found;++X){const int GX=B->X+X*300,GY=B->Y+Y*300;FVector2D Q;if(std::hypot(double(GX-B->X),double(GY-B->Y))<1200||!S.CanPlace(13,SymbolId("CCryoFarm"),GX,GY)||!PC->ProjectWorldLocationToScreen(FVector(GX,GY,0),Q)||OpaqueUI(Q)||Q.X<40||Q.Y<330)continue;BuildGoal=FVector(GX,GY,0);Found=true;}Check(Found,TEXT("legal_visible_build_site"));TestPointer=BuildButtonRect().GetCenter();TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);Check(bPlacing,TEXT("build_button_arms_placement"));BuildAfter=Elapsed+.3f;BuildStage=1;}
 else if(BuildStage==1){PC->ProjectWorldLocationToScreen(BuildGoal,TestPointer);TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);Check(!bPlacing&&!S.CommandHistory().empty()&&S.CommandHistory().back().Action==Order::Build,TEXT("placement_click_submits_build"));BuildAfter=Elapsed+.5f;BuildStage=2;}
 else if(BuildStage==2){BuildSite=15;const auto* O=S.Find(BuildSite);Check(O&&O->ConstructionBuilder==13&&O->Native.IsUnderConstruction()&&HasWorldGeometry(BuildSite),TEXT("authoritative_site_has_geometry"));Focus=BuildGoal+FVector(0,0,400);TargetDistance=6000;BuildAfter=Elapsed+.3f;BuildStage=20;}
 else if(BuildStage==20){Capture(TEXT("building_01_site"));TestKey(EKeys::SpaceBar);BuildSavedHash=S.Hash();TestKey(EKeys::F5);BuildAfter=Elapsed+.3f;BuildStage=3;}
 else if(BuildStage==3){TestKey(EKeys::F9);Check(S.Hash()==BuildSavedHash,TEXT("construction_save_load"));TestKey(EKeys::SpaceBar);BuildStage=4;}
 else if(BuildStage==4&&S.Find(BuildSite)&&S.Find(BuildSite)->Native.IsUnderConstruction()&&BuildConstructionIndex<3&&S.Find(BuildSite)->Native.ConstructionPercentage()>=25.f*(BuildConstructionIndex+1)){++BuildConstructionIndex;int Visible=0;for(auto* Piece:DestructionBodies(BuildSite))Visible+=!Piece->IsHidden();Check(WorldObjects[BuildSite]->IsHidden()&&Visible>0&&Visible<9,TEXT("construction_uses_partial_component_assembly"));Capture(*FString::Printf(TEXT("building_build_%d"),BuildConstructionIndex*25));}
 else if(BuildStage==4&&S.Find(BuildSite)&&!S.Find(BuildSite)->Native.IsUnderConstruction()){Check(S.Find(BuildSite)->Native.ConstructionPercentage()>=100,TEXT("native_construction_completes"));Check(Match()->CheckGameReplay(),TEXT("placement_builder_payment_replay"));Selected={BuildSite};BuildAfter=Elapsed+.3f;BuildStage=40;}
 else if(BuildStage==40){Capture(TEXT("building_02_complete"));BuildAfter=Elapsed+.5f;BuildStage=41;}
 else if(BuildStage==41){TestKey(EKeys::Delete);BuildAfter=Elapsed+1;BuildStage=42;}
 else if(BuildStage==42){const auto Bodies=DestructionBodies(BuildSite);bool Moving=false,Simulating=Bodies.Num()==9;for(auto* Body:Bodies){Moving|=FVector::Dist(Body->GetActorLocation(),RuinRest.FindRef(Body))>10;Simulating&=Body->GetStaticMeshComponent()->IsSimulatingPhysics();}Check(S.IsDead(BuildSite)&&Simulating&&Moving&&WorldObjects[BuildSite]->IsHidden(),TEXT("owned_building_breaks_into_nine_physical_components"));if(Bodies.IsEmpty()){BuildStage=99;return;}TestKey(EKeys::SpaceBar);BuildRuinPose=Bodies[0]->GetActorTransform();BuildAfter=Elapsed+.3f;BuildStage=43;}
 else if(BuildStage==43){auto* Body=DestructionBodies(BuildSite)[0];Check(!Body->GetStaticMeshComponent()->IsSimulatingPhysics()&&FVector::Dist(Body->GetActorLocation(),BuildRuinPose.GetLocation())<.1f,TEXT("pause_freezes_building_physics"));TestKey(EKeys::SpaceBar);BuildAfter=Elapsed+.4f;BuildStage=44;}
 else if(BuildStage==44){Capture(TEXT("building_03_demolition"));BuildAfter=Elapsed+1.3f;BuildStage=49;}
 else if(BuildStage==49){bool Settled=true;for(auto* Body:DestructionBodies(BuildSite)){auto* Mesh=Body->GetStaticMeshComponent();Settled&=!Mesh->IsSimulatingPhysics()&&Mesh->GetCollisionEnabled()==ECollisionEnabled::NoCollision;}Check(Settled,TEXT("ruins_settle_and_release_footprint"));const auto* E=S.Positions().Find(14);Focus=FVector(E->X,E->Y,400);BuildAfter=Elapsed+.4f;BuildStage=50;}
 else if(BuildStage==50){Check(S.Find(14)->Native.HealthState().Health==1400,TEXT("enemy_structure_idle_until_player_order"));Selected={1,2,3};TestKey(EKeys::F7);ProjectEntity(14,TestPointer);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Target&&S.CommandHistory().back().Target==14,TEXT("group_right_click_enemy_structure"));BuildStage=51;}
 else if(BuildStage==51&&S.Find(14)->Native.HealthState().Health<1400){Check(!S.IsDead(14),TEXT("projectiles_damage_building_incrementally"));Capture(TEXT("building_04_attack"));BuildStage=52;}
 else if(BuildStage==52&&!S.IsDead(14)&&BuildDamageIndex<3&&S.Find(14)->Native.HealthState().Health<=1400.f*(.75f-.25f*BuildDamageIndex)){const int Stage=++BuildDamageIndex;int Detached=0,Attached=0;for(int I=0;I<DestructionBodies(14).Num();++I){auto* Piece=DestructionBodies(14)[I];if(PieceBreakAt.Contains(Piece))++Detached;else {++Attached;Check(!Piece->GetStaticMeshComponent()->IsSimulatingPhysics(),TEXT("attached_damage_components_remain_fixed"));}}Check(DamageStages.FindRef(14)==Stage&&Detached==(Stage==1?2:Stage==2?4:7)&&Attached==9-Detached,TEXT("quarter_damage_has_distinct_component_loss"));BuildAfter=Elapsed+.8f;BuildStage=59;}
 else if(BuildStage==59){TestKey(EKeys::SpaceBar);BuildAfter=Elapsed+.3f;BuildStage=60;}
 else if(BuildStage==60){Capture(*FString::Printf(TEXT("building_damage_%d"),BuildDamageIndex*25));BuildAfter=Elapsed+.3f;BuildStage=61;}
 else if(BuildStage==61){TestKey(EKeys::SpaceBar);BuildStage=52;}
 else if(BuildStage==52&&S.IsDead(14)){Check(BuildDamageIndex==3,TEXT("all_three_damage_milestones_captured"));bool Broken=DestructionBodies(14).Num()==9;for(auto* Piece:DestructionBodies(14))Broken&=Piece->GetStaticMeshComponent()->IsSimulatingPhysics();Check(Broken&&WorldObjects[14]->IsHidden(),TEXT("enemy_structure_breaks_into_nine_physical_components"));for(uint32 Id:{1u,2u,3u})Check(S.Find(Id)->Target==0,TEXT("no_new_target_after_destruction"));Check(Match()->CheckGameReplay(),TEXT("structure_combat_and_demolition_replay"));BuildAfter=Elapsed+.6f;BuildStage=53;}
 else if(BuildStage==53){Capture(TEXT("building_05_destroyed"));BuildAfter=Elapsed+10;BuildStage=54;}
 else if(BuildStage==54){bool Fading=true;for(auto* Piece:DestructionBodies(14)){auto* MID=Cast<UMaterialInstanceDynamic>(Piece->GetStaticMeshComponent()->GetMaterial(0));Fading&=MID&&MID->K2_GetScalarParameterValue(TEXT("RuinOpacity"))>0&&MID->K2_GetScalarParameterValue(TEXT("RuinOpacity"))<1;}Check(Fading,TEXT("charred_rubble_material_fades"));Capture(TEXT("building_06_fading"));BuildAfter=Elapsed+5;BuildStage=55;}
 else if(BuildStage==55){Check(!RuinPieces.Contains(14)&&WorldObjects[14]->IsHidden()&&!WorldObjects[14]->GetActorEnableCollision(),TEXT("destroyed_building_cleared_without_respawn"));Capture(TEXT("building_07_cleared"));BuildAfter=Elapsed+.3f;BuildStage=5;}
 else if(BuildStage==5){const FString R=FString::Printf(TEXT("{\"passed\":%s,\"placement\":true,\"builder_construction\":true,\"demolition\":true,\"enemy_building_combat\":true,\"damage_stages_25_50_75\":true,\"construction_phases\":true,\"ruin_fade_cleanup\":true,\"performance_panel\":true,\"viewport_width\":1920,\"viewport_height\":1080,\"save_replay\":true,\"scope\":\"Placement and explicit building attacks/demolition; weapon balance, full fracture, refunds and native parity remain unfinished\"}"),bBuildPassed?TEXT("true"):TEXT("false"));const bool Saved=FFileHelper::SaveStringToFile(R,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("building.json")));BuildStage=100;FPlatformMisc::RequestExitWithStatus(false,bBuildPassed&&Saved?0:1);}
 if(BuildStage==99){FFileHelper::SaveStringToFile(TEXT("{\"passed\":false,\"reason\":\"timeout\"}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("building.json")));BuildStage=100;FPlatformMisc::RequestExitWithStatus(false,1);}
}

void AGameMatchPawn::TestBaseSystems(){bTestPointer=true;const auto& S=Match()->GameState();auto* PC=Cast<APlayerController>(GetController());auto Check=[&](bool V,const TCHAR* N){bBasePassed&=V;UE_LOG(LogGameRTS,Display,TEXT("BaseCheck %s %s"),N,V?TEXT("PASS"):TEXT("FAIL"));};if(!PC||Elapsed<BaseAfter)return;
 if(BaseStage==0&&Elapsed>4){Check(S.BaseState().Enabled,TEXT("base_systems_enabled_in_real_match"));for(const auto& E:S.Objects())if(E.second.Native.NativeType()==SymbolId("CVehicleFactory")&&E.second.Native.Owner()==0)BaseFactory=E.first;Check(BaseFactory!=0,TEXT("test_only_seeded_factory_ready"));if(!S.BaseState().Enabled||!BaseFactory||!S.Find(13)){FFileHelper::SaveStringToFile(TEXT("{\"passed\":false,\"reason\":\"fixture_initialization\"}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("base-economy.json")));FPlatformMisc::RequestExitWithStatus(false,1);return;}Selected={13};const auto* B=S.Positions().Find(13);bool Found=false;for(int Y=-5;Y<=5&&!Found;++Y)for(int X=-5;X<=5&&!Found;++X){const int GX=B->X+X*300,GY=B->Y+Y*300;FVector2D P;if(std::hypot(double(GX-B->X),double(GY-B->Y))<1100||!S.CanPlace(13,SymbolId("CEnergyBank"),GX,GY)||!PC->ProjectWorldLocationToScreen(FVector(GX,GY,0),P)||OpaqueUI(P)||P.X<40||P.Y<330)continue;BuildGoal=FVector(GX,GY,0);Found=true;}Check(Found&&BaseButtons().Num()>=6,TEXT("player_build_choices_and_legal_site"));TestPointer=BaseButtonRect(1).GetCenter();TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);Check(bPlacing&&PlacementType==SymbolId("CEnergyBank"),TEXT("bank_button_selects_actual_build_type"));BaseAfter=Elapsed+.3f;BaseStage=1;}
 else if(BaseStage==1){BaseSite=S.Objects().rbegin()->first+1;PC->ProjectWorldLocationToScreen(BuildGoal,TestPointer);TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);Check(!bPlacing&&S.CommandHistory().back().Action==Order::Build,TEXT("site_click_orders_native_bank"));Focus=BuildGoal+FVector(0,0,400);TargetDistance=6000;BaseStage=2;}
 else if(BaseStage==2&&S.Find(BaseSite)&&S.Find(BaseSite)->Native.ConstructionPercentage()>0){Check(S.Find(BaseSite)->Native.NativeType()==SymbolId("CEnergyBank")&&HasWorldGeometry(BaseSite),TEXT("authoritative_bank_constructs_with_model"));Selected={BaseSite};TestKey(EKeys::SpaceBar);BaseAfter=Elapsed+.25f;BaseStage=3;}
 else if(BaseStage==3){Capture(TEXT("base_01_construction"));BaseMoney=S.Economy(0).Metajoules();TestPointer=BaseButtonRect(0).GetCenter();TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Cancel,TEXT("site_cancel_button_dispatches_order"));TestKey(EKeys::SpaceBar);BaseAfter=Elapsed+.4f;BaseStage=4;}
 else if(BaseStage==4){Check(S.IsDead(BaseSite)&&S.Economy(0).Metajoules()>=BaseMoney&&S.Find(13)->Target==0,TEXT("cancel_refunds_and_releases_builder"));const auto& D=S.BaseState().Deposits[0];Focus=FVector(D.X,D.Y,400);Selected={13};BaseAfter=Elapsed+.4f;BaseStage=5;}
 else if(BaseStage==5){const auto& D=S.BaseState().Deposits[0];PC->ProjectWorldLocationToScreen(FVector(D.X,D.Y,0),TestPointer);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Harvest,TEXT("player_rmb_lava_orders_harvest"));BaseStage=6;}
 else if(BaseStage==6&&S.BaseState().Deposits[0].Stock<S.BaseState().Deposits[0].Capacity-2){Capture(TEXT("base_02_harvest"));const auto* P=S.Positions().Find(BaseFactory);Focus=FVector(P->X,P->Y,400);Selected={BaseFactory};Yaw=245;Pitch=65;TargetDistance=8500;BaseAfter=Elapsed+.4f;BaseStage=7;}
 else if(BaseStage==7){const auto Buttons=BaseButtons();Check(Buttons.Num()>=5&&Buttons[1].Type==SymbolId("CDrillTruck"),TEXT("factory_has_drill_production_command"));TestPointer=BaseButtonRect(1).GetCenter();TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);Check(S.CommandHistory().back().Target==SymbolId("CDrillTruck"),TEXT("drill_button_dispatches_native_type"));BaseAfter=Elapsed+.15f;BaseStage=70;}
 else if(BaseStage==70){TestPointer=BaseButtonRect(1).GetCenter();TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Queue&&S.CommandHistory().back().X==-1&&S.CommandHistory().back().Target==SymbolId("CDrillTruck"),TEXT("right_click_cancels_that_queue_type"));TestPointer=BaseButtonRect(0).GetCenter();TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Queue,TEXT("factory_button_queues_truck"));TestKey(EKeys::L);const auto* P=S.Positions().Find(BaseFactory);const auto Goal=S.Navigation().Nearest({P->X+1600,P->Y+1600});PC->ProjectWorldLocationToScreen(FVector(Goal.X,Goal.Y,0),TestPointer);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Rally,TEXT("player_rally_destination_order"));BaseAfter=Elapsed+.5f;BaseStage=8;}
 else if(BaseStage==8){const auto F=S.BaseState().Factories.find(BaseFactory);Check(F!=S.BaseState().Factories.end()&&F->second.Queue.size()==1&&F->second.Progress>0,TEXT("live_factory_queue_pays_and_advances"));Capture(TEXT("base_03_factory_queue"));BaseCount=S.Objects().size();BaseStage=9;}
 else if(BaseStage==9&&S.Objects().size()>BaseCount){const auto Id=S.Objects().rbegin()->first;Check(S.Find(Id)->Native.NativeType()==SymbolId("CHoverTruck")&&S.Find(Id)->UserMove&&HasWorldGeometry(Id),TEXT("factory_produces_rendered_commandable_truck"));Selected={Id};Capture(TEXT("base_04_produced"));TestKey(EKeys::SpaceBar);BuildSavedHash=S.Hash();TestKey(EKeys::F5);BaseAfter=Elapsed+.3f;BaseStage=10;}
 else if(BaseStage==10){TestKey(EKeys::F9);Check(S.Hash()==BuildSavedHash&&Match()->CheckGameReplay(),TEXT("base_jobs_queue_economy_save_and_replay"));BaseAfter=Elapsed+.3f;BaseStage=11;}
 else if(BaseStage==11){for(const auto& E:S.Objects())if(E.second.Native.Owner()==0){if(E.second.Native.NativeType()==SymbolId("CAircraftHanger"))BaseHangar=E.first;if(E.second.Native.NativeType()==SymbolId("CHoverJet"))BaseJet=E.first;}Check(BaseHangar&&BaseJet,TEXT("test_only_hangar_and_damaged_aircraft_present"));const auto* P=S.Positions().Find(BaseHangar);Focus=FVector(P->X,P->Y,400);Selected={BaseJet};TargetDistance=6500;TestKey(EKeys::SpaceBar);BaseAfter=Elapsed+.4f;BaseStage=12;}
 else if(BaseStage==12){const auto* P=S.Positions().Find(BaseHangar);PC->ProjectWorldLocationToScreen(FVector(P->X,P->Y,250),TestPointer);BaseMoney=S.Find(BaseJet)->Native.HealthState().Health;TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Repair&&S.CommandHistory().back().Target==BaseHangar,TEXT("aircraft_rmb_hangar_orders_repair"));BaseStage=13;}
 else if(BaseStage==13&&S.Find(BaseJet)->Native.HealthState().Health>BaseMoney){Check(S.BaseState().Jobs.count(BaseJet)>0,TEXT("ordered_hangar_repair_changes_actual_hp"));Capture(TEXT("base_05_hangar_repair"));BaseCount=S.Tick();TestKey(EKeys::T);Check(S.CommandHistory().back().Action==Order::Stop&&S.CommandHistory().back().Entity==BaseJet,TEXT("stop_button_dispatches_aircraft_stop"));BaseAfter=Elapsed+.2f;BaseStage=14;}
 else if(BaseStage==14&&S.Tick()>BaseCount){Check(!S.BaseState().Jobs.count(BaseJet)&&!S.BaseState().RepairDebt.count(BaseJet),TEXT("stop_cancels_hangar_repair"));Selected={BaseHangar};Check(BaseButtons().Num()>=4&&BaseButtons()[0].Type==SymbolId("CHoverJet"),TEXT("hangar_has_aircraft_queue_command"));BaseStage=15;}
 else if((BaseStage==15&&Elapsed>BaseAfter)||Elapsed>85){const bool Passed=bBasePassed&&BaseStage==15;FFileHelper::SaveStringToFile(Passed?TEXT("{\"passed\":true,\"build_menu_placement_cancel\":true,\"explicit_harvest\":true,\"factory_queue_spawn_rally\":true,\"drill_queue_ui\":true,\"hangar_repair_ui\":true,\"save_replay\":true}"):TEXT("{\"passed\":false}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("base-economy.json")));FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);}}

void AGameMatchPawn::TestWorkshop(){bTestPointer=true;const auto& S=Match()->GameState();auto* PC=Cast<APlayerController>(GetController());auto Check=[&](bool V,const TCHAR* N){bWorkshopPassed&=V;UE_LOG(LogGameRTS,Display,TEXT("WorkshopCheck %s %s"),N,V?TEXT("PASS"):TEXT("FAIL"));};if(!PC||Elapsed<WorkshopAfter)return;auto Click=[&](uint8 Action,uint32 Type){const auto Buttons=BaseButtons();for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Action==Action&&Buttons[I].Type==Type){TestPointer=BaseButtonRect(I).GetCenter();TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);return true;}return false;};const auto Arm=SymbolId("CBasicHandArm"),Advanced=SymbolId("CEnergyBlasterArm");
 if(WorkshopStage==0&&Elapsed>4){for(const auto& P:S.Objects()){if(P.second.Native.NativeType()==SymbolId("CRobotPartFactory"))WorkshopFactory=P.first;if(P.second.Native.NativeType()==SymbolId("CRobotAssemblyBay"))WorkshopBay=P.first;if(P.second.Native.NativeType()==SymbolId("CResearchFacility"))WorkshopResearch=P.first;}if(!WorkshopFactory||!WorkshopBay||!WorkshopResearch){Check(false,TEXT("fixture_initialization"));WorkshopStage=99;}else {Selected={WorkshopFactory};const auto* P=S.Positions().Find(WorkshopFactory);Focus=FVector(P->X+1000,P->Y+300,400);Yaw=245;Pitch=65;TargetDistance=9500;WorkshopAfter=Elapsed+.3f;WorkshopStage=1;}}
 else if(WorkshopStage==1){Check(S.PartsState().Parts.size()==1&&S.PartsState().Factories.empty(),TEXT("no_automatic_manufacture"));Check(Click(8,Arm),TEXT("part_factory_queue_button"));Check(S.CommandHistory().back().Action==Order::PartQueue,TEXT("actual_part_order_dispatched"));WorkshopStage=2;}
 else if(WorkshopStage==2&&S.PartsState().Parts.size()>1){for(const auto& P:S.PartsState().Parts)if(P.second.Part.Type==Arm&&P.second.Owner==0)WorkshopPart=P.first;Check(WorkshopPart&&CargoActors.Contains(WorkshopPart)&&CargoActors[WorkshopPart].IsValid(),TEXT("manufacture_creates_rendered_physical_component"));Capture(TEXT("workshop_01_manufactured"));Selected={13};const auto* P=S.PartsState().Find(WorkshopPart);PC->ProjectWorldLocationToScreen(FVector(P->X,P->Y,120),TestPointer);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Pickup,TEXT("rmb_loose_part_orders_pickup"));WorkshopStage=3;}
 else if(WorkshopStage==3&&S.PartsState().Cargo(13)){Check(S.PartsState().Cargo(13)->Id==WorkshopPart,TEXT("truck_carries_chosen_part"));Capture(TEXT("workshop_02_carried"));const auto* P=S.Positions().Find(WorkshopBay);PC->ProjectWorldLocationToScreen(FVector(P->X,P->Y,250),TestPointer);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Deliver,TEXT("rmb_bay_orders_delivery"));WorkshopStage=4;}
 else if(WorkshopStage==4&&S.PartsState().Find(WorkshopPart)->Bay==WorkshopBay){Check(!S.PartsState().Cargo(13),TEXT("bay_stores_delivered_component"));const auto& P=S.PartsState().Parts.at(1);PC->ProjectWorldLocationToScreen(FVector(P.X,P.Y,120),TestPointer);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Pickup,TEXT("foreign_sample_pickup_command"));WorkshopStage=5;}
 else if(WorkshopStage==5&&S.PartsState().Cargo(13)){const auto* P=S.Positions().Find(WorkshopBay);PC->ProjectWorldLocationToScreen(FVector(P->X,P->Y,250),TestPointer);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);WorkshopStage=6;}
 else if(WorkshopStage==6&&S.PartsState().Parts.at(1).Bay==WorkshopBay){Selected={WorkshopResearch};Check(Click(10,Advanced),TEXT("delivered_foreign_part_becomes_research_button"));WorkshopAfter=Elapsed+.5f;WorkshopStage=7;}
 else if(WorkshopStage==7){Check(S.PartsState().Research.count(WorkshopResearch)&&S.PartsState().Research.at(WorkshopResearch).Progress>0,TEXT("selected_research_has_real_progress"));Capture(TEXT("workshop_03_research"));WorkshopStage=8;}
 else if(WorkshopStage==8&&S.PartsState().Knows(0,0,{Advanced,1})){Selected={WorkshopFactory};Check(Click(8,Advanced),TEXT("researched_part_now_has_production_button"));WorkshopStage=9;}
 else if(WorkshopStage==9&&S.PartsState().Parts.size()>2){Check(S.PartsState().Parts.rbegin()->second.Part==Workshop::Recipe{Advanced,1},TEXT("researched_native_variant_is_manufactured"));Capture(TEXT("workshop_04_reproduced"));WorkshopAfter=Elapsed+.3f;WorkshopStage=11;}
 if((WorkshopStage==11&&Elapsed>WorkshopAfter)||Elapsed>180||WorkshopStage==99){const bool Passed=bWorkshopPassed&&WorkshopStage==11;FFileHelper::SaveStringToFile(Passed?TEXT("{\"passed\":true,\"manufacture\":true,\"physical_cargo\":true,\"explicit_pickup_delivery\":true,\"research_unlock_reproduction\":true}"):TEXT("{\"passed\":false}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("workshop.json")));FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);WorkshopStage=100;}}

void AGameMatchPawn::TestAssembly(){bTestPointer=true;const auto& S=Match()->GameState();auto* PC=Cast<APlayerController>(GetController());if(!PC||S.Tick()<AssemblyWaitTick)return;auto Check=[&](bool V,const TCHAR* Name){bAssemblyPassed&=V;UE_LOG(LogGameRTS,Display,TEXT("AssemblyCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};auto Click=[&](uint8 Action,uint32 Type=0){const auto Buttons=BaseButtons();for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Action==Action&&Buttons[I].Type==Type){TestPointer=BaseButtonRect(I).GetCenter();TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);AssemblyWaitTick=S.Tick()+1;return true;}return false;};
 if(AssemblyStage==0&&Elapsed>4){for(const auto& P:S.Objects())if(P.second.Native.NativeType()==SymbolId("CRobotAssemblyBay"))AssemblyBay=P.first;if(!AssemblyBay){Check(false,TEXT("assembly_fixture"));AssemblyStage=99;}else {const auto* P=S.Positions().Find(AssemblyBay);Focus=FVector(P->X+800,P->Y+600,400);Yaw=245;Pitch=65;TargetDistance=8000;Selected={7};Check(Click(18),TEXT("farm_crew_training_button"));AssemblyStage=1;}}
 else if(AssemblyStage==1&&!S.AssemblyState().Crews.empty()){Check(S.Battle().World.ActiveCount==4&&S.PartsState().Parts.size()==4,TEXT("training_does_not_automatically_assemble"));Selected={AssemblyBay};AssemblyStage=2;}
 else if(AssemblyStage>=2&&AssemblyStage<=5){Check(Click(20,uint32(AssemblyStage-2)),TEXT("player_selects_component_slot"));++AssemblyStage;}
 else if(AssemblyStage==6){Check(Click(21)&&Click(53,S.AssemblyState().Crews.begin()->first),TEXT("player_selects_trained_crew"));AssemblyStage=7;}
 else if(AssemblyStage==7){Check(S.CanAssemble(AssemblyBay),TEXT("selected_parts_and_crew_ready"));Capture(TEXT("assembly_01_configured"));Check(Click(22),TEXT("explicit_assemble_button"));AssemblyStage=8;}
 else if(AssemblyStage==8&&S.Battle().World.ActiveCount>4){AssemblyUnit=S.Battle().Entity(4);Check(S.Find(AssemblyUnit)&&HasWorldGeometry(AssemblyUnit)&&S.Find(AssemblyUnit)->Target==0&&S.PartsState().Parts.empty(),TEXT("assembly_consumes_parts_creates_rendered_idle_combot"));Selected={AssemblyUnit};const auto& F=S.Battle().World.Fighters[4];Check(F.NativeParts&&F.MaximumHealth[0]==112&&F.MaximumHealth[2]==114&&F.MaximumHealth[3]==179,TEXT("installed_native_component_vitals"));Capture(TEXT("assembly_02_produced"));const auto* P=S.Positions().Find(AssemblyUnit);AssemblyStart=FIntPoint(P->X,P->Y);const auto Goal=S.Navigation().Nearest({P->X+900,P->Y+900});PC->ProjectWorldLocationToScreen(FVector(Goal.X,Goal.Y,0),TestPointer);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::MoveOnly&&S.CommandHistory().back().Entity==AssemblyUnit,TEXT("new_combot_receives_ground_move"));AssemblyStage=9;}
 else if(AssemblyStage==9){const auto* P=S.Positions().Find(AssemblyUnit);if(FMath::Abs(P->X-AssemblyStart.X)+FMath::Abs(P->Y-AssemblyStart.Y)>200){Check(true,TEXT("new_combot_actually_moves"));TestKey(EKeys::T);AssemblyWaitTick=S.Tick()+1;AssemblyStage=10;}}
 else if(AssemblyStage==10){Check(S.Find(AssemblyUnit)->Target==0,TEXT("new_combot_stop_clears_orders"));ProjectEntity(4,TestPointer);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Target&&S.CommandHistory().back().Target==4,TEXT("new_combot_explicit_enemy_target"));AssemblyStage=11;}
 else if(AssemblyStage==11&&(S.Battle().World.Fighters[1].Health[0]<150||S.Battle().World.Fighters[1].Health[3]<350)){Check(S.Battle().World.Fighters[4].Attacks>0&&S.Battle().World.Fighters[4].Shots==0,TEXT("assembled_basic_arms_deliver_real_melee_damage"));Capture(TEXT("assembly_03_combat"));AssemblyWaitTick=S.Tick()+10;AssemblyStage=12;}
 if((AssemblyStage==12&&S.Tick()>=AssemblyWaitTick)||Elapsed>100||AssemblyStage==99){const bool Passed=bAssemblyPassed&&AssemblyStage==12;FFileHelper::SaveStringToFile(Passed?TEXT("{\"passed\":true,\"crew_training_selection\":true,\"explicit_part_selection_assembly\":true,\"produced_combot_movement\":true,\"explicit_melee_combat\":true}"):TEXT("{\"passed\":false}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("assembly.json")));AssemblyStage=100;FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);}}

void AGameMatchPawn::TestPartWeapons(){bTestPointer=true;const auto& S=Match()->GameState();auto* PC=Cast<APlayerController>(GetController());if(!PC||S.Tick()<WeaponsWaitTick)return;auto Check=[&](bool V,const TCHAR* Name){bWeaponsPassed&=V;UE_LOG(LogGameRTS,Display,TEXT("PartWeaponCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};auto EnemyHP=[&](){int N=0;for(int HP:S.Battle().World.Fighters[1].Health)N+=HP;return N;};auto HitWith=[&](uint32 Unit,int Kind){const int I=S.Battle().Index(Unit);for(const auto& C:S.Battle().Cues)if(C.Event.Type==CombatSample::EventType::ProjectileHit&&C.Event.Source==I+1&&C.Event.Target==2&&C.Event.WeaponKind==Kind)return true;return false;};auto HasProjectile=[&](uint32 Unit,int Kind){const int I=S.Battle().Index(Unit);for(const auto& P:S.Battle().World.Projectiles)if(P.Shooter==I&&CombatSample::World::VisualKind(P)==Kind)return true;return false;};
 if(WeaponsStage==0&&Elapsed>4){for(const auto& U:S.AssemblyState().Units){if(U.second.Parts[0].Type==SymbolId("CEnergyBlasterArm"))WeaponsEnergy=U.first;if(U.second.Parts[0].Type==SymbolId("CGattlingGunArm"))WeaponsGun=U.first;}if(!WeaponsEnergy||!WeaponsGun){Check(false,TEXT("new_weapon_fixture"));WeaponsStage=99;}else{const auto* A=S.Positions().Find(WeaponsEnergy);const auto* B=S.Positions().Find(4);Focus=FVector((A->X+B->X)/2,(A->Y+B->Y)/2,400);Yaw=245;Pitch=65;TargetDistance=6500;Selected={WeaponsEnergy};Check(S.Battle().World.Fighters[S.Battle().Index(WeaponsEnergy)].Shots==0,TEXT("no_unsolicited_ranged_attack"));const auto Buttons=BaseButtons();bool Found=false;for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Action==24&&Buttons[I].Type==0){TestPointer=BaseButtonRect(I).GetCenter();TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);Found=true;break;}Check(Found,TEXT("installed_right_arm_button"));WeaponsWaitTick=S.Tick()+1;WeaponsStage=1;}}
 else if(WeaponsStage==1){ProjectEntity(4,TestPointer);WeaponsBefore=EnemyHP();TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Target&&S.CommandHistory().back().Target==4,TEXT("explicit_target_starts_equipped_energy_arm"));WeaponsStage=2;}
 else if(WeaponsStage==2&&HasProjectile(WeaponsEnergy,0)){Check(S.Battle().World.Fighters[S.Battle().Index(WeaponsEnergy)].LastFiredArm==0,TEXT("energy_launches_from_equipped_right_arm"));Capture(TEXT("weapons_01_energy"));WeaponsStage=3;}
 else if(WeaponsStage==3&&HitWith(WeaponsEnergy,0)){Check(true,TEXT("energy_projectile_causes_real_damage"));WeaponsBefore=EnemyHP();TestKey(EKeys::F7);Check(S.CommandHistory().back().Action==Order::Weapon&&S.CommandHistory().back().X==1,TEXT("installed_missile_hotkey_switches_left_arm"));WeaponsStage=4;}
 else if(WeaponsStage==4&&HasProjectile(WeaponsEnergy,1)){Check(S.Battle().World.Fighters[S.Battle().Index(WeaponsEnergy)].LastFiredArm==1,TEXT("homing_missile_uses_equipped_left_arm"));Capture(TEXT("weapons_02_homing"));TestKey(EKeys::T);WeaponsStage=5;}
 else if(WeaponsStage==5&&HitWith(WeaponsEnergy,1)){Check(true,TEXT("launched_missile_survives_stop_and_hits"));Selected={WeaponsGun};TestKey(EKeys::F10);Check(S.CommandHistory().back().Action==Order::Weapon&&S.CommandHistory().back().X==2,TEXT("installed_gatling_hotkey"));WeaponsWaitTick=S.Tick()+1;WeaponsStage=6;}
 else if(WeaponsStage==6){ProjectEntity(4,TestPointer);WeaponsBefore=EnemyHP();TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);WeaponsStage=7;}
 else if(WeaponsStage==7&&HasProjectile(WeaponsGun,2)){Check(true,TEXT("gatling_emits_ballistic_tracer"));Capture(TEXT("weapons_03_gatling"));WeaponsStage=8;}
 else if(WeaponsStage==8&&HitWith(WeaponsGun,2)){Check(true,TEXT("gatling_projectile_causes_real_damage"));TestKey(EKeys::T);WeaponsWaitTick=S.Tick()+10;WeaponsStage=9;}
 if((WeaponsStage==9&&S.Tick()>=WeaponsWaitTick)||Elapsed>90||WeaponsStage==99){const bool Passed=bWeaponsPassed&&WeaponsStage==9;FFileHelper::SaveStringToFile(Passed?TEXT("{\"passed\":true,\"installed_arm_controls\":true,\"energy_projectile_damage\":true,\"left_arm_homing_missile\":true,\"gatling_tracer_damage\":true}"):TEXT("{\"passed\":false}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("part-weapons.json")));WeaponsStage=100;FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);}}

void AGameMatchPawn::TestElevator(){bTestPointer=true;const auto& S=Match()->GameState();auto* PC=Cast<APlayerController>(GetController());if(!PC||Elapsed<ElevatorAfter)return;auto Check=[&](bool V,const TCHAR* Name){bElevatorPassed&=V;UE_LOG(LogGameRTS,Display,TEXT("ElevatorCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
 if(ElevatorStage==0&&Elapsed>4){for(const auto& P:S.Objects())if(P.second.Native.NativeType()==SymbolId("CDrillTruck")&&S.Positions().Find(P.first)->Battlefield==FatigueMatch::Layer::Surface)ElevatorDrill=P.first;if(!ElevatorDrill){Check(false,TEXT("surface_drill_fixture"));ElevatorStage=99;}else {const auto* P=S.Positions().Find(ElevatorDrill);Focus=FVector(P->X+1000,P->Y,400);Yaw=245;Pitch=65;TargetDistance=8500;Selected={ElevatorDrill};ElevatorAfter=Elapsed+.3f;ElevatorStage=1;}}
 else if(ElevatorStage==1){const auto* P=S.Positions().Find(ElevatorDrill);bool Found=false;{const int GX=P->X+1200,GY=P->Y;FVector2D Q;if(S.TerrainState().At(FatigueMatch::Layer::Underground,GX,GY)==Ground::Rock&&S.CanPlace(ElevatorDrill,SymbolId("CSurfaceElevator"),GX,GY)&&PC->ProjectWorldLocationToScreen(FVector(GX,GY,0),Q)&&!OpaqueUI(Q)&&Q.Y>330&&Q.Y<780){ElevatorGoal=FVector(GX,GY,0);Found=true;}}for(int Y=-6;Y<=6&&!Found;++Y)for(int X=-6;X<=6&&!Found;++X){const int GX=P->X+X*300,GY=P->Y+Y*300;FVector2D Q;if(std::hypot(double(GX-P->X),double(GY-P->Y))<1200||S.TerrainState().At(FatigueMatch::Layer::Underground,GX,GY)!=Ground::Rock||!S.CanPlace(ElevatorDrill,SymbolId("CSurfaceElevator"),GX,GY)||!PC->ProjectWorldLocationToScreen(FVector(GX,GY,0),Q)||OpaqueUI(Q)||Q.X<50||Q.X>1750||Q.Y<330||Q.Y>780)continue;ElevatorGoal=FVector(GX,GY,0);Found=true;}Check(Found,TEXT("paired_site_checks_surface_and_underground"));const auto Buttons=BaseButtons();Check(Buttons.Num()==1&&Buttons[0].Type==SymbolId("CSurfaceElevator"),TEXT("drill_has_elevator_command"));TestPointer=BaseButtonRect(0).GetCenter();TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);Check(bPlacing&&PlacementType==SymbolId("CSurfaceElevator"),TEXT("elevator_build_button_arms_placement"));ElevatorAfter=Elapsed+.2f;ElevatorStage=2;}
 else if(ElevatorStage==2){ElevatorRoot=S.Objects().rbegin()->first+1;ElevatorPeer=ElevatorRoot+1;PC->ProjectWorldLocationToScreen(ElevatorGoal,TestPointer);TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Build&&S.CommandHistory().back().Entity==ElevatorDrill,TEXT("site_click_orders_drill_construction"));Focus=ElevatorGoal+FVector(0,0,400);ElevatorStage=3;}
 else if(ElevatorStage==3&&S.Find(ElevatorRoot)&&S.Find(ElevatorRoot)->Native.ConstructionPercentage()>3){Check(S.ShaftsState().Peer(ElevatorRoot)==ElevatorPeer&&S.Find(ElevatorPeer)->Native.ConstructionPercentage()==S.Find(ElevatorRoot)->Native.ConstructionPercentage(),TEXT("paired_foundations_share_live_progress"));Capture(TEXT("elevator_01_building"));ElevatorStage=4;}
 else if(ElevatorStage==4&&!S.Find(ElevatorRoot)->Native.IsUnderConstruction()){Check(S.Find(ElevatorPeer)&&!S.Find(ElevatorPeer)->Native.IsUnderConstruction()&&S.TerrainState().At(FatigueMatch::Layer::Underground,int(ElevatorGoal.X),int(ElevatorGoal.Y))==Ground::Open,TEXT("completion_opens_actual_receiving_chamber"));Selected={ElevatorDrill};ProjectEntity(ElevatorRoot,TestPointer);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Travel,TEXT("rmb_completed_elevator_orders_descent"));ElevatorStage=5;}
 else if(ElevatorStage==5&&S.TerrainState().InTransit(ElevatorDrill)){Capture(TEXT("elevator_02_transit"));ElevatorStage=6;}
 else if(ElevatorStage==6&&S.Positions().Find(ElevatorDrill)->Battlefield==FatigueMatch::Layer::Underground){Check(!S.TerrainState().InTransit(ElevatorDrill),TEXT("drill_genuinely_arrives_underground"));TestKey(EKeys::F2);Focus=ElevatorGoal+FVector(0,0,400);ElevatorAfter=Elapsed+.4f;ElevatorStage=7;}
 else if(ElevatorStage==7){Check(ActiveLayer==1&&WorldObjects.Contains(ElevatorDrill)&&WorldObjects[ElevatorDrill].Get()!=nullptr&&!WorldObjects[ElevatorDrill]->IsHidden()&&HasWorldGeometry(ElevatorPeer),TEXT("underground_view_renders_drill_and_receiver"));Selected={ElevatorDrill};Capture(TEXT("elevator_03_underground"));ProjectEntity(ElevatorPeer,TestPointer);TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Travel,TEXT("receiving_end_orders_return"));ElevatorStage=8;}
 else if(ElevatorStage==8&&S.Positions().Find(ElevatorDrill)->Battlefield==FatigueMatch::Layer::Surface){Check(!S.TerrainState().InTransit(ElevatorDrill),TEXT("same_drill_returns_to_surface"));TestKey(EKeys::F1);Focus=ElevatorGoal+FVector(0,0,400);Selected={ElevatorDrill};ElevatorAfter=Elapsed+.4f;ElevatorStage=9;}
 else if(ElevatorStage==9){Check(!WorldObjects[ElevatorDrill]->IsHidden(),TEXT("returned_drill_visible"));Capture(TEXT("elevator_04_returned"));ElevatorAfter=Elapsed+.25f;ElevatorStage=10;}
 if((ElevatorStage==10&&Elapsed>ElevatorAfter)||Elapsed>120||ElevatorStage==99){const bool Passed=bElevatorPassed&&ElevatorStage==10;FFileHelper::SaveStringToFile(Passed?TEXT("{\"passed\":true,\"drill_placement_construction\":true,\"paired_progress_receiving_chamber\":true,\"actual_underground_arrival_visible\":true,\"actual_surface_return_visible\":true}"):TEXT("{\"passed\":false}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("elevator.json")));ElevatorStage=100;FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);}}


void AGameMatchPawn::TestSalvage(){bTestPointer=true;const auto& S=Match()->GameState();auto* PC=Cast<APlayerController>(GetController());if(!PC||S.Tick()<SalvageWaitTick)return;
 auto Check=[&](bool V,const TCHAR* Name){bSalvagePassed&=V;UE_LOG(LogGameRTS,Display,TEXT("SalvageCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
 auto RMB=[&](){TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);};
 auto Click=[&](uint8 Action,uint32 Type=0){const auto Buttons=BaseButtons();for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Action==Action&&Buttons[I].Type==Type){TestPointer=BaseButtonRect(I).GetCenter();TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);SalvageWaitTick=S.Tick()+1;return true;}return false;};
 if(SalvageStage==0&&Elapsed>4){for(const auto& U:S.AssemblyState().Units)if(S.Find(U.first)->Native.Owner()==1)SalvageEnemy=U.first;for(const auto& O:S.Objects())if(O.second.Native.NativeType()==SymbolId("CRobotAssemblyBay")&&O.second.Native.Owner()==0)SalvageBay=O.first;if(!SalvageEnemy||!SalvageBay){Check(false,TEXT("native_foreign_enemy_fixture"));SalvageStage=99;}else{const auto* P=S.Positions().Find(SalvageEnemy);Focus=FVector(P->X-600,P->Y,400);Yaw=245;Pitch=65;TargetDistance=8500;Selected={1};SalvageWaitTick=S.Tick()+10;SalvageStage=1;}}
 else if(SalvageStage==1){ProjectEntity(SalvageEnemy,TestPointer);RMB();Check(S.CommandHistory().back().Action==Order::Target&&S.CommandHistory().back().Target==SalvageEnemy,TEXT("explicit_real_enemy_attack"));SalvageStage=2;}
 else if(SalvageStage==2){for(const auto& C:S.PartsState().Parts)if(C.second.SourceUnit==SalvageEnemy&&C.second.SourcePart==0)SalvagePart=C.first;if(SalvagePart){TestKey(EKeys::T);Check(!S.Battle().World.Fighters[S.Battle().Index(SalvageEnemy)].ArmAttached,TEXT("combat_sever_creates_native_foreign_salvage"));SalvageWaitTick=S.Tick()+65;SalvageStage=3;}}
 else if(SalvageStage==3){const auto* C=S.PartsState().Find(SalvagePart);Check(C&&C->Part.Type==SymbolId("CHomingMissilesArm")&&C->Part.Slot==1&&C->Owner==1&&CargoActors.Contains(SalvagePart)&&CargoActors[SalvagePart].IsValid()&&!CargoActors[SalvagePart]->IsHidden(),TEXT("recoverable_foreign_arm_rendered_once"));Capture(TEXT("salvage_01_severed"));Selected={13};PC->ProjectWorldLocationToScreen(FVector(C->X,C->Y,120),TestPointer);RMB();Check(S.CommandHistory().back().Action==Order::Pickup,TEXT("hover_rmb_salvage_order"));SalvageStage=4;}
 else if(SalvageStage==4&&S.PartsState().Cargo(13)){Check(S.PartsState().Cargo(13)->Id==SalvagePart&&S.PartsState().Cargo(13)->Owner==0,TEXT("exact_enemy_part_captured"));Capture(TEXT("salvage_02_carried"));ProjectEntity(SalvageBay,TestPointer);RMB();Check(S.CommandHistory().back().Action==Order::Deliver,TEXT("explicit_bay_delivery"));SalvageStage=5;}
 else if(SalvageStage==5&&S.PartsState().Find(SalvagePart)->Bay==SalvageBay){Selected={SalvageBay};Check(!S.PartsState().Knows(0,0,S.PartsState().Find(SalvagePart)->Part),TEXT("foreign_recipe_not_researched"));SalvageStage=6;}
 else if(SalvageStage==6){Check(Click(20,0),TEXT("select_captured_right_arm"));SalvageStage=7;}
 else if(SalvageStage==7){Check(Click(20,2),TEXT("select_legs"));SalvageStage=8;}
 else if(SalvageStage==8){Check(Click(20,3),TEXT("select_torso"));SalvageStage=9;}
 else if(SalvageStage==9){bool Assigned=false;
    if(Click(21))for(const auto& Crew:S.AssemblyState().Crews)if(S.AssemblyState().CrewFree(Crew.first,0,SalvageBay)){Assigned=Click(53,Crew.first);break;}
    Check(Assigned,TEXT("select_crew"));SalvageStage=10;}
 else if(SalvageStage==10){Check(S.CanAssemble(SalvageBay)&&S.AssemblyState().Bays.at(SalvageBay).Selected[0]==SalvagePart,TEXT("captured_part_usable_without_research"));Check(Click(22),TEXT("explicit_captured_arm_assembly"));SalvageStage=11;}
 else if(SalvageStage==11&&S.Battle().World.ActiveCount==6){SalvageUnit=S.Battle().Entity(5);Check(!S.PartsState().Find(SalvagePart)&&S.AssemblyState().Units.at(SalvageUnit).Parts[0]==Workshop::Recipe{SymbolId("CHomingMissilesArm"),1},TEXT("captured_native_variant_installed_not_cloned"));Selected={SalvageUnit};const auto* P=S.Positions().Find(SalvageUnit);const auto* EnemyPos=S.Positions().Find(SalvageEnemy);Focus=FVector((P->X+EnemyPos->X)/2,(P->Y+EnemyPos->Y)/2,400);TargetDistance=11000;Capture(TEXT("salvage_03_equipped"));SalvageWaitTick=S.Tick()+25;SalvageStage=12;}
 else if(SalvageStage==12){if(auto* EnemyModel=Models.Find(SalvageEnemy);EnemyModel&&*EnemyModel)PC->ProjectWorldLocationToScreen((*EnemyModel)->SelectableBounds().GetCenter(),TestPointer);else ProjectEntity(SalvageEnemy,TestPointer);UE_LOG(LogGameRTS,Display,TEXT("SalvageTarget expected=%u picked=%u xy=%.1f,%.1f"),SalvageEnemy,Pick(TestPointer,false),TestPointer.X,TestPointer.Y);RMB();const bool Ordered=S.CommandHistory().back().Action==Order::Target&&S.CommandHistory().back().Target==SalvageEnemy;Check(Ordered,TEXT("captured_weapon_requires_player_target"));UE_LOG(LogGameRTS,Display,TEXT("SalvageTarget status=%s last_action=%u last_entity=%u"),*Status,uint32(S.CommandHistory().back().Action),S.CommandHistory().back().Entity);SalvageStage=Ordered?13:99;}
 else if(SalvageStage==13){for(const auto& P:S.Battle().World.Projectiles)if(P.Shooter==5&&P.Missile){Check(true,TEXT("captured_enemy_arm_launches_real_missile"));Capture(TEXT("salvage_04_firing"));TestKey(EKeys::T);SalvageWaitTick=S.Tick()+8;SalvageStage=14;break;}}
 if((SalvageStage==14&&S.Tick()>=SalvageWaitTick)||Elapsed>110||SalvageStage==99){const bool Passed=bSalvagePassed&&SalvageStage==14;FFileHelper::SaveStringToFile(Passed?TEXT("{\"passed\":true,\"actual_combat_foreign_salvage\":true,\"explicit_hover_pickup_delivery\":true,\"captured_arm_assembly_without_research\":true,\"captured_native_weapon_fires\":true}"):TEXT("{\"passed\":false}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("salvage.json")));SalvageStage=100;FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);}}


void AGameMatchPawn::TestTechnology(){bTestPointer=true;const auto& S=Match()->GameState();auto* PC=Cast<APlayerController>(GetController());if(!PC||Elapsed<TechnologyAfter)return;
 auto Check=[&](bool V,const TCHAR* Name){bTechnologyPassed&=V;UE_LOG(LogGameRTS,Display,TEXT("TechnologyCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
 auto RMB=[&](){TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);};
 auto Reserved=[&](){float N=0;for(const auto& E:S.Objects())if(E.second.Native.Owner()==0)N+=E.second.Native.ManpowerReserved();return N;};
 if(TechnologyStage==0&&Elapsed>3){for(const auto& E:S.Objects())if(E.second.Native.NativeType()==SymbolId("CDrillTruck")&&S.Positions().Find(E.first)->Battlefield==FatigueMatch::Layer::Surface)TechnologyDrill=E.first;for(auto Id:S.TechnologyState().Neutral)TechnologySites.Add(Id);if(!TechnologyDrill||TechnologySites.Num()!=3){Check(false,TEXT("explicit_neutral_alien_site_fixture"));TechnologyStage=99;}else{Selected={13};const auto* P=S.Positions().Find(13);bool Found=false;for(int Y=-5;Y<=5&&!Found;++Y)for(int X=-5;X<=5&&!Found;++X){const int GX=P->X+X*300,GY=P->Y+Y*300;if(std::hypot(double(GX-P->X),double(GY-P->Y))<1000||!S.CanPlace(13,SymbolId("CAIFacility"),GX,GY))continue;TechnologyBuildGoal=FVector(GX,GY,0);Found=true;}Check(Found,TEXT("legal_AIL_build_site"));Focus=TechnologyBuildGoal+FVector(0,0,400);Yaw=245;Pitch=65;TargetDistance=10000;TechnologyReservedBefore=Reserved();const auto Buttons=BaseButtons();bool Clicked=false;for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Action==0&&Buttons[I].Type==SymbolId("CAIFacility")){TestPointer=BaseButtonRect(I).GetCenter();TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);Clicked=true;break;}Check(Clicked&&bPlacing,TEXT("hover_AIL_button_enters_placement"));TechnologyAfter=Elapsed+.4f;TechnologyStage=1;}}
 else if(TechnologyStage==1){PC->ProjectWorldLocationToScreen(TechnologyBuildGoal,TestPointer);Check(!OpaqueUI(TestPointer),TEXT("placement_is_outside_UI"));TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);Check(S.CommandHistory().back().Action==Order::Build&&S.CommandHistory().back().Target==SymbolId("CAIFacility"),TEXT("player_AIL_construction_order"));TechnologyStage=2;}
 else if(TechnologyStage==2){for(const auto& E:S.Objects())if(E.second.Native.NativeType()==SymbolId("CAIFacility"))TechnologyAIL=E.first;if(TechnologyAIL&&S.Find(TechnologyAIL)->Native.IsUnderConstruction()){Check(S.AILLevel(0)==0,TEXT("unfinished_AIL_has_no_bonus"));Selected={TechnologyAIL};Capture(TEXT("technology_01_AIL_building"));TechnologyStage=3;}}
 else if(TechnologyStage==3&&TechnologyAIL&&!S.Find(TechnologyAIL)->Native.IsUnderConstruction()){Check(S.AILLevel(0)==1&&S.WorkforceBonus(0)==.25f&&Reserved()<TechnologyReservedBefore,TEXT("completed_AIL_reduces_actual_workforce_reservations"));Capture(TEXT("technology_02_AIL_active"));TechnologyStage=4;}
 else if(TechnologyStage==4&&TechnologySiteIndex<TechnologySites.Num()){const auto* P=S.Positions().Find(TechnologySites[TechnologySiteIndex]);const auto* D=S.Positions().Find(TechnologyDrill);Focus=FVector((P->X+D->X)/2,(P->Y+D->Y)/2,400);TargetDistance=13000;Selected={TechnologyDrill};TechnologyAfter=Elapsed+.4f;TechnologyStage=5;}
 else if(TechnologyStage==5){const auto Id=TechnologySites[TechnologySiteIndex];if(auto* Body=WorldObjects.Find(Id);Body&&*Body)PC->ProjectWorldLocationToScreen((*Body)->GetComponentsBoundingBox().GetCenter(),TestPointer);else ProjectEntity(Id,TestPointer);RMB();const bool Ordered=S.CommandHistory().back().Action==Order::Capture&&S.CommandHistory().back().Target==Id;Check(Ordered,TEXT("explicit_drill_RMB_alien_capture"));TechnologyStage=Ordered?6:99;}
 else if(TechnologyStage==6){const auto Id=TechnologySites[TechnologySiteIndex];if(!S.NeutralStructure(Id)&&S.Find(Id)->Native.Owner()==0){Check(S.Positions().Find(Id)->Owner==0&&WorldObjects.Contains(Id),TEXT("capture_changes_real_ownership_and_visible_structure"));++TechnologySiteIndex;TechnologyStage=TechnologySiteIndex==3?7:4;}}
 else if(TechnologyStage==7){Check(S.AttackBonus(0)==.25f&&S.DefenseBonus(0)==.25f&&S.ConstructionBonus(0)==.25f&&S.TechnologyState().Jobs.empty(),TEXT("three_captured_enhancers_apply_distinct_live_modifiers"));Capture(TEXT("technology_03_enhancers_owned"));const auto* A=S.Positions().Find(1);const auto* B=S.Positions().Find(4);Focus=FVector((A->X+B->X)/2,(A->Y+B->Y)/2,400);TargetDistance=13000;Selected={1};TechnologyAfter=Elapsed+.5f;TechnologyStage=8;}
 else if(TechnologyStage==8){if(auto* M=Models.Find(4);M&&*M)PC->ProjectWorldLocationToScreen((*M)->SelectableBounds().GetCenter(),TestPointer);else ProjectEntity(4,TestPointer);RMB();Check(S.CommandHistory().back().Action==Order::Target,TEXT("enhancers_do_not_start_friendly_attacks"));TechnologyStage=9;}
 else if(TechnologyStage==9&&S.Battle().World.Fighters[1].LastDamage>0){Check(S.Battle().World.Fighters[1].LastDamage==11,TEXT("captured_attack_enhancer_changes_real_projectile_hit"));Capture(TEXT("technology_04_boosted_combat"));TestKey(EKeys::T);TechnologyAfter=Elapsed+.2f;TechnologyStage=10;}
 if((TechnologyStage==10&&Elapsed>=TechnologyAfter)||Elapsed>90||TechnologyStage==99){const bool Passed=bTechnologyPassed&&TechnologyStage==10;FFileHelper::SaveStringToFile(Passed?TEXT("{\"passed\":true,\"ordered_AIL_build_and_workforce_reduction\":true,\"explicit_drill_capture_three_enhancers\":true,\"real_boosted_projectile_hit\":true,\"test_clock_multiplier\":20}"):TEXT("{\"passed\":false}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("technology.json")));TechnologyStage=100;FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);}}


void AGameMatchPawn::TestFactionModels(){bTestPointer=true;const auto& S=Match()->GameState();auto* PC=Cast<APlayerController>(GetController());if(!PC||Elapsed<FactionAfter)return;
 auto Check=[&](bool V,const TCHAR* Name){bFactionPassed&=V;UE_LOG(LogGameRTS,Display,TEXT("FactionCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
 auto RMB=[&](){TestKey(EKeys::RightMouseButton);TestKey(EKeys::RightMouseButton,IE_Released);};
 if(FactionStage==0&&Elapsed>4){FactionUnits.SetNumZeroed(3);for(const auto& U:S.VisualState().Units)if(U.second[3]>=1&&U.second[3]<=3)FactionUnits[U.second[3]-1]=U.first;if(!FactionUnits[0]||!FactionUnits[1]||!FactionUnits[2]){Check(false,TEXT("three_additional_models_seeded"));FactionStage=99;}else{Check(S.Battle().World.ActiveCount==7&&Models.Contains(1)&&Models[1]->ArtParts()[3]==0&&Models[1]->HasAllMeshes(),TEXT("original_mech_preserved_with_three_additions"));for(int K=0;K<3;++K){const int I=S.Battle().Index(FactionUnits[K]);Check(Models.Contains(FactionUnits[K])&&Models[FactionUnits[K]]->HasAllMeshes()&&Models[FactionUnits[K]]->ArtParts()[3]==K+1&&S.Battle().World.Fighters[I].Shots==0,TEXT("profile_meshes_loaded_without_automatic_combat"));}int MinX=INT32_MAX,MaxX=INT32_MIN,MinY=INT32_MAX,MaxY=INT32_MIN;for(auto Id:FactionUnits){const auto* P=S.Positions().Find(Id);MinX=FMath::Min(MinX,P->X);MaxX=FMath::Max(MaxX,P->X);MinY=FMath::Min(MinY,P->Y);MaxY=FMath::Max(MaxY,P->Y);}Focus=FVector((MinX+MaxX)/2,(MinY+MaxY)/2,350);Yaw=220;Pitch=65;TargetDistance=FMath::Max(13000.f,float(FMath::Max(MaxX-MinX,MaxY-MinY))*2.5f);Selected.Empty();FactionAfter=Elapsed+.6f;FactionStage=1;}}
 else if(FactionStage==1){Capture(TEXT("factions_01_lineup"));FactionStage=2;}
 else if(FactionStage>=2&&FactionStage<=7){const int K=(FactionStage-2)/2;if(FactionStage%2==0){const auto* P=S.Positions().Find(FactionUnits[K]);Focus=FVector(P->X,P->Y,350);Yaw=195;Pitch=24;TargetDistance=1500;Selected={FactionUnits[K]};FactionAfter=Elapsed+.6f;}else Capture(K==0?TEXT("factions_02_rimtech"):K==1?TEXT("factions_03_milagro"):TEXT("factions_04_neuropa"));++FactionStage;}
 else if(FactionStage==8){const auto* P=S.Positions().Find(FactionUnits[1]);Focus=FVector(P->X,P->Y,350);Yaw=220;Pitch=70;TargetDistance=22000;Selected.Empty();FactionAfter=Elapsed+.6f;FactionStage=9;}
 else if(FactionStage==9){Capture(TEXT("factions_05_strategic"));Selected={FactionUnits[0]};const auto* P=S.Positions().Find(FactionUnits[0]);Focus=FVector(P->X,P->Y,350);TargetDistance=2600;Pitch=35;TestKey(EKeys::G);FactionAfter=Elapsed+1.f;FactionStage=10;}
 else if(FactionStage==10){Check(Models[FactionUnits[0]]->IsExploded()&&Models[FactionUnits[0]]->ExplodedPoseValid(),TEXT("new_rimtech_uses_existing_exploded_assembly"));Capture(TEXT("factions_06_exploded"));TestKey(EKeys::G);FactionAfter=Elapsed+.4f;FactionStage=11;}
 else if(FactionStage==11){Selected={FactionUnits[0]};TestKey(EKeys::X);FactionAfter=Elapsed+.35f;FactionStage=12;}
 else if(FactionStage==12){uint32 Cargo=0;for(const auto& C:S.PartsState().Parts)if(C.second.SourceUnit==FactionUnits[0])Cargo=C.first;Check(Cargo&&CargoActors.Contains(Cargo)&&CargoActors[Cargo].IsValid()&&!Models[FactionUnits[0]]->PartPhysics(CombatSample::Part::RightArm)&&S.VisualState().Part(Cargo)==1,TEXT("severed_arm_has_one_pickup_with_original_style"));Capture(TEXT("factions_07_detached"));Selected={FactionUnits[1]};const auto* A=S.Positions().Find(FactionUnits[1]);const auto* B=S.Positions().Find(4);Focus=FVector((A->X+B->X)/2,(A->Y+B->Y)/2,350);TargetDistance=15000;Pitch=60;TestKey(EKeys::P);FactionAfter=Elapsed+.7f;FactionStage=13;}
 else if(FactionStage==13){PC->ProjectWorldLocationToScreen(Models[4]->SelectableBounds().GetCenter(),TestPointer);RMB();Check(S.CommandHistory().back().Action==Order::Target,TEXT("new_milagro_receives_explicit_enemy_target"));FactionStage=14;}
 else if(FactionStage==14){const int I=S.Battle().Index(FactionUnits[1]);bool Hit=false;for(const auto& C:S.Battle().Cues)if(C.Event.Source==I+1&&C.Event.Type==CombatSample::EventType::ProjectileHit)Hit=true;if(Hit){Check(S.Battle().World.Fighters[I].Shots>0,TEXT("milagro_gatling_real_projectile_damage"));Capture(TEXT("factions_08_combat"));TestKey(EKeys::T);Selected={FactionUnits[2]};const auto* P=S.Positions().Find(FactionUnits[2]);FactionStart=FIntPoint(P->X,P->Y);auto MoveGrid=S.Navigation().Inflated(140);for(const auto& Other:S.Positions().Entities())if(Other.Id!=FactionUnits[2]&&Other.Battlefield==FatigueMatch::Layer::Surface&&Other.Type!=FatigueMatch::Kind::Aircraft&&!S.IsDead(Other.Id))MoveGrid.BlockCircle({Other.X,Other.Y},140+S.FootprintForPlacement(Other.Id));auto Goal=MoveGrid.Nearest({P->X+600,P->Y+900});for(const auto Candidate:{NavPoint{P->X+600,P->Y},NavPoint{P->X-600,P->Y},NavPoint{P->X,P->Y+600},NavPoint{P->X,P->Y-600}}){FVector2D Screen;if(MoveGrid.Clear({P->X,P->Y},Candidate)&&PC->ProjectWorldLocationToScreen(FVector(Candidate.X,Candidate.Y,0),Screen)&&!OpaqueUI(Screen)&&Screen.X>30&&Screen.X<1600&&Screen.Y>90&&Screen.Y<850){Goal=Candidate;break;}}PC->ProjectWorldLocationToScreen(FVector(Goal.X,Goal.Y,0),TestPointer);RMB();Check(S.CommandHistory().back().Action==Order::MoveOnly,TEXT("new_neuropa_accepts_player_ground_move"));FactionAfter=Elapsed+.2f;FactionStage=15;}}
 else if(FactionStage==15){const auto* P=S.Positions().Find(FactionUnits[2]);const int DistanceMoved=FMath::Abs(P->X-FactionStart.X)+FMath::Abs(P->Y-FactionStart.Y);Focus=FVector(P->X,P->Y,300);Yaw=195;Pitch=48;TargetDistance=2600;
 if(FactionMotionFrame<3&&DistanceMoved>140+FactionMotionFrame*120){Capture(*FString::Printf(TEXT("factions_walk_%02d"),++FactionMotionFrame));}
 if(DistanceMoved>420){Check(FactionMotionFrame==3,TEXT("three_actual_walk_poses_captured"));TestKey(EKeys::T);FactionAfter=Elapsed+.3f;FactionStage=16;}
 else if(Elapsed>FactionAfter+6){Check(false,TEXT("new_neuropa_move_must_progress"));FactionStage=99;}}
 else if(FactionStage==16){Selected={FactionUnits[0]};TestKey(EKeys::F8);BaseAction(24,1,0);const auto* A=S.Positions().Find(FactionUnits[0]);const auto* B=S.Positions().Find(4);Focus=FVector((A->X+B->X)/2,(A->Y+B->Y)/2,300);Yaw=195;Pitch=30;TargetDistance=6500;FactionAfter=Elapsed+.6f;FactionStage=17;}
 else if(FactionStage==17){PC->ProjectWorldLocationToScreen(Models[4]->SelectableBounds().GetCenter(),TestPointer);RMB();Check(S.CommandHistory().back().Action==Order::Target,TEXT("explicit_RimTech_left_melee_target"));FactionMotionFrame=0;FactionMotionNext=Elapsed;FactionStage=18;}
 else if(FactionStage==18){const auto* A=S.Positions().Find(FactionUnits[0]);const auto* B=S.Positions().Find(4);const auto& F=S.Battle().World.Fighters[S.Battle().Index(FactionUnits[0])];Focus=FVector((A->X+B->X)/2,(A->Y+B->Y)/2,300);TargetDistance=FMath::Max(3000.f,FVector2D(A->X-B->X,A->Y-B->Y).Size()*2.f);
 if(F.AttackAge>=0&&Elapsed>=FactionMotionNext&&FactionMotionFrame<18){Capture(*FString::Printf(TEXT("factions_strike_%02d"),++FactionMotionFrame));FactionMotionNext=Elapsed+.15f;}
 if(FactionMotionFrame>=18&&Elapsed>FactionMotionNext+.35f){FactionPerfSeconds+=GetWorld()->GetDeltaSeconds();++FactionPerfSamples;}
 if(F.Attacks>=3&&F.AttackAge>35&&FactionPerfSeconds>=2){Check(FactionMotionFrame>=9&&F.ActiveArm==1,TEXT("three_real_left_arm_strikes_with_motion_frames"));TestKey(EKeys::SpaceBar);FactionAfter=Elapsed+.2f;FactionStage=19;}}

 else if(FactionStage==19){FactionPauseTick=S.Tick();FactionPausedTransform=Models[FactionUnits[0]]->GetActorTransform();FactionAfter=Elapsed+.3f;FactionStage=20;}
 else if(FactionStage==20){Check(S.Tick()==FactionPauseTick&&Models[FactionUnits[0]]->GetActorTransform().Equals(FactionPausedTransform,.0001f),TEXT("new_interpolation_and_authoritative_clock_freeze_while_paused"));TestKey(EKeys::SpaceBar);TestKey(EKeys::T);FactionAfter=Elapsed+.3f;FactionStage=21;}

 if((FactionStage==21&&Elapsed>=FactionAfter)||Elapsed>150||FactionStage==99){const bool Passed=bFactionPassed&&FactionStage==21;UE_LOG(LogGameRTS,Display,TEXT("FactionCaptureFreePerformance frames=%d seconds=%.3f mean_fps=%.2f"),FactionPerfSamples,FactionPerfSeconds,FactionPerfSeconds>0?FactionPerfSamples/FactionPerfSeconds:0);FFileHelper::SaveStringToFile(Passed?TEXT("{\"passed\":true,\"three_additional_articulated_profiles\":true,\"original_mech_preserved\":true,\"strategic_and_close_runtime_views\":true,\"exploded_and_physics_detachment\":true,\"milagro_real_combat\":true,\"neuropa_player_movement\":true,\"three_ordered_melee_strikes\":true,\"motion_sequence_captured\":true}"):TEXT("{\"passed\":false}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("faction-models.json")));FactionStage=100;FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);}}

// Isolated art QA in the actual game runtime. Never entered in a normal match.
void AGameMatchPawn::TestDirectorModels(float Delta)
{
    auto* PC=Cast<APlayerController>(GetController());if(!PC)return;
    if(auto* H=PC->GetHUD())H->bShowHUD=false;PC->bShowMouseCursor=false;
    if(!DirectorGround){
        for(TActorIterator<AActor> It(GetWorld());It;++It){TArray<UStaticMeshComponent*> Meshes;It->GetComponents<UStaticMeshComponent>(Meshes);if(Meshes.Num())It->SetActorHiddenInGame(true);}
        DirectorGround=GetWorld()->SpawnActor<AStaticMeshActor>();auto* M=DirectorGround->GetStaticMeshComponent();M->SetMobility(EComponentMobility::Movable);M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));M->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/Concrete.Concrete")));DirectorGround->SetActorScale3D(FVector(80,80,1));DirectorGround->SetActorLocation(FVector(0,0,-2));
    }
    if(!DirectorSubject){DirectorSubject=GetWorld()->SpawnActor<AProofMech>();DirectorSubject->SetArtParts({uint8(DirectorStyle),uint8(DirectorStyle),uint8(DirectorStyle),uint8(DirectorStyle)});DirectorSubject->SetReferenceArt(true);DirectorSubject->SetActorLocationAndRotation(FVector::ZeroVector,FRotator::ZeroRotator);bDirectorPassed&=DirectorSubject->HasAllMeshes();Focus=FVector(0,0,330);TargetDistance=Distance=2200;Yaw=195;Pitch=12;DirectorStage=1;DirectorAfter=Elapsed+1.2f;}
    if(DirectorStage<7)DirectorSubject->CombatPose(Elapsed,0,0,0);else if(DirectorStage==7)DirectorSubject->InspectPose(true);
    Distance=FMath::FInterpTo(Distance,TargetDistance,Delta,10);const FVector Direction=FRotator(-Pitch,Yaw,0).Vector();SetActorLocation(Focus-Direction*Distance);SetActorRotation(Direction.Rotation());
    if(Elapsed<DirectorAfter)return;
    auto Shot=[&](const TCHAR* View){Capture(*FString::Printf(TEXT("director_%d_%s"),DirectorStyle,View));UE_LOG(LogGameRTS,Display,TEXT("DirectorModelFrame style=%d view=%s"),DirectorStyle,View);};
    if(DirectorStage==1){bDirectorPassed&=DirectorSubject->ReferenceStanceValid();Shot(TEXT("front"));Yaw=90;DirectorAfter=Elapsed+.45f;DirectorStage=2;}
    else if(DirectorStage==2){Shot(TEXT("side"));Yaw=0;DirectorAfter=Elapsed+.45f;DirectorStage=3;}
    else if(DirectorStage==3){Shot(TEXT("back"));Yaw=195;Pitch=65;TargetDistance=3400;DirectorAfter=Elapsed+.55f;DirectorStage=4;}
    else if(DirectorStage==4){Shot(TEXT("rts"));Focus=FVector(0,0,570);Pitch=12;TargetDistance=500;DirectorAfter=Elapsed+.55f;DirectorStage=5;}
    else if(DirectorStage==5){Shot(TEXT("head_detail"));Focus=FVector(20,140,365);TargetDistance=520;DirectorAfter=Elapsed+.55f;DirectorStage=6;}
    else if(DirectorStage==6){Shot(TEXT("hand_detail"));Focus=FVector(0,0,330);TargetDistance=2700;Pitch=25;DirectorSubject->ToggleExploded();DirectorAfter=Elapsed+1.1f;DirectorStage=7;}
    else if(DirectorStage==7){bDirectorPassed&=DirectorSubject->ExplodedPoseValid();Shot(TEXT("assembly"));DirectorSubject->ToggleExploded();DirectorAfter=Elapsed+.65f;DirectorStage=8;}
    else if(DirectorStage==8){CombatSample::Fighter F;F.NativeParts=true;F.Weapons[0].Enabled=true;F.Weapons[1].Enabled=true;DirectorSubject->BattlePose(F);DirectorSubject->SetReferenceArt(false);DirectorSubject->CombatPose(Elapsed,0,0,0);bDirectorPassed&=DirectorSubject->HasAllMeshes();DirectorAfter=Elapsed+.4f;DirectorStage=9;}
    else if(DirectorStage==9){Shot(TEXT("ranged_modules"));DirectorSubject->SetReferenceArt(true);DirectorSubject->DetachArm();DirectorAfter=Elapsed+.5f;DirectorStage=10;}
    else if(DirectorStage==10){bDirectorPassed&=DirectorSubject->DetachedPhysicsValid();Shot(TEXT("detached"));DirectorAfter=Elapsed+.4f;DirectorStage=11;}
    else if(DirectorStage==11){DirectorSubject->Destroy();DirectorSubject=nullptr;++DirectorStyle;if(DirectorStyle>3){FFileHelper::SaveStringToFile(bDirectorPassed?TEXT("{\"passed\":true,\"engine\":\"Unreal runtime\",\"front_side_back_detail_views\":true,\"all_three_modular_and_real_arm_physics\":true,\"visual_approval\":false}"):TEXT("{\"passed\":false}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("director-models.json")));FPlatformMisc::RequestExitWithStatus(false,bDirectorPassed?0:1);}}
}

void AGameMatchPawn::TestRecon(){bTestPointer=true;const auto& S=Match()->GameState();auto* PC=Cast<APlayerController>(GetController());if(!PC||Elapsed<ReconAfter||S.Tick()<ReconWaitTick)return;
 auto Check=[&](bool V,const TCHAR* Name){bReconPassed&=V;UE_LOG(LogGameRTS,Display,TEXT("ReconCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
 auto Click=[&](FKey Key){TestKey(Key);if(Key==EKeys::LeftMouseButton||Key==EKeys::RightMouseButton)TestKey(Key,IE_Released);};
 auto Choice=[&](uint8 Action,uint32 Type=0){const auto Buttons=BaseButtons();for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Action==Action&&(Action!=20||Buttons[I].Type==Type)){TestPointer=BaseButtonRect(I).GetCenter();Click(EKeys::LeftMouseButton);ReconWaitTick=S.Tick()+1;return true;}return false;};
 auto OrderMove=[&](FVector Goal){const auto R=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(0),0,13,Order::Move,int(Goal.X),int(Goal.Y),0});Check(R==FatigueMatch::Result::Accepted,TEXT("explicit_scout_movement"));};
 if(ReconStage==0&&Elapsed>3){for(const auto& E:S.Objects())if(E.second.Native.Owner()==1&&E.second.Native.NativeType()==SymbolId("CCryoFarm"))ReconEnemy=FMath::Max(ReconEnemy,E.first);const auto* Enemy=S.Positions().Find(ReconEnemy);if(!Enemy){Check(false,TEXT("recon_fixture"));ReconStage=99;}else{ReconGoal=FVector(Enemy->X-3500,Enemy->Y,0);Focus=ReconGoal+FVector(1400,0,400);Yaw=270;Pitch=65;TargetDistance=11000;Selected={13};Check(!S.VisibleTo(0,ReconEnemy)&&WorldObjects.Contains(ReconEnemy)&&WorldObjects[ReconEnemy]->IsHidden(),TEXT("unseen_enemy_geometry_hidden"));Check(Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(0),0,1,Order::Target,0,0,ReconEnemy})==FatigueMatch::Result::InvalidOrder,TEXT("authoritative_hidden_target_rejected"));const auto Buttons=BaseButtons();bool Found=false;for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Type==SymbolId("CImagingPole")){TestPointer=BaseButtonRect(I).GetCenter();Click(EKeys::LeftMouseButton);Found=true;break;}Check(Found&&bPlacing,TEXT("imaging_pole_menu_selects_placement"));ReconAfter=Elapsed+.5f;ReconStage=1;}}
 else if(ReconStage==1){PC->ProjectWorldLocationToScreen(ReconGoal,TestPointer);Check(!OpaqueUI(TestPointer)&&S.CanPlace(13,SymbolId("CImagingPole"),int(ReconGoal.X),int(ReconGoal.Y)),TEXT("legal_visible_placement_site"));Click(EKeys::LeftMouseButton);Check(!S.CommandHistory().empty()&&S.CommandHistory().back().Action==Order::Build,TEXT("actual_click_issues_pole_build"));ReconStage=2;}
 else if(ReconStage==2){for(const auto& E:S.Objects())if(E.second.Native.NativeType()==SymbolId("CImagingPole"))ReconPole=E.first;if(ReconPole&&S.Find(ReconPole)->Native.IsUnderConstruction()){Check(!S.VisibleTo(0,ReconEnemy),TEXT("unfinished_pole_does_not_reveal"));Capture(TEXT("recon_01_fog"));ReconAfter=Elapsed+.5f;ReconStage=3;}}
 else if(ReconStage==3&&ReconPole&&!S.Find(ReconPole)->Native.IsUnderConstruction()){Selected={ReconPole};ReconAfter=Elapsed+.4f;ReconStage=4;}
 else if(ReconStage==4){FVector2D Screen;Check(S.VisibleTo(0,ReconEnemy)&&!WorldObjects[ReconEnemy]->IsHidden()&&ProjectEntity(ReconEnemy,Screen),TEXT("completed_pole_reveals_real_enemy"));if(ProjectEntity(ReconEnemy,Screen))Check(Pick(Screen,false)==ReconEnemy,TEXT("revealed_enemy_is_pickable"));auto* HUD=Cast<AGameMatchHUD>(PC->GetHUD());Check(HUD&&HUD->VisibleEnemyMarkers>0&&HUD->FogTriangles>0,TEXT("actual_minimap_marker_and_world_fog_drawn"));Capture(TEXT("recon_02_revealed"));ReconAfter=Elapsed+.5f;ReconStage=5;}
 else if(ReconStage==5){Click(EKeys::Delete);Check(S.CommandHistory().back().Action==Order::Demolish&&S.CommandHistory().back().Entity==ReconPole,TEXT("explicit_pole_demolition"));ReconAfter=Elapsed+.5f;ReconStage=6;}
 else if(ReconStage==6){FVector2D Screen;const auto* P=S.Positions().Find(ReconEnemy);PC->ProjectWorldLocationToScreen(FVector(P->X,P->Y,300),Screen);Check(S.IsDead(ReconPole)&&S.VisibleTo(0,ReconEnemy)&&!WorldObjects[ReconEnemy]->IsHidden(),TEXT("pole_loss_keeps_discovered_area_revealed"));Check(ProjectEntity(ReconEnemy,TestPointer)&&Pick(Screen,false)==ReconEnemy,TEXT("discovered_enemy_remains_pickable"));auto* HUD=Cast<AGameMatchHUD>(PC->GetHUD());Check(HUD&&HUD->VisibleEnemyMarkers>0,TEXT("discovered_enemy_retained_on_minimap"));Capture(TEXT("recon_03_lost"));Selected={13};OrderMove(ReconGoal+FVector(2000,0,0));ReconStage=7;}
 else if(ReconStage==7&&S.VisibleTo(0,ReconEnemy)){Click(EKeys::T);ReconAfter=Elapsed+.4f;ReconStage=8;}
 else if(ReconStage==8){Check(!WorldObjects[ReconEnemy]->IsHidden()&&!S.Find(13)->Target,TEXT("ordered_scout_reveals_without_attacking"));Capture(TEXT("recon_04_scout"));OrderMove(ReconGoal-FVector(1600,0,0));ReconStage=9;}
 else if(ReconStage==9&&!S.Positions().Find(13)->Moving){Check(S.Find(13)->Target==0,TEXT("scout_does_not_acquire_enemy"));ReconAfter=Elapsed+.4f;ReconStage=10;}

 else if(ReconStage==10){for(const auto& E:S.Objects()){if(E.second.Native.NativeType()==SymbolId("CRobotAssemblyBay"))ReconBay=E.first;if(E.second.Native.Owner()==1&&S.Positions().Find(E.first)->Battlefield==FatigueMatch::Layer::Underground)ReconUnderEnemy=E.first;}Check(ReconBay&&ReconUnderEnemy,TEXT("new_recon_inventory_fixture"));if(!ReconBay||!ReconUnderEnemy){ReconStage=99;}else{const auto* P=S.Positions().Find(ReconBay);Focus=FVector(P->X,P->Y,400);TargetDistance=10000;TestKey(EKeys::F2);Selected.Empty();ReconAfter=Elapsed+.5f;ReconStage=11;}}
 else if(ReconStage==11){const auto* P=S.Positions().Find(ReconUnderEnemy);Check(!S.TerrainKnown(0,FatigueMatch::Layer::Underground,P->X,P->Y)&&!S.VisibleTo(0,ReconUnderEnemy)&&WorldObjects[ReconUnderEnemy]->IsHidden(),TEXT("unexplored_underground_hides_terrain_and_enemy"));Capture(TEXT("recon_05_underground_shroud"));ReconAfter=Elapsed+.5f;ReconStage=12;}
 else if(ReconStage==12){TestKey(EKeys::F1);Selected={ReconBay};Check(Choice(20,0),TEXT("choose_recon_assembly_right_arm"));ReconStage=13;}
 else if(ReconStage>=13&&ReconStage<=15){Check(Choice(20,uint32(ReconStage-12)),TEXT("choose_recon_assembly_remaining_parts"));++ReconStage;}
 else if(ReconStage==16){Check(Choice(21),TEXT("choose_recon_crew"));ReconStage=17;}
 else if(ReconStage==17){Check(S.CanAssemble(ReconBay)&&Choice(22),TEXT("explicit_recon_component_assembly"));ReconStage=bReconPassed?18:99;}
 else if(ReconStage==18){for(const auto& U:S.AssemblyState().Units)if(U.second.Parts[2].Type==SymbolId("CReconLegs")&&U.second.Parts[3].Type==SymbolId("CReconTorso"))ReconUnit=U.first;if(ReconUnit){Check(HasWorldGeometry(ReconUnit)&&S.VisionRadius(ReconUnit,FatigueMatch::Layer::Surface)==6000&&S.Find(ReconUnit)->Target==0,TEXT("assembled_recon_parts_expand_vision_without_orders"));Selected={ReconUnit};Capture(TEXT("recon_06_assembled"));ReconAfter=Elapsed+.4f;ReconStage=19;}}
 else if(ReconStage==19){TestKey(EKeys::F2);ReconAfter=Elapsed+.5f;ReconStage=20;}
 else if(ReconStage==20){const auto* P=S.Positions().Find(ReconUnderEnemy);Check(S.VisibleTo(0,ReconUnderEnemy)&&S.TerrainKnown(0,FatigueMatch::Layer::Underground,P->X,P->Y)&&!WorldObjects[ReconUnderEnemy]->IsHidden(),TEXT("surface_recon_legs_reveal_underground_enemy_and_shroud"));Capture(TEXT("recon_07_underground_revealed"));ReconAfter=Elapsed+.4f;ReconStage=21;}
 else if(ReconStage==21){TestKey(EKeys::F1);Selected={ReconUnit};TestKey(EKeys::C);ReconAfter=Elapsed+.4f;ReconStage=22;}
 else if(ReconStage==22){Check((S.Find(ReconUnit)->Detached&4)&&S.VisionRadius(ReconUnit,FatigueMatch::Layer::Underground)==0&&S.VisionRadius(ReconUnit,FatigueMatch::Layer::Surface)==3600,TEXT("lost_recon_legs_remove_cross_layer_vision_torso_survives"));TestKey(EKeys::F2);ReconAfter=Elapsed+.5f;ReconStage=23;}
 else if(ReconStage==23){const auto* P=S.Positions().Find(ReconUnderEnemy);Check(S.VisibleTo(0,ReconUnderEnemy)&&S.TerrainKnown(0,FatigueMatch::Layer::Underground,P->X,P->Y)&&!WorldObjects[ReconUnderEnemy]->IsHidden(),TEXT("explored_underground_stays_clear_after_sensor_loss"));Capture(TEXT("recon_08_underground_fog"));ReconAfter=Elapsed+.5f;ReconStage=24;}
 if((ReconStage==24&&Elapsed>ReconAfter)||Elapsed>100||ReconStage==99){const bool Passed=bReconPassed&&ReconStage==24;FFileHelper::SaveStringToFile(Passed?TEXT("{\"passed\":true,\"surface_fog\":true,\"ordered_imaging_pole\":true,\"hidden_render_pick_minimap\":true,\"pole_loss_and_mobile_scout\":true,\"underground_shroud_and_fog\":true,\"assembled_recon_parts_and_loss\":true,\"original_numeric_parity\":false}"):TEXT("{\"passed\":false}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("recon.json")));ReconStage=100;FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);}}

void AGameMatchPawn::TestRecovery(){bTestPointer=true;const auto& S=Match()->GameState();auto* PC=Cast<APlayerController>(GetController());if(!PC||Elapsed<RecoveryAfter||S.Tick()<RecoveryWait)return;
 auto Check=[&](bool V,const TCHAR* Name){bRecoveryPassed&=V;UE_LOG(LogGameRTS,Display,TEXT("RecoveryCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
 auto Click=[&](FKey Key){TestKey(Key);if(Key==EKeys::LeftMouseButton||Key==EKeys::RightMouseButton)TestKey(Key,IE_Released);RecoveryWait=S.Tick()+1;};
 auto Button=[&](uint8 Action,uint32 Type,uint8 Slot=0){const auto B=BaseButtons();for(int I=0;I<B.Num();++I)if(B[I].Action==Action&&B[I].Type==Type&&B[I].Slot==Slot){TestPointer=BaseButtonRect(I).GetCenter();Click(EKeys::LeftMouseButton);return true;}return false;};
 const Workshop::Recipe Foreign{SymbolId("CHomingMissilesArm"),1};
 if(RecoveryStage==0&&Elapsed>3){for(const auto& E:S.Objects()){if(E.second.Native.NativeType()==SymbolId("CRobotAssemblyBay"))RecoveryBay=E.first;if(E.second.Native.NativeType()==SymbolId("CResearchFacility"))RecoveryLab=E.first;if(E.second.Native.NativeType()==SymbolId("CRobotPartFactory"))RecoveryFactory=E.first;}for(const auto& P:S.PartsState().Parts)if(P.second.Part==Foreign)RecoveryPart=P.first;if(!RecoveryBay||!RecoveryLab||!RecoveryFactory||!RecoveryPart){Check(false,TEXT("recovery_fixture"));RecoveryStage=99;}else{const auto* P=S.Positions().Find(RecoveryBay);Focus=FVector(P->X-600,P->Y,400);Yaw=270;Pitch=65;TargetDistance=10000;const auto* T=S.Positions().Find(13);RecoveryReturn=FVector(T->X,T->Y,0);Selected={13};RecoveryAfter=Elapsed+.4f;RecoveryStage=1;}}
 else if(RecoveryStage==1){const auto* C=S.PartsState().Find(RecoveryPart);PC->ProjectWorldLocationToScreen(FVector(C->X,C->Y,120),TestPointer);Click(EKeys::RightMouseButton);Check(S.CommandHistory().back().Action==Order::Pickup,TEXT("actual_rmb_picks_captured_arm"));RecoveryStage=2;}
 else if(RecoveryStage==2&&S.PartsState().Cargo(13)){Capture(TEXT("recovery_01_picked_up"));ProjectEntity(RecoveryBay,TestPointer);Click(EKeys::RightMouseButton);Check(S.CommandHistory().back().Action==Order::Deliver,TEXT("actual_rmb_delivers_to_bay"));RecoveryStage=3;}
 else if(RecoveryStage==3&&S.PartsState().Find(RecoveryPart)->Bay==RecoveryBay){Check(!S.PartsState().Knows(0,0,Foreign),TEXT("captured_arm_has_not_been_researched"));Selected={1};ProjectEntity(RecoveryBay,TestPointer);Click(EKeys::RightMouseButton);Check(S.CommandHistory().back().Action==Order::Dock,TEXT("existing_combot_rmb_returns_for_refit"));RecoveryStage=4;}
 else if(RecoveryStage==4&&S.DockedAt(1)==RecoveryBay){Check(Button(26,RecoveryPart,0),TEXT("stored_foreign_arm_is_real_refit_button"));RecoveryStage=5;}
 else if(RecoveryStage==5){Check(!S.PartsState().Find(RecoveryPart)&&S.AssemblyState().Units.contains(1)&&S.AssemblyState().Units.at(1).Parts[0]==Foreign&&!S.PartsState().Knows(0,0,Foreign),TEXT("foreign_arm_equipped_on_existing_combot_before_research"));Check(S.VisualState().For(1)[0]==2&&S.Battle().World.Fighters[0].Weapons[0].Kind==CombatSample::Weapon::Missile,TEXT("captured_model_origin_and_real_weapon_preserved"));Capture(TEXT("recovery_02_foreign_refit"));RecoveryAfter=Elapsed+.4f;RecoveryStage=50;}
 else if(RecoveryStage==50){auto* HUD=Cast<AGameMatchHUD>(PC->GetHUD());Check(HUD&&HUD->FloatingDamageCount()==0,TEXT("refit_does_not_report_fake_combat_damage"));Selected={RecoveryLab};RecoveryAfter=Elapsed+.3f;RecoveryStage=6;}
 else if(RecoveryStage==6){Check(Button(10,Foreign.Type,1),TEXT("installed_unfamiliar_part_is_research_choice"));RecoveryStage=7;}
 else if(RecoveryStage==7&&S.PartsState().Research.contains(RecoveryLab)&&S.PartsState().Research.at(RecoveryLab).Progress>0){Capture(TEXT("recovery_03_research"));RecoveryStage=8;}
 else if(RecoveryStage==8&&S.PartsState().Knows(0,0,Foreign)){Selected={RecoveryFactory};Check(Button(8,Foreign.Type,1),TEXT("researched_variant_can_be_manufactured"));RecoveryStage=9;}
 else if(RecoveryStage==9){uint32 Produced=0;for(const auto& P:S.PartsState().Parts)if(P.second.Part==Foreign&&!P.second.Bay&&!P.second.Carrier)Produced=P.first;if(Produced){Check(CargoActors.Contains(Produced)&&CargoActors[Produced].IsValid()&&S.VisualState().Part(Produced)==2,TEXT("captured_variant_manufacture_creates_real_part_with_captured_design"));Focus=FVector(S.Positions().Find(RecoveryFactory)->X,S.Positions().Find(RecoveryFactory)->Y,400);Capture(TEXT("recovery_04_manufactured"));RecoveryAfter=Elapsed+.5f;RecoveryStage=10;}}
 else if(RecoveryStage==10){bool Found=false;for(int X=0;X<=8000&&!Found;X+=1000){const auto Q=S.Navigation().Inflated(200).Nearest({X,-6500});if(!S.VisibleAt(0,FatigueMatch::Layer::Surface,Q.X,Q.Y)&&std::hypot(double(Q.X-RecoveryReturn.X),double(Q.Y-RecoveryReturn.Y))>4500){RecoveryGoal=FVector(Q.X,Q.Y,0);Found=true;}}Check(Found,TEXT("initially_undiscovered_scout_destination"));Focus=RecoveryGoal+FVector(0,0,400);Selected={13};RecoveryAfter=Elapsed+.4f;RecoveryStage=11;}
 else if(RecoveryStage==11){PC->ProjectWorldLocationToScreen(RecoveryGoal,TestPointer);Click(EKeys::RightMouseButton);Check(S.CommandHistory().back().Action==Order::MoveOnly,TEXT("player_orders_scout_into_unknown_area"));RecoveryStage=12;}
 else if(RecoveryStage==12&&S.ExplorationData(FatigueMatch::Layer::Surface).Seen(0,int(RecoveryGoal.X),int(RecoveryGoal.Y))){Capture(TEXT("recovery_05_discovered"));Check(Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(0),0,13,Order::Move,int(RecoveryReturn.X),int(RecoveryReturn.Y),0})==FatigueMatch::Result::Accepted,TEXT("explicit_return_order"));RecoveryStage=13;}
 else if(RecoveryStage==13&&!ReconVision::Covers(S.VisionSources(0),int(RecoveryGoal.X),int(RecoveryGoal.Y))){Check(S.VisibleAt(0,FatigueMatch::Layer::Surface,int(RecoveryGoal.X),int(RecoveryGoal.Y))&&S.ExplorationData(FatigueMatch::Layer::Surface).Seen(0,int(RecoveryGoal.X),int(RecoveryGoal.Y)),TEXT("discovered_area_stays_revealed_outside_all_live_radii"));RecoveryAfter=Elapsed+.5f;RecoveryStage=14;}
 else if(RecoveryStage==14){Capture(TEXT("recovery_06_stays_revealed"));RecoveryAfter=Elapsed+.4f;RecoveryStage=15;}
 if((RecoveryStage==15&&Elapsed>RecoveryAfter)||Elapsed>160||RecoveryStage==99||!bRecoveryPassed){const bool Passed=bRecoveryPassed&&RecoveryStage==15;FFileHelper::SaveStringToFile(Passed?TEXT("{\"passed\":true,\"permanent_discovery\":true,\"actual_pickup_delivery\":true,\"existing_combot_foreign_refit_before_research\":true,\"installed_sample_research_and_manufacture\":true,\"unsupported_specials_pending\":true}"):TEXT("{\"passed\":false}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("recovery.json")));RecoveryStage=100;FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);}}

void AGameMatchPawn::TestFieldRecovery(){bTestPointer=true;const auto& S=Match()->GameState();auto* PC=Cast<APlayerController>(GetController());if(!PC||Elapsed<FieldAfter||S.Tick()<FieldWait)return;
 auto Check=[&](bool V,const TCHAR* Name){bFieldPassed&=V;UE_LOG(LogGameRTS,Display,TEXT("FieldRecoveryCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
 auto Click=[&](FKey Key){TestKey(Key);if(Key==EKeys::LeftMouseButton||Key==EKeys::RightMouseButton)TestKey(Key,IE_Released);FieldWait=S.Tick()+1;};
 auto Aim=[&](uint32 Id){if(auto* M=Models.Find(Id);M&&*M)return PC->ProjectWorldLocationToScreen((*M)->SelectableBounds().GetCenter(),TestPointer);return ProjectEntity(Id,TestPointer);};
 auto TotalHealth=[&](uint32 Id){const auto& F=S.Battle().World.Fighters[S.Battle().Index(Id)];int N=0;for(auto HP:F.Health)N+=HP;return N;};
 const Workshop::Recipe Foreign{SymbolId("CHomingMissilesArm"),1};
 if(FieldStage==0&&Elapsed>3){bool HasBay=false;for(const auto& O:S.Objects())if(O.second.Native.NativeType()==SymbolId("CRobotAssemblyBay"))HasBay=true;for(const auto& U:S.AssemblyState().Units)if(S.Find(U.first)->Native.Owner()==1&&U.second.Parts[0]==Foreign)FieldEnemy=U.first;Check(!HasBay&&FieldEnemy,TEXT("field_scenario_has_no_assembly_bay"));if(!FieldEnemy){FieldStage=99;}else{const auto* P=S.Positions().Find(FieldEnemy);Focus=FVector(P->X-900,P->Y,400);Yaw=270;Pitch=65;TargetDistance=10000;Selected={1};FieldAfter=Elapsed+.4f;FieldStage=1;}}
 else if(FieldStage==1){Aim(FieldEnemy);Click(EKeys::RightMouseButton);Check(S.CommandHistory().back().Action==Order::Target&&S.CommandHistory().back().Target==FieldEnemy,TEXT("player_targets_real_installed_foreign_arm_opponent"));FieldStage=2;}
 else if(FieldStage==2){for(const auto& P:S.PartsState().Parts)if(P.second.SourceUnit==FieldEnemy&&P.second.SourcePart==0)FieldPart=P.first;if(FieldPart){Check(S.PartsState().Find(FieldPart)->Part==Foreign&&S.VisualState().Part(FieldPart)==2,TEXT("actual_combat_sever_yields_foreign_native_arm"));FieldCondition=S.PartsState().Find(FieldPart)->Health;Click(EKeys::T);FieldAfter=Elapsed+2.3f;FieldStage=3;}}
 else if(FieldStage==3){const auto Buttons=BaseButtons();bool Found=false;for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Action==28&&Buttons[I].Type==0){TestPointer=BaseButtonRect(I).GetCenter();Click(EKeys::LeftMouseButton);Found=true;break;}Check(Found&&S.CommandHistory().back().Action==Order::EjectArm,TEXT("real_eject_right_arm_button"));FieldAfter=Elapsed+.4f;FieldStage=4;}
 else if(FieldStage==4)
 {
    uint32 OwnArm=0;
    for(const auto& Entry:S.PartsState().Parts)
        if(Entry.second.SourceUnit==1&&Entry.second.SourcePart==0&&Entry.second.Health>0&&!Entry.second.Carrier&&!Entry.second.Bay)
            OwnArm=Entry.first;
    Check(!S.Battle().World.Fighters[0].ArmAttached&&OwnArm,TEXT("ejected_arm_is_recoverable_on_battlefield"));
    const auto* Actor=CargoActors.Find(OwnArm);
    if(!Actor||!Actor->IsValid()){FieldStage=99;return;}
    Capture(TEXT("field_01_ejected"));
    Check(PC->ProjectWorldLocationToScreen((*Actor)->GetComponentsBoundingBox(true).GetCenter(),TestPointer)
        &&PickCargo(TestPointer)==OwnArm,TEXT("own_arm_mesh_is_clickable"));
    Click(EKeys::LeftMouseButton);
    Check(S.CommandHistory().back().Action==Order::FieldFit&&S.CommandHistory().back().Target==OwnArm,
        TEXT("left_click_recovers_own_arm"));
    FieldStage=40;
 }
 else if(FieldStage==40&&S.Battle().World.Fighters[0].ArmAttached)
 {
    Check(Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(0),0,1,Order::EjectArm,0})
        ==FatigueMatch::Result::Accepted,TEXT("empty_slot_for_foreign_arm_test"));
    FieldStage=41;
 }
 else if(FieldStage==41&&!S.Battle().World.Fighters[0].ArmAttached)
 {
    const auto* Actor=CargoActors.Find(FieldPart);
    if(!Actor||!Actor->IsValid())return;
    Check(PC->ProjectWorldLocationToScreen((*Actor)->GetComponentsBoundingBox(true).GetCenter(),TestPointer)
        &&PickCargo(TestPointer)==FieldPart,TEXT("foreign_arm_mesh_is_clickable"));
    Click(EKeys::RightMouseButton);
    Check(S.CommandHistory().back().Action==Order::FieldFit&&S.CommandHistory().back().Target==FieldPart,
        TEXT("combot_rmb_dropped_arm_orders_field_fit"));
    FieldStage=5;
 }
 else if(FieldStage==5&&!S.PartsState().Find(FieldPart)){Check(S.AssemblyState().Units.at(1).Parts[0]==Foreign&&S.Battle().World.Fighters[0].ArmAttached&&S.Battle().World.Fighters[0].Health[0]==int(FieldCondition)&&S.VisualState().For(1)[0]==2,TEXT("field_fit_preserves_foreign_recipe_condition_and_geometry_origin"));bool UsedBase=false;for(const auto& C:S.CommandHistory())UsedBase|=C.Action==Order::Dock||C.Action==Order::Deliver||C.Action==Order::Research||C.Action==Order::Pickup;Check(!UsedBase&&!S.DockDestination(1)&&S.Find(1)->Target==0,TEXT("no_truck_bay_research_or_spontaneous_attack_required"));FieldShots=S.Battle().World.Fighters[0].Shots;FieldAfter=Elapsed+.5f;FieldStage=6;}
 else if(FieldStage==6){Check(S.Battle().World.Fighters[0].Shots==FieldShots&&S.Find(1)->Target==0,TEXT("recovered_weapon_waits_for_player_attack_order"));Capture(TEXT("field_02_equipped"));FieldAfter=Elapsed+.4f;FieldStage=7;}
 else if(FieldStage==7){Aim(4);FieldHealth=TotalHealth(4);Click(EKeys::RightMouseButton);Check(S.CommandHistory().back().Action==Order::Target&&S.CommandHistory().back().Target==4,TEXT("player_orders_recovered_weapon_attack"));FieldStage=8;}
 else if(FieldStage==8){for(const auto& P:S.Battle().World.Projectiles)if(P.Shooter==0&&P.Missile){Check(true,TEXT("field_recovered_arm_launches_real_missile"));Capture(TEXT("field_03_missile"));FieldStage=9;break;}}
 else if(FieldStage==9&&TotalHealth(4)<FieldHealth){Check(true,TEXT("field_recovered_weapon_causes_actual_enemy_health_loss"));Click(EKeys::T);Capture(TEXT("field_04_hit"));FieldAfter=Elapsed+.5f;FieldStage=10;}
 if((FieldStage==10&&Elapsed>FieldAfter)||Elapsed>75||!bFieldPassed||FieldStage==99){const bool Passed=bFieldPassed&&FieldStage==10;FFileHelper::SaveStringToFile(Passed?TEXT("{\"passed\":true,\"actual_combat_foreign_sever\":true,\"explicit_eject_and_rmb_field_pickup\":true,\"own_arm_left_click_pickup\":true,\"no_truck_bay_or_research_needed\":true,\"captured_arm_fires_and_hits\":true,\"condition_and_origin_preserved\":true}"):TEXT("{\"passed\":false}"),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("field-recovery.json")));FieldStage=100;FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);}}
