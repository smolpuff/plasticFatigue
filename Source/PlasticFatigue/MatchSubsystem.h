#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MatchWorld.h"
#include "Game/MatchState.h"
#include "Game/MatchSession.h"
#include "Game/MatchTransport.h"
#include "Game/SalvageFixture.h"
#include "Game/TechnologyFixture.h"
#include "Game/ReconFixture.h"
#include "Game/RecoveryFixture.h"
#include "Game/FieldRecoveryFixture.h"
#include "Game/FactionCombotLayout.h"
#include "MatchSubsystem.generated.h"

// A single authoritative match clock independent of render actors/camera layers.
UCLASS()
class UMatchSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    const FatigueMatch::World& State() const { return Simulation; }
    FatigueMatch::Result Submit(const FatigueMatch::Command& Command) { return Simulation.Submit(Command); }
    const FatigueGame::MatchState& GameState() const {return Game.State();}
    float PresentationAlpha()const{return FMath::Clamp(float(Accumulator*30),0.f,1.f);}
    FatigueMatch::Result SubmitGameCommand(const FatigueGame::MatchCommand& Command);
    uint8 LocalPlayer() const {return Network?Network->Player():0;}
    FString NetworkStatus() const {return Network?Network->Status():TEXT("Local development match");}
    void StartDevelopmentMatch();
    bool SaveMatch(const FString& Path) const;
    bool LoadMatch(const FString& Path);
    void PauseMatch(bool Value){if(!Network)Game.SetPaused(Value);}
    void SetGameplaySmokeSpeed(double Value){GameplaySmokeSpeed=FMath::Clamp(Value,1.,20.);}
    bool CheckGameReplay() const {return Game.CheckReplay();}
    bool ConfigureDevelopmentBattle(FatigueGame::GridNavigation Grid,bool Layers=false,bool Builder=false,bool Economy=false,bool BaseFixture=false,bool WorkshopFixture=false,bool AssemblyFixture=false,bool WeaponsFixture=false,bool ElevatorFixture=false,bool SalvageFixture=false,bool TechnologyFixture=false,bool ReconFixture=false,bool RecoveryFixture=false,bool FieldFixture=false)
    {if(Network||Game.Tick()!=0)return false;auto Initial=Game.State();if(!Initial.EnableDevelopmentBattle(std::move(Grid)))return false;if(Layers&&!Initial.EnableLayerWorld())return false;if(Builder){const auto P=Initial.Navigation().Inflated(200).Nearest({-900,-2500});if(!Initial.Spawn(0,Initial.Find(1)->Native.FactionSlot(),FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,FatigueGame::SymbolId("CHoverTruck"),P.X,P.Y,30))return false;const auto Enemy=Initial.Navigation().Inflated(430).Nearest({4500,1500});if(!Initial.Spawn(1,Initial.Find(4)->Native.FactionSlot(),FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,FatigueGame::SymbolId("CCryoFarm"),Enemy.X,Enemy.Y,0))return false;}if(Economy&&!Initial.EnableBaseSystems(false,true))return false;if(Economy&&!BaseFixture&&!WorkshopFixture&&!AssemblyFixture&&!WeaponsFixture&&!ElevatorFixture&&!SalvageFixture&&!TechnologyFixture&&!ReconFixture&&!RecoveryFixture&&!FieldFixture)Initial.EquipFactionStarters();if(BaseFixture){auto& TestEconomy=const_cast<FatigueGame::PlayerEconomy&>(Initial.Economy(0));TestEconomy.ChangeCapacity(50,0);TestEconomy.Thaw(50);const auto Q=Initial.Navigation().Inflated(430).Nearest({-3000,-4500});if(!Initial.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,FatigueGame::SymbolId("CVehicleFactory"),Q.X,Q.Y,0))return false;const auto H=Initial.Navigation().Inflated(430).Nearest({Q.X+1800,Q.Y});if(!Initial.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,FatigueGame::SymbolId("CAircraftHanger"),H.X,H.Y,0))return false;const auto Jet=Initial.Spawn(0,0,FatigueMatch::Kind::Aircraft,FatigueMatch::Layer::Surface,FatigueGame::SymbolId("CHoverJet"),H.X+700,H.Y,30);if(!Jet||!Initial.ApplyHit(Jet,FatigueGame::SymbolId("EnergyBlast_UnitParams"),0,.2f))return false;}if(WorkshopFixture){auto& E=const_cast<FatigueGame::PlayerEconomy&>(Initial.Economy(0));E.ChangeCapacity(100,10000);E.Thaw(100);E.IncreaseMetajoules(5000);const auto Q=Initial.Navigation().Inflated(430).Nearest({-3000,-4500});for(const auto& Item:{std::pair{FatigueGame::SymbolId("CRobotPartFactory"),0},std::pair{FatigueGame::SymbolId("CRobotAssemblyBay"),1800},std::pair{FatigueGame::SymbolId("CResearchFacility"),3600}})if(!Initial.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,Item.first,Q.X+Item.second,Q.Y,0))return false;auto& Parts=const_cast<FatigueGame::Workshop&>(Initial.PartsState());if(!Parts.Add({FatigueGame::SymbolId("CEnergyBlasterArm"),1},1,0,Q.X+600,Q.Y+1000))return false;}if(AssemblyFixture){auto& E=const_cast<FatigueGame::PlayerEconomy&>(Initial.Economy(0));E.ChangeCapacity(100,10000);E.Thaw(100);E.IncreaseMetajoules(5000);const auto Q=Initial.Navigation().Inflated(430).Nearest({-3000,-4500});const auto Bay=Initial.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,FatigueGame::SymbolId("CRobotAssemblyBay"),Q.X,Q.Y,0);if(!Bay)return false;auto& Parts=const_cast<FatigueGame::Workshop&>(Initial.PartsState());for(int K=0;K<4;++K){auto Id=Parts.Add({FatigueGame::SymbolId(K<2?"CBasicHandArm":K==2?"CBasicLegs":"CBasicTorso"),0},0,0,Q.X,Q.Y);if(!Id)return false;Parts.Parts.at(Id).Bay=Bay;}const auto Enemy=Initial.Navigation().Inflated(140).Nearest({Q.X+1800,Q.Y+1800});auto& Space=const_cast<FatigueMatch::World&>(Initial.Positions());Space.SetPosition(4,Enemy.X,Enemy.Y);Space.SetGoal(4,Enemy.X,Enemy.Y,false);auto& Battle=const_cast<FatigueGame::DevelopmentBattle&>(Initial.Battle());Battle.Spawns[1]=Enemy;Battle.World.Fighters[1].Held=true;}if(WeaponsFixture){auto& E=const_cast<FatigueGame::PlayerEconomy&>(Initial.Economy(0));E.ChangeCapacity(100,10000);E.Thaw(100);auto& A=const_cast<FatigueGame::CombotAssembly&>(Initial.AssemblyState());auto& Parts=const_cast<FatigueGame::Workshop&>(Initial.PartsState());const auto Q=Initial.Navigation().Inflated(430).Nearest({-3000,-4500});for(int U=0;U<2;++U){const auto Bay=Initial.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,FatigueGame::SymbolId("CRobotAssemblyBay"),Q.X+U*1800,Q.Y+U*1200,0);if(!Bay)return false;E.AllocateManpower(8,FatigueGame::CombotAssembly::CrewPeople);const auto Crew=A.NextCrew++;A.Crews.emplace(Crew,FatigueGame::CombotAssembly::Crew{Crew,0,0});auto& B=A.Bays[Bay];B.Crew=Crew;B.Running=true;B.Progress=.99f;for(int K=0;K<4;++K){const auto Type=FatigueGame::SymbolId(K==0?(U?"CGattlingGunArm":"CEnergyBlasterArm"):K==1?(U?"CBasicHandArm":"CHomingMissilesArm"):K==2?"CBasicLegs":"CBasicTorso");auto Id=Parts.Add({Type,0},0,0,Q.X,Q.Y);if(!Id)return false;Parts.Parts.at(Id).Bay=Bay;B.Selected[K]=Id;}}const auto Enemy=Initial.Navigation().Inflated(140).Nearest({Q.X+2400,Q.Y});auto& Space=const_cast<FatigueMatch::World&>(Initial.Positions());Space.SetPosition(4,Enemy.X,Enemy.Y);Space.SetGoal(4,Enemy.X,Enemy.Y,false);auto& Battle=const_cast<FatigueGame::DevelopmentBattle&>(Initial.Battle());Battle.Spawns[1]=Enemy;Battle.World.Fighters[1].Held=true;}if(ElevatorFixture){const auto P=Initial.Navigation().Inflated(200).Nearest({-3000,-4500});if(!Initial.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,FatigueGame::SymbolId("CDrillTruck"),P.X,P.Y,30))return false;}if(SalvageFixture&&!FatigueGame::ConfigureSalvageFixture(Initial))return false;if(Economy&&!BaseFixture&&!WorkshopFixture&&!AssemblyFixture&&!WeaponsFixture&&!ElevatorFixture&&!SalvageFixture&&!FatigueGame::SeedDevelopmentHedoth(Initial,TechnologyFixture))return false;if(Economy&&!BaseFixture&&!WorkshopFixture&&!AssemblyFixture&&!WeaponsFixture&&!ElevatorFixture&&!SalvageFixture&&!TechnologyFixture&&!FatigueGame::SeedFactionCombots(Initial))return false;if(ReconFixture){if(!FatigueGame::SeedReconInventory(Initial))return false;auto& S=const_cast<FatigueMatch::World&>(Initial.Positions());int Index=0;for(const auto& E:Initial.Objects())if(S.Find(E.first)->Battlefield==FatigueMatch::Layer::Surface&&E.second.Native.NativeType()!=FatigueGame::SymbolId("CRobotAssemblyBay")){const int X=E.second.Native.Owner()==0?-9500+(Index%3)*1000:9500,Y=E.second.Native.Owner()==0?-9500+(Index/3)*1000:9500;S.SetPosition(E.first,X,Y);S.SetGoal(E.first,X,Y,false);++Index;}const auto Q=Initial.Navigation().Inflated(430).Nearest({-5000,-6500});S.SetPosition(13,Q.X-1600,Q.Y);S.SetGoal(13,Q.X-1600,Q.Y,false);if(!Initial.Spawn(1,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,FatigueGame::SymbolId("CCryoFarm"),Q.X+3500,Q.Y,0))return false;}
if(RecoveryFixture&&!FatigueGame::ConfigureRecoveryFixture(Initial))return false;if(FieldFixture&&!FatigueGame::ConfigureFieldRecoveryFixture(Initial))return false;Game.Begin(std::move(Initial));return true;}
    bool StartLAN(bool Host,const FString& Endpoint,uint8 LocalFaction=0,uint8 GuestFaction=0);
    bool NewLocalMatch(uint8 LocalFaction,uint8 EnemyFaction);
    bool StartOnline(bool Host,const FString& Code,uint8 LocalFaction=0,uint8 GuestFaction=0);
    FString OnlineCode()const{return Network?Network->OnlineCode():FString();}
    const FString& ConnectionError()const{return LastConnectionError;}
    void LeaveLAN();
    bool NetworkReady()const{return Network&&!bAwaitingGuest&&Network->Ready()&&!Network->Failed();}
    const FMatchTransport* Transport()const{return Network.Get();}
    void FreezeNetworkTest(){bNetworkFrozen=true;if(Network)Network->Publish(Game,true);}
    bool IsNetworkMatch()const{return Network.IsValid();}
protected:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
private:
    FatigueMatch::World Simulation,Replay,Restored;
    FatigueGame::MatchSession Game,GameReplay,GameRestored,BeforeLAN;
    TUniquePtr<FMatchTransport> Network;
    FString LastConnectionError;
    bool bAwaitingGuest=false;
    bool bGameStarted=false,bNetworkSmoke=false,bNetworkStarted=false,bNetworkFrozen=false,bNetworkSent=false;
    double NetworkAge=0,NetworkFinalAge=0;
    void TestNetwork(float Delta);
    void FinishNetwork(bool Passed);
    double Accumulator=0,GameplaySmokeSpeed=1;
    bool bSmoke=false,bPassed=true,bFinished=false;
    bool bIntegratedSmoke=false;
    void Check(bool Value,const TCHAR* Name);
    void Finish();
};
