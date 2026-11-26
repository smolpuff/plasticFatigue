#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "../ProofViewer.h"
#include "Engine/StaticMeshActor.h"
using namespace FatigueGame;
namespace {FBox2D Box(HUDRect R){return FBox2D(FVector2D(R.X,R.Y),FVector2D(R.X+R.W,R.Y+R.H));}}
GameHUDLayout AGameMatchPawn::HUDLayout()const{int32 W=1280,H=720;if(auto* PC=Cast<APlayerController>(GetController()))PC->GetViewportSize(W,H);return GameHUDLayout(float(W),float(H));}
FBox2D AGameMatchPawn::MinimapRect()const{return Box(HUDLayout().Map());}
FBox2D AGameMatchPawn::LayerButtonRect(int Index)const{return Box(HUDLayout().Layer(Index));}
FBox2D AGameMatchPawn::LANButtonRect()const{return Box(HUDLayout().Global(3));}
FBox2D AGameMatchPawn::AttackButtonRect()const{return Box(HUDLayout().Order(2));}
FBox2D AGameMatchPawn::StopButtonRect()const{return Box(HUDLayout().Order(1));}
FBox2D AGameMatchPawn::BuildButtonRect()const{return Box(HUDLayout().Order(3));}
FBox2D AGameMatchPawn::BaseButtonRect(int Index)const{const auto L=HUDLayout();const int Count=BaseButtons().Num();HUDCommandPage=FMath::Clamp(HUDCommandPage,0,FMath::Max(0,(Count-1)/L.Slots()));return Box(L.Command(Index,Count,HUDCommandPage));}
bool AGameMatchPawn::CommandVisible(int Index)const{const auto L=HUDLayout();const int Count=BaseButtons().Num();HUDCommandPage=FMath::Clamp(HUDCommandPage,0,FMath::Max(0,(Count-1)/L.Slots()));return Index>=HUDCommandPage*L.Slots()&&Index<FMath::Min(Count,(HUDCommandPage+1)*L.Slots());}
void AGameMatchPawn::ArmMove(){if(Selected.IsEmpty()){Status=TEXT("Select units first");return;}ExitInspection();bAttackTargeting=bRailTargeting=bPlacing=bRazeTargeting=bRallyTargeting=bServiceTargeting=false;bMoveTargeting=true;Status=TEXT("MOVE: choose a destination; right-click or Esc cancels");}
void AGameMatchPawn::MoveAt(FVector2D Point){FVector Goal;if(MinimapRect().IsInside(Point))Goal=MinimapPoint(Point);else if(!Ground(Point,Goal))return;bMoveTargeting=bAttackTargeting=bRailTargeting=bPlacing=bRazeTargeting=bRallyTargeting=bServiceTargeting=false;auto Ids=Selected.Array();Ids.Sort();int Accepted=0;for(auto Id:Ids){const auto& S=Match()->GameState();Accepted+=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Match()->LocalPlayer()),Match()->LocalPlayer(),Id,Order::MoveOnly,int32(FMath::RoundToInt(Goal.X)),int32(FMath::RoundToInt(Goal.Y))})==FatigueMatch::Result::Accepted;}Status=FString::Printf(TEXT("Move ordered: %d"),Accepted);}
bool AGameMatchPawn::HandleHUDClick(FVector2D Point){
 if(LANMenuOpen())return false;const auto L=HUDLayout();
 for(int I=0;I<5;++I)if(Box(L.Global(I)).IsInside(Point)){if(I==0)Pause();else if(I==1)Save();else if(I==2)Load();else if(I==3)ToggleLAN();else TogglePerformance();return true;}
 for(int I=0;I<3;++I)if(LayerButtonRect(I).IsInside(Point)){SetLayer(I);return true;}
 if(MinimapRect().IsInside(Point)){if(bRallyTargeting){RallyAt(Point);return true;}bCloseFollow=false;Focus=MinimapPoint(Point)+FVector(0,0,400);bMapDrag=true;return true;}
 if(Box(L.Order(0)).IsInside(Point)){ArmMove();return true;}
 if(StopButtonRect().IsInside(Point)){StopOrders();return true;}
 if(AttackButtonRect().IsInside(Point)){ArmAttack();return true;}
 if(BuildButtonRect().IsInside(Point)){BeginBuild();return true;}
 const int Count=BaseButtons().Num();if(Count>L.Slots())for(int I=0;I<2;++I)if(Box(L.Page(I)).IsInside(Point)){HUDCommandPage=FMath::Clamp(HUDCommandPage+(I?1:-1),0,(Count-1)/L.Slots());return true;}
 return false;
}

AActor* AGameMatchPawn::HUDSubject(uint32 Id)const{if(const auto* M=Models.Find(Id);M&&*M)return M->Get();if(const auto* M=WorldObjects.Find(Id);M&&*M)return M->Get();return nullptr;}


void AGameMatchPawn::ArmService(ServiceOrder Service)
{
    ExitInspection();
    bMoveTargeting = bAttackTargeting = bRailTargeting = bPlacing = bRazeTargeting = bRallyTargeting = false;
    bSelecting = bRight = bMapDrag = false;
    bServiceTargeting = true;
    ArmedService = Service;
    switch (Service)
    {
    case ServiceOrder::EnterCrew: Status=TEXT("Click an empty friendly Assembly Bay or a powered-down Combot. Right-click cancels."); break;
    case ServiceOrder::Deliver: Status=TEXT("Click a friendly Combot Assembly Bay to deliver the part."); break;
    case ServiceOrder::Harvest: Status=TEXT("Click a discovered energy deposit to extract from it."); break;
    case ServiceOrder::Repair: Status=TEXT("Click a friendly repair target or send aircraft to a hangar."); break;
    }
}

void AGameMatchPawn::CancelService()
{
    bServiceTargeting=false;
    Status=TEXT("Order cancelled.");
}

void AGameMatchPawn::ServiceAt(FVector2D Point)
{
    const auto Player=Match()->LocalPlayer();
    if (ArmedService==ServiceOrder::Harvest)
    {
        FVector GroundPoint;
        if (!Ground(Point,GroundPoint))
            return;
        const auto& State=Match()->GameState();
        const auto* Deposit=State.BaseState().At(FatigueMatch::Layer(ActiveLayer),int32(GroundPoint.X),int32(GroundPoint.Y));
        if (!Deposit || !State.VisibleAt(Player,Deposit->Layer,Deposit->X,Deposit->Y))
        {
            Status=TEXT("Choose a discovered energy deposit, or right-click to cancel.");
            return;
        }
        auto Ids=Selected.Array();
        Ids.Sort();
        int Accepted=0;
        const auto DepositId=Deposit->Id;
        for (const uint32 Id : Ids)
        {
            const auto& Current=Match()->GameState();
            if (Current.CanHarvest(Id,DepositId))
                Accepted+=Match()->SubmitGameCommand({Current.Tick()+1,Current.NextSequence(Player),
                    Player,Id,Order::Harvest,0,0,DepositId})==FatigueMatch::Result::Accepted;
        }
        if (Accepted)
            bServiceTargeting=false;
        Status=Accepted ? FString::Printf(TEXT("Extraction ordered for %d truck(s)."),Accepted)
                        : FString(TEXT("Select a Hover Truck on this layer to extract energy."));
        return;
    }

    const bool EnterCrew=ArmedService==ServiceOrder::EnterCrew;
    const bool Deliver=ArmedService==ServiceOrder::Deliver;
    const uint32 Target=Pick(Point,true);
    auto Ids=Selected.Array();
    Ids.Sort();
    int Accepted=0;
    for (const uint32 Id : Ids)
    {
        const auto& State=Match()->GameState();
        const bool Eligible=EnterCrew ? State.CanEnterCrew(Id,Target) : Deliver ? State.CanDeliverPart(Id,Target) : State.CanOrderRepair(Id,Target);
        if (!Eligible)
            continue;
        Accepted+=Match()->SubmitGameCommand({State.Tick()+1,State.NextSequence(Player),
            Player,Id,EnterCrew?Order::EnterCrew:Deliver?Order::Deliver:Order::Repair,0,0,Target})==FatigueMatch::Result::Accepted;
    }
    if (Accepted)
        bServiceTargeting=false;
    if (EnterCrew)
        Status=Accepted ? FString::Printf(TEXT("Crew re-entry ordered for %d crew(s)."),Accepted)
                        : FString(TEXT("Choose an idle empty friendly bay or a powered-down Combot on this layer."));
    else if (Deliver)
        Status=Accepted ? FString::Printf(TEXT("Delivery ordered for %d truck(s)."),Accepted)
                        : FString(TEXT("Choose a completed friendly assembly bay, or right-click to cancel."));
    else
        Status=Accepted ? FString::Printf(TEXT("Repair ordered for %d unit(s)."),Accepted)
                        : FString(TEXT("Choose a friendly repair target, or right-click to cancel."));
}


void AGameMatchPawn::ArmRally()
{
    const auto& State = Match()->GameState();
    const auto Player = Match()->LocalPlayer();
    for (const uint32 Id : Selected)
    {
        const auto* Entity = State.Find(Id);
        if (!Entity || State.IsDead(Id) || Entity->Native.Owner()!=Player || Entity->Native.IsUnderConstruction()
            || !BaseSystems::SupportsRally(Entity->Native.NativeType()))
            continue;
        bMoveTargeting = bAttackTargeting = bRailTargeting = bPlacing = bRazeTargeting = bServiceTargeting = false;
        bRallyTargeting = true;
        Status = TEXT("Select a rally point on the battlefield or minimap. Esc cancels.");
        return;
    }
    Status = TEXT("Select a completed production building to set a rally point.");
}

void AGameMatchPawn::RallyAt(FVector2D Point)
{
    FVector Destination;
    if (MinimapRect().IsInside(Point))
        Destination = MinimapPoint(Point);
    else if (!Ground(Point, Destination))
        return;

    auto Ids = Selected.Array();
    Ids.Sort();
    const auto Player = Match()->LocalPlayer();
    int Accepted = 0;
    for (const uint32 Id : Ids)
    {
        const auto& State = Match()->GameState();
        const auto* Position = State.Positions().Find(Id);
        if (!Position || int(Position->Battlefield)!=ActiveLayer)
            continue;
        Accepted += Match()->SubmitGameCommand({State.Tick()+1, State.NextSequence(Player), Player, Id,
            Order::Rally, int32(Destination.X), int32(Destination.Y)}) == FatigueMatch::Result::Accepted;
    }
    bRallyTargeting = !Accepted;
    Status = Accepted ? FString::Printf(TEXT("Rally point set for %d building(s)."), Accepted)
                      : FString(TEXT("Choose a rally point on the production building's layer."));
}

void AGameMatchPawn::ClearRally()
{
    bRallyTargeting = false;
    auto Ids = Selected.Array();
    Ids.Sort();
    const auto Player = Match()->LocalPlayer();
    int Accepted = 0;
    for (const uint32 Id : Ids)
    {
        const auto& State = Match()->GameState();
        const auto Factory = State.BaseState().Factories.find(Id);
        if (Factory==State.BaseState().Factories.end() || !Factory->second.Rally)
            continue;
        Accepted += Match()->SubmitGameCommand({State.Tick()+1, State.NextSequence(Player), Player, Id,
            Order::ClearRally}) == FatigueMatch::Result::Accepted;
    }
    Status = FString::Printf(TEXT("Rally point cleared for %d building(s)."), Accepted);
}


void AGameMatchPawn::AircraftLayer()
{
    auto Ids=Selected.Array();
    Ids.Sort();
    const auto Player=Match()->LocalPlayer();
    int Accepted=0;
    for (const uint32 Id : Ids)
    {
        const auto& State=Match()->GameState();
        if (!State.CanDirectFlight(Id))
            continue;
        const auto Layer=State.Positions().Find(Id)->Battlefield;
        const int Destination=Layer==FatigueMatch::Layer::Orbit?0:2;
        Accepted+=Match()->SubmitGameCommand({State.Tick()+1,State.NextSequence(Player),Player,Id,
            Order::Travel,Destination})==FatigueMatch::Result::Accepted;
    }
    Status=Accepted?FString::Printf(TEXT("Layer flight ordered for %d unit(s)."),Accepted)
                   :FString(TEXT("Select aircraft or a flight-equipped Combot on the surface or in orbit."));
}

void AGameMatchPawn::PassageMode()
{
    SetOutpostMode(0);
}

void AGameMatchPawn::SetOutpostMode(int Mode)
{
    auto Ids=Selected.Array();
    Ids.Sort();
    const auto Player=Match()->LocalPlayer();
    int Accepted=0;
    for (const uint32 Id : Ids)
    {
        const auto& State=Match()->GameState();
        const auto* Link=State.OutpostPassage(Id);
        if (!Link || Link->Owner!=Player)
            continue;
        const int DestinationMode=Mode?Mode:int(Link->Mode==Passage::Launch?Passage::Teleport:Passage::Launch);
        Accepted+=Match()->SubmitGameCommand({State.Tick()+1,State.NextSequence(Player),Player,Id,
            Order::PassageMode,DestinationMode})==FatigueMatch::Result::Accepted;
    }
    Status=Accepted?FString::Printf(TEXT("Transport mode ordered for %d outpost(s)."),Accepted)
                   :FString(TEXT("Select a completed outpost to change transport mode."));
}

void AGameMatchPawn::DesignateReceivingOutpost()
{
    auto Ids=Selected.Array();
    Ids.Sort();
    const auto Player=Match()->LocalPlayer();
    for (const uint32 Id : Ids)
    {
        const auto& State=Match()->GameState();
        const auto* Link=State.OutpostPassage(Id);
        if (Link&&Link->Owner==Player&&Match()->SubmitGameCommand({State.Tick()+1,State.NextSequence(Player),
            Player,Id,Order::Primary})==FatigueMatch::Result::Accepted)
        {
            Status=TEXT("Primary outpost designated. Set it to Teleport mode to receive units.");
            return;
        }
    }
    Status=TEXT("Select a completed outpost to designate as the receiver.");
}
