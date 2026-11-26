#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "../ProofViewer.h"
#include "CombinedBattleEffects.h"
#include "LayerTerrainView.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMeshActor.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "HAL/PlatformApplicationMisc.h"

void AGameMatchPawn::EndPlay(const EEndPlayReason::Type Reason)
{CloseLANMenu();Super::EndPlay(Reason);}
void AGameMatchPawn::CloseLANMenu()
{
    if(LANMenu&&GetWorld()&&GetWorld()->GetGameViewport())GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(LANMenu.ToSharedRef());
    LANMenu.Reset();LANEndpoint.Reset();OnlineCodeEntry.Reset();LANHostButton.Reset();LANJoinButton.Reset();
    if(auto* PC=Cast<APlayerController>(GetController())){PC->FlushPressedKeys();FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false);Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);PC->SetInputMode(Mode);}
}
void AGameMatchPawn::CycleSetupFaction(int Seat)
{
    if(Seat>=0 && Seat<2 && !Match()->IsNetworkMatch())SetupFactions[Seat]=(SetupFactions[Seat]+1)%3;
}
void AGameMatchPawn::StartLocalFromMenu()
{
    if(!Match()->NewLocalMatch(SetupFactions[0],SetupFactions[1])){Status=TEXT("Could not start local match");return;}
    CloseLANMenu();ResetLANPresentation();bPresentedLAN=false;
    for(const auto& E:Match()->GameState().Objects())if(!E.second.Native.Owner()&&E.second.Native.NativeType()==FatigueGame::SymbolId("CRobot")){
        const auto* P=Match()->GameState().Positions().Find(E.first);Focus=FVector(P->X,P->Y,400);Selected={E.first};break;
    }
    Status=TEXT("New local match");
}
void AGameMatchPawn::ToggleLAN()
{
    if(LANMenu){CloseLANMenu();return;}
    bSelecting=bRight=bMiddle=bMapDrag=bPlacing=false;
    FString Addresses=TEXT("127.0.0.1 (same computer)");
    TArray<TSharedPtr<FInternetAddr>> Adapters;
    if(auto* S=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);S&&S->GetLocalAdapterAddresses(Adapters))
        for(const auto& A:Adapters){const auto IP=A->ToString(false);if(!IP.Contains(TEXT(":"))&&!IP.StartsWith(TEXT("127."))&&IP!=TEXT("0.0.0.0"))Addresses+=TEXT("   ")+IP;}
    const TWeakObjectPtr<AGameMatchPawn> Self(this);
    auto FactionButton=[Self](int Seat){
        return SNew(SButton).IsEnabled_Lambda([Self](){return Self.IsValid()&&!Self->Match()->IsNetworkMatch();})
        .Text_Lambda([Self,Seat](){
            if(!Self.IsValid()) return FText::GetEmpty();
            const TCHAR* Names[]={TEXT("RimTech"),TEXT("MilAgro"),TEXT("Neuropa")};
            return FText::FromString(FString::Printf(TEXT("%s: %s"),Seat?TEXT("Opponent / guest"):TEXT("Player / host"),Names[Self->SetupFactions[Seat]]));
        }).OnClicked_Lambda([Self,Seat](){if(Self.IsValid())Self->CycleSetupFaction(Seat);return FReply::Handled();});
    };
    LANMenu=SNew(SOverlay)
    +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
    [SNew(SBox).WidthOverride(500)
      [SNew(SBorder).Padding(20)
       [SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,12)[SNew(STextBlock).Text(FText::FromString(TEXT("Match setup")))]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[FactionButton(0)]
            +SHorizontalBox::Slot().FillWidth(1)[FactionButton(1)]]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[SNew(SButton).Text(FText::FromString(TEXT("Start new local match")))
            .IsEnabled_Lambda([Self](){return Self.IsValid()&&!Self->Match()->IsNetworkMatch();})
            .OnClicked_Lambda([Self](){if(Self.IsValid())Self->StartLocalFromMenu();return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[SNew(STextBlock).AutoWrapText(true).Text(FText::FromString(TEXT("Play online with a shared join code, or use the host's IPv4 address for LAN. Both players need this same build.")))]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[SNew(SButton).Text(FText::FromString(TEXT("Host Online (EOS)"))).IsEnabled_Lambda([Self](){return Self.IsValid()&&!Self->Match()->IsNetworkMatch();}).OnClicked_Lambda([Self](){if(Self.IsValid())Self->EnterOnline(true,FString());return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[SAssignNew(OnlineCodeEntry,SEditableTextBox).HintText(FText::FromString(TEXT("Paste online join code")))]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[SNew(SButton).Text(FText::FromString(TEXT("Join Online by Code"))).IsEnabled_Lambda([Self](){return Self.IsValid()&&!Self->Match()->IsNetworkMatch();}).OnClicked_Lambda([Self](){if(Self.IsValid())Self->EnterOnline(false,Self->OnlineCodeEntry->GetText().ToString());return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[SNew(SButton).Text(FText::FromString(TEXT("Copy online join code"))).IsEnabled_Lambda([Self](){return Self.IsValid()&&!Self->Match()->OnlineCode().IsEmpty();}).OnClicked_Lambda([Self](){if(Self.IsValid())FPlatformApplicationMisc::ClipboardCopy(*Self->Match()->OnlineCode());return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[SNew(STextBlock).AutoWrapText(true).Text_Lambda([Self](){return FText::FromString(Self.IsValid()?Self->Match()->OnlineCode():FString());})]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[SAssignNew(LANEndpoint,SEditableTextBox).Text(FText::FromString(TEXT("127.0.0.1:28740"))).HintText(FText::FromString(TEXT("Host IPv4:port")))]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[SAssignNew(LANHostButton,SButton).Text(FText::FromString(TEXT("Host new match"))).IsEnabled_Lambda([Self](){return Self.IsValid()&&!Self->Match()->IsNetworkMatch();}).OnClicked_Lambda([Self](){if(Self.IsValid())Self->EnterLAN(true,Self->LANEndpoint->GetText().ToString());return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[SAssignNew(LANJoinButton,SButton).Text(FText::FromString(TEXT("Join host"))).IsEnabled_Lambda([Self](){return Self.IsValid()&&!Self->Match()->IsNetworkMatch();}).OnClicked_Lambda([Self](){if(Self.IsValid())Self->EnterLAN(false,Self->LANEndpoint->GetText().ToString());return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[SNew(SButton).Text(FText::FromString(TEXT("Leave match / return to local demo"))).IsEnabled_Lambda([Self](){return Self.IsValid()&&Self->Match()->IsNetworkMatch();}).OnClicked_Lambda([Self](){if(Self.IsValid())Self->LeaveLAN();return FReply::Handled();})]
        +SVerticalBox::Slot().AutoHeight().Padding(0,8)[SNew(STextBlock).AutoWrapText(true).Text(FText::FromString(TEXT("Your addresses: ")+Addresses))]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[SNew(STextBlock).AutoWrapText(true).Text_Lambda([Self](){return FText::FromString(Self.IsValid()?Self->Match()->NetworkStatus():FString());})]
        +SVerticalBox::Slot().AutoHeight()[SNew(SButton).Text(FText::FromString(TEXT("Close [F4 / Esc]"))).OnClicked_Lambda([Self](){if(Self.IsValid())Self->CloseLANMenu();return FReply::Handled();})]
       ]]];
    GetWorld()->GetGameViewport()->AddViewportWidgetContent(LANMenu.ToSharedRef(),100);
}
void AGameMatchPawn::ResetLANPresentation()
{
    ExitInspection();BayPanel=BayMenu::Assembly;Selected.Empty();for(auto& Group:Groups)Group.Empty();
    bSelecting=bRight=bMiddle=bMapDrag=bPlacing=bRazeTargeting=bRallyTargeting=bAttackTargeting=bMoveTargeting=bServiceTargeting=bCloseFollow=false;
    for(auto& P:Models)if(P.Value)P.Value->Destroy();Models.Empty();ModelTeams.Empty();ModelDamage.Empty();
    for(auto& P:WallSectionActors)if(P.Value.IsValid())P.Value->Destroy();WallSectionActors.Empty();
    for(auto& P:WallTurretActors)if(P.Value.IsValid())P.Value->Destroy();WallTurretActors.Empty();
    for(auto& P:RailActors)if(P.Value.IsValid())P.Value->Destroy();RailActors.Empty();bRailTargeting=false;
    for(auto& P:UnitWeaponActors)if(P.Value.IsValid())P.Value->Destroy();UnitWeaponActors.Empty();
    for(auto& P:WorldObjects)if(P.Value)P.Value->Destroy();WorldObjects.Empty();WorldObjectTypes.Empty();WorldObjectOwners.Empty();
    for(auto& P:CargoActors)if(P.Value.IsValid())P.Value->Destroy();CargoActors.Empty();StaffViews.Reset();StaffTick=MAX_uint64;
    TArray<uint32> Ruins;RuinPieces.GetKeys(Ruins);for(auto Id:Ruins)ClearFarmPieces(Id);
    PieceBreakAt.Empty();PausedRuinBodies.Empty();RuinVelocity.Empty();RuinAngular.Empty();RuinRest.Empty();
    RuinAt.Empty();DamageStages.Empty();NextDamageSmoke.Empty();
    if(BattleEffects)BattleEffects->Destroy();BattleEffects=GetWorld()->SpawnActor<ACombinedBattleEffects>();
    if(LayerTerrain)LayerTerrain->Destroy();LayerTerrain=GetWorld()->SpawnActor<ALayerTerrainView>();
    BattleRevision=UINT64_MAX;MenuEntity=0;PendingFieldPart=0;ActiveLayer=0;
    if(auto* PC=Cast<APlayerController>(GetController()))if(auto* HUD=Cast<AGameMatchHUD>(PC->GetHUD()))HUD->ResetCombatFeedback();
    SetLayer(0);ResetCamera();PresentedPlayer=255;
}
void AGameMatchPawn::EnterLAN(bool Host,const FString& Endpoint)
{
    if(!Match()->StartLAN(Host,Endpoint,SetupFactions[0],SetupFactions[1])){Status=TEXT("Cannot start LAN match. Check IPv4:port and whether the port is already in use.");return;}
    CloseLANMenu();ResetLANPresentation();bPresentedLAN=true;
    Status=Host?TEXT("LAN host ready; waiting for player 2"):TEXT("Connecting to LAN host");
}
void AGameMatchPawn::EnterOnline(bool Host,const FString& Code)
{
    if(!Match()->StartOnline(Host,Code,SetupFactions[0],SetupFactions[1])){Status=Match()->ConnectionError();return;}
    CloseLANMenu();ResetLANPresentation();bPresentedLAN=true;
    Status=Host?TEXT("Connecting online; reopen Multiplayer to copy your join code"):TEXT("Connecting to online host");
}
void AGameMatchPawn::LeaveLAN()
{CloseLANMenu();Match()->LeaveLAN();ResetLANPresentation();bPresentedLAN=false;Status=TEXT("Returned to local demo");}
void AGameMatchPawn::TickLAN()
{
    if(!Match()->IsNetworkMatch()||!Match()->NetworkReady())return;
    const uint8 Player=Match()->LocalPlayer();
    if(Player!=PresentedPlayer)
    {
        if(!bPresentedLAN)return;
        PresentedPlayer=Player;
        for(const auto& E:Match()->GameState().Objects())if(E.second.Native.Owner()==Player&&E.second.Native.NativeType()==FatigueGame::SymbolId("CRobot"))
        {const auto* P=Match()->GameState().Positions().Find(E.first);Focus=FVector(P->X,P->Y,400);Selected={E.first};break;}
        Status=FString::Printf(TEXT("%s player %u — your units await your orders"),Match()->Transport()->IsOnline()?TEXT("Online"):TEXT("LAN"),Player+1);
    }
}
