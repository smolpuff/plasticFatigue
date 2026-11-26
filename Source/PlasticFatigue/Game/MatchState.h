#pragma once
#include "MobileWalls.h"
#include "WallTurrets.h"
#include "RailSystems.h"
#include "UnitCombat.h"
#include "PartAbilities.h"
#include "../MatchWorld.h"
#include "GameEntity.h"
#include "StateCodec.h"
#include "GridNavigation.h"
#include "DevelopmentBattle.h"
#include "LayerWorld.h"
#include "BaseSystems.h"
#include "Workshop.h"
#include "CombotAssembly.h"
#include "PartWeapons.h"
#include "ElevatorShafts.h"
#include "Technology.h"
#include "CombotVisuals.h"
#include "ReconVision.h"
#include "ExplorationState.h"
#include "RefitState.h"
#include <map>

namespace FatigueGame
{
enum class Order : uint8_t {Move,Stop,Target,Builders,Sever,Weapon,Stance,Hold,Restart,Dig,Travel,PassageMode,Primary,Build,Assist,Demolish,Cancel,Raze,Harvest,Man,Queue,Rally,EndPrebuild,Repair,PartQueue,Pickup,Deliver,DropCargo,Research,TrainCrew,FitPart,AssignCrew,Assemble,SelectArm,Capture,Dock,Refit,EjectArm,FieldFit,InstallWallTurret,CancelWallTurret,InstallReconTurret,CancelReconTurret,ReconSalvo,DefenseDisc,InstallRailTurret,RailShot,PowerPulse,JetFlight,ClearRally,UnloadStoredPart,MoveOnly,EjectCrew,EnterCrew};
constexpr uint8_t LastOrder=uint8_t(Order::EnterCrew);
struct MatchCommand
{
    uint64_t Tick=0,Sequence=0;
    uint8_t Player=0;
    uint32_t Entity=0;
    Order Action=Order::Stop;
    int32_t X=0,Y=0;
    uint32_t Target=0;
};
// One authoritative owner for spatial/native entities, economy, construction,
// commands and save state. Renderer/selection state never owns these values.
class MatchState
{
public:
    static constexpr uint32_t MaxCommands=100000;
    struct Object {GameEntity Native;int32_t Builders=0;uint32_t Target=0;uint8_t Detached=0;bool UserMove=false;NavPoint Destination;std::vector<NavPoint> Route;uint32_t ConstructionBuilder=0;uint8_t StructureAge=0;bool ReturningFire=false;};
    uint64_t Tick() const {return Space.Tick();}
    const FatigueMatch::World& Positions() const {return Space;}
    const std::map<uint32_t,Object>& Objects() const {return Entities;}
    const Object* Find(uint32_t Id) const {auto It=Entities.find(Id);return It==Entities.end()?nullptr:&It->second;}
    const PlayerEconomy& Economy(uint8_t Player) const {return Players[Player<8?Player:0];}
    const CombotVisuals& VisualState()const{return Visuals;}
    const Technology& TechnologyState()const{return Tech;}
    const PartAbilities& AbilityState()const{return Abilities;}
    const CombotAssembly::Crew* FieldCrew(uint32_t Entity)const{
        if(!Entity)return nullptr;
        for(const auto& C:Assembly.Crews)if(C.second.Field==Entity)return &C.second;
        return nullptr;
    }
    bool CanAssignCrew(uint32_t Crew,uint8_t Owner,uint32_t Bay)const{
        if(!Assembly.CrewFree(Crew,Owner,Bay))return false;
        const auto Stored=Assembly.Crews.at(Crew).StoredBay;
        return !Stored||!IsDead(Stored);
    }
    bool PoweredDown(uint32_t Id)const{
        const auto U=Assembly.Units.find(Id);
        return U!=Assembly.Units.end()&&!U->second.Crew&&!IsDead(Id);
    }
    bool CanEjectCrew(uint32_t Id)const{
        const auto* O=Find(Id);const auto* P=Space.Find(Id);
        if(!Base.Enabled||!O||!P||IsDead(Id)||Terrain.InTransit(Id)||!Space.CanSpawnCount(1))return false;
        if(O->Native.NativeType()==SymbolId("CRobotAssemblyBay")){
            const auto B=Assembly.Bays.find(Id);NavPoint Exit;
            return Operable(Id)&&B!=Assembly.Bays.end()&&!B->second.Running
                &&Assembly.CrewFree(B->second.Crew,O->Native.Owner(),Id)&&FactoryExit(Id,SymbolId("CRobotCrew"),Exit);
        }
        if(!Demo.Enabled||Demo.Index(Id)<0||Airborne(Id))return false; // Airborne ejection/landing rules UNKNOWN.
        const auto U=Assembly.Units.find(Id);NavPoint Exit;
        return (U==Assembly.Units.end()?(Assembly.NextCrew<1000000&&Assembly.Crews.size()<10000):U->second.Crew!=0)
            &&CrewExit(Id,Exit,false);
    }
    bool CanEnterCrew(uint32_t Entity,uint32_t Target)const{
        const auto* C=FieldCrew(Entity);const auto* O=Find(Target);
        const auto* P=Space.Find(Entity);const auto* Q=Space.Find(Target);
        if(!Base.Enabled||!C||C->Lost||IsDead(Entity)||!O||!P||!Q||Entity==Target||IsDead(Target)
            ||C->Owner!=O->Native.Owner()||P->Battlefield!=Q->Battlefield||Terrain.InTransit(Entity)
            ||Terrain.InTransit(Target)||O->Native.IsUnderConstruction()||!VisibleTo(C->Owner,Target))return false;
        if(O->Native.NativeType()==SymbolId("CRobotAssemblyBay")){
            const auto B=Assembly.Bays.find(Target);
            return Operable(Target)&&(B==Assembly.Bays.end()||(!B->second.Running&&!B->second.Crew));
        }
        return PoweredDown(Target)&&!Airborne(Target);
    }
    // Manual PDF41: Jet Pack Torso permits unassisted surface/orbit travel
    // and flight across orbital gaps. Surface hover is an explicit saved mode.
    bool HasJetPack(uint32_t Id)const{const auto U=Assembly.Units.find(Id);const int I=Demo.Index(Id);return Base.Enabled&&U!=Assembly.Units.end()&&U->second.Crew&&I>=0&&!IsDead(Id)&&U->second.Parts[3].Type==SymbolId("CJetPackTorso")&&Demo.World.Fighters[I].Health[3]>0;}
    bool OrbitalJetFlight(uint32_t Id)const{const auto* P=Space.Find(Id);return P&&P->Battlefield==FatigueMatch::Layer::Orbit&&HasJetPack(Id);}
    const LayerLink* OutpostPassage(uint32_t Id) const
    {
        const auto* Outpost = Find(Id);
        if (!Terrain.Enabled || !Outpost || IsDead(Id) || Outpost->Native.IsUnderConstruction()
            || Outpost->Native.NativeType()!=SymbolId("COutpost"))
            return nullptr;
        for (const auto& Link : Terrain.Links)
            if (Link.Source==Id && Link.Owner==Outpost->Native.Owner() && Link.Mode!=Passage::Elevator)
                return &Link;
        return nullptr;
    }
    bool CanDirectFlight(uint32_t Id)const{const auto* P=Space.Find(Id);return P&&CanTravel(Id,0,P->Battlefield==FatigueMatch::Layer::Orbit?0:2);}
    bool SurfaceJetFlight(uint32_t Id)const{return Abilities.SurfaceJets.contains(Id)&&HasJetPack(Id);}
    bool Airborne(uint32_t Id)const{const auto* P=Space.Find(Id);return P&&(P->Type==FatigueMatch::Kind::Aircraft||SurfaceJetFlight(Id)||OrbitalJetFlight(Id));}
    int CombotElevation(uint32_t Id)const{return SurfaceJetFlight(Id)?1400:OrbitalJetFlight(Id)?120:0;}
    int CombatHeight(uint32_t Id)const{const auto* P=Space.Find(Id);return !P?0:Demo.Index(Id)>=0&&Airborne(Id)?CombotElevation(Id)+470:P->Type==FatigueMatch::Kind::Aircraft?AircraftHeight(P->Battlefield):220;}
    bool CanJetFlight(uint32_t Id,bool Takeoff)const{
        const auto* P=Space.Find(Id);const auto* O=Find(Id);if(!P||!O||!HasJetPack(Id)||Terrain.InTransit(Id)||P->Battlefield!=FatigueMatch::Layer::Surface||Takeoff==SurfaceJetFlight(Id))return false;
        if(Takeoff)return !(O->Detached&4)&&!AirDefenseAt(O->Native.Owner(),P->Battlefield,{P->X,P->Y});
        return JetLandingClear(Id,P->X,P->Y);
    }
    bool JetLandingClear(uint32_t Id,int X,int Y)const{
        const auto* P=Space.Find(Id);if(!P||!HasJetPack(Id)||P->Battlefield==FatigueMatch::Layer::Underground||!Navigation(P->Battlefield).Inflated(Footprint(Id)).Free(X,Y))return false;
        for(const auto& U:Space.Entities())if(U.Id!=Id&&U.Battlefield==P->Battlefield&&!Airborne(U.Id)&&!IsDead(U.Id)&&!Terrain.InTransit(U.Id)&&std::hypot(double(U.X-X),double(U.Y-Y))<Footprint(Id)+Footprint(U.Id))return false;
        for(const auto& W:WallSections())if(W.Layer==uint8_t(P->Battlefield)&&MobileWalls::DistanceSquared({X,Y},W.From,W.To)<(Footprint(Id)+MobileWalls::HalfThickness)*(Footprint(Id)+MobileWalls::HalfThickness))return false;
        return true;
    }

    bool CanPowerPulse(uint32_t Id)const{const auto U=Assembly.Units.find(Id);const auto* O=Find(Id);const auto Ready=Abilities.Pulses.find(Id);return Base.Enabled&&O&&!PoweredDown(Id)&&U!=Assembly.Units.end()&&U->second.Parts[2].Type==SymbolId("CPowerPulseLegs")&&!(O->Detached&4)&&!IsDead(Id)&&!Airborne(Id)&&!Terrain.InTransit(Id)&&(Ready==Abilities.Pulses.end()||Ready->second.ReadyAt<=Tick());}
    const UnitCombat& UnitCombatState()const{return Conventional;}
    bool IsDirectTarget(uint32_t Id)const{const auto* P=Space.Find(Id);return IsBuilding(Id)||(P&&(P->Type==FatigueMatch::Kind::GroundVehicle||P->Type==FatigueMatch::Kind::Crew||P->Type==FatigueMatch::Kind::Aircraft));}
    bool CombotTargetAllowed(uint32_t Id,uint32_t Target)const{const auto* Q=Space.Find(Target);const int I=Demo.Index(Id);if(!Q||I<0||PoweredDown(Id))return false;const auto& F=Demo.World.Fighters[I];if(Airborne(Id)&&(F.Mode==2||Demo.World.Gun(I)<0))return false;if(!Airborne(Target))return true;const auto U=Assembly.Units.find(Id);return U!=Assembly.Units.end()&&F.Mode!=2&&Demo.World.Gun(I)>=0&&U->second.Parts[F.ActiveArm].Type==SymbolId("CGattlingGunArm");}
    bool UnitTargetAllowed(uint32_t Id,uint32_t Target,bool RequireSight=true)const{const auto* A=Find(Id);const auto* B=Find(Target);const auto* P=Space.Find(Id);const auto* Q=Space.Find(Target);return A&&B&&P&&Q&&UnitCombat::Supported(A->Native.NativeType())&&!IsDead(Id)&&!IsDead(Target)&&A->Native.Owner()!=B->Native.Owner()&&!Terrain.InTransit(Id)&&!Terrain.InTransit(Target)&&P->Battlefield==Q->Battlefield&&(!Airborne(Target)||UnitCombat::Get(A->Native.NativeType()).AirTargets)&&!Camouflaged(Target)&&(!RequireSight||VisibleTo(A->Native.Owner(),Target));}
    const RailSystems& RailState()const{return Rails;}
    bool CanInstallRail(uint32_t Id,uint32_t Type)const{const auto* O=Find(Id);return Base.Enabled&&O&&O->Native.NativeType()==SymbolId("CRailGun")&&RailSystems::Kind(Type)<=2&&!Rails.Mounts.contains(Id)&&Operable(Id)&&Space.Find(Id)->Battlefield!=FatigueMatch::Layer::Underground&&Players[O->Native.Owner()].CanAfford(0,EntityTypeCatalog::Parameters(Type,O->Native.FactionSlot())->BaseCost);}
    bool CanInstallRecon(uint32_t Id)const{return CanInstallRail(Id,RailSystems::Turret(0));}
    bool CanFireRail(uint32_t Id,int X,int Y,int Layer)const{
        const auto* O=Find(Id);const auto* P=Space.Find(Id);const auto M=Rails.Mounts.find(Id);
        if(!Base.Enabled||!O||!P||O->Native.NativeType()!=SymbolId("CRailGun")||!Operable(Id)||M==Rails.Mounts.end()||M->second.Kind==0||M->second.Progress<1||M->second.Cooldown||Layer<0||Layer>2||P->Battlefield==FatigueMatch::Layer::Underground||!Coordinate(X)||!Coordinate(Y)||Navigation(FatigueMatch::Layer(Layer)).Index(X,Y)<0||Rails.Shells.size()>=512)return false;
        if(M->second.Kind==1?Layer==1:Layer!=1)return false;
        const auto* D=UnitCatalog::Find(RailSystems::Payload(M->second.Kind),O->Native.FactionSlot());const double Distance=std::hypot(double(X-P->X),double(Y-P->Y));
        return Distance>=RailSystems::MinimumRange&&Distance<=RailSystems::MaximumRange&&D&&Players[O->Native.Owner()].CanAfford(0,D->BaseCost);
    }

    bool CanFireRecon(uint32_t Id,int X,int Y)const{
        const auto* O=Find(Id);const auto* P=Space.Find(Id);const auto M=Rails.Mounts.find(Id);
        if(!Base.Enabled||!O||!P||O->Native.NativeType()!=SymbolId("CRailGun")||!Operable(Id)||M==Rails.Mounts.end()||M->second.Kind!=0||M->second.Progress<1||M->second.Cooldown||P->Battlefield==FatigueMatch::Layer::Underground||!Coordinate(X)||!Coordinate(Y)||Navigation(P->Battlefield).Index(X,Y)<0||Rails.Poles.size()+RailSystems::SalvoSize>512||Rails.NextSalvo>=10000000||!Space.CanSpawnCount(RailSystems::SalvoSize))return false;
        const double D=std::hypot(double(X-P->X),double(Y-P->Y));const auto* Pole=EntityTypeCatalog::Parameters(SymbolId("CImagingPole"),O->Native.FactionSlot());
        return D>=RailSystems::MinimumRange&&D<=RailSystems::MaximumRange&&Players[O->Native.Owner()].CanAfford(0,Pole->BaseCost*RailSystems::SalvoSize);
    }
    const WallTurrets& WallTurretState()const{return Turrets;}
    bool CanInstallWallTurret(uint32_t Id,uint32_t Type)const{
        const auto* O=Find(Id);const auto* P=Space.Find(Id);
        if(!Base.Enabled||!O||!P||O->Native.NativeType()!=SymbolId("CMobileWall")||!WallTurrets::Type(Type)||Turrets.Mounts.contains(Id)||!Operable(Id)||P->Moving||!O->Route.empty()||Terrain.InTransit(Id))return false;
        const auto* D=EntityTypeCatalog::Parameters(Type,O->Native.FactionSlot());
        return D&&Players[O->Native.Owner()].CanAfford(D->BaseManpower,D->BaseCost);
    }
    bool WallTurretTarget(uint32_t Wall,uint32_t Target)const{
        const auto M=Turrets.Mounts.find(Wall);const auto* O=Find(Wall);const auto* T=Find(Target);const auto* P=Space.Find(Wall);const auto* Q=Space.Find(Target);
        return M!=Turrets.Mounts.end()&&M->second.Progress>=1&&O&&T&&P&&Q&&!IsDead(Wall)&&!IsDead(Target)&&!Terrain.InTransit(Target)&&O->Native.Owner()!=T->Native.Owner()&&P->Battlefield==Q->Battlefield&&WallTurrets::Air(M->second.Type)==Airborne(Target)&&VisibleTo(O->Native.Owner(),Target);
    }
    bool FogEnabled()const{return Base.Enabled;}
    int VisionRadius(uint32_t Id,FatigueMatch::Layer L)const{const auto* O=Find(Id);const auto* P=Space.Find(Id);if(!O||!P||L==FatigueMatch::Layer::Orbit||NeutralStructure(Id)||!Operable(Id)||Terrain.InTransit(Id))return 0;bool Legs=false,Torso=false,Sonar=false;if(auto U=Assembly.Units.find(Id);U!=Assembly.Units.end()){Legs=U->second.Parts[2].Type==SymbolId("CReconLegs")&&!(O->Detached&4);Sonar=U->second.Parts[2].Type==SymbolId("CSonarLegs")&&!(O->Detached&4);Torso=U->second.Parts[3].Type==SymbolId("CReconTorso");}if(P->Battlefield!=L&&!((Legs||Sonar)&&P->Battlefield==FatigueMatch::Layer::Surface&&L==FatigueMatch::Layer::Underground))return 0;if(Sonar&&L==FatigueMatch::Layer::Underground)return 4200;if(Legs)return Torso?6000:4200;if(Torso&&L==FatigueMatch::Layer::Surface)return 3600;return O->Native.NativeType()==SymbolId("CImagingPole")?ReconVision::PoleRadius:IsBuilding(Id)?ReconVision::StructureRadius:ReconVision::MobileRadius;}
    std::vector<ReconVision::Source> VisionSources(uint8_t Owner,FatigueMatch::Layer L=FatigueMatch::Layer::Surface)const{std::vector<ReconVision::Source> Out;if(Owner>=8)return Out;for(const auto& E:Entities)if(E.second.Native.Owner()==Owner){const int Radius=VisionRadius(E.first,L);if(Radius>0){const auto* P=Space.Find(E.first);Out.push_back({P->X,P->Y,Radius});}}return Out;}
    bool VisibleAt(uint8_t Owner,FatigueMatch::Layer L,int X,int Y)const{return Owner<8&&(!FogEnabled()||L==FatigueMatch::Layer::Orbit||ExplorationData(L).Seen(Owner,X,Y)||ReconVision::Covers(VisionSources(Owner,L),X,Y));}
    bool TerrainKnown(uint8_t Owner,FatigueMatch::Layer L,int X,int Y)const{return Owner<8&&(!FogEnabled()||L!=FatigueMatch::Layer::Underground||Exploration.Seen(Owner,X,Y)||VisibleAt(Owner,L,X,Y));}
    const ExplorationState& ExplorationData(FatigueMatch::Layer L=FatigueMatch::Layer::Underground)const{return L==FatigueMatch::Layer::Surface?SurfaceExploration:Exploration;}
    bool CamoFieldActive(uint32_t Id)const{const auto U=Assembly.Units.find(Id);const auto* O=Find(Id);const int I=Demo.Index(Id);if(!Base.Enabled||!O||U==Assembly.Units.end()||I<0||U->second.Parts[3].Type!=SymbolId("CGRPCammoTorso")||!Operable(Id)||Terrain.InTransit(Id))return false;const auto& F=Demo.World.Fighters[I];if((O->Target&&Find(O->Target)&&Find(O->Target)->Native.Owner()!=O->Native.Owner())||F.AttackAge>=0||Demo.World.Tick-F.LastShot<30)return false;auto Pulse=Abilities.Pulses.find(Id);return Pulse==Abilities.Pulses.end()||Pulse->second.ReadyAt<=Tick()||Pulse->second.ReadyAt-Tick()<=PartAbilities::PulseCooldown-30;}
    bool Camouflaged(uint32_t Id)const{const auto* O=Find(Id);const auto* P=Space.Find(Id);if(!O||!P||IsDead(Id)||NeutralStructure(Id)||Terrain.InTransit(Id))return false;for(const auto& U:Assembly.Units)if(Find(U.first)->Native.Owner()==O->Native.Owner()&&Space.Find(U.first)->Battlefield==P->Battlefield&&CamoFieldActive(U.first)){const auto* Q=Space.Find(U.first);if(std::hypot(double(P->X-Q->X),double(P->Y-Q->Y))<=2400)return true;}return false;}
    bool VisibleTo(uint8_t Owner,uint32_t Id)const{const auto* O=Find(Id);const auto* P=Space.Find(Id);return Owner<8&&O&&P&&!Terrain.InTransit(Id)&&(O->Native.Owner()==Owner&&!NeutralStructure(Id)||(!Camouflaged(Id)&&VisibleAt(Owner,P->Battlefield,P->X,P->Y)));}
    bool NeutralStructure(uint32_t Id)const{return Tech.Neutral.contains(Id);}
    unsigned TechnologyCount(uint8_t Owner,uint32_t Type)const{unsigned N=0;for(const auto& E:Entities)if(E.second.Native.Owner()==Owner&&E.second.Native.NativeType()==Type&&!Tech.Neutral.contains(E.first)&&Operable(E.first))++N;return N;}
    unsigned AILLevel(uint8_t Owner)const{return Base.Enabled?TechnologyCount(Owner,SymbolId("CAIFacility")):0;}
    float WorkforceBonus(uint8_t Owner)const{return Technology::Bonus(AILLevel(Owner));}
    float AttackBonus(uint8_t Owner)const{return Base.Enabled?Technology::Bonus(TechnologyCount(Owner,SymbolId("CAttackEnhancer"))):0;}
    float DefenseBonus(uint8_t Owner)const{return Base.Enabled?Technology::Bonus(TechnologyCount(Owner,SymbolId("CDefenseEnhancer"))):0;}
    float ConstructionBonus(uint8_t Owner)const{return Base.Enabled?Technology::Bonus(TechnologyCount(Owner,SymbolId("CConstructionEnhancer"))):0;}
    float RequiredPeople(const UnitDefinition& D,uint8_t Owner)const{return ManpowerRequirement(D,(D.PointerCapabilities&1)?WorkforceBonus(Owner):0);}
    uint32_t SpawnHedoth(uint32_t Type,FatigueMatch::Layer L,int X,int Y){if(!Base.Enabled||!Technology::Hedoth(Type))return 0;auto Id=Spawn(7,0,FatigueMatch::Kind::GroundVehicle,L,Type,X,Y,0);if(Id)Tech.Neutral.insert(Id);return Id;}
    bool CanCapture(uint32_t Truck,uint32_t Target)const{const auto* A=Find(Truck);const auto* B=Find(Target);return Base.Enabled&&A&&B&&A->Native.NativeType()==SymbolId("CDrillTruck")&&Technology::Hedoth(B->Native.NativeType())&&VisibleTo(A->Native.Owner(),Target)&&!IsDead(Truck)&&!IsDead(Target)&&!B->Native.IsUnderConstruction()&&!Terrain.InTransit(Truck)&&Space.Find(Truck)->Battlefield==Space.Find(Target)->Battlefield&&(NeutralStructure(Target)||A->Native.Owner()!=B->Native.Owner());}
    const ElevatorShafts& ShaftsState()const{return Shafts;}
    static bool BuilderKindMatches(uint32_t BuilderType,uint32_t Type){return BuilderType==SymbolId(ElevatorShafts::Type(Type)?"CDrillTruck":"CHoverTruck");}
    bool CompatibleBuilder(uint32_t Builder,uint32_t Type)const{const auto* O=Find(Builder);if(!O)return false;return (!ElevatorShafts::Type(Type)||Base.Enabled)&&BuilderKindMatches(O->Native.NativeType(),Type);}
    const CombotAssembly& AssemblyState()const{return Assembly;}
    const Workshop& PartsState()const{return Parts;}
    std::vector<Workshop::Recipe> Recipes(uint32_t Factory)const{std::vector<Workshop::Recipe> Result;const auto* O=Find(Factory);if(!O)return Result;for(size_t I=0;I<PartCatalog::Count();++I)for(uint8_t Slot=0;Slot<3;++Slot){Workshop::Recipe R{PartCatalog::Begin()[I].Type,Slot};if(Parts.Knows(O->Native.Owner(),O->Native.FactionSlot(),R))Result.push_back(R);}return Result;}
    bool CanHarvest(uint32_t Truck,uint32_t DepositId) const
    {
        const auto* Unit=Find(Truck);
        const auto* Position=Space.Find(Truck);
        const auto* Deposit=Base.FindDeposit(DepositId);
        return Base.Enabled&&Unit&&Position&&Deposit&&!IsDead(Truck)
            &&Unit->Native.NativeType()==SymbolId("CHoverTruck")&&!Terrain.InTransit(Truck)
            &&Position->Battlefield==Deposit->Layer
            &&VisibleAt(Unit->Native.Owner(),Deposit->Layer,Deposit->X,Deposit->Y);
    }

    bool CanPickupPart(uint32_t Truck,uint32_t Part) const
    {
        const auto* Unit=Find(Truck);
        const auto* Position=Space.Find(Truck);
        const auto* Cargo=Parts.Find(Part);
        return Base.Enabled&&Unit&&Position&&!IsDead(Truck)&&Unit->Native.NativeType()==SymbolId("CHoverTruck")
            &&!Terrain.InTransit(Truck)&&!Parts.Cargo(Truck)&&Cargo&&!Cargo->Carrier&&!Cargo->Bay
            &&Cargo->Layer==uint8_t(Position->Battlefield)
            &&VisibleAt(Unit->Native.Owner(),Position->Battlefield,Cargo->X,Cargo->Y);
    }

    bool CanDeliverPart(uint32_t Truck,uint32_t Bay) const
    {
        const auto* Unit=Find(Truck);
        const auto* Building=Find(Bay);
        const auto* Source=Space.Find(Truck);
        const auto* Destination=Space.Find(Bay);
        return Base.Enabled&&Unit&&Building&&Source&&Destination&&!IsDead(Truck)&&!IsDead(Bay)
            &&Unit->Native.NativeType()==SymbolId("CHoverTruck")&&Building->Native.NativeType()==SymbolId("CRobotAssemblyBay")
            &&Unit->Native.Owner()==Building->Native.Owner()&&!Building->Native.IsUnderConstruction()
            &&Source->Battlefield==Destination->Battlefield&&!Terrain.InTransit(Truck)&&Parts.Cargo(Truck);
    }

    bool CanOrderRepair(uint32_t Unit, uint32_t Target) const
    {
        if (!Base.Enabled || Unit == Target || IsDead(Unit) || IsDead(Target))
            return false;
        const auto* SourcePosition = Space.Find(Unit);
        const auto* TargetPosition = Space.Find(Target);
        if (!SourcePosition || !TargetPosition || SourcePosition->Battlefield != TargetPosition->Battlefield
            || Terrain.InTransit(Unit) || Terrain.InTransit(Target))
            return false;
        const auto& Source = Find(Unit)->Native;
        const auto& Recipient = Find(Target)->Native;
        if (Source.Owner() != Recipient.Owner() || Recipient.IsUnderConstruction())
            return false;
        if (SourcePosition->Type == FatigueMatch::Kind::Aircraft)
            return Recipient.NativeType() == SymbolId("CAircraftHanger");
        return Source.NativeType() == SymbolId("CHoverTruck") && !Airborne(Target);
    }
    bool CanDock(uint32_t Unit,uint32_t Bay)const{const auto* U=Find(Unit);const auto* B=Find(Bay);const auto* P=Space.Find(Unit);const auto* Q=Space.Find(Bay);return Base.Enabled&&U&&B&&P&&Q&&!PoweredDown(Unit)&&Demo.Index(Unit)>=0&&B->Native.NativeType()==SymbolId("CRobotAssemblyBay")&&U->Native.Owner()==B->Native.Owner()&&!IsDead(Unit)&&!IsDead(Bay)&&!B->Native.IsUnderConstruction()&&!SurfaceJetFlight(Unit)&&!Terrain.InTransit(Unit)&&P->Battlefield==Q->Battlefield&&(!(U->Detached&4)||std::hypot(double(P->X-Q->X),double(P->Y-Q->Y))<=RefitState::Reach);}
    uint32_t DockedAt(uint32_t Unit)const{const auto J=Refits.Bays.find(Unit);if(J==Refits.Bays.end()||!CanDock(Unit,J->second)||!Operable(J->second))return 0;const auto* P=Space.Find(Unit);const auto* Q=Space.Find(J->second);return std::hypot(double(P->X-Q->X),double(P->Y-Q->Y))<=RefitState::Reach?J->second:0;}
    uint32_t RefitGeneration(uint32_t Unit)const{auto I=Refits.Revisions.find(Unit);return I==Refits.Revisions.end()?0:I->second;}
    uint32_t DockDestination(uint32_t Unit)const{auto I=Refits.Bays.find(Unit);return I==Refits.Bays.end()?0:I->second;}
    bool CanEjectArm(uint32_t Unit,int Slot)const{const auto* O=Find(Unit);const int I=Demo.Index(Unit);return Base.Enabled&&O&&!PoweredDown(Unit)&&I>=0&&!IsDead(Unit)&&!Terrain.InTransit(Unit)&&Slot>=0&&Slot<2&&Demo.World.Attached(I,Slot)&&Parts.NextId<1000000&&Parts.Parts.size()<16384&&(Assembly.Units.contains(Unit)||(Assembly.NextCrew<1000000&&Assembly.Crews.size()<10000));}
    int FieldArmSide(uint32_t Part) const
    {
        const auto* Cargo=Parts.Find(Part);
        if(!Cargo)return -1;
        const uint8_t Appearance=Visuals.CargoAppearance(Part);
        if(Appearance&CombotVisuals::SalvageLook)return (Appearance&CombotVisuals::LeftArm)?1:0;
        return Cargo->SourceUnit&&Cargo->SourcePart<2?Cargo->SourcePart:-1;
    }
    bool CanFieldFit(uint32_t Unit,int Slot,uint32_t Part)const{const auto* O=Find(Unit);const auto* P=Space.Find(Unit);const auto* C=Parts.Find(Part);const int I=Demo.Index(Unit);if(!Base.Enabled||!O||!P||I<0||PoweredDown(Unit)||IsDead(Unit)||SurfaceJetFlight(Unit)||Terrain.InTransit(Unit)||Slot<0||Slot>1||!C||C->Carrier||C->Bay||C->Layer!=uint8_t(P->Battlefield)||PartCatalog::Find(C->Part.Type)->Kind!=0||!VisibleAt(O->Native.Owner(),P->Battlefield,C->X,C->Y))return false;const int Side=FieldArmSide(Part);if(Side>=0&&Slot!=Side)return false;if(Demo.World.Attached(I,Slot)&&(Parts.NextId>=1000000||Parts.Parts.size()>=16384))return false;return (!(O->Detached&4)||std::hypot(double(P->X-C->X),double(P->Y-C->Y))<=RefitState::FieldReach)&&(Assembly.Units.contains(Unit)||(Assembly.NextCrew<1000000&&Assembly.Crews.size()<10000));}
    uint32_t FieldFitTarget(uint32_t Unit)const{auto I=Refits.Field.find(Unit);return I==Refits.Field.end()?0:I->second.Part;}
    bool CanRefit(uint32_t Unit,int Slot,uint32_t Part)const{const auto Bay=DockedAt(Unit);const auto* C=Parts.Find(Part);if(!Bay||Slot<0||Slot>3||!C||C->Owner!=Find(Unit)->Native.Owner()||C->Bay!=Bay||PartCatalog::Find(C->Part.Type)->Kind!=(Slot<2?0:Slot==2?1:2)||Parts.NextId>=1000000||Parts.Parts.size()>=16384)return false;if(Slot==3&&OrbitalJetFlight(Unit)&&C->Part.Type!=SymbolId("CJetPackTorso")){const auto* P=Space.Find(Unit);if(!JetLandingClear(Unit,P->X,P->Y))return false;}for(const auto& B:Assembly.Bays)if(B.second.Running&&std::find(B.second.Selected.begin(),B.second.Selected.end(),Part)!=B.second.Selected.end())return false;return Assembly.Units.contains(Unit)||(Assembly.NextCrew<1000000&&Assembly.Crews.size()<10000);}
    std::vector<Workshop::Recipe> ResearchChoices(uint32_t Facility)const{std::vector<Workshop::Recipe> R;const auto* O=Find(Facility);if(!O)return R;for(size_t I=0;I<PartCatalog::Count();++I)for(uint8_t Slot=0;Slot<3;++Slot){Workshop::Recipe P{PartCatalog::Begin()[I].Type,Slot};if(!Parts.Knows(O->Native.Owner(),O->Native.FactionSlot(),P)&&ResearchSample(O->Native.Owner(),P))R.push_back(P);}return R;}
    const std::vector<MatchCommand>& CommandHistory() const {return History;}
    uint64_t NextSequence(uint8_t Player) const {return Player<8?Sequences[Player]+1:0;}
    bool IsPaused() const {return Paused;}
    void SetPlayerControlled(uint8_t Mask){if(Tick()==0)PlayerControlledMask=Mask;}
    uint8_t PlayerControlled()const{return PlayerControlledMask;}
    bool IsDead(uint32_t Id)const {const int I=Demo.Index(Id);const auto* O=Find(Id);return !O||(I>=0?Demo.World.Fighters[I].HullHealth<=0:O->Native.HealthState().DeathThresholdReached());}
    void SetPaused(bool Value){Paused=Value;}
    const DevelopmentBattle& Battle()const{return Demo;}
    const GridNavigation& Navigation(FatigueMatch::Layer L=FatigueMatch::Layer::Surface)const{return Terrain.Enabled?Terrain.Navigation(L):Nav;}
    const LayerWorld& TerrainState()const{return Terrain;}
    const BaseSystems& BaseState()const{return Base;}
    bool CanAssemble(uint32_t Id)const{const auto* O=Find(Id);auto I=Assembly.Bays.find(Id);if(!O||Demo.World.ActiveCount<4||!FatigueMatch::World::Eligible(FatigueMatch::Kind::Combot,Space.Find(Id)->Battlefield)||!Operable(Id)||I==Assembly.Bays.end()||!Assembly.CrewFree(I->second.Crew,O->Native.Owner(),Id)||Demo.World.ActiveCount>=CombatSample::MaxFighters)return false;const auto& B=I->second;if(!B.Selected[2]||!B.Selected[3])return false;std::set<uint32_t> Seen;for(int K=0;K<4;++K){auto P=B.Selected[K];if(!P){if(K>=2)return false;continue;}const auto* C=Parts.Find(P);if(!C||C->Bay!=Id||C->Owner!=O->Native.Owner()||!Seen.insert(P).second||PartCatalog::Find(C->Part.Type)->Kind!=(K<2?0:K==2?1:2)||!PartWeapons::Supported(C->Part.Type))return false;}return true;}
    uint32_t AddDevelopmentCombot(uint8_t Style,int X,int Y,uint8_t Owner=0){
        if(Owner>=8||!Base.Enabled||Style>3||Demo.World.ActiveCount>=CombatSample::MaxFighters||
            Assembly.NextCrew>=1000000||Players[Owner].AvailableManpower()<CombotAssembly::CrewPeople)return 0;
        uint8_t Slot=0;
        for(const auto& E:Entities)if(E.second.Native.Owner()==Owner){Slot=E.second.Native.FactionSlot();break;}
        std::array<Workshop::Component,4> Items{};
        for(int K=0;K<4;++K){
            Items[K].Id=uint32_t(K+1);
            Items[K].Part={K==0?PartCatalog::StartingRangedArm(Slot):SymbolId(K==1?"CBasicHandArm":K==2?"CBasicLegs":"CBasicTorso"),Slot};
            Items[K].Health=EntityTypeCatalog::Parameters(Items[K].Part.Type,Slot)->MaximumHealth;
        }
        const auto Unit=Spawn(Owner,Slot,FatigueMatch::Kind::Combot,FatigueMatch::Layer::Surface,SymbolId("CRobot"),X,Y,14);
        if(!Unit)return 0;
        const auto Crew=Assembly.NextCrew++;Players[Owner].AllocateManpower(8,CombotAssembly::CrewPeople);
        Assembly.Crews.emplace(Crew,CombotAssembly::Crew{Crew,Unit,Owner});
        InitializeCombot(Unit,Crew,Items,{X,Y},FatigueMatch::Layer::Surface);
        Visuals.Units[Unit]={Style,Style,Style,Style};
        if(Style==0){auto& F=Demo.World.Fighters[Demo.Index(Unit)];F.YawDegrees=180;F.Mode=0;}
        return Unit;
    }
    void EquipFactionStarters(){
        if(!Base.Enabled||!Demo.Enabled)return;
        std::array<unsigned,8> StarterIndex{};
        for(const uint32_t Id:{1u,2u,3u,4u}){
            const int I=Demo.Index(Id);
            const auto& Native=Find(Id)->Native;
            const auto Arms=PartCatalog::StartingArms(Native.FactionSlot(),StarterIndex[Native.Owner()]++);
            if(Assembly.Units.contains(Id))continue;
            PromoteLegacyCombot(Id,&Arms);
            Demo.World.SelectArm(I,0);
            Visuals.Units[Id].fill(uint8_t(Native.FactionSlot()+1));
            // Both multiplayer formations face across the diagonal battlefield.
            // The original two-fighter demo reset only turns its second fighter.
            if(PlayerControlledMask==3)Demo.World.Fighters[I].YawDegrees=Native.Owner()==0?45:-135;
        }
    }
    bool HasCore(uint8_t Owner)const{for(const auto& P:Entities)if(P.second.Native.Owner()==Owner&&P.second.Native.NativeType()==SymbolId("CMatterConverter")&&!IsDead(P.first)&&!P.second.Native.IsUnderConstruction())return true;return false;}
    bool EnableBaseSystems(bool Prebuild=false,bool Balanced=false){if(Base.Enabled||Tick()!=0||!Terrain.Enabled)return false;Base.Enabled=true;Base.Prebuild=Prebuild;
        const auto A=Navigation().Inflated(200).Nearest({-4500,-4500});Base.Deposits={{1,FatigueMatch::Layer::Surface,A.X,A.Y,5000,5000},{2,FatigueMatch::Layer::Underground,-1800,-900,10000,10000}};
        if(Balanced){for(uint8_t Owner=0;Owner<8;++Owner){float SeedCrew=0;for(const auto& E:Entities)if(E.second.Native.Owner()==Owner)SeedCrew+=ManpowerRequirement(*E.second.Native.Parameters(),0);Players[Owner].Initialize(15+SeedCrew,1000,15+SeedCrew,2050);}for(auto& E:Entities){E.second.Native.ResetManpowerAssignment();E.second.Native.AllocateManpower(Players[E.second.Native.Owner()]);}const auto Q=Navigation().Inflated(430).Nearest({-6000,-4000});const auto Core=Spawn(0,Find(1)->Native.FactionSlot(),FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CMatterConverter"),Q.X,Q.Y,0);if(!Core)return false;Base.Facilities[Core].Applied=true;}
        RecordExploration();return true;}
    void AddOpposingStartingDeposits(){
        const auto count=Base.Deposits.size();
        for(size_t i=0;i<count;++i){
            const auto deposit=Base.Deposits[i];
            const auto point=Navigation(deposit.Layer).Inflated(200).Nearest({-deposit.X,-deposit.Y});
            Base.Deposits.push_back({uint32_t(Base.Deposits.size()+1),deposit.Layer,point.X,point.Y,deposit.Stock,deposit.Capacity});
        }
    }
    float Staffing(uint32_t Id,bool AtDeath=false)const{const auto* O=Find(Id);if(!O||(!AtDeath&&IsDead(Id)))return 0;const float Need=O->Native.ManpowerState()?O->Native.ManpowerReserved():RequiredPeople(*O->Native.Parameters(),O->Native.Owner());if(Need<=0)return 1;if(!O->Native.ManpowerState())return 0;float Pool=std::max(0.f,Players[O->Native.Owner()].TotalManpower()-(Assembly.Reserved(O->Native.Owner())+Turrets.Reserved(O->Native.Owner())));for(const auto& E:Entities)if(E.second.Native.Owner()==O->Native.Owner()&&E.second.Native.ManpowerState()&&(E.first==Id||!IsDead(E.first))){const float N=E.second.Native.ManpowerReserved();if(E.first==Id)return std::clamp(Pool/N,0.f,1.f);Pool=std::max(0.f,Pool-N);}return 0;}
    bool Operable(uint32_t Id)const{const auto* O=Find(Id);const auto F=Base.Facilities.find(Id);return O&&!IsDead(Id)&&!PoweredDown(Id)&&!O->Native.IsUnderConstruction()&&Staffing(Id)>=1&&(F==Base.Facilities.end()||!F->second.Evacuated);}
    // DOCUMENTED_MANUAL: core/outpost power their rings; relays must connect;
    // structures outside powered rings have no shields. Radii are provisional cm.
    float DefenseRadius(uint32_t Id)const{const auto* O=Find(Id);if(!O)return 0;const auto T=O->Native.NativeType();return T==SymbolId("CMatterConverter")||T==SymbolId("COutpost")?3000.f:T==SymbolId("CDataRelay")?2500.f:0;}
    std::vector<uint32_t> PoweredDefense(uint8_t Owner,FatigueMatch::Layer L)const{std::vector<uint32_t> Powered,Relays;for(const auto& E:Entities)if(E.second.Native.Owner()==Owner&&Space.Find(E.first)->Battlefield==L&&Operable(E.first)&&DefenseRadius(E.first)>0){if(E.second.Native.NativeType()==SymbolId("CDataRelay"))Relays.push_back(E.first);else Powered.push_back(E.first);}bool Changed=true;while(Changed){Changed=false;for(auto I=Relays.begin();I!=Relays.end();){bool Touch=false;const auto* A=Space.Find(*I);for(auto Source:Powered){const auto* B=Space.Find(Source);if(std::hypot(double(A->X-B->X),double(A->Y-B->Y))<=DefenseRadius(*I)+DefenseRadius(Source)){Touch=true;break;}}if(Touch){Powered.push_back(*I);I=Relays.erase(I);Changed=true;}else ++I;}}return Powered;}
    bool ShieldSourcePowered(uint32_t Id)const{const auto* P=Space.Find(Id);const auto* O=Find(Id);if(!P||!O)return false;const auto Powered=PoweredDefense(O->Native.Owner(),P->Battlefield);return std::find(Powered.begin(),Powered.end(),Id)!=Powered.end();}
    std::vector<MobileWalls::Section> WallSections()const{
        std::vector<MobileWalls::Column> Columns;
        for(const auto& E:Entities)if(E.second.Native.NativeType()==SymbolId("CMobileWall")&&!E.second.Native.IsUnderConstruction()&&!IsDead(E.first)){
            const auto* P=Space.Find(E.first);if(!P->Moving&&E.second.Route.empty()&&!Terrain.InTransit(E.first))Columns.push_back({E.first,E.second.Native.Owner(),uint8_t(P->Battlefield),{P->X,P->Y}});
        }
        return MobileWalls::Sections(Columns);
    }
    bool CombatLineOfSight(NavPoint A,NavPoint B,FatigueMatch::Layer Layer,uint32_t IgnoreWall=0,uint32_t IgnoreWall2=0)const{
        if(!Navigation(Layer).Visible(A,B))return false;
        for(const auto& E:Entities)if(E.first!=IgnoreWall&&E.first!=IgnoreWall2&&E.second.Native.NativeType()==SymbolId("CMobileWall")&&!IsDead(E.first)&&!E.second.Native.IsUnderConstruction()){
            const auto* P=Space.Find(E.first);if(P->Battlefield==Layer&&MobileWalls::DistanceSquared({P->X,P->Y},A,B)<MobileWalls::Radius*MobileWalls::Radius)return false;
        }
        for(const auto& S:WallSections())if(S.Layer==uint8_t(Layer)&&S.A!=IgnoreWall&&S.B!=IgnoreWall&&S.A!=IgnoreWall2&&S.B!=IgnoreWall2){
            const int Steps=1+std::max(std::abs(B.X-A.X),std::abs(B.Y-A.Y))/50;
            for(int I=0;I<=Steps;++I){const NavPoint P{A.X+int(int64_t(B.X-A.X)*I/Steps),A.Y+int(int64_t(B.Y-A.Y)*I/Steps)};
                if(MobileWalls::DistanceSquared(P,S.From,S.To)<MobileWalls::HalfThickness*MobileWalls::HalfThickness)return false;
            }
        }
        return true;
    }
    bool BuildingShielded(uint32_t Id)const{if(const auto* W=Find(Id);W&&W->Native.NativeType()==SymbolId("CMobileWall"))return !W->Native.IsUnderConstruction()&&!Space.Find(Id)->Moving&&W->Route.empty();if(!Base.Enabled)return true;const auto* O=Find(Id);const auto* P=Space.Find(Id);if(!O||!P||!IsBuilding(Id)||O->Native.IsUnderConstruction())return false;for(auto Source:PoweredDefense(O->Native.Owner(),P->Battlefield)){const auto* Q=Space.Find(Source);if(std::hypot(double(P->X-Q->X),double(P->Y-Q->Y))<=DefenseRadius(Source))return true;}return false;}
    // First documented build-menu entry only; registry membership is not a
    // production unlock. Reach/footprint/placement algorithm are provisional.
    bool CanPlace(uint32_t Builder,uint32_t Type,int X,int Y)const {
        const auto* O=Find(Builder);const auto* P=Space.Find(Builder);if(!O||!P||IsDead(Builder)||Terrain.InTransit(Builder)||!CompatibleBuilder(Builder,Type))return false;
        const bool Elevator=ElevatorShafts::Type(Type);if(Elevator){if(!Terrain.Enabled||P->Battlefield==FatigueMatch::Layer::Orbit||Type!=SymbolId(P->Battlefield==FatigueMatch::Layer::Surface?"CSurfaceElevator":"CUndergroundElevator")||!Space.CanSpawnCount(2)||Terrain.Links.size()+2>1024||(!Terrain.Links.empty()&&Terrain.Links.back().Id>UINT32_MAX-2)||Shafts.Peers.size()>=1020)return false;const auto* A=EntityTypeCatalog::Parameters(Type,O->Native.FactionSlot());const auto* B=EntityTypeCatalog::Parameters(SymbolId(P->Battlefield==FatigueMatch::Layer::Surface?"CUndergroundElevator":"CSurfaceElevator"),O->Native.FactionSlot());if(!A||!B||A->BaseManpower!=0||B->BaseManpower!=0||A->BaseCost!=B->BaseCost||A->MaximumHealth!=B->MaximumHealth||A->BaseBuildTime!=B->BaseBuildTime||A->MechanicalShield!=B->MechanicalShield||A->EnergyShield!=B->EnergyShield||!ElevatorSite(X,Y,P->Battlefield))return false;}
        else if(Base.Enabled?!BaseSystems::Buildable(Type):(P->Battlefield!=FatigueMatch::Layer::Surface||Type!=SymbolId("CCryoFarm")))return false;

        if(Base.Enabled&&(Type==SymbolId("COutpost")||Type==SymbolId("CAircraftHanger")||Type==SymbolId("CRailGun"))&&P->Battlefield==FatigueMatch::Layer::Underground)return false;
        if(Base.Enabled&&Type!=SymbolId("CMatterConverter")&&!HasCore(O->Native.Owner()))return false;
        const auto* D=EntityTypeCatalog::Parameters(Type,O->Native.FactionSlot());if(!D||!(D->PointerCapabilities&1)||!(D->BaseCost>0)||!Players[O->Native.Owner()].CanAfford(RequiredPeople(*D,O->Native.Owner()),D->BaseCost))return false;
        const auto& G=Navigation(P->Battlefield);if(!G.Enabled()||!G.Inflated(430).Free(X,Y)||X-430<G.Minimum||Y-430<G.Minimum||X+430>=G.Minimum+G.Width*G.Cell||Y+430>=G.Minimum+G.Width*G.Cell)return false;
        for(const auto& E:Space.Entities())if(E.Battlefield==P->Battlefield&&!IsDead(E.Id)&&!Terrain.InTransit(E.Id)&&!Airborne(E.Id)&&std::hypot(double(X-E.X),double(Y-E.Y))<430+Footprint(E.Id))return false;
        return true;
    }
    int FootprintForPlacement(uint32_t Id)const{return Footprint(Id);}
    bool IsBuilding(uint32_t Id)const {const auto* O=Find(Id);return O&&(O->Native.Parameters()->PointerCapabilities&1)!=0;}
    bool EnableLayerWorld(bool mirrored=false)
    {
        if(Tick()!=0||!Demo.Enabled||Terrain.Enabled||Space.Entities().size()!=7)return false;Terrain=LayerWorld::Development(Nav,mirrored);if(!Terrain.Enabled)return false;
        using FatigueMatch::Kind;using FatigueMatch::Layer;
        const auto slot=Find(1)->Native.FactionSlot();
        if(!Spawn(0,slot,Kind::GroundVehicle,Layer::Underground,SymbolId("CDrillTruck"),-900,0,25))return false;
        return AddStartingLayerFacilities(0,slot,{6000,-3000},{-6000,6000});
    }
    bool AddStartingLayerFacilities(uint8_t owner,uint8_t slot,NavPoint pad,NavPoint outpost)
    {
        using FatigueMatch::Kind;using FatigueMatch::Layer;
        pad=Navigation().Nearest(pad);
        const auto surfaceOutpost=Navigation().Nearest(outpost);
        const auto upper=Spawn(owner,slot,Kind::GroundVehicle,Layer::Surface,SymbolId("CSurfaceElevator"),pad.X,pad.Y,0);
        const auto lower=Spawn(owner,slot,Kind::GroundVehicle,Layer::Underground,SymbolId("CUndergroundElevator"),pad.X,pad.Y,0);
        if(!upper||!lower)return false;
        const uint32_t first=Terrain.Links.empty()?1:Terrain.Links.back().Id+1;
        Terrain.Links.insert(Terrain.Links.end(),{
            {first,upper,lower,owner,Passage::Elevator,Layer::Surface,Layer::Underground,pad,pad,60},
            {first+1,lower,upper,owner,Passage::Elevator,Layer::Underground,Layer::Surface,pad,pad,60}});
        // Spawn registers the launch link for each outpost.
        if(!Spawn(owner,slot,Kind::GroundVehicle,Layer::Surface,SymbolId("COutpost"),surfaceOutpost.X,surfaceOutpost.Y,0)||
           !Spawn(owner,slot,Kind::GroundVehicle,Layer::Orbit,SymbolId("COutpost"),outpost.X,outpost.Y,0))return false;
        Terrain.OpenArea(1,pad,1000);
        Terrain.OpenArea(2,outpost,1400);
        return Terrain.Valid();
    }
    bool EnableDevelopmentBattle(GridNavigation Grid)
    {
        if(Tick()!=0||!Grid.Valid()||!Find(1)||!Find(2)||!Find(3)||!Find(4)||Find(1)->Native.NativeType()!=SymbolId("CRobot")||Find(4)->Native.NativeType()!=SymbolId("CRobot")||Find(2)->Native.NativeType()!=SymbolId("CRobot")||Find(3)->Native.NativeType()!=SymbolId("CRobot"))return false;Nav=std::move(Grid);Demo.Enabled=true;Demo.World.ActiveCount=4;for(auto& L:ClearanceCache)for(auto& C:L)C={};
        for(auto& Pair:Entities){const auto* P=Space.Find(Pair.first);if(P->Battlefield==FatigueMatch::Layer::Surface&&Pair.second.Native.NativeType()==SymbolId("CRobot")){const auto Free=Clearance(Pair.first).Nearest({P->X,P->Y});Space.SetPosition(Pair.first,Free.X,Free.Y);Space.SetGoal(Pair.first,Free.X,Free.Y,false);}}
        for(int I=0;I<Demo.World.ActiveCount;++I){const uint32_t Id=Demo.Entity(I);const auto* P=Space.Find(Id);Demo.Spawns[I]={P->X,P->Y};Space.SetSpeed(Id,14);}ResetBattle();return true;
    }
    bool InitializePlayer(uint8_t Player,float Workers,float Energy,float WorkerCap,float EnergyCap)
    {
        if(Player>=8||Tick()!=0||!Entities.empty())return false;
        for(float Value:{Workers,Energy,WorkerCap,EnergyCap})if(!std::isfinite(Value)||Value<0||Value>1.e9f)return false;
        Players[Player].Initialize(Workers,Energy,WorkerCap,EnergyCap);return true;
    }
    uint32_t Spawn(uint8_t Owner,uint8_t Slot,FatigueMatch::Kind Kind,FatigueMatch::Layer Layer,uint32_t Type,int32_t X,int32_t Y,int32_t Speed,bool Construction=false,int Builders=0)
    {
        if(Owner>=8||Slot>=3||Builders<0||Builders>1000)return 0;
        if(Terrain.Enabled&&(Terrain.Grids[0].Index(X,Y)<0||(Type==SymbolId("COutpost")&&Layer==FatigueMatch::Layer::Underground)))return 0;
        GameEntity Native;
        if(!(Construction?Native.InitializeConstruction(1,Type,Owner,Slot):Native.Initialize(1,Type,Owner,Slot)))return 0;
        if(Base.Enabled&&Players[Owner].AvailableManpower()<RequiredPeople(*Native.Parameters(),Owner))return 0;
        if(Type==SymbolId("CMobileWall"))Speed=MobileWalls::Speed;
        const uint32_t Id=Space.Spawn(Owner,Kind,Layer,X,Y,Speed);if(!Id)return 0;
        if(Construction)Native.InitializeConstruction(Id,Type,Owner,Slot);else Native.Initialize(Id,Type,Owner,Slot);
        if(Type!=SymbolId("CRobotCrew"))Native.AllocateManpower(Players[Owner],Base.Enabled&&(Native.Parameters()->PointerCapabilities&1)?WorkforceBonus(Owner):0);
        Entities.emplace(Id,Object{Native,Construction?Builders:0,0});
        if(Terrain.Enabled&&Type==SymbolId("COutpost")&&Layer!=FatigueMatch::Layer::Underground){const uint32_t Link=Terrain.Links.empty()?1:Terrain.Links.back().Id+1;Terrain.Links.push_back({Link,Id,0,Owner,Passage::Launch,Layer,Layer==FatigueMatch::Layer::Surface?FatigueMatch::Layer::Orbit:FatigueMatch::Layer::Surface,{X,Y},{X,Y},60});++Terrain.Revision;}
        RecordExploration();return Id;
    }
    FatigueMatch::Result Submit(const MatchCommand& Command)
    {
        using FatigueMatch::Result;
        if(Command.Player>=8)return Result::InvalidPlayer;
        if(Command.Sequence==0||Command.Sequence!=NextSequence(Command.Player))return Result::Sequence;
        if(Command.Tick<=Tick()||Command.Tick-Tick()>3600||Command.Tick<LastScheduledTick[Command.Player])return Result::Tick;
        const auto* Object=Find(Command.Entity);if(!Object)return Result::Entity;
        if(Object->Native.Owner()!=Command.Player||NeutralStructure(Command.Entity))return Result::Ownership;
        if(uint8_t(Command.Action)>LastOrder||!Coordinate(Command.X)||!Coordinate(Command.Y)||Pending.size()>=MaxCommands||History.size()>=MaxCommands)return Result::InvalidOrder;
        const bool Movement=Command.Action==Order::Move||Command.Action==Order::MoveOnly;
        if(Command.Action==Order::MoveOnly&&Command.Target)return Result::InvalidOrder;
        if(IsDead(Command.Entity)&&Command.Action!=Order::Restart)return Result::InvalidOrder;
        if(PoweredDown(Command.Entity)&&Command.Action!=Order::Stop)return Result::InvalidOrder;
        if(Command.Action==Order::EjectCrew&&(Command.X||Command.Y||Command.Target||!CanEjectCrew(Command.Entity)))return Result::InvalidOrder;
        if(Command.Action==Order::EnterCrew&&(Command.X||Command.Y||!CanEnterCrew(Command.Entity,Command.Target)))return Result::InvalidOrder;
        if(FieldCrew(Command.Entity)&&Command.Action!=Order::Move&&Command.Action!=Order::MoveOnly
            &&Command.Action!=Order::Stop&&Command.Action!=Order::Travel&&Command.Action!=Order::EnterCrew)return Result::InvalidOrder;

        if(Movement&&(Object->Detached&4||Object->Native.IsUnderConstruction()||((Object->Native.Parameters()->PointerCapabilities&1)&&Object->Native.NativeType()!=SymbolId("CMobileWall"))))return Result::InvalidOrder;
        const auto* Position=Space.Find(Command.Entity);
        if(Demo.Index(Command.Entity)>=0&&(std::abs(int64_t(Command.X))>100000||std::abs(int64_t(Command.Y))>100000))return Result::InvalidOrder;
        if(Terrain.Enabled&&Movement&&Navigation(Position->Battlefield).Index(Command.X,Command.Y)<0)return Result::InvalidOrder;
        if(Movement&&Navigation(Position->Battlefield).Enabled()&&Position->Battlefield==FatigueMatch::Layer::Surface&&Position->Type!=FatigueMatch::Kind::Aircraft&&Navigation(Position->Battlefield).Index(Command.X,Command.Y)<0)return Result::InvalidOrder;
        if(uint8_t(Command.Action)>=4&&uint8_t(Command.Action)<=uint8_t(Order::Restart)&&(!Demo.Enabled||Object->Native.NativeType()!=SymbolId("CRobot")))return Result::InvalidOrder;
        if(Command.Action==Order::Sever&&(Command.X<0||Command.X>2))return Result::InvalidOrder;
        if(Command.Action==Order::Weapon&&Assembly.Units.contains(Command.Entity)){bool Found=false;const int I=Demo.Index(Command.Entity);for(int K=0;K<2;++K)if(Demo.World.Attached(I,K)&&Demo.World.Fighters[I].Weapons[K].Enabled&&int(Demo.World.Fighters[I].Weapons[K].Kind)==Command.X)Found=true;if(!Found)return Result::InvalidOrder;}
        if(Command.Action==Order::SelectArm&&(!Assembly.Units.contains(Command.Entity)||Command.X<0||Command.X>1||!Demo.World.Attached(Demo.Index(Command.Entity),Command.X)))return Result::InvalidOrder;

        if(Command.Action==Order::Weapon&&(Command.X<0||Command.X>2||Demo.Index(Command.Entity)<0))return Result::InvalidOrder;
        if(Command.Action==Order::Weapon&&!Assembly.Units.contains(Command.Entity)&&Command.X==2)return Result::InvalidOrder;
        if(Command.Action==Order::Stance&&Assembly.Units.contains(Command.Entity)&&Command.X!=2)return Result::InvalidOrder;
        if(Command.Action==Order::Stance&&(Command.X<0||Command.X>2||Demo.Index(Command.Entity)<0))return Result::InvalidOrder;
        if(Command.Action==Order::Hold&&(Command.X<0||Command.X>1||Command.Entity!=Demo.Blue))return Result::InvalidOrder;
        if(Command.Action==Order::Restart&&Command.Entity!=Demo.Blue)return Result::InvalidOrder;
        if(Command.Action==Order::Target)
        {
            if(Object->Native.NativeType()==SymbolId("CMobileWall")&&!WallTurretTarget(Command.Entity,Command.Target))return Result::InvalidOrder;
            if(Demo.Index(Command.Entity)>=0&&!CombotTargetAllowed(Command.Entity,Command.Target))return Result::InvalidOrder;
            if(UnitCombat::Supported(Object->Native.NativeType())&&!UnitTargetAllowed(Command.Entity,Command.Target))return Result::InvalidOrder;
            const auto* Target=Find(Command.Target);
            if(Object->Native.NativeType()==SymbolId("CImagingPole")||Object->Native.NativeType()==SymbolId("CRailGun")||Object->Native.NativeType()==SymbolId("CPointDefenseSystem")||!Target||!VisibleTo(Command.Player,Command.Target)||Target->Native.Owner()==Command.Player||IsDead(Command.Target)||Terrain.InTransit(Command.Entity)||Terrain.InTransit(Command.Target)||Space.Find(Command.Target)->Battlefield!=Position->Battlefield||(Demo.Index(Command.Entity)>=0&&Demo.Index(Command.Target)<0&&!IsDirectTarget(Command.Target)))return Result::InvalidOrder;
        }
        if(Command.Action==Order::PowerPulse&&!CanPowerPulse(Command.Entity))return Result::InvalidOrder;
        if(Command.Action==Order::JetFlight&&((Command.X!=0&&Command.X!=1)||!CanJetFlight(Command.Entity,Command.X==1)))return Result::InvalidOrder;
        if(Command.Action==Order::InstallRailTurret&&!CanInstallRail(Command.Entity,Command.Target))return Result::InvalidOrder;
        if(Command.Action==Order::RailShot&&(Command.Target>2||!CanFireRail(Command.Entity,Command.X,Command.Y,int(Command.Target))))return Result::InvalidOrder;
        if(Command.Action==Order::InstallReconTurret&&!CanInstallRecon(Command.Entity))return Result::InvalidOrder;
        if(Command.Action==Order::CancelReconTurret){auto M=Rails.Mounts.find(Command.Entity);if(M==Rails.Mounts.end()||M->second.Progress>=1)return Result::InvalidOrder;}
        if(Command.Action==Order::ReconSalvo&&!CanFireRecon(Command.Entity,Command.X,Command.Y))return Result::InvalidOrder;
        if(Command.Action==Order::DefenseDisc){auto D=Rails.Defenses.find(Command.Entity);if(Object->Native.NativeType()!=SymbolId("CPointDefenseSystem")||Object->Native.IsUnderConstruction()||D==Rails.Defenses.end()||(Command.X!=1&&Command.X!=-1)||(Command.X==1&&D->second.Discs+D->second.Queue>=6)||(Command.X==-1&&!D->second.Queue))return Result::InvalidOrder;}
        if(Command.Action==Order::InstallWallTurret&&!CanInstallWallTurret(Command.Entity,Command.Target))return Result::InvalidOrder;
        if(Command.Action==Order::CancelWallTurret){auto M=Turrets.Mounts.find(Command.Entity);if(M==Turrets.Mounts.end()||M->second.Progress>=1)return Result::InvalidOrder;}
        if(Command.Action==Order::Capture&&!CanCapture(Command.Entity,Command.Target))return Result::InvalidOrder;
        if(Command.Action==Order::Dig&&(!Terrain.Enabled||Object->Native.NativeType()!=SymbolId("CDrillTruck")||Position->Battlefield!=FatigueMatch::Layer::Underground||Terrain.At(Position->Battlefield,Command.X,Command.Y)!=Ground::Rock))return Result::InvalidOrder;
        if(Command.Action==Order::Travel&&!CanTravel(Command.Entity,Command.Target,Command.X))return Result::InvalidOrder;
        if(Command.Action==Order::PassageMode&&(!OutpostPassage(Command.Entity)||Command.X<1||Command.X>2))return Result::InvalidOrder;
        if(Command.Action==Order::Primary&&!OutpostPassage(Command.Entity))return Result::InvalidOrder;
        if(Command.Action==Order::Demolish&&(!Demo.Enabled||!IsBuilding(Command.Entity)))return Result::InvalidOrder;
        if(Command.Action==Order::Build&&!CanPlace(Command.Entity,Command.Target,Command.X,Command.Y))return Result::InvalidOrder;
        if(Command.Action==Order::Assist){const auto* Site=Find(Command.Target);if(!Site||!CompatibleBuilder(Command.Entity,Site->Native.NativeType())||Terrain.InTransit(Command.Entity)||!Site->Native.IsUnderConstruction()||IsDead(Command.Target)||Site->Native.Owner()!=Command.Player||Space.Find(Command.Target)->Battlefield!=Position->Battlefield)return Result::InvalidOrder;}
        if(Command.Action==Order::Builders&&(!Object->Native.IsUnderConstruction()||Command.X<0||Command.X>1000))return Result::InvalidOrder;
        if(uint8_t(Command.Action)>uint8_t(Order::Demolish)&&!Base.Enabled&&!Movement)return Result::InvalidOrder;
        if(Command.Action==Order::Cancel&&(!IsBuilding(Command.Entity)||!Object->Native.IsUnderConstruction()))return Result::InvalidOrder;
        if(Command.Action==Order::Harvest&&!CanHarvest(Command.Entity,Command.Target))return Result::InvalidOrder;
        if(Command.Action==Order::Raze){const auto* T=Find(Command.Target);if(!VisibleTo(Command.Player,Command.Target)||Object->Native.NativeType()!=SymbolId("CHoverTruck")||Terrain.InTransit(Command.Entity)||!T||!IsBuilding(Command.Target)||IsDead(Command.Target)||Space.Find(Command.Target)->Battlefield!=Position->Battlefield)return Result::InvalidOrder;}
        if(Command.Action==Order::Man&&(!IsBuilding(Command.Entity)||ManpowerRequirement(*Object->Native.Parameters(),0)<=0||Object->Native.IsUnderConstruction()||Command.X<0||Command.X>1||(Command.X==1&&!Object->Native.ManpowerState()&&!Players[Command.Player].CanAfford(RequiredPeople(*Object->Native.Parameters(),Command.Player),0))))return Result::InvalidOrder;
        if(Command.Action==Order::Queue){const auto F=Base.Factories.find(Command.Entity);if(!BaseSystems::Produces(Object->Native.NativeType(),Command.Target)||!FatigueMatch::World::Eligible(BaseSystems::AirOutput(Command.Target)?FatigueMatch::Kind::Aircraft:FatigueMatch::Kind::GroundVehicle,Position->Battlefield)||Object->Native.IsUnderConstruction()||(Command.X!=1&&Command.X!=-1)||(Command.X==1&&F!=Base.Factories.end()&&std::count(F->second.Queue.begin(),F->second.Queue.end(),Command.Target)>=10)||(Command.X==-1&&(F==Base.Factories.end()||std::find(F->second.Queue.begin(),F->second.Queue.end(),Command.Target)==F->second.Queue.end())))return Result::InvalidOrder;}
        if(Command.Action==Order::Rally||Command.Action==Order::ClearRally){
            if(!Base.Enabled||!BaseSystems::SupportsRally(Object->Native.NativeType())||Object->Native.IsUnderConstruction())
                return Result::InvalidOrder;
            if(Command.Action==Order::Rally&&Navigation(Position->Battlefield).Index(Command.X,Command.Y)<0)
                return Result::InvalidOrder;
            if(Command.Action==Order::ClearRally&&(Command.X||Command.Y||Command.Target))
                return Result::InvalidOrder;
        }
        if(Command.Action==Order::Repair&&!CanOrderRepair(Command.Entity,Command.Target))return Result::InvalidOrder;
        if(Command.Action==Order::PartQueue||Command.Action==Order::Research){const bool Researching=Command.Action==Order::Research;const auto Type=SymbolId(Researching?"CResearchFacility":"CRobotPartFactory");Workshop::Recipe Rcp{Command.Target,uint8_t(Command.Y)};const auto& Queues=Researching?Parts.Research:Parts.Factories;auto F=Queues.find(Command.Entity);if(Object->Native.NativeType()!=Type||Object->Native.IsUnderConstruction()||Command.Y<0||Command.Y>2||!PartCatalog::Valid(Rcp.Type,Rcp.Slot)||(Command.X!=1&&Command.X!=-1))return Result::InvalidOrder;
            if(Command.X==1){if((Researching?Parts.Knows(Command.Player,Object->Native.FactionSlot(),Rcp):!Parts.Knows(Command.Player,Object->Native.FactionSlot(),Rcp))||(Researching&&(!ResearchSample(Command.Player,Rcp)||ResearchQueued(Command.Player,Rcp)))||(F!=Queues.end()&&(F->second.Queue.size()>=512||std::count(F->second.Queue.begin(),F->second.Queue.end(),Rcp)>=(Researching?1:10))))return Result::InvalidOrder;}else if(F==Queues.end()||std::find(F->second.Queue.begin(),F->second.Queue.end(),Rcp)==F->second.Queue.end())return Result::InvalidOrder;}
        if(Command.Action==Order::Pickup&&!CanPickupPart(Command.Entity,Command.Target))return Result::InvalidOrder;
        if(Command.Action==Order::Deliver&&!CanDeliverPart(Command.Entity,Command.Target))return Result::InvalidOrder;
        if(Command.Action==Order::UnloadStoredPart){
            NavPoint Exit;
            if(Command.X||Command.Y||!StoredPartExit(Command.Entity,Command.Target,Exit))
                return Result::InvalidOrder;
        }
        if(Command.Action==Order::DropCargo&&(!Parts.Cargo(Command.Entity)||Terrain.InTransit(Command.Entity)))return Result::InvalidOrder;
        if(Command.Action==Order::TrainCrew){const auto Q=Assembly.Farms.find(Command.Entity);if(Object->Native.NativeType()!=SymbolId("CCryoFarm")||Object->Native.IsUnderConstruction()||(Command.X!=1&&Command.X!=-1)||(Command.X==1&&Q!=Assembly.Farms.end()&&Q->second.Count>=10)||(Command.X==-1&&(Q==Assembly.Farms.end()||!Q->second.Count)))return Result::InvalidOrder;}
        if(Command.Action==Order::FitPart||Command.Action==Order::AssignCrew||Command.Action==Order::Assemble){if(!Demo.Enabled||Object->Native.NativeType()!=SymbolId("CRobotAssemblyBay")||Object->Native.IsUnderConstruction())return Result::InvalidOrder;auto B=Assembly.Bays.find(Command.Entity);if(Command.Action!=Order::Assemble&&B!=Assembly.Bays.end()&&B->second.Running)return Result::InvalidOrder;
            if(Command.Action==Order::FitPart){if(Command.X<0||Command.X>3)return Result::InvalidOrder;if(Command.Target){const auto* C=Parts.Find(Command.Target);if(!C||C->Bay!=Command.Entity||C->Owner!=Command.Player||PartCatalog::Find(C->Part.Type)->Kind!=(Command.X<2?0:Command.X==2?1:2)||!PartWeapons::Supported(C->Part.Type))return Result::InvalidOrder;if(B!=Assembly.Bays.end())for(int K=0;K<4;++K)if(K!=Command.X&&B->second.Selected[K]==Command.Target)return Result::InvalidOrder;}}
            if(Command.Action==Order::AssignCrew&&Command.Target&&!CanAssignCrew(Command.Target,Command.Player,Command.Entity))return Result::InvalidOrder;
            if(Command.Action==Order::Assemble&&((Command.X!=0&&Command.X!=1)||(Command.X==1&&(!CanAssemble(Command.Entity)||(B!=Assembly.Bays.end()&&B->second.Running)))))return Result::InvalidOrder;}
        if(Command.Action==Order::EjectArm&&!CanEjectArm(Command.Entity,Command.X))return Result::InvalidOrder;
        if(Command.Action==Order::FieldFit&&!CanFieldFit(Command.Entity,Command.X,Command.Target))return Result::InvalidOrder;
        if(Command.Action==Order::Dock&&!CanDock(Command.Entity,Command.Target))return Result::InvalidOrder;
        if(Command.Action==Order::Refit&&!CanRefit(Command.Entity,Command.X,Command.Target))return Result::InvalidOrder;
        if(Command.Action==Order::EndPrebuild&&!Base.Prebuild)return Result::InvalidOrder;
        Sequences[Command.Player]=Command.Sequence;LastScheduledTick[Command.Player]=Command.Tick;Pending.push_back(Command);History.push_back(Command);
        std::sort(Pending.begin(),Pending.end(),Before);
        // History is canonical too, so cross-player packet arrival does not
        // alter snapshots/desync hashes. This is not a network transport.
        std::sort(History.begin(),History.end(),Before);return Result::Accepted;
    }
    void Step()
    {
        if(Paused||Tick()==UINT64_MAX)return;
        RecordExploration();
        const uint64_t Next=Tick()+1;size_t Count=0;
        while(Count<Pending.size()&&Pending[Count].Tick==Next)
        {
            auto C=Pending[Count++];
            const bool MoveWithoutBoarding=C.Action==Order::MoveOnly;
            if(MoveWithoutBoarding)C.Action=Order::Move;
            auto It=Entities.find(C.Entity);
            if(It==Entities.end()||(IsDead(C.Entity)&&C.Action!=Order::Restart))continue;
            auto& Object=It->second;
            if(Object.Native.Owner()!=C.Player||NeutralStructure(C.Entity))continue;
            if(PoweredDown(C.Entity)&&C.Action!=Order::Stop)continue;
            if(C.Action==Order::EjectCrew&&!CanEjectCrew(C.Entity))continue;
            if(C.Action==Order::EnterCrew&&!CanEnterCrew(C.Entity,C.Target))continue;
            if(C.Action==Order::Travel&&!CanTravel(C.Entity,C.Target,C.X))continue;
            if(auto* Crew=MutableFieldCrew(C.Entity);Crew&&(C.Action==Order::Move||C.Action==Order::Stop||C.Action==Order::Travel)){Crew->Destination=0;Crew->Retreat=false;}
            if(C.Action==Order::Repair&&!CanOrderRepair(C.Entity,C.Target))continue;
            if(C.Action==Order::Harvest&&!CanHarvest(C.Entity,C.Target))continue;
            if(C.Action==Order::Pickup&&!CanPickupPart(C.Entity,C.Target))continue;
            if(C.Action==Order::Deliver&&!CanDeliverPart(C.Entity,C.Target))continue;
            if(C.Action!=Order::Weapon&&C.Action!=Order::Stance&&C.Action!=Order::SelectArm&&C.Action!=Order::PowerPulse)Tech.Jobs.erase(C.Entity);
            const int Fighter=Demo.Index(C.Entity);if(auto U=Conventional.Shooters.find(C.Entity);U!=Conventional.Shooters.end())U->second.Defending=false;
            if(Object.ReturningFire&&C.Action!=Order::Weapon&&C.Action!=Order::Stance&&C.Action!=Order::SelectArm&&C.Action!=Order::PowerPulse){Object.ReturningFire=false;Object.Target=0;}
            if(C.Action==Order::Move||C.Action==Order::Stop||C.Action==Order::Target||C.Action==Order::Travel||C.Action==Order::Dock||C.Action==Order::Restart||C.Action==Order::JetFlight)Refits.Bays.erase(C.Entity);
            if(C.Action==Order::Move||C.Action==Order::Stop||C.Action==Order::Target||C.Action==Order::Build||C.Action==Order::Assist||C.Action==Order::Travel||C.Action==Order::Raze||C.Action==Order::Harvest||C.Action==Order::Repair||C.Action==Order::Pickup||C.Action==Order::Deliver||C.Action==Order::DropCargo||C.Action==Order::Capture||C.Action==Order::JetFlight){Base.Jobs.erase(C.Entity);Base.RepairDebt.erase(C.Entity);}
            if(C.Action==Order::Move||C.Action==Order::Stop||C.Action==Order::Target||C.Action==Order::Build||C.Action==Order::Assist||C.Action==Order::Travel||C.Action==Order::Raze||C.Action==Order::Harvest||C.Action==Order::Repair||C.Action==Order::Pickup||C.Action==Order::Deliver||C.Action==Order::DropCargo||C.Action==Order::Capture)Parts.Jobs.erase(C.Entity);

            if(C.Action==Order::Move||C.Action==Order::Stop||C.Action==Order::Target||C.Action==Order::Travel||C.Action==Order::Dock||C.Action==Order::EjectArm||C.Action==Order::FieldFit||C.Action==Order::Restart||C.Action==Order::JetFlight){Refits.Field.erase(C.Entity);if(C.Action==Order::FieldFit||C.Action==Order::EjectArm)Refits.Bays.erase(C.Entity);}
            if(C.Action==Order::EjectCrew)EjectCrew(C.Entity);
            else if(C.Action==Order::EnterCrew){auto* Crew=MutableFieldCrew(C.Entity);Stop(C.Entity);Terrain.Cancel(C.Entity);Object.Target=0;Crew->Destination=C.Target;Crew->Retreat=false;}
            else if(C.Action==Order::JetFlight){if(CanJetFlight(C.Entity,C.X==1)){Object.Target=0;Stop(C.Entity);if(C.X)Abilities.SurfaceJets.insert(C.Entity);else Abilities.SurfaceJets.erase(C.Entity);if(Fighter>=0)Demo.World.Fighters[Fighter].Held=true;}}
            else if(C.Action==Order::PowerPulse){if(CanPowerPulse(C.Entity))TriggerPowerPulse(C.Entity);}
            else if(C.Action==Order::InstallRailTurret){if(CanInstallRail(C.Entity,C.Target)){Stop(C.Entity);Object.Target=0;RailSystems::Mount M;M.Kind=RailSystems::Kind(C.Target);Rails.Mounts.emplace(C.Entity,M);}}
            else if(C.Action==Order::RailShot){if(C.Target<=2&&CanFireRail(C.Entity,C.X,C.Y,int(C.Target)))LaunchRail(C.Entity,C.X,C.Y,int(C.Target));}
            else if(C.Action==Order::InstallReconTurret){if(CanInstallRecon(C.Entity)){Stop(C.Entity);Object.Target=0;Rails.Mounts.emplace(C.Entity,RailSystems::Mount{});}}
            else if(C.Action==Order::CancelReconTurret)CancelRecon(C.Entity);
            else if(C.Action==Order::ReconSalvo){if(CanFireRecon(C.Entity,C.X,C.Y))LaunchRecon(C.Entity,C.X,C.Y);}
            else if(C.Action==Order::DefenseDisc){auto D=Rails.Defenses.find(C.Entity);if(D!=Rails.Defenses.end()){auto& V=D->second;if(C.X==1&&V.Discs+V.Queue<6)++V.Queue;else if(C.X==-1&&V.Queue){if(V.Queue==1){Players[C.Player].IncreaseMetajoules(V.Paid);V.Paid=V.Progress=0;}--V.Queue;}}}
            else if(C.Action==Order::InstallWallTurret){if(CanInstallWallTurret(C.Entity,C.Target)){const auto* D=EntityTypeCatalog::Parameters(C.Target,Object.Native.FactionSlot());const auto Allocation=Players[C.Player].AllocateManpower(1,D->BaseManpower);if(Allocation.Accepted){Stop(C.Entity);Object.Target=0;Turrets.Mounts.emplace(C.Entity,WallTurrets::Mount{C.Target,C.Player,Object.Native.FactionSlot(),0,0,D->BaseManpower});}}}
            else if(C.Action==Order::CancelWallTurret){auto M=Turrets.Mounts.find(C.Entity);if(M!=Turrets.Mounts.end()&&M->second.Progress<1)RemoveWallTurret(C.Entity,true,true);}
            else if(C.Action==Order::EjectArm)EjectArm(C.Entity,C.X);
            else if(C.Action==Order::FieldFit){if(CanFieldFit(C.Entity,C.X,C.Target)){Stop(C.Entity);Terrain.Cancel(C.Entity);Object.Target=0;Refits.Field[C.Entity]={C.Target,uint8_t(C.X)};Demo.World.Fighters[Fighter].Held=false;}}
            else if(C.Action==Order::Dock){if(CanDock(C.Entity,C.Target)){Stop(C.Entity);Terrain.Cancel(C.Entity);Object.Target=0;Object.StructureAge=0;Refits.Bays[C.Entity]=C.Target;Demo.World.Fighters[Fighter].Held=false;}}
            else if(C.Action==Order::Refit)ApplyRefit(C.Entity,C.X,C.Target);
            else if(C.Action==Order::Capture){if(CanCapture(C.Entity,C.Target)){Stop(C.Entity);Object.Target=0;Tech.Jobs[C.Entity]={C.Target,0};}}
            else if(C.Action==Order::Move){Terrain.Cancel(C.Entity);Object.StructureAge=0;Object.UserMove=true;Object.Destination={C.X,C.Y};Object.Target=0;
                if(!MoveWithoutBoarding)for(const auto& Link:Terrain.Links)if(std::hypot(double(C.X-Link.Entry.X),double(C.Y-Link.Entry.Y))<350&&CanTravel(C.Entity,Link.Id,0)){LayerWork J;J.Entity=C.Entity;J.Kind=1;J.Link=Link.Id;Terrain.Work[C.Entity]=J;Object.UserMove=false;break;}
                Route(C.Entity,Object.Destination);if(Fighter>=0)Demo.World.Fighters[Fighter].Held=false;}
            else if(C.Action==Order::Stop){CancelRecon(C.Entity);auto Mount=Turrets.Mounts.find(C.Entity);if(Mount!=Turrets.Mounts.end()&&Mount->second.Progress<1)RemoveWallTurret(C.Entity,true,true);if(auto B=Assembly.Bays.find(C.Entity);B!=Assembly.Bays.end()){B->second.Running=false;B->second.Progress=0;}if(Object.Native.IsUnderConstruction())for(auto& Worker:Entities)if(Worker.second.Target&&Shafts.Root(Worker.second.Target)==Shafts.Root(C.Entity)){Worker.second.Target=0;Stop(Worker.first);}Stop(C.Entity);Object.Target=0;if(Fighter>=0)Demo.World.Fighters[Fighter].Held=true;}
            else if(C.Action==Order::Target){if(!VisibleTo(C.Player,C.Target))continue;Terrain.Cancel(C.Entity);Object.StructureAge=0;Object.Target=C.Target;Object.UserMove=false;Object.Route.clear();if(Object.Native.NativeType()==SymbolId("CMobileWall"))Stop(C.Entity);if(Fighter>=0)Demo.World.Fighters[Fighter].Held=false;}
            else if(C.Action==Order::Demolish)DestroyStructure(C.Entity);
            else if(C.Action==Order::Builders)Object.Builders=C.X;
            else if(C.Action==Order::Sever)Sever(C.Entity,CombatSample::Part(C.X));
            else if(C.Action==Order::Weapon){Object.StructureAge=0;if(Assembly.Units.contains(C.Entity)){for(int K=0;K<2;++K)if(Demo.World.Attached(Fighter,K)&&Demo.World.Fighters[Fighter].Weapons[K].Enabled&&int(Demo.World.Fighters[Fighter].Weapons[K].Kind)==C.X){Demo.World.SelectArm(Fighter,K);break;}}else {Demo.World.SetWeapon(Fighter,CombatSample::Weapon(C.X));Demo.World.Fighters[Fighter].Mode=1;Demo.World.Fighters[Fighter].AttackAge=-1;}}
            else if(C.Action==Order::SelectArm){Object.StructureAge=0;Demo.World.SelectArm(Fighter,C.X);}

            else if(C.Action==Order::Stance){Object.StructureAge=0;Demo.World.Fighters[Fighter].Mode=C.X;Demo.World.Fighters[Fighter].AttackAge=-1;}
            else if(C.Action==Order::Hold)Demo.World.HoldRed(C.X!=0);
            else if(C.Action==Order::Restart)ResetBattle();
            else if(C.Action==Order::Dig){Stop(C.Entity);Object.Target=0;const auto* P=Space.Find(C.Entity);if(P->Battlefield==FatigueMatch::Layer::Underground&&Terrain.At(P->Battlefield,C.X,C.Y)==Ground::Rock){LayerWork J;J.Entity=C.Entity;J.Cell=Terrain.Grids[1].Index(C.X,C.Y);Terrain.Work[C.Entity]=J;}}
            else if(C.Action==Order::Travel){
                Stop(C.Entity);
                LayerWork Journey;
                Journey.Entity=C.Entity;
                Journey.Link=C.Target;
                Journey.Kind=C.Target?1:2;
                Journey.To=uint8_t(C.X);
                Terrain.Work[C.Entity]=Journey;
                Object.Target=0;
                if(Fighter>=0)Demo.World.Fighters[Fighter].Held=false;
            }
            else if(C.Action==Order::PassageMode){
                if(const auto* Existing=OutpostPassage(C.Entity);Existing&&Existing->Mode!=Passage(C.X)){
                    const auto LinkId=Existing->Id;
                    for(auto& Link:Terrain.Links)if(Link.Id==LinkId){Link.Mode=Passage(C.X);++Terrain.Revision;break;}
                }
            }
            else if(C.Action==Order::Primary&&OutpostPassage(C.Entity))Terrain.Primary[C.Player]=C.Entity;
            else if(C.Action==Order::Build){if(CanPlace(C.Entity,C.Target,C.X,C.Y)){const auto Layer=Space.Find(C.Entity)->Battlefield;const auto Id=ElevatorShafts::Type(C.Target)?CreateShaft(C.Player,Object.Native.FactionSlot(),Layer,C.X,C.Y):Spawn(C.Player,Object.Native.FactionSlot(),FatigueMatch::Kind::GroundVehicle,Layer,C.Target,C.X,C.Y,0,true,0);if(Id){Stop(C.Entity);Object.Target=Id;Entities.at(Id).ConstructionBuilder=C.Entity;}}}
            else if(C.Action==Order::Assist){const auto Site=Entities.find(C.Target);if(Site!=Entities.end()&&Site->second.Native.IsUnderConstruction()&&!IsDead(C.Target)&&Site->second.Native.Owner()==C.Player&&Space.Find(C.Entity)->Battlefield==Space.Find(C.Target)->Battlefield){Stop(C.Entity);Object.Target=C.Target;Site->second.ConstructionBuilder=C.Entity;}}
            else if(C.Action==Order::Cancel){if(Object.Native.IsUnderConstruction())FinishRaze(C.Entity,C.Player);}
            else if(C.Action==Order::Harvest){const auto* D=Base.FindDeposit(C.Target);if(D&&D->Layer==Space.Find(C.Entity)->Battlefield){Stop(C.Entity);Object.Target=0;Base.Jobs[C.Entity]={0,C.Target};}}
            else if(C.Action==Order::Raze){if(IsBuilding(C.Target)&&!IsDead(C.Target)&&Space.Find(C.Target)->Battlefield==Space.Find(C.Entity)->Battlefield){Stop(C.Entity);Object.Target=0;Base.Jobs[C.Entity]={1,C.Target};for(auto& W:Entities)if(W.second.Target&&Shafts.Root(W.second.Target)==Shafts.Root(C.Target)&&CompatibleBuilder(W.first,Entities.at(C.Target).Native.NativeType())){W.second.Target=0;Stop(W.first);}}}
            else if(C.Action==Order::Man){auto& F=Base.Facilities[C.Entity];if(C.X==0){Object.Native.ReleaseManpower(Players[C.Player],true);F.Evacuated=true;}else if(Object.Native.ManpowerState()||Players[C.Player].CanAfford(RequiredPeople(*Object.Native.Parameters(),C.Player),0)){Object.Native.AllocateManpower(Players[C.Player],WorkforceBonus(C.Player));F.Evacuated=false;}}
            else if(C.Action==Order::Queue){auto& F=Base.Factories[C.Entity];if(C.X==1&&std::count(F.Queue.begin(),F.Queue.end(),C.Target)<10)F.Queue.push_back(C.Target);else if(C.X==-1){for(size_t I=F.Queue.size();I>0;--I)if(F.Queue[I-1]==C.Target){if(I==1){Players[C.Player].IncreaseMetajoules(F.Paid);F.Paid=F.Progress=0;}F.Queue.erase(F.Queue.begin()+I-1);break;}}}
            else if(C.Action==Order::Repair){Stop(C.Entity);Object.Target=0;Base.Jobs[C.Entity]={uint8_t(Space.Find(C.Entity)->Type==FatigueMatch::Kind::Aircraft?3:2),C.Target};}
            else if(C.Action==Order::Rally){
                auto& Factory=Base.Factories[C.Entity];
                Factory.Rally=true;
                Factory.X=C.X;
                Factory.Y=C.Y;
            }
            else if(C.Action==Order::ClearRally){
                const auto Factory=Base.Factories.find(C.Entity);
                if(Factory!=Base.Factories.end()){
                    Factory->second.Rally=false;
                    Factory->second.X=Factory->second.Y=0;
                }
            }
            else if(C.Action==Order::PartQueue||C.Action==Order::Research){auto& Q=(C.Action==Order::Research?Parts.Research:Parts.Factories)[C.Entity];Workshop::Recipe Rcp{C.Target,uint8_t(C.Y)};if(C.X==1&&Q.Queue.size()<512&&(C.Action!=Order::Research||(!Parts.Knows(C.Player,Object.Native.FactionSlot(),Rcp)&&ResearchSample(C.Player,Rcp)&&!ResearchQueued(C.Player,Rcp)))&&std::count(Q.Queue.begin(),Q.Queue.end(),Rcp)<(C.Action==Order::Research?1:10))Q.Queue.push_back(Rcp);else if(C.X==-1)for(size_t I=Q.Queue.size();I>0;--I)if(Q.Queue[I-1]==Rcp){if(I==1){Players[C.Player].IncreaseMetajoules(Q.Paid);Q.Paid=Q.Progress=0;}Q.Queue.erase(Q.Queue.begin()+I-1);break;}}
            else if(C.Action==Order::Pickup||C.Action==Order::Deliver){Stop(C.Entity);Object.Target=0;Parts.Jobs[C.Entity]={uint8_t(C.Action==Order::Deliver),C.Target};}
            else if(C.Action==Order::UnloadStoredPart){
                NavPoint Exit;
                if(StoredPartExit(C.Entity,C.Target,Exit)){
                    auto& Cargo=Parts.Parts.at(C.Target);
                    Cargo.Bay=0;
                    Cargo.X=Exit.X;
                    Cargo.Y=Exit.Y;
                    Cargo.Layer=uint8_t(Space.Find(C.Entity)->Battlefield);
                    if(auto Bay=Assembly.Bays.find(C.Entity);Bay!=Assembly.Bays.end())
                        for(auto& Slot:Bay->second.Selected)if(Slot==C.Target)Slot=0;
                }
            }
            else if(C.Action==Order::DropCargo||C.Action==Order::Capture){for(auto& P:Parts.Parts)if(P.second.Carrier==C.Entity){const auto* Pos=Space.Find(C.Entity);P.second.Carrier=0;P.second.Layer=uint8_t(Pos->Battlefield);P.second.X=Pos->X;P.second.Y=Pos->Y;}}
            else if(C.Action==Order::TrainCrew){auto& Q=Assembly.Farms[C.Entity];if(C.X==1&&Q.Count<10)++Q.Count;else if(C.X==-1&&Q.Count){if(Q.Count==1){Players[C.Player].IncreaseMetajoules(Q.Paid);Q.Paid=Q.Progress=0;}--Q.Count;}}
            else if(C.Action==Order::FitPart){auto& B=Assembly.Bays[C.Entity];if(!B.Running){const auto* Cmp=C.Target?Parts.Find(C.Target):nullptr;bool Valid=!C.Target||(Cmp&&Cmp->Bay==C.Entity&&Cmp->Owner==C.Player&&PartWeapons::Supported(Cmp->Part.Type)&&PartCatalog::Find(Cmp->Part.Type)->Kind==(C.X<2?0:C.X==2?1:2));for(int K=0;K<4;++K)if(K!=C.X&&C.Target&&B.Selected[K]==C.Target)Valid=false;if(Valid)B.Selected[C.X]=C.Target;}}
            else if(C.Action==Order::AssignCrew){auto& B=Assembly.Bays[C.Entity];if(!B.Running&&(!C.Target||CanAssignCrew(C.Target,C.Player,C.Entity))){B.Crew=C.Target;if(C.Target)Assembly.Crews.at(C.Target).StoredBay=C.Entity;}}
            else if(C.Action==Order::Assemble){auto& B=Assembly.Bays[C.Entity];if(!C.X){B.Running=false;B.Progress=0;}else if(!B.Running&&CanAssemble(C.Entity)){B.Running=true;B.Progress=0;}}
            else if(C.Action==Order::EndPrebuild)Base.Prebuild=false;
        }
        Pending.erase(Pending.begin(),Pending.begin()+Count);
        if(Base.Enabled)RebalanceWorkforce();
        AdvanceBuilders();
        for(auto& Pair:Entities)
        {
            auto& Object=Pair.second;
            if(Shafts.Mirror(Pair.first))continue;
            if(IsDead(Pair.first)||(Object.Detached&4))
            {Stop(Pair.first);continue;}
            Object.Native.AdvanceConstruction(1.0f/30.0f,Object.Builders,Players[Object.Native.Owner()],ConstructionBonus(Object.Native.Owner()));
            if(Base.Enabled)Object.Native.ClampAbandonedConstruction();
        }
        SynchronizeShafts();
        if(Base.Enabled){AdvanceTechnology();RebalanceWorkforce();AdvanceBase();AdvanceWorkshop();AdvanceAssembly();AdvanceCrews();AdvanceRefits();AdvanceFieldFitting();AdvanceRailSystems();}
        for(auto& Pair:Entities)if(!IsDead(Pair.first)&&Pair.second.UserMove&&Pair.second.Route.empty()&&Tick()%30==0)Route(Pair.first,Pair.second.Destination);
        if(Terrain.Enabled)AdvanceTerrain();
        if(Base.Enabled){AdvancePassiveParts();PrepareUnitOrders();}
        if(Demo.Enabled)PrepareBattle();
        for(auto& Pair:Entities)if(!Pair.second.Route.empty())
        {
            const auto* P=Space.Find(Pair.first);if(IsDead(Pair.first)||PoweredDown(Pair.first)||(Pair.second.Detached&4)){Stop(Pair.first);continue;}
            if(Navigation(P->Battlefield).Enabled()&&!Flies(*P)&&Tick()%15==0){const auto Dynamic=WithUnits(Pair.first,Pair.second.Target);if(!Dynamic.Clear({P->X,P->Y},Pair.second.Route[0]))Route(Pair.first,Pair.second.Destination);}
            if(!Pair.second.Route.empty())Space.SetGoal(Pair.first,Pair.second.Route[0].X,Pair.second.Route[0].Y,true);
        }
        const auto BeforeAir=AircraftPositions();Space.Step(Nav.Enabled()||Terrain.Enabled);if(Nav.Enabled()||Terrain.Enabled)ResolveCrowding();EnforceAirspace(BeforeAir);
        for(auto& Pair:Entities){auto& O=Pair.second;const auto* P=Space.Find(Pair.first);if(!O.Route.empty()&&P->X==O.Route[0].X&&P->Y==O.Route[0].Y){O.Route.erase(O.Route.begin());if(O.Route.empty()&&std::abs(P->X-O.Destination.X)+std::abs(P->Y-O.Destination.Y)<20)O.UserMove=false;}}
        if(Demo.Enabled)FinishBattle();
        if(Base.Enabled){AdvanceCrews();SynchronizeCargo();}
        std::erase_if(Abilities.SurfaceJets,[&](uint32_t Id){const auto* P=Space.Find(Id);return !P||!HasJetPack(Id)||P->Battlefield!=FatigueMatch::Layer::Surface;});
        RefreshFlightState();RecordExploration();
    }
    // Simulation-internal events, not arbitrary damage/heal client commands.
    bool ApplyHit(uint32_t Id,uint32_t WeaponKey,uint8_t Slot,float HitFactor=1)
    {
        // The native CRobot controller's1HP record is not aggregate Combot
        // health. Sample participants use serialized part/hull health only;
        // reject scalar-native damage injection into those controller records.
        if(Demo.Index(Id)>=0||(Shafts.Contains(Id)&&IsDead(Id)))return false;
        auto It=Entities.find(Id);const auto* Weapon=UnitCatalog::Find(WeaponKey,Slot);
        if(It==Entities.end()||!Weapon||!std::isfinite(HitFactor)||HitFactor<0||HitFactor>1000)return false;
        const auto Root=Shafts.Root(Id);Entities.at(Root).Native.ReceiveBasicHit(*Weapon,0,DefenseBonus(It->second.Native.Owner()),HitFactor,!IsBuilding(Id)||BuildingShielded(Id));if(Shafts.Contains(Id)){if(IsDead(Root))DestroyStructure(Root,true);else SynchronizeShaft(Root);}return true;
    }
    std::vector<uint8_t> Save() const
    {
        StateWriter W;W.Put(0x584d4650,4);
        for(char C:OriginalBuildSha256)W.Put(uint8_t(C),1);
        W.Put(Paused,1);const auto Spatial=Space.Save();W.Put(Spatial.size(),4);
        W.Bytes.insert(W.Bytes.end(),Spatial.begin(),Spatial.end());
        for(const auto& Player:Players)for(float Value:Player.Snapshot())W.Float(Value);
        for(uint64_t Sequence:Sequences)W.Put(Sequence,8);
        W.Put(Entities.size(),4);
        for(const auto& Pair:Entities)
        {
            const auto S=Pair.second.Native.Snapshot();
            W.Put(S.Id,4);W.Put(S.TypeKey,4);W.Put(S.ResourceState,1);W.Put(S.Player,1);W.Put(S.Slot,1);W.Put(S.Building,1);
            W.Float(S.Vitals.Health);W.Float(S.Vitals.MaximumHealth);
            const auto& C=S.Construction;
            for(float Value:{C.Progress.Paid,C.Progress.Percentage,C.Progress.Health,C.Progress.TimeDebt,C.Progress.CostPerPercent,C.Progress.PercentPerEnergy,C.Cost,C.MaximumHealth,C.Rate})W.Float(Value);
            W.Put(C.Valid,1);W.Put(uint32_t(Pair.second.Builders),4);W.Put(Pair.second.Target,4);
        }
        W.Put(History.size(),4);for(const auto& Command:History)WriteCommand(W,Command);
        W.Put(Pending.size(),4);for(const auto& Command:Pending)WriteCommand(W,Command);
        Nav.Write(W);Demo.Write(W);W.Put(Entities.size(),4);
        for(const auto& Pair:Entities){const auto& O=Pair.second;W.Put(O.Detached,1);W.Put(O.UserMove,1);W.Put(uint32_t(O.Destination.X),4);W.Put(uint32_t(O.Destination.Y),4);W.Put(O.Route.size(),4);for(auto P:O.Route){W.Put(uint32_t(P.X),4);W.Put(uint32_t(P.Y),4);}}
        Terrain.Write(W);for(const auto& Pair:Entities){W.Put(Pair.second.ConstructionBuilder,4);W.Put(Pair.second.StructureAge,1);}Base.Write(W);Parts.Write(W);Assembly.Write(W);Tech.Write(W);for(const auto& E:Entities)W.Float(E.second.Native.ManpowerReserved());Shafts.Write(W);Visuals.Write(W);if(Base.Enabled&&!Exploration.Width){ExplorationState Initial;Initial.Initialize(Terrain.Grids[1]);for(uint8_t P=0;P<8;++P)Initial.Mark(P,VisionSources(P,FatigueMatch::Layer::Underground));Initial.Write(W);}else Exploration.Write(W);if(Base.Enabled&&!SurfaceExploration.Width){ExplorationState Initial;Initial.Initialize(Terrain.Grids[0]);for(uint8_t P=0;P<8;++P)Initial.Mark(P,VisionSources(P,FatigueMatch::Layer::Surface));Initial.Write(W);}else SurfaceExploration.Write(W);Refits.Write(W);Visuals.WriteBlueprints(W);W.Put(PlayerControlledMask,1);for(const auto& E:Entities)W.Put(E.second.ReturningFire,1);Turrets.Write(W);Rails.Write(W);Conventional.Write(W);Abilities.Write(W);Assembly.WriteField(W);W.Put(StateHash(W.Bytes),8);return W.Bytes;
    }
    bool Load(const std::vector<uint8_t>& Bytes)
    {
        if(Bytes.size()<8||Bytes.size()>32*1024*1024)return false;
        std::vector<uint8_t> Body(Bytes.begin(),Bytes.end()-8);StateReader Footer{Bytes};Footer.Offset=Bytes.size()-8;
        if(Footer.Get(8)!=StateHash(Body))return false;
        StateReader R{Body};const auto Version=R.Get(4);if(Version!=0x584d4650&&Version!=0x574d4650&&Version!=0x564d4650&&Version!=0x554d4650&&Version!=0x544d4650&&Version!=0x534d4650&&Version!=0x524d4650&&Version!=0x514d4650&&Version!=0x504d4650&&Version!=0x4f4d4650&&Version!=0x4e4d4650&&Version!=0x4d4d4650&&Version!=0x4c4d4650&&Version!=0x4b4d4650&&Version!=0x4a4d4650&&Version!=0x494d4650&&Version!=0x484d4650&&Version!=0x474d4650&&Version!=0x464d4650&&Version!=0x454d4650&&Version!=0x444d4650&&Version!=0x434d4650&&Version!=0x424d4650&&Version!=0x414d4650&&Version!=0x394d4650&&Version!=0x314d4650&&Version!=0x324d4650&&Version!=0x334d4650&&Version!=0x344d4650&&Version!=0x354d4650&&Version!=0x364d4650&&Version!=0x374d4650&&Version!=0x384d4650)return false;
        for(char C:OriginalBuildSha256)if(R.Get(1)!=uint8_t(C))return false;
        MatchState Candidate;const auto Pause=R.Get(1);if(Pause>1)return false;Candidate.Paused=Pause!=0;
        const auto Size=R.Get(4);if(!R.Valid||Size>8*1024*1024||R.Offset+Size>Body.size())return false;
        std::vector<uint8_t> Spatial(Body.begin()+R.Offset,Body.begin()+R.Offset+Size);R.Offset+=Size;
        if(!Candidate.Space.Load(Spatial)||Candidate.Space.HasExternalCommands())return false;
        for(auto& Player:Candidate.Players)
        {std::array<float,7> Values;for(auto& Value:Values)Value=R.Float();if(!Player.Restore(Values))return false;}
        for(auto& Sequence:Candidate.Sequences)Sequence=R.Get(8);
        const auto Count=R.Get(4);if(Count!=Candidate.Space.Entities().size())return false;
        uint32_t Previous=0;
        for(uint64_t i=0;i<Count;++i)
        {
            GameEntity::Saved S;S.Id=uint32_t(R.Get(4));S.TypeKey=uint32_t(R.Get(4));S.ResourceState=uint32_t(R.Get(1));S.Player=uint8_t(R.Get(1));S.Slot=uint8_t(R.Get(1));
            const auto Building=R.Get(1);S.Building=Building!=0;S.Vitals={R.Float(),R.Float()};
            auto& C=S.Construction;
            C.Progress={R.Float(),R.Float(),R.Float(),R.Float(),R.Float(),R.Float()};C.Cost=R.Float();C.MaximumHealth=R.Float();C.Rate=R.Float();const auto Valid=R.Get(1);C.Valid=Valid!=0;
            Object Object;Object.Builders=R.Signed();Object.Target=uint32_t(R.Get(4));
            const auto* Position=Candidate.Space.Find(S.Id);
            if(!R.Valid||S.Id<=Previous||!Position||Position->Owner!=S.Player||Building>1||Valid>1||Object.Builders<0||Object.Builders>1000||!Object.Native.Restore(S))return false;
            Previous=S.Id;Candidate.Entities.emplace(S.Id,Object);
        }
        for(const auto& Pair:Candidate.Entities)if(Pair.second.Target&&!Candidate.Find(Pair.second.Target))return false;
        for(auto* Commands:{&Candidate.History,&Candidate.Pending})
        {
            const auto CommandsCount=R.Get(4);if(CommandsCount>MaxCommands)return false;
            std::array<std::vector<uint64_t>,8> Seen;
            for(uint64_t i=0;i<CommandsCount;++i)
            {
                const auto C=ReadCommand(R);const auto* O=Candidate.Find(C.Entity);
                if(!R.Valid||C.Player>=8||C.Sequence==0||C.Sequence>Candidate.Sequences[C.Player]||!O||(O->Native.Owner()!=C.Player&&!Technology::Hedoth(O->Native.NativeType()))||uint8_t(C.Action)>LastOrder||!Coordinate(C.X)||!Coordinate(C.Y))return false;
                if(Commands==&Candidate.Pending&&(C.Tick<=Candidate.Tick()||C.Tick-Candidate.Tick()>3600))return false;
                if(!Commands->empty()&&!Before(Commands->back(),C))return false;
                if(C.Action==Order::Target&&!Candidate.Find(C.Target))return false;
                if(C.Action==Order::Builders&&(C.X<0||C.X>1000))return false;
                if(C.Action==Order::JetFlight&&(Version<0x544d4650||C.X<0||C.X>1))return false;
                if(C.Action==Order::ClearRally&&(Version<0x554d4650||C.X||C.Y||C.Target))return false;
                if(C.Action==Order::UnloadStoredPart&&(Version<0x554d4650||C.X||C.Y||!C.Target))return false;
                if(C.Action==Order::MoveOnly&&(Version<0x554d4650||C.Target))return false;
                if(C.Action==Order::EjectCrew&&(Version<0x564d4650||C.X||C.Y||C.Target))return false;
                if(C.Action==Order::EnterCrew&&(Version<0x564d4650||C.X||C.Y||!Candidate.Find(C.Target)))return false;
                if(Commands==&Candidate.History)
                {
                    if(C.Sequence!=Seen[C.Player].size()+1||C.Tick<Candidate.LastScheduledTick[C.Player])return false;
                    Candidate.LastScheduledTick[C.Player]=C.Tick;
                }
                Seen[C.Player].push_back(C.Sequence);Commands->push_back(C);
            }
            for(size_t Player=0;Player<8;++Player)
            {
                auto& Values=Seen[Player];std::sort(Values.begin(),Values.end());
                if(std::adjacent_find(Values.begin(),Values.end())!=Values.end())return false;
                if(Commands==&Candidate.History)
                {
                    if(Values.size()!=Candidate.Sequences[Player])return false;
                    for(size_t i=0;i<Values.size();++i)if(Values[i]!=i+1)return false;
                }
            }
        }
        // Pending operations must exactly equal the future suffix of history.
        std::vector<MatchCommand> Future;
        for(const auto& C:Candidate.History)if(C.Tick>Candidate.Tick())Future.push_back(C);
        StateWriter A,B;for(const auto& C:Future)WriteCommand(A,C);for(const auto& C:Candidate.Pending)WriteCommand(B,C);
        if(A.Bytes!=B.Bytes)return false;
        if(Version!=0x314d4650)
        {
            if(!Candidate.Nav.Read(R,Version>=0x334d4650)||!Candidate.Demo.Read(R,Version>=0x344d4650,Version>=0x364d4650,Version>=0x384d4650,Version>=0x434d4650,Version>=0x444d4650,Version>=0x534d4650,Version>=0x584d4650)||R.Get(4)!=Candidate.Entities.size())return false;
            uint64_t TotalPoints=0;
            for(auto& Pair:Candidate.Entities){auto& O=Pair.second;O.Detached=uint8_t(R.Get(1));const auto User=R.Get(1);O.UserMove=User!=0;O.Destination={R.Signed(),R.Signed()};const auto N=R.Get(4);TotalPoints+=N;
                if(O.Detached>7||User>1||!Coordinate(O.Destination.X)||!Coordinate(O.Destination.Y)||N>16386||TotalPoints>1000000)return false;
                for(uint64_t I=0;I<N;++I){NavPoint P{R.Signed(),R.Signed()};if(!Coordinate(P.X)||!Coordinate(P.Y)||(Candidate.Nav.Enabled()&&Version<0x364d4650&&!Candidate.Nav.Free(P.X,P.Y)))return false;O.Route.push_back(P);}
            }
            if(Candidate.Demo.Enabled){if(Version<0x354d4650)return false;for(const auto& Pair:Candidate.Entities)if(Candidate.Demo.Index(Pair.first)>=0&&Pair.second.Target&&Candidate.Demo.Index(Pair.second.Target)<0&&!Candidate.IsDirectTarget(Pair.second.Target))return false;if(uint64_t(Candidate.Demo.World.Tick)>Candidate.Tick())return false;for(int I=0;I<Candidate.Demo.World.ActiveCount;++I){const auto* O=Candidate.Find(Candidate.Demo.Entity(I));if(!O||O->Native.NativeType()!=SymbolId("CRobot"))return false;const auto& F=Candidate.Demo.World.Fighters[I];if(O->Detached!=((F.ArmAttached?0:1)|(F.LeftArmAttached?0:2)|(F.LegsAttached?0:4)))return false;}}
        }
        if(Version>=0x364d4650){if(!Candidate.Terrain.Read(R))return false;if(Candidate.Terrain.Enabled){
            for(const auto& Link:Candidate.Terrain.Links){const auto* S=Candidate.Find(Link.Source);if(!S||S->Native.Owner()!=Link.Owner||Candidate.Space.Find(Link.Source)->Battlefield!=Link.From)return false;
                const uint32_t Expected=Link.Mode==Passage::Elevator?SymbolId(Link.From==FatigueMatch::Layer::Surface?"CSurfaceElevator":"CUndergroundElevator"):SymbolId("COutpost");if(S->Native.NativeType()!=Expected)return false;
                if(Link.Mode==Passage::Elevator){const auto* D=Candidate.Find(Link.Destination);if(!D||D->Native.Owner()!=Link.Owner||Candidate.Space.Find(Link.Destination)->Battlefield!=Link.To||D->Native.NativeType()!=SymbolId(Link.To==FatigueMatch::Layer::Surface?"CSurfaceElevator":"CUndergroundElevator"))return false;}}
            for(const auto& Pair:Candidate.Terrain.Work){const auto* O=Candidate.Find(Pair.first);const auto& W=Pair.second;if(!O||(W.Destination&&(!Candidate.Find(W.Destination)||(W.Kind!=1||Candidate.Terrain.FindLink(W.Link)->Mode!=Passage::Elevator)&&Candidate.Find(W.Destination)->Native.Owner()!=O->Native.Owner())))return false;const auto* P=Candidate.Space.Find(Pair.first);
                if(W.Kind==0&&(O->Native.NativeType()!=SymbolId("CDrillTruck")||P->Battlefield!=FatigueMatch::Layer::Underground))return false;
                if(W.Kind==1){const auto* L=Candidate.Terrain.FindLink(W.Link);if(!L||(L->Mode!=Passage::Elevator&&L->Owner!=O->Native.Owner())||L->From!=P->Battlefield)return false;
                    if(W.Started&&L->Mode==Passage::Elevator&&(W.To!=uint8_t(L->To)||W.Destination!=L->Destination||W.Arrival.X!=L->Exit.X||W.Arrival.Y!=L->Exit.Y))return false;}
                if(W.Kind==2&&((P->Type!=FatigueMatch::Kind::Aircraft&&P->Type!=FatigueMatch::Kind::Combot)||P->Battlefield==FatigueMatch::Layer::Underground||W.To==int(P->Battlefield)))return false;
                if(W.Started&&(!FatigueMatch::World::Eligible(P->Type,FatigueMatch::Layer(W.To))||!O->Route.empty()||P->Moving))return false;}
            for(size_t Owner=0;Owner<8;++Owner){const auto Id=Candidate.Terrain.Primary[Owner];if(Id&&(!Candidate.Find(Id)||Candidate.Find(Id)->Native.NativeType()!=SymbolId("COutpost")||Candidate.Find(Id)->Native.Owner()!=Owner))return false;}
        }}
        if(Version>=0x374d4650)for(auto& Pair:Candidate.Entities){auto& O=Pair.second;O.ConstructionBuilder=uint32_t(R.Get(4));O.StructureAge=Version>=0x384d4650?uint8_t(R.Get(1)):0;if(O.StructureAge>43)return false;if(O.ConstructionBuilder){const auto* Assigned=Candidate.Find(O.ConstructionBuilder);if(!Assigned||!BuilderKindMatches(Assigned->Native.NativeType(),O.Native.NativeType())||Assigned->Native.Owner()!=O.Native.Owner()||!(O.Native.Parameters()->PointerCapabilities&1)||(Version<0x394d4650&&O.Builders>1))return false;}}
        for(const auto& Shot:Candidate.Demo.StructureShots)if(!Candidate.IsDirectTarget(Shot.Target))return false;
        if(Version>=0x394d4650){if(!Candidate.Base.Read(R,Version>=0x414d4650))return false;if(Candidate.Base.Enabled){
            for(const auto& P:Candidate.Base.Facilities)if(!Candidate.IsBuilding(P.first))return false;
            for(const auto& P:Candidate.Base.Jobs){const auto* O=Candidate.Find(P.first);if(!O)return false;const auto* Pos=Candidate.Space.Find(P.first);if(P.second.Kind<3&&O->Native.NativeType()!=SymbolId("CHoverTruck"))return false;if(P.second.Kind==0){const auto* D=Candidate.Base.FindDeposit(P.second.Target);if(!D||D->Layer!=Pos->Battlefield)return false;}else {const auto* T=Candidate.Find(P.second.Target);if(!T||Candidate.Space.Find(P.second.Target)->Battlefield!=Pos->Battlefield)return false;if(P.second.Kind==1&&!Candidate.IsBuilding(P.second.Target))return false;if(P.second.Kind>=2&&T->Native.Owner()!=O->Native.Owner())return false;if(P.second.Kind==3&&(Pos->Type!=FatigueMatch::Kind::Aircraft||T->Native.NativeType()!=SymbolId("CAircraftHanger")))return false;}}
            for(const auto& P:Candidate.Base.Factories){const auto* O=Candidate.Find(P.first);if(!O||!BaseSystems::SupportsRally(O->Native.NativeType()))return false;for(auto T:P.second.Queue)if(!BaseSystems::Produces(O->Native.NativeType(),T))return false;if(!P.second.Queue.empty()){const auto* D=EntityTypeCatalog::Parameters(P.second.Queue.front(),O->Native.FactionSlot());if(!D||P.second.Paid>D->BaseCost+.01f||std::abs(P.second.Paid-D->BaseCost*P.second.Progress)>.05f)return false;}}

        }}
        if(Version>=0x424d4650){
            if(!Candidate.Parts.Read(R,Version>=0x464d4650))return false;
            // Preserve paid legacy and already accepted pending manufacture under
            // the old shared starter list without granting it to new matches.
            if(Version<0x584d4650)Candidate.RestoreLegacyQueuedArmRecipes();
            if(!Candidate.ValidWorkshop())return false;
        }
        if(Version>=0x434d4650){if(!Candidate.Assembly.Read(R,Version>=0x4a4d4650,Version>=0x564d4650))return false;if(Version<0x584d4650)for(const auto& U:Candidate.Assembly.Units){const int I=Candidate.Demo.Index(U.first);if(I<0)return false;auto& F=Candidate.Demo.World.Fighters[I];for(int K=0;K<2;++K)if(U.second.Parts[K].Type&&(Version<0x534d4650||U.second.Parts[K].Type==SymbolId("CCarpetBombArm")))F.Weapons[K]=PartWeapons::Get(U.second.Parts[K].Type,U.second.Parts[K].Slot);}if(Version<0x564d4650&&!Candidate.ValidAssembly())return false;}
        if(Version>=0x474d4650){if(!Candidate.Tech.Read(R)||!Candidate.ValidTechnology())return false;for(auto& E:Candidate.Entities)if(!E.second.Native.RestoreReservation(R.Float()))return false;}

        if(Version>=0x454d4650&&(!Candidate.Shafts.Read(R)||!Candidate.ValidShafts()))return false;
        if(Version>=0x484d4650){if(!Candidate.Visuals.Read(R,Version>=0x554d4650))return false;for(const auto& U:Candidate.Visuals.Units)if(Candidate.Demo.Index(U.first)<0)return false;for(const auto& C:Candidate.Visuals.Cargo)if(!Candidate.Parts.Find(C.first))return false;}
        if(!Candidate.ValidSalvage())return false;
        if(Version>=0x494d4650){if(!Candidate.Exploration.Read(R)||(Candidate.Base.Enabled?!Candidate.Exploration.Matches(Candidate.Terrain.Grids[1]):Candidate.Exploration.Width!=0))return false;}
        else Candidate.RecordExploration();
        if(Version>=0x4a4d4650){if(!Candidate.SurfaceExploration.Read(R)||(Candidate.Base.Enabled?!Candidate.SurfaceExploration.Matches(Candidate.Terrain.Grids[0]):Candidate.SurfaceExploration.Width!=0)||!Candidate.Refits.Read(R,Version>=0x4b4d4650)||!Candidate.ValidRefits()||!Candidate.Visuals.ReadBlueprints(R))return false;}
        else Candidate.RecordSurfaceExploration();
        if(Version>=0x4c4d4650)Candidate.PlayerControlledMask=uint8_t(R.Get(1));
        if(Version>=0x4d4d4650)for(auto& E:Candidate.Entities){const auto On=R.Get(1);if(On>1||(On&&(Candidate.Demo.Index(E.first)<0||!E.second.Target||(Candidate.Demo.Index(E.second.Target)<0&&!Candidate.IsDirectTarget(E.second.Target))||E.second.Native.Owner()==Candidate.Find(E.second.Target)->Native.Owner())))return false;E.second.ReturningFire=On!=0;}
        if(Version>=0x4e4d4650){if(!Candidate.Turrets.Read(R)||!Candidate.ValidWallTurrets())return false;}
        if(Version>=0x4f4d4650){if(!Candidate.Rails.Read(R,Version>=0x504d4650)||!Candidate.ValidRails())return false;}
        if(Version>=0x514d4650){if(!Candidate.Conventional.Read(R)||!Candidate.ValidUnitCombat())return false;}
        if(Version>=0x524d4650){if(!Candidate.Abilities.Read(R,Version>=0x544d4650))return false;for(const auto& P:Candidate.Abilities.Pulses)if(Candidate.Demo.Index(P.first)<0||!Candidate.Assembly.Units.contains(P.first)||P.second.ReadyAt>Candidate.Tick()+PartAbilities::PulseCooldown)return false;}
        for(auto Id:Candidate.Abilities.SurfaceJets)if(!Candidate.HasJetPack(Id)||Candidate.Space.Find(Id)->Battlefield!=FatigueMatch::Layer::Surface||Candidate.Refits.Bays.contains(Id)||Candidate.Refits.Field.contains(Id))return false;
        for(const auto& Pair:Candidate.Entities){const auto* P=Candidate.Space.Find(Pair.first);if(Candidate.Navigation(P->Battlefield).Enabled())for(auto Point:Pair.second.Route)if(Candidate.Navigation(P->Battlefield).Index(Point.X,Point.Y)<0||(!Candidate.Flies(*P)&&!Candidate.Navigation(P->Battlefield).Free(Point.X,Point.Y)))return false;}
        for(const auto& Job:Candidate.Terrain.Work)if(Job.second.Kind==2){const auto* P=Candidate.Space.Find(Job.first);if(P->Type!=FatigueMatch::Kind::Aircraft&&!Candidate.HasJetPack(Job.first))return false;}
        if(Version>=0x564d4650&&(!Candidate.Assembly.ReadField(R,Version>=0x574d4650)||!Candidate.ValidAssembly()||!Candidate.ValidCrews()))return false;
        if(Candidate.Base.Enabled){std::array<std::array<double,3>,8> Used{};for(const auto& E:Candidate.Entities){const auto AllocationState=E.second.Native.ManpowerState();if(AllocationState==2)return false;const float N=E.second.Native.ManpowerReserved();if(AllocationState==1)Used[E.second.Native.Owner()][0]+=N;else if(AllocationState==3){Used[E.second.Native.Owner()][1]+=N;Used[E.second.Native.Owner()][2]+=N;}}for(size_t I=0;I<8;++I){Used[I][0]+=Candidate.Assembly.Reserved(uint8_t(I));Used[I][1]+=Candidate.Turrets.Reserved(uint8_t(I));Used[I][2]+=Candidate.Turrets.Reserved(uint8_t(I));const auto V=Candidate.Players[I].Snapshot();for(float F:V)if(F<0)return false;for(int K=0;K<3;++K)if(std::abs(V[4+K]-Used[I][K])>.1)return false;}}
        if(!R.Valid||R.Offset!=Body.size())return false;
        for(const auto& Unit:Candidate.Assembly.Units){
            auto& Fighter=Candidate.Demo.World.Fighters[Candidate.Demo.Index(Unit.first)];
            for(int Arm=0;Arm<2;++Arm)Fighter.Weapons[Arm].Role=PartWeapons::Role(Unit.second.Parts[Arm].Type);
        }
        Candidate.RefreshFlightState();
        *this=std::move(Candidate);return true;
    }
    uint64_t Hash() const {return StateHash(Save());}
private:
    void TriggerPowerPulse(uint32_t Id){
        const auto* O=Find(Id);const auto* P=Space.Find(Id);const auto& Legs=Assembly.Units.at(Id).Parts[2];const auto* D=UnitCatalog::Find("PowerPulse_UnitParams",Legs.Slot);if(!D)return;
        Abilities.Pulses[Id]={Tick()+PartAbilities::PulseCooldown,P->X,P->Y,uint8_t(P->Battlefield)};std::set<uint32_t> Roots;
        for(const auto& E:Entities){const auto* Q=Space.Find(E.first);if(E.second.Native.Owner()==O->Native.Owner()||NeutralStructure(E.first)||IsDead(E.first)||Terrain.InTransit(E.first)||Q->Battlefield!=P->Battlefield||std::hypot(double(P->X-Q->X),double(P->Y-Q->Y))>PartAbilities::PulseRadius)continue;if(IsBuilding(E.first)&&!Roots.insert(Shafts.Root(E.first)).second)continue;const float Bonus=1+AttackBonus(O->Native.Owner());HitDirectChannels(E.first,{D->MechanicalOffense*Bonus,D->EnergyOffense*Bonus},Id);}
    }
    // DOCUMENTED_MANUAL PDF41: slow self-repair, fast low-shield legs and sonar
    // underground discovery. 1HP/s, attached-part priority, 28cm/tick high speed
    // and 4200cm sonar coverage are INFERRED, not recovered native values.
    void AdvancePassiveParts(){
        for(const auto& U:Assembly.Units){const auto Id=U.first;const int I=Demo.Index(Id);if(I<0||IsDead(Id)||PoweredDown(Id))continue;const auto& O=Entities.at(Id);auto& F=Demo.World.Fighters[I];
            Space.SetSpeed(Id,(O.Detached&4)?0:U.second.Parts[2].Type==SymbolId("CHighSpeedLegs")?28:14);
            if(U.second.Parts[3].Type!=SymbolId("CSelfRepairTorso")||(Tick()+1)%30)continue;
            for(int K:{3,0,1,2})if((K==3||!(O.Detached&(1<<K)))&&F.Health[K]>0&&F.Health[K]<F.MaximumHealth[K]){++F.Health[K];F.HullHealth=F.Health[3];F.ArmHealth=F.Health[0];break;}
        }
    }
#include "ConventionalCombat.inl"
    std::map<uint32_t,std::pair<FatigueMatch::Layer,NavPoint>> AircraftPositions()const{
        std::map<uint32_t,std::pair<FatigueMatch::Layer,NavPoint>> Out;for(const auto& E:Space.Entities())if(Airborne(E.Id)&&!IsDead(E.Id)&&!Terrain.InTransit(E.Id))Out.emplace(E.Id,std::make_pair(E.Battlefield,NavPoint{E.X,E.Y}));return Out;
    }
    static int AircraftHeight(FatigueMatch::Layer L){return L==FatigueMatch::Layer::Surface?1400:80;}
    bool AirDefenseAt(uint8_t Owner,FatigueMatch::Layer Layer,NavPoint At)const{
        for(const auto& D:Rails.Defenses){const auto* O=Find(D.first);const auto* P=Space.Find(D.first);if(D.second.Discs>0&&O->Native.Owner()!=Owner&&P->Battlefield==Layer&&Operable(D.first)&&std::hypot(double(At.X-P->X),double(At.Y-P->Y),double(AircraftHeight(Layer)))<=RailSystems::DefenseRadius)return true;}return false;
    }
    void EnforceAirspace(const std::map<uint32_t,std::pair<FatigueMatch::Layer,NavPoint>>& Before){
        for(const auto& A:Before){const auto* P=Space.Find(A.first);if(!P||IsDead(A.first)||Terrain.InTransit(A.first)||P->Battlefield!=A.second.first)continue;const NavPoint From=A.second.second,To{P->X,P->Y};if(From.X==To.X&&From.Y==To.Y)continue;
            for(auto& D:Rails.Defenses){const auto* O=Find(D.first);const auto* Q=Space.Find(D.first);if(!D.second.Discs||O->Native.Owner()==Find(A.first)->Native.Owner()||Q->Battlefield!=P->Battlefield||!Operable(D.first))continue;
                const double Z=AircraftHeight(P->Battlefield),Radius2=double(RailSystems::DefenseRadius)*RailSystems::DefenseRadius-Z*Z;
                const double Old=MobileWalls::DistanceSquared({Q->X,Q->Y},From,From),Next=MobileWalls::DistanceSquared({Q->X,Q->Y},To,To);
                // Existing occupants may leave; incoming movement stops at the
                // boundary and retains the explicit destination for later retry.
                const bool Block=Old<=Radius2?Next<Old:MobileWalls::DistanceSquared({Q->X,Q->Y},From,To)<=Radius2;
                if(Block){Space.SetPosition(A.first,From.X,From.Y);D.second.AirDenials=std::min(30000000u,D.second.AirDenials+1);break;}
            }
        }
    }
    void LaunchRail(uint32_t Id,int X,int Y,int Layer){
        const auto* O=Find(Id);const auto* P=Space.Find(Id);auto& M=Rails.Mounts.at(Id);const auto* D=UnitCatalog::Find(RailSystems::Payload(M.Kind),O->Native.FactionSlot());if(!D||!Players[O->Native.Owner()].SpendMetajoules(D->BaseCost))return;
        const int Duration=std::max(1,int(std::ceil((std::hypot(double(X-P->X),double(Y-P->Y))+(int(P->Battlefield)==Layer?0:6000))/RailSystems::Speed)));
        const float Bonus=1+AttackBonus(O->Native.Owner());Rails.Shells.push_back({Id,O->Native.Owner(),O->Native.FactionSlot(),uint8_t(P->Battlefield),uint8_t(Layer),M.Kind,P->X,P->Y,X,Y,0,Duration,D->MechanicalOffense*Bonus,D->EnergyOffense*Bonus});M.Cooldown=RailSystems::Reload;
    }
    bool InterceptShell(const RailSystems::Shell& S){
        for(auto& D:Rails.Defenses){const auto* O=Find(D.first);const auto* P=Space.Find(D.first);if(D.second.Discs>0&&O->Native.Owner()!=S.Owner&&int(P->Battlefield)==RailSystems::ShellLayer(S)&&Operable(D.first)&&std::hypot(double(S.X-P->X),double(S.Y-P->Y),double(RailSystems::ShellHeight(S)))<=RailSystems::DefenseRadius){--D.second.Discs;++D.second.Interceptions;return true;}}return false;
    }
    void RailExplosion(const RailSystems::Shell& S){
        std::set<uint32_t> HitRoots;
        for(auto& E:Entities){const auto* P=Space.Find(E.first);if(IsDead(E.first)||Terrain.InTransit(E.first)||Airborne(E.first))continue;
            if(S.Kind==2?(P->Battlefield!=FatigueMatch::Layer::Surface&&P->Battlefield!=FatigueMatch::Layer::Underground):int(P->Battlefield)!=S.To)continue;
            if(std::hypot(double(P->X-S.EndX),double(P->Y-S.EndY))>RailSystems::BlastRadius)continue;
            if(IsBuilding(E.first)&&!HitRoots.insert(Shafts.Root(E.first)).second)continue;
            HitDirectChannels(E.first,{S.Mechanical,S.Energy},S.Source);
        }
        Demo.Add({CombatSample::EventType::ProjectileHit,0,0,int(std::lround(S.Mechanical+S.Energy)),{S.EndX,S.EndY,100},CombatSample::Part::Torso,int(S.To),1});
    }
    void AdvanceRailShells(){
        for(auto I=Rails.Shells.begin();I!=Rails.Shells.end();){auto& S=*I;const int Remaining=std::max(1,S.Duration-S.Age);S.X+=(S.EndX-S.X)/Remaining;S.Y+=(S.EndY-S.Y)/Remaining;++S.Age;
            if(InterceptShell(S)){I=Rails.Shells.erase(I);continue;}if(S.Age<S.Duration){++I;continue;}RailExplosion(S);I=Rails.Shells.erase(I);
        }
    }
    bool ValidRails()const{
        if(!Base.Enabled&&(!Rails.Mounts.empty()||!Rails.Defenses.empty()||!Rails.Poles.empty()||!Rails.Shells.empty()))return false;
        for(const auto& M:Rails.Mounts){const auto* O=Find(M.first);if(!O||O->Native.NativeType()!=SymbolId("CRailGun")||O->Native.IsUnderConstruction()||Space.Find(M.first)->Battlefield==FatigueMatch::Layer::Underground)return false;}
        for(const auto& D:Rails.Defenses){const auto* O=Find(D.first);if(!O||O->Native.NativeType()!=SymbolId("CPointDefenseSystem")||O->Native.IsUnderConstruction())return false;}
        for(const auto& P:Rails.Poles){const auto* O=Find(P.Source);if(!O||O->Native.NativeType()!=SymbolId("CRailGun")||O->Native.Owner()!=P.Owner||O->Native.FactionSlot()!=P.Slot)return false;}
        for(const auto& P:Rails.Shells){const auto* O=Find(P.Source);if(!O||O->Native.NativeType()!=SymbolId("CRailGun")||O->Native.Owner()!=P.Owner||O->Native.FactionSlot()!=P.Slot)return false;}
        return true;
    }
    void CancelRecon(uint32_t Id){auto M=Rails.Mounts.find(Id);if(M!=Rails.Mounts.end()&&M->second.Progress<1){Players[Find(Id)->Native.Owner()].IncreaseMetajoules(M->second.Paid);Rails.Mounts.erase(M);}}
    void LaunchRecon(uint32_t Id,int X,int Y){
        const auto* O=Find(Id);const auto* P=Space.Find(Id);const auto* Pole=EntityTypeCatalog::Parameters(SymbolId("CImagingPole"),O->Native.FactionSlot());
        if(!Players[O->Native.Owner()].SpendMetajoules(Pole->BaseCost*RailSystems::SalvoSize))return;
        uint32_t Random=Rails.NextSalvo++*1664525u+Id*1013904223u;
        auto Offset=[&](){Random=Random*1664525u+1013904223u;return int(Random%uint32_t(2*RailSystems::Scatter+1))-RailSystems::Scatter;};
        for(int I=0;I<RailSystems::SalvoSize;++I){const int EX=X+Offset(),EY=Y+Offset();const int Duration=std::max(1,int(std::ceil(std::hypot(double(EX-P->X),double(EY-P->Y))/RailSystems::Speed)));
            Rails.Poles.push_back({Id,O->Native.Owner(),O->Native.FactionSlot(),uint8_t(P->Battlefield),P->X,P->Y,P->X,P->Y,EX,EY,0,Duration});}
        Rails.Mounts.at(Id).Cooldown=RailSystems::Reload;
    }
    bool PoleHitsObject(const RailSystems::Pole& Pole)const{
        if(RailSystems::Height(Pole)>900)return false;
        for(const auto& E:Space.Entities())if(E.Id!=Pole.Source&&uint8_t(E.Battlefield)==Pole.Layer&&!IsDead(E.Id)&&!Terrain.InTransit(E.Id)&&!Airborne(E.Id)&&std::hypot(double(Pole.X-E.X),double(Pole.Y-E.Y))<Footprint(E.Id)+30)return true;
        return false;
    }
    bool InterceptPole(const RailSystems::Pole& Pole){
        for(auto& Pair:Rails.Defenses){auto& D=Pair.second;const auto* O=Find(Pair.first);const auto* P=Space.Find(Pair.first);
            if(D.Discs>0&&O->Native.Owner()!=Pole.Owner&&uint8_t(P->Battlefield)==Pole.Layer&&Operable(Pair.first)&&std::hypot(double(Pole.X-P->X),double(Pole.Y-P->Y),double(RailSystems::Height(Pole)))<=RailSystems::DefenseRadius){--D.Discs;++D.Interceptions;return true;}}
        return false;
    }
    void AdvanceRailSystems(){
        for(const auto& E:Entities)if(E.second.Native.NativeType()==SymbolId("CPointDefenseSystem")&&!E.second.Native.IsUnderConstruction()&&!IsDead(E.first))Rails.Defenses.try_emplace(E.first);
        for(auto I=Rails.Mounts.begin();I!=Rails.Mounts.end();){const uint32_t Id=I->first;auto& M=I->second;if(IsDead(Id)){I=Rails.Mounts.erase(I);continue;}if(M.Cooldown>0)--M.Cooldown;
            if(M.Progress<1&&Operable(Id)){const auto* O=Find(Id);const auto* D=EntityTypeCatalog::Parameters(RailSystems::Turret(M.Kind),O->Native.FactionSlot());
                const float Step=std::min(1.f-M.Progress,float((1+ConstructionBonus(O->Native.Owner()))/(30*D->BaseBuildTime))),Cost=std::min(D->BaseCost-M.Paid,Step*D->BaseCost);
                if(Players[O->Native.Owner()].SpendMetajoules(Cost)){M.Paid+=Cost;M.Progress=std::min(1.f,M.Progress+Step);}}
            ++I;
        }
        for(auto I=Rails.Defenses.begin();I!=Rails.Defenses.end();){const uint32_t Id=I->first;auto& D=I->second;if(IsDead(Id)){I=Rails.Defenses.erase(I);continue;}
            if(D.Queue&&D.Discs<6&&Operable(Id)){const auto* O=Find(Id);const auto* P=EntityTypeCatalog::Parameters(SymbolId("CPointDefenseSystemDisc"),O->Native.FactionSlot());
                const float Step=std::min(1.f-D.Progress,float((1+ConstructionBonus(O->Native.Owner()))/(30*P->BaseBuildTime))),Cost=std::min(P->BaseCost-D.Paid,Step*P->BaseCost);
                if(Players[O->Native.Owner()].SpendMetajoules(Cost)){D.Paid+=Cost;D.Progress=std::min(1.f,D.Progress+Step);if(D.Progress>=1){++D.Discs;--D.Queue;D.Paid=D.Progress=0;}}}
            ++I;
        }
        for(auto I=Rails.Poles.begin();I!=Rails.Poles.end();){auto& Pole=*I;const int Remaining=std::max(1,Pole.Duration-Pole.Age);Pole.X+=(Pole.EndX-Pole.X)/Remaining;Pole.Y+=(Pole.EndY-Pole.Y)/Remaining;++Pole.Age;
            if(InterceptPole(Pole)||PoleHitsObject(Pole)){I=Rails.Poles.erase(I);continue;}
            if(Pole.Age<Pole.Duration){++I;continue;}
            const auto Layer=FatigueMatch::Layer(Pole.Layer);const auto GroundType=Terrain.At(Layer,Pole.EndX,Pole.EndY);
            if(Navigation(Layer).Free(Pole.EndX,Pole.EndY)&&(GroundType==Ground::Open||GroundType==Ground::Asteroid))Spawn(Pole.Owner,Pole.Slot,FatigueMatch::Kind::GroundVehicle,Layer,SymbolId("CImagingPole"),Pole.EndX,Pole.EndY,0);
            I=Rails.Poles.erase(I);
        }
    }
    bool ValidWallTurrets()const{
        if(!Base.Enabled&&(!Turrets.Mounts.empty()||!Turrets.Shots.empty()))return false;
        for(const auto& M:Turrets.Mounts){const auto* O=Find(M.first);if(!O||O->Native.NativeType()!=SymbolId("CMobileWall")||IsDead(M.first)||O->Native.IsUnderConstruction()||O->Native.Owner()!=M.second.Owner||O->Native.FactionSlot()!=M.second.Slot)return false;}
        for(const auto& S:Turrets.Shots){const auto* O=Find(S.Source);const auto* T=Find(S.Target);if(!O||!T||O->Native.NativeType()!=SymbolId("CMobileWall")||O->Native.Owner()==T->Native.Owner())return false;}
        return true;
    }
    void RemoveWallTurret(uint32_t Id,bool Refund,bool Returned){
        auto I=Turrets.Mounts.find(Id);if(I==Turrets.Mounts.end())return;const auto M=I->second;
        Players[M.Owner].ReleaseManpower(3,M.People,Returned);
        if(Refund)Players[M.Owner].IncreaseMetajoules(M.Paid);
        Turrets.Mounts.erase(I);
    }
    void AdvanceWallTurrets(){
        for(auto I=Turrets.Mounts.begin();I!=Turrets.Mounts.end();){
            const uint32_t Id=I->first;auto& M=I->second;
            if(IsDead(Id)){++I;RemoveWallTurret(Id,false,false);continue;}
            if(M.Cooldown>0)--M.Cooldown;
            const auto* O=Find(Id);const auto* P=Space.Find(Id);
            if(!Operable(Id)||P->Moving||!O->Route.empty()){++I;continue;}
            if(M.Progress<1){const auto* D=EntityTypeCatalog::Parameters(M.Type,M.Slot);
                const float Step=std::min(1.f-M.Progress,float((1+ConstructionBonus(M.Owner))/(30*D->BaseBuildTime)));
                const float Cost=std::min(D->BaseCost-M.Paid,Step*D->BaseCost);
                if(Players[M.Owner].SpendMetajoules(Cost)){M.Paid+=Cost;M.Progress=std::min(1.f,M.Progress+Step);}
                ++I;continue;
            }
            auto& Wall=Entities.at(Id);
            if(Wall.Target&&!WallTurretTarget(Id,Wall.Target))Wall.Target=0;
            if(!Wall.Target||M.Cooldown||Turrets.Shots.size()>=512||M.Shots>=10000000){++I;continue;}
            const auto* Q=Space.Find(Wall.Target);const double Distance=std::hypot(double(P->X-Q->X),double(P->Y-Q->Y));
            if(Distance<=WallTurrets::Range(M.Type)&&CombatLineOfSight({P->X,P->Y},{Q->X,Q->Y},P->Battlefield,Id,Wall.Target)){
                Turrets.Shots.push_back({Id,Wall.Target,M.Type,M.Slot,uint8_t(P->Battlefield),0,std::max(1,int(std::ceil(Distance/WallTurrets::Speed(M.Type)))),P->X,P->Y,Q->X,Q->Y});
                M.Cooldown=WallTurrets::Reload(M.Type);++M.Shots;
            }
            ++I;
        }
        for(auto I=Turrets.Shots.begin();I!=Turrets.Shots.end();){
            auto& S=*I;const auto* Q=Space.Find(S.Target);
            if(!Q||IsDead(S.Target)||Terrain.InTransit(S.Target)||uint8_t(Q->Battlefield)!=S.Layer){I=Turrets.Shots.erase(I);continue;}
            // Missile tracking is provisional. Ground shots retain their aimed endpoint.
            if(WallTurrets::Air(S.Type)){S.EndX=Q->X;S.EndY=Q->Y;}
            const int OldX=S.X,OldY=S.Y,Remaining=std::max(1,S.Duration-S.Age);
            S.X+=(S.EndX-S.X)/Remaining;S.Y+=(S.EndY-S.Y)/Remaining;++S.Age;
            if(!CombatLineOfSight({OldX,OldY},{S.X,S.Y},Q->Battlefield,S.Source,S.Target)){I=Turrets.Shots.erase(I);continue;}
            if(S.Age<S.Duration){++I;continue;}
            if(WallTurrets::Air(S.Type)==Airborne(S.Target)&&std::hypot(double(Q->X-S.EndX),double(Q->Y-S.EndY))<=Footprint(S.Target)+130){
                const auto* Payload=UnitCatalog::Find(WallTurrets::Payload(S.Type),S.Slot);const auto* Source=Find(S.Source);
                if(Payload&&Source){const float Bonus=1+AttackBonus(Source->Native.Owner());const DamageChannels Damage{Payload->MechanicalOffense*Bonus,Payload->EnergyOffense*Bonus};
                    const int Fighter=Demo.Index(S.Target),ImpactZ=Airborne(S.Target)?CombatHeight(S.Target):300;
                    HitDirectChannels(S.Target,Damage,S.Source);
                    Demo.Add({CombatSample::EventType::ProjectileHit,0,Fighter+1,int(std::lround(Damage.Mechanical+Damage.Energy)),{Q->X,Q->Y,ImpactZ},CombatSample::Part::Torso,int(S.Layer),WallTurrets::Air(S.Type)?1:WallTurrets::Laser(S.Type)?0:2});
                }
            }
            I=Turrets.Shots.erase(I);
        }
    }
    PartAbilities Abilities;
    UnitCombat Conventional;
    RailSystems Rails;
    WallTurrets Turrets;
    uint8_t PlayerControlledMask=1;
    void RecordSurfaceExploration(){if(!Base.Enabled)return;if(!SurfaceExploration.Width)SurfaceExploration.Initialize(Terrain.Grids[0]);for(uint8_t Owner=0;Owner<8;++Owner)SurfaceExploration.Mark(Owner,VisionSources(Owner,FatigueMatch::Layer::Surface));}
    void RecordExploration(){RecordSurfaceExploration();if(!Base.Enabled)return;if(!Exploration.Width)Exploration.Initialize(Terrain.Grids[1]);for(uint8_t Owner=0;Owner<8;++Owner)Exploration.Mark(Owner,VisionSources(Owner,FatigueMatch::Layer::Underground));}
    bool ValidRefits()const{for(const auto& J:Refits.Bays){const auto* U=Find(J.first);const auto* B=Find(J.second);if(!Base.Enabled||!U||!B||Demo.Index(J.first)<0||B->Native.NativeType()!=SymbolId("CRobotAssemblyBay")||U->Native.Owner()!=B->Native.Owner())return false;}for(const auto& R:Refits.Revisions)if(Demo.Index(R.first)<0||!R.second)return false;for(const auto& J:Refits.Field)if(!Find(J.first)||Demo.Index(J.first)<0||!Parts.Find(J.second.Part)||J.second.Slot>1)return false;return true;}
    void AdvanceRefits(){for(auto I=Refits.Bays.begin();I!=Refits.Bays.end();){const auto Unit=I->first,Bay=I->second;if(!CanDock(Unit,Bay)){Stop(Unit);I=Refits.Bays.erase(I);continue;}const auto* P=Space.Find(Unit);const auto* Q=Space.Find(Bay);const int Index=Demo.Index(Unit);if(std::hypot(double(P->X-Q->X),double(P->Y-Q->Y))>RefitState::Reach){Demo.World.Fighters[Index].Held=false;if(Entities.at(Unit).Route.empty())Route(Unit,{Q->X,Q->Y});}else {Stop(Unit);Demo.World.Fighters[Index].Held=true;Demo.World.Fighters[Index].AttackAge=-1;}++I;}}
    void EjectArm(uint32_t Unit,int Slot){if(!CanEjectArm(Unit,Slot))return;PromoteLegacyCombot(Unit);auto& F=Demo.World.Fighters[Demo.Index(Unit)];const auto Before=F;const auto PreviousMask=Entities.at(Unit).Detached;const int Condition=F.Health[Slot];F.Health[Slot]=0;if(Slot==0){F.ArmAttached=false;F.ArmHealth=0;}else F.LeftArmAttached=false;Entities.at(Unit).Detached|=uint8_t(1<<Slot);Entities.at(Unit).Target=0;Stop(Unit);F.Held=true;F.AttackAge=-1;RecoverSevered(Unit,CombatSample::Part(Slot));bool Recovered=false;for(const auto& P:Parts.Parts)if(P.second.SourceUnit==Unit&&P.second.SourcePart==Slot)Recovered=true;if(!Recovered){F=Before;Entities.at(Unit).Detached=PreviousMask;return;}for(auto& P:Parts.Parts)if(P.second.SourceUnit==Unit&&P.second.SourcePart==Slot)P.second.Health=std::min(float(Condition),EntityTypeCatalog::Parameters(P.second.Part.Type,P.second.Part.Slot)->MaximumHealth);++Refits.Revisions[Unit];if(Demo.World.Attached(Demo.Index(Unit),1-Slot))Demo.World.SelectArm(Demo.Index(Unit),1-Slot);}
    void AdvanceFieldFitting(){for(auto I=Refits.Field.begin();I!=Refits.Field.end();){const auto Unit=I->first;const auto J=I->second;bool Done=!CanFieldFit(Unit,J.Slot,J.Part);if(!Done){const auto* P=Space.Find(Unit);const auto* C=Parts.Find(J.Part);if(std::hypot(double(P->X-C->X),double(P->Y-C->Y))<=RefitState::FieldReach){Stop(Unit);ApplyRefit(Unit,J.Slot,J.Part,true);Done=true;}else {Demo.World.Fighters[Demo.Index(Unit)].Held=false;if(Entities.at(Unit).Route.empty())Route(Unit,{C->X,C->Y});}}if(Done){Stop(Unit);I=Refits.Field.erase(I);}else ++I;}}
    void PromoteLegacyCombot(uint32_t Unit,const std::array<uint32_t,2>* Arms=nullptr){if(Assembly.Units.contains(Unit))return;const int Index=Demo.Index(Unit);auto& F=Demo.World.Fighters[Index];CombotAssembly::Unit U;U.Crew=Assembly.NextCrew++;const auto Owner=Find(Unit)->Native.Owner();Assembly.Crews.emplace(U.Crew,CombotAssembly::Crew{U.Crew,Unit,Owner,true});for(int K=0;K<4;++K){U.Parts[K]=Arms&&K<2?Workshop::Recipe{(*Arms)[K],Find(Unit)->Native.FactionSlot()}:K==3?Workshop::Recipe{SymbolId("CBasicTorso"),Find(Unit)->Native.FactionSlot()}:SalvageRecipe(Unit,K);const auto* D=EntityTypeCatalog::Parameters(U.Parts[K].Type,U.Parts[K].Slot);const float Fraction=F.MaximumHealth[K]?float(F.Health[K])/F.MaximumHealth[K]:0;F.MaximumHealth[K]=int(std::lround(D->MaximumHealth));F.Health[K]=Fraction>0?std::max(1,int(std::lround(Fraction*F.MaximumHealth[K]))):0;F.MechanicalShield[K]=D->MechanicalShield;F.EnergyShield[K]=D->EnergyShield;if(K<2)F.Weapons[K]=PartWeapons::Get(U.Parts[K].Type,U.Parts[K].Slot);}F.NativeParts=true;F.HullHealth=F.Health[3];F.ArmHealth=F.Health[0];Assembly.Units.emplace(Unit,U);}
    void ApplyRefit(uint32_t Unit,int Slot,uint32_t Part,bool Field=false){if(Field?!CanFieldFit(Unit,Slot,Part):!CanRefit(Unit,Slot,Part))return;const auto Incoming=Parts.Parts.at(Part);const auto Style=Visuals.Part(Part);PromoteLegacyCombot(Unit);auto& U=Assembly.Units.at(Unit);const int Index=Demo.Index(Unit);auto& F=Demo.World.Fighters[Index];const auto* P=Space.Find(Unit);const auto Bay=DockedAt(Unit);const auto Old=U.Parts[Slot];if(Old.Type&&F.Health[Slot]>0){const auto Returned=Parts.Add(Old,Find(Unit)->Native.Owner(),uint8_t(P->Battlefield),Field?Incoming.X:P->X,Field?Incoming.Y:P->Y);if(!Returned)return;auto& C=Parts.Parts.at(Returned);C.Health=std::min(float(F.Health[Slot]),EntityTypeCatalog::Parameters(Old.Type,Old.Slot)->MaximumHealth);if(Field)Visuals.RememberSalvage(Returned,Visuals.For(Unit)[Slot],Slot==1,Find(Unit)->Native.Owner());else{C.Bay=Bay;Visuals.Cargo[Returned]=Visuals.For(Unit)[Slot];}}for(auto& Existing:Parts.Parts)if(Existing.second.SourceUnit==Unit&&Existing.second.SourcePart==Slot){Existing.second.SourceUnit=0;Existing.second.SourcePart=0;}U.Parts[Slot]=Incoming.Part;const auto* D=EntityTypeCatalog::Parameters(Incoming.Part.Type,Incoming.Part.Slot);F.Health[Slot]=std::max(1,int(std::lround(Incoming.Health)));F.MaximumHealth[Slot]=int(std::lround(D->MaximumHealth));F.MechanicalShield[Slot]=D->MechanicalShield;F.EnergyShield[Slot]=D->EnergyShield;if(Slot<2)F.Weapons[Slot]=PartWeapons::Get(Incoming.Part.Type,Incoming.Part.Slot);if(Slot<3)Entities.at(Unit).Detached&=uint8_t(~(1<<Slot));F.ArmAttached=F.Health[0]>0;F.LeftArmAttached=F.Health[1]>0;F.LegsAttached=F.Health[2]>0;F.ArmHealth=F.Health[0];F.HullHealth=F.Health[3];F.AttackAge=-1;F.MoveOrder=false;F.Held=true;Entities.at(Unit).Target=0;Entities.at(Unit).StructureAge=0;Visuals.Units[Unit][Slot]=Style;++Refits.Revisions[Unit];Parts.Parts.erase(Part);Visuals.Cargo.erase(Part);for(auto& B:Assembly.Bays)for(auto& Id:B.second.Selected)if(Id==Part)Id=0;if(Slot<2)Demo.World.SelectArm(Index,Slot);else if(!Demo.World.Attached(Index,F.ActiveArm))Demo.World.SelectArm(Index,F.ArmAttached?0:1);}
    void DestroyStructure(uint32_t Id,bool Damaged=false){if(Shafts.Contains(Id)){const auto Peer=Shafts.Peer(Id);DestroyOneStructure(Id,Damaged);DestroyOneStructure(Peer,Damaged);}else DestroyOneStructure(Id,Damaged);}
    void DestroyOneStructure(uint32_t Id,bool Damaged=false){if(!IsBuilding(Id)||(!Damaged&&IsDead(Id)))return;auto& O=Entities.at(Id);RemoveWallTurret(Id,false,!Damaged);Rails.Mounts.erase(Id);Rails.Defenses.erase(Id);O.Native.Destroy();O.Builders=0;O.Target=0;Stop(Id);const auto* P=Space.Find(Id);Demo.Add({CombatSample::EventType::Destroyed,0,0,0,{P->X,P->Y,200},CombatSample::Part::Torso,int(P->Battlefield)});
        for(auto& Pair:Entities)if(Pair.second.Target==Id){Pair.second.Target=0;Stop(Pair.first);}}
    void HitBuildingChannels(uint32_t Id,DamageChannels Damage){if(!IsBuilding(Id)||IsDead(Id))return;const bool Shielded=BuildingShielded(Id);const auto Root=Shafts.Root(Id);Entities.at(Root).Native.ReceiveChannels(Damage,Shielded,DefenseBonus(Find(Id)->Native.Owner()));if(IsDead(Root))DestroyStructure(Root,true);else if(Shafts.Contains(Id))SynchronizeShaft(Root);}
    void HitStructure(uint32_t Id,int Damage,bool Energy,uint32_t Source=0){HitDirectChannels(Id,Energy?DamageChannels{0,double(Damage)}:DamageChannels{double(Damage),0},Source);}
    // Bridges the existing explicitly provisional Combot weapons to real native
    // building health/shields. Weapon balance/range/timing remain provisional.
    void CarpetBlast(const CombatSample::Projectile& P){
        const auto Source=Demo.Entity(P.Shooter);
        const auto Owner=Find(Source)->Native.Owner();
        std::set<uint32_t> Roots;
        for(const auto& E:Entities){
            const auto Id=E.first;const auto* Q=Space.Find(Id);
            if(E.second.Native.Owner()==Owner||NeutralStructure(Id)||IsDead(Id)||Terrain.InTransit(Id)
                ||Airborne(Id)||int(Q->Battlefield)!=P.Layer||!Roots.insert(Shafts.Root(Id)).second)continue;
            if(std::hypot(double(Q->X)-P.Position.X,double(Q->Y)-P.Position.Y)>CombatSample::World::CarpetRadius+Footprint(Id))continue;
            HitDirectChannels(Id,{P.Mechanical,P.Energy},Source);
        }
    }
    void AdvanceStructureCombat(){
        for(auto& S:Demo.StructureShots){auto& P=S.Visual;const auto* Target=Space.Find(S.Target);
            if(P.Carpet){
                auto Sight=[&](CombatSample::Point A,CombatSample::Point B,int Layer){
                    return std::min(A.Z,B.Z)>=900||CombatLineOfSight({A.X,A.Y},{B.X,B.Y},FatigueMatch::Layer(Layer),S.Target);
                };
                if(CombatSample::World::AdvanceBomb(P,Sight)){
                    CarpetBlast(P);Demo.Add({CombatSample::EventType::ProjectileHit,P.Shooter+1,0,CombatSample::World::Nominal(P),P.Position,CombatSample::Part::Torso,P.Layer,3});
                }
                continue;
            }
            if(!Target||IsDead(S.Target)||int(Target->Battlefield)!=P.Layer){P.Active=false;continue;}P.Previous=P.Position;++P.Age;if(P.Missile&&P.Guided)P.End={Target->X,Target->Y,CombatHeight(S.Target)};const double T=std::min(1.,double(P.Age)/P.Duration);P.Position={P.Start.X+int((P.End.X-P.Start.X)*T),P.Start.Y+int((P.End.Y-P.Start.Y)*T),P.Start.Z+int((P.End.Z-P.Start.Z)*T)+(P.Missile?int(std::sin(T*3.141592653589793)*180):0)};
            const bool Blocked=std::min(P.Previous.Z,P.Position.Z)<900&&!CombatLineOfSight({P.Previous.X,P.Previous.Y},{P.Position.X,P.Position.Y},FatigueMatch::Layer(P.Layer),S.Target);if(Blocked||P.Age>=P.Duration){P.Active=false;const int Damage=CombatSample::World::Nominal(P);Demo.Add({CombatSample::EventType::ProjectileHit,P.Shooter+1,0,Damage,P.Position,CombatSample::Part::Torso,P.Layer,CombatSample::World::VisualKind(P)});if(!Blocked){if(IsBuilding(S.Target)||std::hypot(double(Target->X-P.Position.X),double(Target->Y-P.Position.Y))<=Footprint(S.Target)+130){const auto Source=Demo.Entity(P.Shooter);if(P.Mechanical>=0)HitDirectChannels(S.Target,{P.Mechanical,P.Energy},Source);else HitStructure(S.Target,Damage,!P.Missile,Source);}}}}
        std::erase_if(Demo.StructureShots,[](const DevelopmentBattle::StructureShot& S){return !S.Visual.Active;});
        for(int I=0;I<Demo.World.ActiveCount;++I){const uint32_t Id=Demo.Entity(I);auto& O=Entities.at(Id);auto& F=Demo.World.Fighters[I];if(!O.Target||!IsDirectTarget(O.Target)||IsDead(O.Target)||IsDead(Id)||F.Held||!F.LegsAttached){O.StructureAge=0;continue;}const auto* P=Space.Find(Id);const auto* T=Space.Find(O.Target);if(P->Battlefield!=T->Battlefield||Terrain.InTransit(Id)){O.StructureAge=0;continue;}
            const double DX=T->X-P->X,DY=T->Y-P->Y,D=std::hypot(DX,DY);const int Yaw=int(std::lround(std::atan2(DY,DX)*180/3.141592653589793));const int Turn=((Yaw-F.YawDegrees+180)%360+360)%360-180;F.YawDegrees=((F.YawDegrees+std::clamp(Turn,-8,8)+180)%360+360)%360-180;
            const bool Close=!Airborne(Id)&&!Airborne(O.Target)&&F.Mode!=1&&(F.Mode==2||!F.ArmAttached||I==1||D<920);const int Reach=Footprint(O.Target)+(Close?510:Demo.World.Reach(I)+35);if(D>Reach||std::abs(Turn)>12||!O.Route.empty()||!CombatLineOfSight({P->X,P->Y},{T->X,T->Y},P->Battlefield,O.Target)){O.StructureAge=0;continue;}
            const CombatSample::Point Aim{T->X,T->Y,CombatHeight(O.Target)};if(Close){if(F.NativeParts?!Demo.World.Attached(I,F.ActiveArm):!F.LeftArmAttached){O.StructureAge=0;continue;}if(!O.StructureAge){if(!Demo.World.MeleeReady(I))continue;Demo.World.MeleeRecovery(I);O.StructureAge=1;F.AttackStyle=F.Attacks++%3;Demo.Add({CombatSample::EventType::AttackStarted,I+1,0,0,Aim,CombatSample::Part::Torso,int(P->Battlefield)});}else ++O.StructureAge;F.AttackAge=int(O.StructureAge)-1;
                if(O.StructureAge==(F.AttackStyle==0?25:19)){Demo.Add({CombatSample::EventType::MeleeHit,I+1,0,F.NativeParts?int(std::lround(Demo.World.MeleeChannels(I).first+Demo.World.MeleeChannels(I).second)):38,Aim,CombatSample::Part::Torso,int(P->Battlefield)});if(F.NativeParts){const auto Channels=Demo.World.MeleeChannels(I);HitDirectChannels(O.Target,{Channels.first,Channels.second},Id);}else HitStructure(O.Target,int(std::lround(38*(1+AttackBonus(O.Native.Owner())))),false,Id);}if(O.StructureAge>=43){O.StructureAge=0;F.AttackAge=-1;}}
            else if(Demo.World.Gun(I)>=0&&Demo.World.GunReady(I)&&Demo.StructureShots.size()<512&&Demo.World.NextProjectileId<10000000){Demo.World.FireVolley(I,-1,Aim,CombatSample::Part::Torso,Demo.StructureShots.size(),[&](CombatSample::Projectile Shot){
                    Demo.StructureShots.push_back({O.Target,Shot});
                    Demo.Add({CombatSample::EventType::Shot,I+1,0,CombatSample::World::Nominal(Shot),Shot.Start,CombatSample::Part::Torso,int(P->Battlefield),CombatSample::World::VisualKind(Shot)});
                });}

        }
    }
    void AdvanceBuilders(){for(auto& Pair:Entities){auto& Site=Pair.second;if(!IsBuilding(Pair.first)||(!Site.ConstructionBuilder&&!Base.Enabled))continue;Site.Builders=0;Site.ConstructionBuilder=0;if(Shafts.Mirror(Pair.first))continue;
        for(auto& W:Entities){auto& Builder=W.second;if(Builder.Native.Owner()!=Site.Native.Owner()||!Builder.Target||Shafts.Root(Builder.Target)!=Pair.first||!CompatibleBuilder(W.first,Site.Native.NativeType()))continue;const auto* P=Space.Find(W.first);const auto* Q=Space.Find(Builder.Target);if(!Q||!Site.Native.IsUnderConstruction()||IsDead(Pair.first)||IsDead(W.first)||P->Battlefield!=Q->Battlefield||Terrain.InTransit(W.first)){Builder.Target=0;Stop(W.first);continue;}
         if(!Site.ConstructionBuilder)Site.ConstructionBuilder=W.first;if(std::hypot(double(P->X-Q->X),double(P->Y-Q->Y))<=900){Stop(W.first);if(!Base.Enabled||Staffing(W.first)>=1)++Site.Builders;}else if(Builder.Route.empty())Route(W.first,{Q->X,Q->Y});}
    }}
    void FinishRaze(uint32_t Id,uint8_t Owner){if(!IsBuilding(Id)||IsDead(Id))return;auto& O=Entities.at(Id);const auto S=O.Native.Snapshot();const float Investment=O.Native.IsUnderConstruction()?std::clamp(S.Construction.Progress.Paid,0.f,O.Native.Parameters()->BaseCost):O.Native.Parameters()->BaseCost;Players[Owner].IncreaseMetajoules(Investment*(Base.Prebuild?1.f:.5f));O.Native.ReleaseManpower(Players[O.Native.Owner()],Owner==O.Native.Owner(),Staffing(Id,true)*O.Native.ManpowerReserved());DestroyStructure(Id);}
    bool StoredPartExit(uint32_t Bay,uint32_t Part,NavPoint& Exit) const
    {
        const auto* Building=Find(Bay);
        const auto* Cargo=Parts.Find(Part);
        const auto AssemblyJob=Assembly.Bays.find(Bay);
        if(!Building||Building->Native.NativeType()!=SymbolId("CRobotAssemblyBay")||!Operable(Bay)
            ||!Cargo||Cargo->Bay!=Bay||Cargo->Carrier||Cargo->Owner!=Building->Native.Owner()
            ||(AssemblyJob!=Assembly.Bays.end()&&AssemblyJob->second.Running))
            return false;
        return FactoryExit(Bay,Cargo->Part.Type,Exit,true);
    }
    bool FactoryExit(uint32_t Factory,uint32_t Output,NavPoint& Out,bool Component=false)const{const auto* P=Space.Find(Factory);if(BaseSystems::AirOutput(Output)){Out={P->X+700,P->Y};return Navigation(P->Battlefield).Index(Out.X,Out.Y)>=0;}const auto G=Navigation(P->Battlefield).Inflated(200);const int Start=G.Index(P->X,P->Y);if(Start<0)return false;for(int Ring=2;Ring<=8;++Ring)for(int Y=-Ring;Y<=Ring;++Y)for(int X=-Ring;X<=Ring;++X){if(std::max(std::abs(X),std::abs(Y))!=Ring)continue;const int CX=Start%G.Width+X,CY=Start/G.Width+Y;if(CX<0||CY<0||CX>=G.Width||CY>=G.Width)continue;const auto Q=G.Center(CY*G.Width+CX);if(!G.Free(Q.X,Q.Y))continue;bool Free=true;for(const auto& E:Space.Entities())if(E.Battlefield==P->Battlefield&&!IsDead(E.Id)&&!Terrain.InTransit(E.Id)&&!Airborne(E.Id)&&std::hypot(double(E.X-Q.X),double(E.Y-Q.Y))<Footprint(E.Id)+200)Free=false;if(Component)for(const auto& Part:Parts.Parts){const auto& C=Part.second;if(!C.Carrier&&!C.Bay&&C.Layer==uint8_t(P->Battlefield)&&std::hypot(double(C.X-Q.X),double(C.Y-Q.Y))<360)Free=false;}if(Free){Out=Q;return true;}}return false;}
    void InitializeCombot(uint32_t Unit,uint32_t Crew,const std::array<Workshop::Component,4>& Items,NavPoint Exit,FatigueMatch::Layer Layer){const int Index=Demo.World.ActiveCount++;Demo.ExtraIds[Index]=Unit;Demo.Spawns[Index]=Exit;auto& F=Demo.World.Fighters[Index];F=CombatSample::Fighter{};F.Id=Index+1;F.X=Exit.X;F.Y=Exit.Y;F.Mode=2;F.NativeParts=true;CombotAssembly::Unit Installed;Installed.Crew=Crew;for(int K=0;K<4;++K){const auto* C=Items[K].Id?&Items[K]:nullptr;if(C){Installed.Parts[K]=C->Part;const auto* D=EntityTypeCatalog::Parameters(C->Part.Type,C->Part.Slot);F.Health[K]=int(std::lround(C->Health));F.MaximumHealth[K]=int(std::lround(D->MaximumHealth));if(K<2)F.Weapons[K]=PartWeapons::Get(C->Part.Type,C->Part.Slot);F.MechanicalShield[K]=D->MechanicalShield;F.EnergyShield[K]=D->EnergyShield;if(K==0||K==1){F.MeleeMechanical=D->MechanicalOffense;F.MeleeEnergy=D->EnergyOffense;}}else F.Health[K]=F.MaximumHealth[K]=0;}F.ArmAttached=F.Health[0]>0;F.LeftArmAttached=F.Health[1]>0;if(F.Weapons[0].Enabled||F.Weapons[1].Enabled){F.ActiveArm=F.Weapons[0].Enabled?0:1;F.RangedWeapon=F.Weapons[F.ActiveArm].Kind;F.Mode=1;}F.LegsAttached=F.Health[2]>0;F.ArmHealth=F.Health[0];F.HullHealth=F.Health[3];Entities.at(Unit).Detached=uint8_t((F.ArmAttached?0:1)|(F.LeftArmAttached?0:2));Demo.World.CommandTargets[Index]=-1;Demo.World.Present[Index]=true;Demo.World.Layers[Index]=int(Layer);Assembly.Crews.at(Crew).Unit=Unit;Assembly.Crews.at(Crew).StoredBay=0;Assembly.Units.emplace(Unit,Installed);}
    bool ValidAssembly()const{std::set<uint32_t> Crewed;for(const auto& P:Assembly.Crews)if(P.second.Unit){const auto* O=Find(P.second.Unit);auto U=Assembly.Units.find(P.second.Unit);if(!O||O->Native.Owner()!=P.second.Owner||U==Assembly.Units.end()||U->second.Crew!=P.first||!Crewed.insert(P.second.Unit).second)return false;}for(const auto& P:Assembly.Farms)if(!Find(P.first)||Find(P.first)->Native.NativeType()!=SymbolId("CCryoFarm"))return false;for(const auto& P:Assembly.Bays){const auto* O=Find(P.first);if(!O||O->Native.NativeType()!=SymbolId("CRobotAssemblyBay"))return false;if(P.second.Crew&&!Assembly.CrewFree(P.second.Crew,O->Native.Owner(),P.first))return false;if(P.second.Running&&(!P.second.Crew||!P.second.Selected[2]||!P.second.Selected[3]))return false;for(int K=0;K<4;++K)if(P.second.Selected[K]){auto C=Parts.Find(P.second.Selected[K]);if(!C||C->Bay!=P.first||C->Owner!=O->Native.Owner()||PartCatalog::Find(C->Part.Type)->Kind!=(K<2?0:K==2?1:2))return false;}}
        for(const auto& P:Assembly.Units){const int I=Demo.Index(P.first);const auto* O=Find(P.first);auto C=Assembly.Crews.find(P.second.Crew);if(I<0||!O||O->Native.NativeType()!=SymbolId("CRobot")||(P.second.Crew&&(C==Assembly.Crews.end()||C->second.Owner!=O->Native.Owner()||(!IsDead(P.first)&&C->second.Unit!=P.first))))return false;const auto& F=Demo.World.Fighters[I];if(!F.NativeParts)return false;for(int K=0;K<4;++K){auto R=P.second.Parts[K];if(!R.Type){if(K>=2||F.MaximumHealth[K]||F.Health[K])return false;}else {const auto* D=EntityTypeCatalog::Parameters(R.Type,R.Slot);if(!D||!PartWeapons::Supported(R.Type)||PartCatalog::Find(R.Type)->Kind!=(K<2?0:K==2?1:2)||int(std::lround(D->MaximumHealth))!=F.MaximumHealth[K]||D->MechanicalShield!=F.MechanicalShield[K]||D->EnergyShield!=F.EnergyShield[K])return false;if(K<2){const auto Expected=PartWeapons::Get(R.Type,R.Slot);const auto& Actual=F.Weapons[K];if(Expected.Enabled!=Actual.Enabled||Expected.Kind!=Actual.Kind||Expected.Mechanical!=Actual.Mechanical||Expected.Energy!=Actual.Energy||Expected.MeleeMechanical!=Actual.MeleeMechanical||Expected.MeleeEnergy!=Actual.MeleeEnergy||Expected.Speed!=Actual.Speed||Expected.Range!=Actual.Range||Expected.Cooldown!=Actual.Cooldown||Expected.Guided!=Actual.Guided)return false;}}}}for(int I=4;I<Demo.World.ActiveCount;++I)if(!Assembly.Units.contains(Demo.Entity(I)))return false;return true;}
#include "CrewSystems.inl"
    void AdvanceAssembly(){constexpr float Dt=1.f/30;for(auto& P:Assembly.Farms){auto& T=P.second;const auto* O=Find(P.first);if(IsDead(P.first)){T={};continue;}if(!Operable(P.first)||!T.Count||Assembly.NextCrew>=1000000||Assembly.Crews.size()>=10000||Players[O->Native.Owner()].AvailableManpower()<CombotAssembly::CrewPeople)continue;auto& E=Players[O->Native.Owner()];const float Delta=std::min(1-T.Progress,Dt/CombotAssembly::CrewSeconds),Cost=std::max(0.f,std::min(CombotAssembly::CrewCost-T.Paid,CombotAssembly::CrewCost*Delta));if(Cost&&!E.SpendMetajoules(Cost))continue;T.Progress=std::min(1.f,T.Progress+Delta);T.Paid+=Cost;if(T.Progress>=.999999f){E.AllocateManpower(8,CombotAssembly::CrewPeople);const auto Id=Assembly.NextCrew++;auto& Crew=Assembly.Crews.emplace(Id,CombotAssembly::Crew{Id,0,O->Native.Owner()}).first->second;Crew.StoredBay=NearestCrewShelter(P.first,Crew.Owner);--T.Count;T.Progress=T.Paid=0;}}
        for(auto& P:Assembly.Bays){auto& B=P.second;if(IsDead(P.first))continue;if(!B.Running||!CanAssemble(P.first))continue;B.Progress=std::min(1.f,B.Progress+Dt/(CombotAssembly::AssemblySeconds*(1-ConstructionBonus(Find(P.first)->Native.Owner()))));if(B.Progress<.999999f)continue;NavPoint Exit;if(!FactoryExit(P.first,SymbolId("CRobot"),Exit))continue;const auto* O=Find(P.first);const auto Layer=Space.Find(P.first)->Battlefield;if(!FatigueMatch::World::Eligible(FatigueMatch::Kind::Combot,Layer))continue;const auto Unit=Spawn(O->Native.Owner(),O->Native.FactionSlot(),FatigueMatch::Kind::Combot,Layer,SymbolId("CRobot"),Exit.X,Exit.Y,14);if(!Unit)continue;std::array<Workshop::Component,4> Items{};std::array<uint8_t,4> Styles{};for(int K=0;K<4;++K)if(const auto* C=Parts.Find(B.Selected[K])){Items[K]=*C;Styles[K]=Visuals.Part(C->Id);}InitializeCombot(Unit,B.Crew,Items,Exit,Layer);Visuals.Units[Unit]=Styles;ApplyProductionRally(P.first,Unit);for(auto Id:B.Selected)if(Id){Parts.Parts.erase(Id);Visuals.Cargo.erase(Id);}B={};}

    }
    bool ElevatorSite(int X,int Y,FatigueMatch::Layer From)const{for(int L=0;L<2;++L){const auto Layer=FatigueMatch::Layer(L);const auto& G=Navigation(Layer);if(X-430<G.Minimum||Y-430<G.Minimum||X+430>=G.Minimum+G.Width*G.Cell||Y+430>=G.Minimum+G.Width*G.Cell)return false;if((!L||From==Layer)&&!G.Inflated(430).Free(X,Y))return false;for(int DY=-2;DY<=2;++DY)for(int DX=-2;DX<=2;++DX)if(Terrain.At(Layer,X+DX*200,Y+DY*200)==Ground::Bedrock)return false;for(const auto& E:Space.Entities())if(E.Battlefield==Layer&&!IsDead(E.Id)&&!Airborne(E.Id)&&std::hypot(double(X-E.X),double(Y-E.Y))<430+Footprint(E.Id))return false;}return true;}
    uint32_t CreateShaft(uint8_t Owner,uint8_t Slot,FatigueMatch::Layer Layer,int X,int Y){const auto Other=Layer==FatigueMatch::Layer::Surface?FatigueMatch::Layer::Underground:FatigueMatch::Layer::Surface;const auto A=Spawn(Owner,Slot,FatigueMatch::Kind::GroundVehicle,Layer,SymbolId(Layer==FatigueMatch::Layer::Surface?"CSurfaceElevator":"CUndergroundElevator"),X,Y,0,true);if(!A)return 0;const auto B=Spawn(Owner,Slot,FatigueMatch::Kind::GroundVehicle,Other,SymbolId(Other==FatigueMatch::Layer::Surface?"CSurfaceElevator":"CUndergroundElevator"),X,Y,0,true);if(!B){DestroyOneStructure(A);return 0;}Shafts.Add(A,B);const auto Link=Terrain.Links.empty()?1:Terrain.Links.back().Id+1;Terrain.Links.push_back({Link,A,B,Owner,Passage::Elevator,Layer,Other,{X,Y},{X,Y},60});Terrain.Links.push_back({Link+1,B,A,Owner,Passage::Elevator,Other,Layer,{X,Y},{X,Y},60});++Terrain.Revision;return A;}
    void SynchronizeShaft(uint32_t Id){const auto Root=Shafts.Root(Id),Peer=Shafts.Peer(Root);if(Peer)Entities.at(Peer).Native.CopyShaftState(Entities.at(Root).Native);}
    void SynchronizeShafts(){for(const auto& P:Shafts.Peers)if(P.first<P.second){if(IsDead(P.first)&&IsDead(P.second))continue;if(IsDead(P.first)||IsDead(P.second)){DestroyStructure(P.first,true);continue;}SynchronizeShaft(P.first);if(!Entities.at(P.first).Native.IsUnderConstruction()&&!Shafts.Opened.contains(P.first)){const auto* Pos=Space.Find(P.first);Terrain.OpenArea(1,{Pos->X,Pos->Y},ElevatorShafts::ChamberRadius);Shafts.Opened.insert(P.first);}}}
    bool ValidShafts()const{if(!Shafts.Peers.empty()&&(!Terrain.Enabled||!Base.Enabled))return false;for(const auto& P:Shafts.Peers)if(P.first<P.second){const auto* A=Find(P.first);const auto* B=Find(P.second);const auto* X=Space.Find(P.first);const auto* Y=Space.Find(P.second);if(!A||!B||A->Native.Owner()!=B->Native.Owner()||A->Native.FactionSlot()!=B->Native.FactionSlot()||X->X!=Y->X||X->Y!=Y->Y||int(X->Battlefield)+int(Y->Battlefield)!=1||X->Battlefield==Y->Battlefield||A->Native.NativeType()!=SymbolId(X->Battlefield==FatigueMatch::Layer::Surface?"CSurfaceElevator":"CUndergroundElevator")||B->Native.NativeType()!=SymbolId(Y->Battlefield==FatigueMatch::Layer::Surface?"CSurfaceElevator":"CUndergroundElevator"))return false;const auto AS=A->Native.Snapshot(),BS=B->Native.Snapshot();if(AS.Building!=BS.Building||AS.Vitals.Health!=BS.Vitals.Health||AS.Vitals.MaximumHealth!=BS.Vitals.MaximumHealth||AS.Construction.Progress.Paid!=BS.Construction.Progress.Paid||AS.Construction.Progress.Percentage!=BS.Construction.Progress.Percentage)return false;if(Shafts.Opened.contains(P.first)&&(AS.Building||Terrain.At(FatigueMatch::Layer::Underground,X->X,X->Y)!=Ground::Open))return false;if(!IsDead(P.first)&&!AS.Building&&!Shafts.Opened.contains(P.first))return false;for(auto Id:{P.first,P.second}){int Links=0;for(const auto& L:Terrain.Links)if(L.Source==Id){const auto* Pos=Space.Find(Id);if(L.Mode!=Passage::Elevator||L.Destination!=Shafts.Peer(Id)||L.From!=Pos->Battlefield||L.To!=Space.Find(L.Destination)->Battlefield||L.Entry.X!=Pos->X||L.Entry.Y!=Pos->Y||L.Exit.X!=Pos->X||L.Exit.Y!=Pos->Y)return false;++Links;}if(Links!=1)return false;}}return true;}
    uint8_t ResearchDesign(uint8_t Owner,Workshop::Recipe R)const{for(const auto& P:Parts.Parts)if(P.second.Owner==Owner&&P.second.Part==R&&P.second.Bay&&!IsDead(P.second.Bay)&&Visuals.Part(P.first))return Visuals.Part(P.first);for(const auto& U:Assembly.Units)if(Find(U.first)->Native.Owner()==Owner&&!IsDead(U.first))for(int K=0;K<4;++K)if(U.second.Parts[K]==R&&Visuals.For(U.first)[K])return Visuals.For(U.first)[K];return 0;}
    bool ResearchQueued(uint8_t Owner,Workshop::Recipe R)const{for(const auto& P:Parts.Research)if(!IsDead(P.first)&&Find(P.first)->Native.Owner()==Owner&&std::find(P.second.Queue.begin(),P.second.Queue.end(),R)!=P.second.Queue.end())return true;return false;}
    bool ResearchSample(uint8_t Owner,Workshop::Recipe R)const{for(const auto& P:Parts.Parts)if(P.second.Owner==Owner&&P.second.Part==R&&P.second.Bay&&!IsDead(P.second.Bay))return true;for(const auto& U:Assembly.Units)if(Find(U.first)->Native.Owner()==Owner&&!IsDead(U.first)&&DockedAt(U.first)){const auto& F=Demo.World.Fighters[Demo.Index(U.first)];for(int K=0;K<4;++K)if(U.second.Parts[K]==R&&(K==3||K==0&&F.ArmAttached||K==1&&F.LeftArmAttached||K==2&&F.LegsAttached))return true;}return false;}
    void RestoreLegacyQueuedArmRecipes(){
        auto Restore=[&](uint32_t Factory,Workshop::Recipe Recipe){
            const auto* O=Find(Factory);if(!O||O->Native.NativeType()!=SymbolId("CRobotPartFactory")
                ||Recipe.Slot!=O->Native.FactionSlot()||!PartCatalog::Valid(Recipe.Type,Recipe.Slot))return;
            const auto T=Recipe.Type;
            const bool Old=T==SymbolId("CHomingMissilesArm")||T==SymbolId("CGattlingGunArm")||
                T==SymbolId("CEnergyBlasterArm")||T==SymbolId("CAxeArm")||T==SymbolId("CKatanaSwordArm")||
                T==SymbolId("CShieldArm")||T==SymbolId("CEnergyShieldArm");
            if(Old&&!Parts.Knows(O->Native.Owner(),Recipe.Slot,Recipe))Parts.Known[O->Native.Owner()].insert(Recipe);
        };
        for(const auto& F:Parts.Factories)for(const auto& R:F.second.Queue)Restore(F.first,R);
        for(const auto& C:Pending)if(C.Action==Order::PartQueue&&C.X==1)Restore(C.Entity,{C.Target,uint8_t(C.Y)});
    }
    bool ValidWorkshop()const{
        for(const auto& P:Parts.Parts){const auto& C=P.second;if(C.Carrier||C.Bay){const auto Id=C.Carrier?C.Carrier:C.Bay;const auto* O=Find(Id);if(!O||O->Native.Owner()!=C.Owner||O->Native.NativeType()!=SymbolId(C.Carrier?"CHoverTruck":"CRobotAssemblyBay"))return false;}}
        for(const auto& P:Parts.Jobs){const auto* O=Find(P.first);if(!O||O->Native.NativeType()!=SymbolId("CHoverTruck"))return false;if(P.second.Kind==0){if(!Parts.Find(P.second.Target))return false;}else {const auto* B=Find(P.second.Target);if(!B||B->Native.NativeType()!=SymbolId("CRobotAssemblyBay")||B->Native.Owner()!=O->Native.Owner()||!Parts.Cargo(P.first))return false;}}
        for(int K=0;K<2;++K)for(const auto& P:K?Parts.Research:Parts.Factories){const auto* O=Find(P.first);if(!O||O->Native.NativeType()!=SymbolId(K?"CResearchFacility":"CRobotPartFactory"))return false;if(!P.second.Queue.empty()){const auto R=P.second.Queue.front();const auto* D=EntityTypeCatalog::Parameters(R.Type,R.Slot);if(!D||std::abs(P.second.Paid-D->BaseCost*P.second.Progress)>.05f)return false;}for(auto R:P.second.Queue)if(!K&&!Parts.Knows(O->Native.Owner(),O->Native.FactionSlot(),R))return false;}
        return true;
    }
    void SynchronizeCargo()
    {
        for(auto& Entry:Parts.Parts)
        {
            auto& Cargo=Entry.second;
            if(Cargo.Carrier)
            {
                const auto* Position=Space.Find(Cargo.Carrier);
                if(Position)
                {
                    Cargo.X=Position->X;
                    Cargo.Y=Position->Y;
                    Cargo.Layer=uint8_t(Position->Battlefield);
                }
                if(!Position||IsDead(Cargo.Carrier))
                    Cargo.Carrier=0;
            }
            if(Cargo.Bay&&IsDead(Cargo.Bay))
            {
                const uint32_t BayId=Cargo.Bay;
                if(auto Bay=Assembly.Bays.find(BayId);Bay!=Assembly.Bays.end())
                    Bay->second.Selected={};
                if(const auto* Position=Space.Find(BayId))
                {
                    NavPoint Exit;
                    if(!FactoryExit(BayId,Cargo.Part.Type,Exit,true))
                        Exit={Position->X,Position->Y};
                    Cargo.X=Exit.X;
                    Cargo.Y=Exit.Y;
                    Cargo.Layer=uint8_t(Position->Battlefield);
                }
                Cargo.Bay=0;
            }
        }
    }
    void AdvanceWorkshop(){constexpr float Dt=1.f/30;
        SynchronizeCargo();
        for(auto I=Parts.Jobs.begin();I!=Parts.Jobs.end();){const auto Id=I->first;auto& O=Entities.at(Id);const auto J=I->second;bool Done=IsDead(Id);const auto* P=Space.Find(Id);NavPoint Goal;auto C=Parts.Parts.find(J.Target);
            if(!Done&&J.Kind==0){Done=C==Parts.Parts.end()||C->second.Carrier||C->second.Bay||C->second.Layer!=uint8_t(P->Battlefield)||Parts.Cargo(Id);if(!Done)Goal={C->second.X,C->second.Y};}
            if(!Done&&J.Kind==1){Done=!CanDeliverPart(Id,J.Target);if(!Done){const auto* Q=Space.Find(J.Target);Goal={Q->X,Q->Y};}}
            if(!Done&&!Terrain.InTransit(Id)){if(std::hypot(double(P->X-Goal.X),double(P->Y-Goal.Y))>900){if(O.Route.empty())Route(Id,Goal);}else if(Staffing(Id)>=1){Stop(Id);if(J.Kind==0){C->second.Carrier=Id;C->second.Owner=O.Native.Owner();}else if(Operable(J.Target)){for(auto& V:Parts.Parts)if(V.second.Carrier==Id){V.second.Carrier=0;V.second.Bay=J.Target;V.second.X=Goal.X;V.second.Y=Goal.Y;}}else {++I;continue;}Done=true;}}
            if(Done){Stop(Id);I=Parts.Jobs.erase(I);}else ++I;
        }
        for(int K=0;K<2;++K)for(auto& P:K?Parts.Research:Parts.Factories){auto& Q=P.second;const auto* O=Find(P.first);if(IsDead(P.first)){Q={};continue;}if(!O||!Operable(P.first)||Q.Queue.empty())continue;const auto R=Q.Queue.front();if(K&&!ResearchSample(O->Native.Owner(),R))continue;const auto* D=EntityTypeCatalog::Parameters(R.Type,R.Slot);const float Delta=std::min(1-Q.Progress,Dt/float(std::max(1.,BuildDuration(*D,K?0:ConstructionBonus(O->Native.Owner())))));// Account cumulative part investment on a binary fraction. Repeating a
            // rounded per-tick debit at RTS balances can otherwise drift by
            // multiple metajoules across one factory queue.
            const float Progress=std::min(1.f,Q.Progress+Delta);
            const float Paid=Progress>=.999999f?D->BaseCost:std::round(D->BaseCost*Progress*32.f)/32.f;
            const float Cost=std::max(0.f,Paid-Q.Paid);
            if(Cost&&!Players[O->Native.Owner()].SpendMetajoules(Cost))continue;
            Q.Paid+=Cost;Q.Progress=Progress;if(Q.Progress>=.999999f){if(K){Visuals.Learn(O->Native.Owner(),R.Type,R.Slot,ResearchDesign(O->Native.Owner(),R));Parts.Known[O->Native.Owner()].insert(R);}else {NavPoint Exit;if(!FactoryExit(P.first,R.Type,Exit,true))continue;const auto* Pos=Space.Find(P.first);const auto Created=Parts.Add(R,O->Native.Owner(),uint8_t(Pos->Battlefield),Exit.X,Exit.Y);if(!Created)continue;const auto Style=Visuals.Blueprint(O->Native.Owner(),R.Type,R.Slot);Visuals.Cargo[Created]=Style?Style:uint8_t(R.Slot+1);}Q.Queue.erase(Q.Queue.begin());Q.Paid=Q.Progress=0;}}
    }
    void RebalanceWorkforce(){for(auto& E:Entities)if(!IsDead(E.first)&&E.second.Native.ManpowerState()&&(E.second.Native.Parameters()->PointerCapabilities&1))E.second.Native.ReallocateManpower(Players[E.second.Native.Owner()],WorkforceBonus(E.second.Native.Owner()));}
    void AdvanceTechnology(){for(auto I=Tech.Jobs.begin();I!=Tech.Jobs.end();){const auto Truck=I->first;auto& J=I->second;if(!CanCapture(Truck,J.Target)){Stop(Truck);I=Tech.Jobs.erase(I);continue;}const auto* A=Space.Find(Truck);const auto* B=Space.Find(J.Target);if(std::hypot(double(A->X-B->X),double(A->Y-B->Y))>Technology::Reach){J.Ticks=0;if(Entities.at(Truck).Route.empty())Route(Truck,{B->X,B->Y});++I;continue;}Stop(Truck);if(Staffing(Truck)<1){J.Ticks=0;++I;continue;}if(++J.Ticks<Technology::CaptureTicks){++I;continue;}const auto Target=J.Target;const auto Owner=Find(Truck)->Native.Owner();auto& N=Entities.at(Target).Native;N.ReleaseManpower(Players[N.Owner()],true);N.ChangeOwner(Owner);Space.SetOwner(Target,Owner);N.AllocateManpower(Players[Owner],WorkforceBonus(Owner));Tech.Neutral.erase(Target);Base.Facilities[Target].Evacuated=false;for(auto& Other:Tech.Jobs)if(Other.first!=Truck&&Other.second.Target==Target)Other.second.Ticks=0;std::erase_if(Pending,[&](const MatchCommand& C){return C.Entity==Target&&C.Player!=Owner;});I=Tech.Jobs.erase(I);}}
    bool ValidTechnology()const{for(auto Id:Tech.Neutral){const auto* O=Find(Id);if(!O||!Technology::Hedoth(O->Native.NativeType())||O->Native.Owner()!=7)return false;}for(const auto& J:Tech.Jobs){const auto* A=Find(J.first);const auto* B=Find(J.second.Target);if(!A||!B||A->Native.NativeType()!=SymbolId("CDrillTruck")||!Technology::Hedoth(B->Native.NativeType()))return false;}return true;}
    void AdvanceBase(){constexpr float Dt=1.f/30;std::vector<uint32_t> Harvesting;
        for(auto I=Base.Jobs.begin();I!=Base.Jobs.end();){const auto Id=I->first;const auto J=I->second;auto O=Entities.find(Id);bool Done=O==Entities.end()||IsDead(Id)||Terrain.InTransit(Id);if(!Done){const auto* P=Space.Find(Id);NavPoint Goal;const auto* D=J.Kind==0?Base.FindDeposit(J.Target):nullptr;if(J.Kind==0){Done=!D||D->Layer!=P->Battlefield;if(D)Goal={D->X,D->Y};}else {const auto* T=Space.Find(J.Target);Done=J.Kind>=2?!CanOrderRepair(Id,J.Target):!T||IsDead(J.Target)||T->Battlefield!=P->Battlefield;if(T)Goal={T->X,T->Y};}
         if(!Done&&std::hypot(double(P->X-Goal.X),double(P->Y-Goal.Y))>900){if(O->second.Route.empty())Route(Id,Goal);}else if(!Done){Stop(Id);if(Staffing(Id)>=1){if(J.Kind==0){for(auto& Deposit:Base.Deposits)if(Deposit.Id==J.Target&&Players[O->second.Native.Owner()].Metajoules()<Players[O->second.Native.Owner()].MaximumMetajoules()){Harvesting.push_back(Deposit.Id);const float Amount=std::min(Deposit.Stock,(Deposit.Layer==FatigueMatch::Layer::Underground?BaseSystems::UndergroundHarvest:BaseSystems::SurfaceHarvest)*Dt);const float Before=Players[O->second.Native.Owner()].Metajoules();Players[O->second.Native.Owner()].IncreaseMetajoules(Amount);Deposit.Stock=std::max(0.f,Deposit.Stock-(Players[O->second.Native.Owner()].Metajoules()-Before));}}
           else if(J.Kind==1){auto& T=Entities.at(Shafts.Root(J.Target));const auto* Def=T.Native.Parameters();const float Remaining=T.Native.HealthState().Health;const float Work=Def->MaximumHealth/std::max(1.f,Def->BaseBuildTime)*Dt;if(Remaining-Work<1){FinishRaze(J.Target,O->second.Native.Owner());Done=true;}else {T.Native.Dismantle(Work);if(Shafts.Contains(J.Target))SynchronizeShaft(J.Target);}}
           else {const uint32_t Target=J.Kind==3?Id:J.Target;const bool Ready=J.Kind!=3||Operable(J.Target);auto& T=Entities.at(Target);const int Fighter=Demo.Index(Target);bool Damaged=false;float Need=0;if(Fighter>=0){const auto& F=Demo.World.Fighters[Fighter];const auto Max=F.MaximumHealth;for(int K=0;K<4;++K)if((K==3||K==0&&F.ArmAttached||K==1&&F.LeftArmAttached||K==2&&F.LegsAttached)&&F.Health[K]<Max[K])Need+=float(Max[K]-F.Health[K]);}else Need=T.Native.HealthState().MaximumHealth-T.Native.HealthState().Health;Damaged=Need>.01f;
            if(!Damaged)Done=true;else if(Ready){Base.RepairDebt[Id]=std::min(.25f,Base.RepairDebt[Id]+Dt);if(Base.RepairDebt[Id]>=.25f){const float Amount=std::min(Need,4.f);if(Players[O->second.Native.Owner()].SpendMetajoules(Amount)){if(Fighter>=0){auto& F=Demo.World.Fighters[Fighter];const auto Max=F.MaximumHealth;int Remaining=int(Amount);for(int K:{3,0,1,2})if(K==3||K==0&&F.ArmAttached||K==1&&F.LeftArmAttached||K==2&&F.LegsAttached){const int Add=std::min(Remaining,Max[K]-F.Health[K]);F.Health[K]+=Add;Remaining-=Add;}F.HullHealth=F.Health[3];F.ArmHealth=F.Health[0];}else {Entities.at(Shafts.Root(Target)).Native.Heal(Amount);if(Shafts.Contains(Target))SynchronizeShaft(Target);}Base.RepairDebt[Id]=0;}}}
           }}}}

         if(Done){if(Find(Id))Stop(Id);Base.RepairDebt.erase(Id);I=Base.Jobs.erase(I);}else ++I;}
        for(auto& D:Base.Deposits)if(std::find(Harvesting.begin(),Harvesting.end(),D.Id)==Harvesting.end())D.Stock=std::min(D.Capacity,D.Stock+(D.Layer==FatigueMatch::Layer::Underground?BaseSystems::UndergroundRegen:BaseSystems::SurfaceRegen)*Dt);
        for(auto& E:Entities){auto& O=E.second;auto& Player=Players[O.Native.Owner()];if(IsDead(E.first)){O.Native.ReleaseManpower(Player,false,Staffing(E.first,true)*O.Native.ManpowerReserved());if(IsBuilding(E.first)){auto& F=Base.Facilities[E.first];if(F.Applied){Player.ChangeCapacity(-BaseSystems::Workers(O.Native.NativeType()),-BaseSystems::Storage(O.Native.NativeType()));F.Applied=false;}if(auto I=Base.Factories.find(E.first);I!=Base.Factories.end())I->second={};}continue;}
         if(!IsBuilding(E.first)||O.Native.IsUnderConstruction())continue;auto& F=Base.Facilities[E.first];if(!F.Applied){Player.ChangeCapacity(BaseSystems::Workers(O.Native.NativeType()),BaseSystems::Storage(O.Native.NativeType()));F.Frozen=BaseSystems::Workers(O.Native.NativeType());F.Applied=true;}
         if(!Operable(E.first))continue;if((O.Native.NativeType()==SymbolId("CCryoFarm")||O.Native.NativeType()==SymbolId("CMatterConverter"))&&F.Frozen>0){F.ThawDebt+=Dt;if(F.ThawDebt>=BaseSystems::ThawSeconds){const float Thawed=Player.Thaw(std::min(1.f,F.Frozen));F.Frozen-=Thawed;F.ThawDebt=0;}}
         if(O.Native.NativeType()==SymbolId("CSolarPanel")){const auto L=Space.Find(E.first)->Battlefield;Player.IncreaseMetajoules((L==FatigueMatch::Layer::Orbit?BaseSystems::OrbitSolar:L==FatigueMatch::Layer::Surface?BaseSystems::SurfaceSolar:0)*Dt);}}
        for(auto& P:Base.Factories){auto& F=P.second;const auto* O=Find(P.first);if(!O||!Operable(P.first)||F.Queue.empty())continue;const auto* D=EntityTypeCatalog::Parameters(F.Queue.front(),O->Native.FactionSlot());auto& Player=Players[O->Native.Owner()];if(!D||Player.AvailableManpower()<RequiredPeople(*D,O->Native.Owner()))continue;
         const float Delta=std::min(1-F.Progress,Dt/float(std::max(1.,BuildDuration(*D,ConstructionBonus(O->Native.Owner()))))),Cost=std::min(D->BaseCost-F.Paid,D->BaseCost*Delta);if(Cost>0&&!Player.SpendMetajoules(Cost))continue;F.Paid+=Cost;F.Progress=std::min(1.f,F.Progress+Delta);if(F.Progress>=.999999f){NavPoint Exit;if(!FactoryExit(P.first,F.Queue.front(),Exit))continue;const auto* Pos=Space.Find(P.first);const auto Id=Spawn(O->Native.Owner(),O->Native.FactionSlot(),BaseSystems::AirOutput(F.Queue.front())?FatigueMatch::Kind::Aircraft:FatigueMatch::Kind::GroundVehicle,Pos->Battlefield,F.Queue.front(),Exit.X,Exit.Y,UnitCombat::MovementSpeed(F.Queue.front()));if(!Id)continue;F.Queue.erase(F.Queue.begin());F.Paid=F.Progress=0;ApplyProductionRally(P.first,Id);}}
    }
    FatigueMatch::World Space;
    std::map<uint32_t,Object> Entities;
    std::array<PlayerEconomy,8> Players;
    std::array<uint64_t,8> Sequences{};
    std::array<uint64_t,8> LastScheduledTick{}; // Reconstructed from validated saved history.
    std::vector<MatchCommand> Pending,History;
    bool Paused=false;
    GridNavigation Nav;
    DevelopmentBattle Demo;
    LayerWorld Terrain;
    BaseSystems Base;
    Technology Tech;
    CombotVisuals Visuals;
    ExplorationState Exploration,SurfaceExploration;
    RefitState Refits;
    Workshop Parts;
    CombotAssembly Assembly;
    ElevatorShafts Shafts;
    mutable std::array<std::array<GridNavigation,6>,3> ClearanceCache;
    mutable uint64_t ClearanceRevision=UINT64_MAX;
    int Footprint(uint32_t Id)const {const auto* O=Find(Id);if(O&&(O->Native.Parameters()->PointerCapabilities&1))return 430;if(O&&(O->Native.NativeType()==SymbolId("CHoverTruck")||O->Native.NativeType()==SymbolId("CDrillTruck")))return 200;if(O&&O->Native.NativeType()==SymbolId("CMissileCar"))return 170;if(O&&O->Native.NativeType()==SymbolId("CMobileArtillery"))return 220;const auto K=Space.Find(Id)->Type;return K==FatigueMatch::Kind::Combot?140:K==FatigueMatch::Kind::Crew?35:85;}
    bool Flies(const FatigueMatch::Entity& P)const{return Airborne(P.Id)||(P.Battlefield==FatigueMatch::Layer::Orbit&&Find(P.Id)->Native.NativeType()==SymbolId("CHoverTruck"));}
    GridNavigation EmptyNavigation(FatigueMatch::Layer L)const {auto G=Navigation(L);std::fill(G.Blocked.begin(),G.Blocked.end(),uint8_t(0));std::fill(G.Occluded.begin(),G.Occluded.end(),uint8_t(0));return G;}
    const GridNavigation& Clearance(uint32_t Id)const {const auto* P=Space.Find(Id);const auto Kind=P->Type;const int R=Footprint(Id);if(ClearanceRevision!=Terrain.Revision){for(auto& L:ClearanceCache)for(auto& G:L)G={};ClearanceRevision=Terrain.Revision;}const auto& NavLayer=Navigation(P->Battlefield);auto& C=ClearanceCache[size_t(P->Battlefield)][R==430?4:R==200?5:size_t(Kind)];if(C.Width!=NavLayer.Width||C.Cell!=NavLayer.Cell||C.Minimum!=NavLayer.Minimum)C=NavLayer.Inflated(R);return C;}

    std::array<NavPoint,CombatSample::MaxFighters> BeforePositions{};
    static int Radius(FatigueMatch::Kind Kind){return Kind==FatigueMatch::Kind::Combot?140:Kind==FatigueMatch::Kind::Crew?35:85;}
    void ResolveCrowding()
    {
        const auto& Units=Space.Entities();
        for(size_t I=0;I<Units.size();++I)for(size_t J=I+1;J<Units.size();++J){const auto& A=Units[I];const auto& B=Units[J];if(IsDead(A.Id)||IsDead(B.Id)||A.Battlefield!=B.Battlefield||Airborne(A.Id)||Airborne(B.Id)||Terrain.InTransit(A.Id)||Terrain.InTransit(B.Id)||(!A.Moving&&!B.Moving))continue;
            double DX=double(B.X-A.X),DY=double(B.Y-A.Y),D=std::hypot(DX,DY);const double Gap=Footprint(A.Id)+Footprint(B.Id);if(D>=Gap)continue;if(D<.01){DX=1;DY=0;D=1;}
            const double Share=A.Moving&&B.Moving?.5:1.,Push=std::min(20.,(Gap-D)*Share+1),Side=A.Moving&&B.Moving?5.:0.;const int X=int(std::lround(DX/D*Push-DY/D*Side)),Y=int(std::lround(DY/D*Push+DX/D*Side));
            if(A.Moving&&Clearance(A.Id).Clear({A.X,A.Y},{A.X-X,A.Y-Y}))Space.SetPosition(A.Id,A.X-X,A.Y-Y);
            if(B.Moving&&Clearance(B.Id).Clear({B.X,B.Y},{B.X+X,B.Y+Y}))Space.SetPosition(B.Id,B.X+X,B.Y+Y);
        }
    }
    void Stop(uint32_t Id){Terrain.Cancel(Id);auto& O=Entities.at(Id);if(!O.Target){auto U=Conventional.Shooters.find(Id);if(U!=Conventional.Shooters.end())U->second.Defending=false;}if(O.ReturningFire){O.ReturningFire=false;O.Target=0;}O.StructureAge=0;O.Route.clear();O.UserMove=false;const auto* P=Space.Find(Id);Space.SetGoal(Id,P->X,P->Y,false);}
    GridNavigation WithUnits(uint32_t Id,uint32_t Target)const
    {
        const int Radius=Footprint(Id);auto Grid=Clearance(Id);if(!Grid.Enabled())return Grid;
        for(const auto& P:Space.Entities())if(P.Id!=Id&&P.Id!=Target&&!IsDead(P.Id)&&!Terrain.InTransit(P.Id)&&!P.Moving&&P.Battlefield==Space.Find(Id)->Battlefield&&!Airborne(P.Id))Grid.BlockCircle({P.X,P.Y},std::max(0,Radius+Footprint(P.Id)-Grid.Cell*71/100));
        for(const auto& S:WallSections())if(S.Layer==uint8_t(Space.Find(Id)->Battlefield)&&S.A!=Id&&S.B!=Id){
            const int Steps=1+std::max(std::abs(S.To.X-S.From.X),std::abs(S.To.Y-S.From.Y))/std::max(1,Grid.Cell/2);
            for(int I=0;I<=Steps;++I)Grid.BlockCircle({S.From.X+int(int64_t(S.To.X-S.From.X)*I/Steps),S.From.Y+int(int64_t(S.To.Y-S.From.Y)*I/Steps)},Radius+MobileWalls::HalfThickness);
        }
        const auto* P=Space.Find(Id);const int Cell=Grid.Index(P->X,P->Y);if(Cell>=0)Grid.Blocked[Cell]=Navigation(P->Battlefield).Blocked[Cell];return Grid;
    }
    void ApplyProductionRally(uint32_t Structure,uint32_t Unit)
    {
        const auto Factory=Base.Factories.find(Structure);
        if(Factory==Base.Factories.end()||!Factory->second.Rally)
            return;
        auto& Entity=Entities.at(Unit);
        Entity.UserMove=true;
        Route(Unit,{Factory->second.X,Factory->second.Y});
        const int Fighter=Demo.Index(Unit);
        if(Fighter>=0)
            Demo.World.Fighters[Fighter].Held=false;
    }

    void Route(uint32_t Id,NavPoint Goal)
    {
        auto& O=Entities.at(Id);const auto* P=Space.Find(Id);O.Destination=Goal;
        if(Navigation(P->Battlefield).Enabled()&&!Flies(*P))
        {const auto Static=Clearance(Id).Path({P->X,P->Y},Goal);if(!Static.empty())O.Destination=Static.back();uint32_t Ignore=O.Target;if(auto J=Terrain.Work.find(Id);J!=Terrain.Work.end()&&J->second.Kind==1)if(const auto* L=Terrain.FindLink(J->second.Link))Ignore=L->Source;const auto Grid=WithUnits(Id,Ignore);O.Route=Static.empty()?std::vector<NavPoint>{}:Grid.Path({P->X,P->Y},O.Destination);}
        else O.Route={Goal};
        if(O.Route.empty())Space.SetGoal(Id,P->X,P->Y,false);else Space.SetGoal(Id,O.Route[0].X,O.Route[0].Y,true);
    }
    bool CanTravel(uint32_t Id,uint32_t LinkId,int Desired)const
    {
        const auto* O=Find(Id);const auto* P=Space.Find(Id);if(!Terrain.Enabled||!O||!P||PoweredDown(Id)||IsDead(Id)||(O->Detached&4)||O->Native.IsUnderConstruction()||(O->Native.Parameters()->PointerCapabilities&1)||Terrain.InTransit(Id))return false;
        if(!LinkId)return (P->Type==FatigueMatch::Kind::Aircraft||HasJetPack(Id))&&(P->Battlefield==FatigueMatch::Layer::Surface||P->Battlefield==FatigueMatch::Layer::Orbit)&&(Desired==0||Desired==2)&&Desired!=int(P->Battlefield);
        const auto* L=Terrain.FindLink(LinkId);if(!L||(L->Mode!=Passage::Elevator&&L->Owner!=O->Native.Owner())||L->From!=P->Battlefield||!Find(L->Source)||IsDead(L->Source)||Find(L->Source)->Native.IsUnderConstruction())return false;
        if(L->Mode==Passage::Elevator){if(Shafts.Contains(L->Source)&&(!Operable(L->Source)||!Operable(L->Destination)))return false;return FatigueMatch::World::Eligible(P->Type,L->To)&&P->Type!=FatigueMatch::Kind::Aircraft;}
        return P->Battlefield!=FatigueMatch::Layer::Underground;
    }
    bool ResolveJourney(uint32_t Id,LayerWork& J)const
    {
        const auto* P=Space.Find(Id);const auto* O=Find(Id);if(J.Kind==2){J.Arrival={P->X,P->Y};J.Destination=0;J.Remaining=Terrain.FlightTicks;return true;}
        const auto* L=Terrain.FindLink(J.Link);if(!L||(L->Mode!=Passage::Elevator&&L->Owner!=O->Native.Owner())||IsDead(L->Source)||Find(L->Source)->Native.IsUnderConstruction())return false;
        if(L->Mode==Passage::Elevator){if(!L->Destination||IsDead(L->Destination)||Find(L->Destination)->Native.IsUnderConstruction())return false;J.Destination=L->Destination;J.To=uint8_t(L->To);J.Arrival=L->Exit;J.Remaining=L->Duration;}
        else if(L->Mode==Passage::Launch){J.Destination=0;J.To=L->From==FatigueMatch::Layer::Surface?2:0;const auto* S=Space.Find(L->Source);J.Arrival={S->X,S->Y};J.Remaining=L->Duration;}
        else {std::vector<uint32_t> Peers;for(const auto& Pair:Entities)if(Pair.second.Native.Owner()==O->Native.Owner()&&Pair.second.Native.NativeType()==SymbolId("COutpost")&&!IsDead(Pair.first)&&!Pair.second.Native.IsUnderConstruction())Peers.push_back(Pair.first);
            const uint32_t Destination=Peers.size()==2?(Peers[0]==L->Source?Peers[1]:Peers[0]):Terrain.Primary[O->Native.Owner()];if(!Destination||Destination==L->Source||std::find(Peers.begin(),Peers.end(),Destination)==Peers.end())return false;
            const auto* D=Space.Find(Destination);bool Receiving=false;for(const auto& Peer:Terrain.Links)if(Peer.Source==Destination&&Peer.Mode==Passage::Teleport)Receiving=true;if(!Receiving||D->Battlefield==FatigueMatch::Layer::Underground)return false;J.Destination=Destination;J.To=uint8_t(D->Battlefield);J.Arrival={D->X,D->Y};J.Remaining=Terrain.TeleportTicks;}
        return FatigueMatch::World::Eligible(P->Type,FatigueMatch::Layer(J.To));
    }
    bool Landing(uint32_t Id,const LayerWork& J,NavPoint& Out)const
    {
        const auto* P=Space.Find(Id);const auto Layer=FatigueMatch::Layer(J.To);if(!FatigueMatch::World::Eligible(P->Type,Layer))return false;
        const bool Jet=HasJetPack(Id);const bool Air=P->Type==FatigueMatch::Kind::Aircraft||(Layer==FatigueMatch::Layer::Orbit&&(Jet||Find(Id)->Native.NativeType()==SymbolId("CHoverTruck")));
        if(Jet&&AirDefenseAt(Find(Id)->Native.Owner(),Layer,J.Arrival))return false;
        if(!Air&&Terrain.At(Layer,J.Arrival.X,J.Arrival.Y)==Ground::Void)return false;if(P->Type==FatigueMatch::Kind::Aircraft){Out=J.Arrival;return Navigation(Layer).Index(Out.X,Out.Y)>=0&&!AirDefenseAt(Find(Id)->Native.Owner(),Layer,Out);}
        auto Grid=Air?EmptyNavigation(Layer):Navigation(Layer).Inflated(Footprint(Id));
        for(const auto& Unit:Space.Entities())if(Unit.Id!=Id&&Unit.Battlefield==Layer&&!Airborne(Unit.Id))Grid.BlockCircle({Unit.X,Unit.Y},std::max(0,Footprint(Id)+Footprint(Unit.Id)+Grid.Cell*71/100));
        const int Start=Grid.Index(J.Arrival.X,J.Arrival.Y);if(Start<0)return false;
        for(int Ring=0;Ring<=8;++Ring)for(int Y=-Ring;Y<=Ring;++Y)for(int X=-Ring;X<=Ring;++X){if(std::max(std::abs(X),std::abs(Y))!=Ring)continue;const int CX=Start%Grid.Width+X,CY=Start/Grid.Width+Y;if(CX<0||CY<0||CX>=Grid.Width||CY>=Grid.Width)continue;const auto Q=Grid.Center(CY*Grid.Width+CX);if(Grid.Free(Q.X,Q.Y)){Out=Q;return true;}}
        return false;
    }
    void AdvanceTerrain()
    {
        for(auto I=Terrain.Work.begin();I!=Terrain.Work.end();){auto& J=I->second;const uint32_t Id=I->first;auto* P=Space.Find(Id);auto& O=Entities.at(Id);bool Complete=false;
            auto Halt=[&](){O.Route.clear();O.UserMove=false;Space.SetGoal(Id,P->X,P->Y,false);};
            if(IsDead(Id)||(O.Detached&4)){Halt();Complete=true;}
            else if(J.Kind==0){
                if(O.Native.NativeType()!=SymbolId("CDrillTruck")||P->Battlefield!=FatigueMatch::Layer::Underground||J.Cell<0||Terrain.Tiles[1][J.Cell]==Ground::Bedrock){Halt();Complete=true;}
                else if(Terrain.Tiles[1][J.Cell]==Ground::Open){const auto Goal=Terrain.Grids[1].Center(J.Cell);Route(Id,Goal);Complete=true;}
                else {
                    if(J.Front<0||Terrain.Tiles[1][J.Front]!=Ground::Rock){J.Front=Terrain.NextRock({P->X,P->Y},J.Cell);J.Remaining=Terrain.DigTicks;}
                    if(J.Front<0){Halt();Complete=true;}
                    else {const auto Rock=Terrain.Grids[1].Center(J.Front);const double D=std::hypot(double(Rock.X-P->X),double(Rock.Y-P->Y));
                        if(D<=Footprint(Id)+Terrain.CellSize()*2){Halt();J.Stall=0;if(J.Remaining)--J.Remaining;if(!J.Remaining){Terrain.Excavate(J.Front,Footprint(Id)+Terrain.CellSize());J.Front=-1;}}
                        else if(O.Route.empty()){const auto Approach=Clearance(Id).Nearest(Rock);Route(Id,Approach);if(O.Route.empty()||++J.Stall>900){Halt();Complete=true;}}
                    }
                }
            }
            else {
                const auto* L=J.Kind==1?Terrain.FindLink(J.Link):nullptr;
                if(J.Kind==1&&(!L||(L->Mode!=Passage::Elevator&&L->Owner!=O.Native.Owner())||!Find(L->Source)||IsDead(L->Source)||(L->Destination&&IsDead(L->Destination)))){Halt();Complete=true;}
                else if(!J.Started){
                    const NavPoint Entry=J.Kind==2?NavPoint{P->X,P->Y}:L->Entry;
                    if(std::hypot(double(Entry.X-P->X),double(Entry.Y-P->Y))<=(J.Kind==2?450:Footprint(Id)+Footprint(L->Source)+100)){Halt();bool Busy=false;for(const auto& Other:Terrain.Work)if(Other.first!=Id&&Other.second.Started&&J.Link){const auto* Peer=Terrain.FindLink(Other.second.Link);if(Other.second.Link==J.Link||(Shafts.Contains(L->Source)&&Peer&&Shafts.Root(Peer->Source)==Shafts.Root(L->Source)))Busy=true;}if(!Busy){if(ResolveJourney(Id,J))J.Started=true;else Complete=true;}}
                    else if(O.Route.empty()){Route(Id,Entry);if(O.Route.empty()&&++J.Stall>900)Complete=true;}
                }
                else {Halt();if(J.Destination&&IsDead(J.Destination))Complete=true;else if(J.Remaining)--J.Remaining;else {NavPoint Exit;if(Landing(Id,J,Exit)){Space.SetLayer(Id,FatigueMatch::Layer(J.To));Space.SetPosition(Id,Exit.X,Exit.Y);Space.SetGoal(Id,Exit.X,Exit.Y,false);O.Target=0;++Terrain.Transfers;Complete=true;}
                        else if((P->Type!=FatigueMatch::Kind::Aircraft&&!HasJetPack(Id)&&O.Native.NativeType()!=SymbolId("CHoverTruck")&&Terrain.At(FatigueMatch::Layer(J.To),J.Arrival.X,J.Arrival.Y)==Ground::Void)||++J.Stall>900){++Terrain.FailedTransfers;Complete=true;}}}
            }
            if(Complete){const int Fighter=Demo.Index(Id);if(Fighter>=0)Demo.World.Fighters[Fighter].Held=false;I=Terrain.Work.erase(I);}else ++I;
        }
    }
    void ResetBattle()
    {
        const auto Previous=Demo.World.Fighters;const int Count=std::max(4,Demo.World.ActiveCount);Demo.World.Reset();Demo.World.ActiveCount=Count;for(int I=0;I<Count;++I)if(I>=4||Assembly.Units.contains(Demo.Entity(I)))Demo.World.Fighters[I]=Previous[I];Refits.Bays.clear();Refits.Field.clear();for(auto& E:Entities)E.second.ReturningFire=false;for(int I=0;I<4;++I)Demo.World.Fighters[I].Id=I+1;Demo.Cues.clear();Demo.StructureShots.clear();++Demo.Revision;
        for(auto& Pair:Entities)if(Pair.second.Native.NativeType()==SymbolId("CRobot")&&!Assembly.Units.contains(Pair.first)){Pair.second.Detached=0;Stop(Pair.first);}
        for(int I=0;I<4;++I){auto& F=Demo.World.Fighters[I];F.X=Demo.Spawns[I].X;F.Y=Demo.Spawns[I].Y;const uint32_t Id=Demo.Entity(I);Space.SetLayer(Id,FatigueMatch::Layer::Surface);Space.SetPosition(Id,F.X,F.Y);Space.SetGoal(Id,F.X,F.Y,false);Entities.at(Id).Target=0;F.Held=false;if(I!=1)F.Mode=1;Demo.World.CommandTargets[I]=-1;}
    }
    Workshop::Recipe SalvageRecipe(uint32_t Id,int Part)const{
        if(Part<0||Part>2)return {};auto U=Assembly.Units.find(Id);if(U!=Assembly.Units.end())return U->second.Parts[Part];
        const int I=Demo.Index(Id);if(I<0||I>=4)return {};const auto* O=Find(Id);if(!O)return {};
        // INFERRED loadout mapping for the four legacy development samples only.
        const auto Type=Part==2?SymbolId("CBasicLegs"):Part==1?SymbolId("CBasicHandArm"):PartCatalog::StartingRangedArm(O->Native.FactionSlot());
        return {Type,O->Native.FactionSlot()};
    }
    void RecoverSevered(uint32_t Id,CombatSample::Part Part){
        if(!Base.Enabled)return;for(const auto& C:Parts.Parts)if(C.second.SourceUnit==Id&&C.second.SourcePart==uint8_t(Part))return;const int K=int(Part),I=Demo.Index(Id);if(K<0||K>2||I<0||!Demo.World.Fighters[I].HullHealth)return;
        const auto R=SalvageRecipe(Id,K);if(!R.Type)return;const auto* O=Find(Id);const auto* P=Space.Find(Id);if(!O||!P||Terrain.InTransit(Id))return;
        const auto Hit=Demo.World.TargetPoint(I,Part);const auto& G=Navigation(P->Battlefield);NavPoint Q=G.Nearest({Hit.X,Hit.Y});
        // Deterministic, passable, separated authoritative pickup location, independent of cosmetic physics.
        bool Found=false;for(int Ring=0;Ring<=6&&!Found;++Ring)for(int D=0;D<8&&!Found;++D){const int DX[]={1,1,0,-1,-1,-1,0,1},DY[]={0,1,1,1,0,-1,-1,-1};auto Candidate=G.Nearest({Q.X+DX[D]*Ring*360,Q.Y+DY[D]*Ring*360});if(!G.Free(Candidate.X,Candidate.Y))continue;bool Clear=true;for(const auto& C:Parts.Parts)if(!C.second.Carrier&&!C.second.Bay&&C.second.Layer==uint8_t(P->Battlefield)&&std::hypot(double(C.second.X-Candidate.X),double(C.second.Y-Candidate.Y))<360){Clear=false;break;}if(Clear){Q=Candidate;Found=true;}}
        if(!Found)return;const auto NewId=Parts.Add(R,O->Native.Owner(),uint8_t(P->Battlefield),Q.X,Q.Y);if(!NewId)return;
        auto& C=Parts.Parts.at(NewId);Visuals.RememberSalvage(NewId,Visuals.For(Id)[K],K==1,O->Native.Owner());C.SourceUnit=Id;C.SourcePart=uint8_t(K);
        // INFERRED: zero-HP sever event leaves a recoverable quarter-health component.
        C.Health=std::max(1.f,float(std::lround(C.Health*.25f)));
    }
    bool ValidSalvage()const{std::set<std::pair<uint32_t,uint8_t>> Seen;for(const auto& P:Parts.Parts){const auto& C=P.second;if(!C.SourceUnit)continue;const auto* O=Find(C.SourceUnit);if(!O||O->Native.NativeType()!=SymbolId("CRobot")||C.SourcePart>2||!Seen.emplace(C.SourceUnit,C.SourcePart).second)return false;auto U=Assembly.Units.find(C.SourceUnit);if(U!=Assembly.Units.end()&&!(U->second.Parts[C.SourcePart]==C.Part))return false;}return true;}
    void Sever(uint32_t Id,CombatSample::Part Part)
    {
        auto& O=Entities.at(Id);const uint8_t Bit=uint8_t(1<<uint8_t(Part));if(O.Detached&Bit)return;O.Detached|=Bit;
        const int I=Demo.Index(Id);const auto* P=Space.Find(Id);CombatSample::Point Hit{P->X,P->Y,Part==CombatSample::Part::Legs?170:450};
        if(I>=0){auto& F=Demo.World.Fighters[I];Hit=Demo.World.TargetPoint(I,Part);F.Health[int(Part)]=0;if(Part==CombatSample::Part::RightArm){F.ArmAttached=false;F.ArmHealth=0;}else if(Part==CombatSample::Part::LeftArm)F.LeftArmAttached=false;else F.LegsAttached=false;}
        RecoverSevered(Id,Part);if(Part==CombatSample::Part::Legs)Stop(Id);Demo.Add({CombatSample::EventType::ArmSevered,0,I+1,0,Hit,Part,int(P->Battlefield)});
    }
    bool ReturnFireAllowed(uint32_t Unit,uint32_t Attacker)const
    {
        const auto* O=Find(Unit);const auto* Enemy=Find(Attacker);const auto* P=Space.Find(Unit);const auto* Q=Space.Find(Attacker);const int I=Demo.Index(Unit);
        if(!O||!Enemy||!P||!Q||I<0||!CombotTargetAllowed(Unit,Attacker)||Camouflaged(Attacker)||(Demo.Index(Attacker)<0&&!IsDirectTarget(Attacker))||O->Native.Owner()==Enemy->Native.Owner()||IsDead(Unit)||IsDead(Attacker)||Terrain.InTransit(Unit)||Terrain.InTransit(Attacker)||P->Battlefield!=Q->Battlefield||((PlayerControlledMask&(1u<<O->Native.Owner()))&&!VisibleTo(O->Native.Owner(),Attacker))||O->UserMove||!O->Route.empty()||Terrain.Work.contains(Unit)||Base.Jobs.contains(Unit)||Parts.Jobs.contains(Unit)||Tech.Jobs.contains(Unit)||Refits.Field.contains(Unit)||Refits.Bays.contains(Unit))return false;
        const auto& F=Demo.World.Fighters[I];if(!F.LegsAttached)return false;
        const double Distance=std::max(0.,std::hypot(double(P->X-Q->X),double(P->Y-Q->Y))-(IsBuilding(Attacker)?Footprint(Attacker):0));const int Gun=Demo.World.Gun(I);
        const bool Ranged=F.Mode!=2&&Gun>=0&&Distance<(F.NativeParts?F.Weapons[Gun].Range:3300);
        const bool Melee=!Airborne(Unit)&&!Airborne(Attacker)&&F.Mode!=1&&Distance<520&&Demo.World.Attached(I,F.NativeParts?F.ActiveArm:1);
        return (Ranged||Melee)&&CombatLineOfSight({P->X,P->Y},{Q->X,Q->Y},P->Battlefield,IsBuilding(Attacker)?Attacker:0);
    }
    void RefreshFlightState(){for(int I=0;I<Demo.World.ActiveCount;++I){const auto Id=Demo.Entity(I);Demo.World.Flying[I]=Airborne(Id);Demo.World.Elevations[I]=CombotElevation(Id);}}
    void PrepareBattle()
    {
        for(int I=0;I<Demo.World.ActiveCount;++I)
        {
            const uint32_t Id=Demo.Entity(I);auto& O=Entities.at(Id);auto& F=Demo.World.Fighters[I];Demo.World.AttackBonuses[I]=AttackBonus(O.Native.Owner());Demo.World.DefenseBonuses[I]=DefenseBonus(O.Native.Owner());const auto* P=Space.Find(Id);
            if(O.ReturningFire&&!ReturnFireAllowed(Id,O.Target)){Stop(Id);O.Target=0;F.Held=(PlayerControlledMask&(1u<<O.Native.Owner()))!=0;}
            Demo.World.Stationary[I]=O.ReturningFire;Demo.World.Flying[I]=Airborne(Id);Demo.World.Elevations[I]=CombotElevation(Id);
            if(O.Target&&(!CombotTargetAllowed(Id,O.Target)||(!O.ReturningFire&&!VisibleTo(O.Native.Owner(),O.Target))||(Demo.Index(O.Target)<0&&!IsDirectTarget(O.Target))||IsDead(O.Target)||Terrain.InTransit(O.Target)||Space.Find(O.Target)->Battlefield!=P->Battlefield)){O.Target=0;O.Route.clear();Space.SetGoal(Id,P->X,P->Y,false);}
            Demo.World.CommandTargets[I]=O.Target?Demo.Index(O.Target):-1;
            const uint32_t Enemy=O.Target?O.Target:Id;const auto* T=Space.Find(Enemy);
            Demo.World.Present[I]=!Terrain.InTransit(Id);Demo.World.Layers[I]=uint8_t(P->Battlefield);F.X=P->X;F.Y=P->Y;BeforePositions[I]={P->X,P->Y};
            if(Terrain.InTransit(Id)||PoweredDown(Id)){
                // AdvanceTerrain already holds a boarded fighter at the pad.
                // Stop cancels the journey, so reserve it for crew shutdown.
                if(PoweredDown(Id))Stop(Id);
                O.Target=0;O.ReturningFire=false;F.MoveOrder=false;F.Held=true;F.AttackAge=-1;Demo.World.CommandTargets[I]=-1;continue;}
            if(!F.LegsAttached||!F.HullHealth||F.Held){Stop(Id);F.MoveOrder=false;continue;}
            const double Distance=std::hypot(double(T->X-P->X),double(T->Y-P->Y));
            const bool Close=!Airborne(Id)&&!Airborne(Enemy)&&F.Mode!=1&&(F.Mode==2||!F.ArmAttached||I==1||Distance<920);const double Reach=(IsBuilding(Enemy)?Footprint(Enemy):0)+(Close?510:Demo.World.Reach(I)+35);
            if(!O.UserMove&&O.Target&&!O.ReturningFire)
            {
                if((Distance>Reach||!CombatLineOfSight({P->X,P->Y},{T->X,T->Y},P->Battlefield,IsBuilding(Enemy)?Enemy:0))&&(IsDirectTarget(Enemy)||Demo.World.Fighters[Demo.World.CommandTargets[I]].HullHealth))
                {O.Target=Enemy;if(O.Route.empty()||std::abs(O.Destination.X-T->X)+std::abs(O.Destination.Y-T->Y)>400)Route(Id,{T->X,T->Y});}
                else {O.Route.clear();Space.SetGoal(Id,P->X,P->Y,false);}
            }
            F.MoveOrder=O.UserMove||!O.Route.empty()||!O.Target;F.GoalX=O.Route.empty()?P->X:O.Route[0].X;F.GoalY=O.Route.empty()?P->Y:O.Route[0].Y;
        }
        Demo.World.Step({},100000,[this](CombatSample::Point A,CombatSample::Point B,int L){return std::min(A.Z,B.Z)>=900||CombatLineOfSight({A.X,A.Y},{B.X,B.Y},FatigueMatch::Layer(L));});
        for(const auto& Bomb:Demo.World.CarpetImpacts)CarpetBlast(Bomb);
        AdvanceStructureCombat();
        AdvanceWallTurrets();
        AdvanceRailShells();
        AdvanceUnitProjectiles();
        for(int I=0;I<Demo.World.ActiveCount;++I){const uint32_t Id=Demo.Entity(I);const auto& F=Demo.World.Fighters[I];auto& O=Entities.at(Id);
            if(O.Route.empty()){const auto* P=Space.Find(Id);if(F.LegsAttached&&!F.Held&&(F.X!=P->X||F.Y!=P->Y)&&Clearance(Id).Clear({P->X,P->Y},{F.X,F.Y}))Space.SetGoal(Id,F.X,F.Y,true);else Space.SetGoal(Id,P->X,P->Y,false);}}
    }
    void FinishBattle()
    {
        for(const auto& E:Demo.World.Events){Demo.Add(E);
            // Actual hits identify their source to non-player defenders even beyond
            // ordinary sight radius. Player units retain visibility/order guards.
            if((E.Type==CombatSample::EventType::ProjectileHit||E.Type==CombatSample::EventType::MeleeHit)&&E.Source>0&&E.Source<=Demo.World.ActiveCount&&E.Target>0&&E.Target<=Demo.World.ActiveCount)
            {
                const uint32_t Victim=Demo.Entity(E.Target-1),Attacker=Demo.Entity(E.Source-1);auto& V=Entities.at(Victim);
                if(PlayerControlledMask&(1u<<V.Native.Owner()))
                {if(!V.Target&&ReturnFireAllowed(Victim,Attacker)){V.Target=Attacker;V.ReturningFire=true;Demo.World.Fighters[E.Target-1].Held=false;}}
                else if(!V.Target&&!Demo.World.Fighters[E.Target-1].Held)
                {
                    if(VisibleTo(V.Native.Owner(),Attacker))V.Target=Attacker;
                    else if(ReturnFireAllowed(Victim,Attacker)){V.Target=Attacker;V.ReturningFire=true;}
                }
            }
        }
        for(int I=0;I<Demo.World.ActiveCount;++I){const uint32_t Id=Demo.Entity(I);auto& F=Demo.World.Fighters[I];const auto* P=Space.Find(Id);F.X=P->X;F.Y=P->Y;F.VX=F.X-BeforePositions[I].X;F.VY=F.Y-BeforePositions[I].Y;
            auto& O=Entities.at(Id);const uint8_t Mask=uint8_t((F.ArmAttached?0:1)|(F.LeftArmAttached?0:2)|(F.LegsAttached?0:4));for(int K=0;K<3;++K)if((Mask&(1<<K))&&!(O.Detached&(1<<K)))RecoverSevered(Id,CombatSample::Part(K));O.Detached=Mask;if(!F.LegsAttached)Stop(Id);}
    }
    static bool Coordinate(int32_t V){return V>=-FatigueMatch::World::CoordinateLimit&&V<=FatigueMatch::World::CoordinateLimit;}
    static bool Before(const MatchCommand& A,const MatchCommand& B)
    {return A.Tick!=B.Tick?A.Tick<B.Tick:A.Player!=B.Player?A.Player<B.Player:A.Sequence<B.Sequence;}
    static void WriteCommand(StateWriter& W,const MatchCommand& C)
    {W.Put(C.Tick,8);W.Put(C.Sequence,8);W.Put(C.Player,1);W.Put(C.Entity,4);W.Put(uint8_t(C.Action),1);W.Put(uint32_t(C.X),4);W.Put(uint32_t(C.Y),4);W.Put(C.Target,4);}
    static MatchCommand ReadCommand(StateReader& R)
    {MatchCommand C;C.Tick=R.Get(8);C.Sequence=R.Get(8);C.Player=uint8_t(R.Get(1));C.Entity=uint32_t(R.Get(4));C.Action=Order(R.Get(1));C.X=R.Signed();C.Y=R.Signed();C.Target=uint32_t(R.Get(4));return C;}
};
}
