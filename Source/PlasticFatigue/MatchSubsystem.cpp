#include "MatchSubsystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "Game/DevelopmentScenario.h"
#include "Game/MultiplayerScenario.h"
#include "Game/EOSMatchService.h"

DEFINE_LOG_CATEGORY_STATIC(LogFatigueMatch,Log,All);
using namespace FatigueMatch;

bool UMatchSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{return Type==EWorldType::Game||Type==EWorldType::PIE;}
TStatId UMatchSubsystem::GetStatId() const
{RETURN_QUICK_DECLARE_CYCLE_STAT(UMatchSubsystem,STATGROUP_Tickables);}
void UMatchSubsystem::Check(bool Value,const TCHAR* Name)
{
    bPassed &= Value;
    UE_LOG(LogFatigueMatch,Display,TEXT("MatchCheck %s %s"),Name,Value?TEXT("PASS"):TEXT("FAIL"));
}
void UMatchSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    bSmoke=FParse::Param(FCommandLine::Get(),TEXT("MatchSmoke"));
    bIntegratedSmoke=FParse::Param(FCommandLine::Get(),TEXT("IntegratedMatchSmoke"));
    if(bIntegratedSmoke)
    {
        StartDevelopmentMatch();GameReplay=Game;
        for(const auto& C:{FatigueGame::MatchCommand{1,1,0,1,FatigueGame::Order::Move,3000,0,0},FatigueGame::MatchCommand{1,2,0,5,FatigueGame::Order::Move,3000,0,0},FatigueGame::MatchCommand{1,3,0,6,FatigueGame::Order::Move,3000,0,0},FatigueGame::MatchCommand{120,4,0,1,FatigueGame::Order::Stop,0,0,0}})
        {
            Check(Game.Submit(C)==Result::Accepted,TEXT("integrated_command"));
            Check(GameReplay.Submit(C)==Result::Accepted,TEXT("integrated_replay_command"));
        }
    }
    if(!bSmoke)return;
    // Fixture values are deliberately not original game balance.
    for(World* W:{&Simulation,&Replay})
    {
        Check(W->Spawn(0,Kind::Combot,Layer::Surface,-100,0,5)==1,TEXT("surface_stable_id"));
        Check(W->Spawn(1,Kind::Crew,Layer::Underground,0,0,3)==2,TEXT("underground_stable_id"));
        Check(W->Spawn(2,Kind::Aircraft,Layer::Orbit,0,0,7)==3,TEXT("orbit_stable_id"));
    }
    const Command A{1,1,0,1,Action::Move,1000,0},B{1,1,1,2,Action::Move,1000,1000},C{1,1,2,3,Action::Move,-1000,1000};
    for(const auto& Command:{A,B,C})Check(Simulation.Submit(Command)==Result::Accepted,TEXT("authorized_order"));
    for(const auto& Command:{C,A,B})Check(Replay.Submit(Command)==Result::Accepted,TEXT("reordered_arrival"));
    Check(Simulation.Submit({2,2,0,2,Action::Stop,0,0})==Result::Ownership,TEXT("reject_foreign_unit_order"));
    Check(Simulation.Submit(A)==Result::Sequence,TEXT("reject_duplicate_order"));
    Check(Simulation.Hash()==Replay.Hash(),TEXT("canonical_pending_commands"));
}
void UMatchSubsystem::Tick(float DeltaTime)
{
    if(bFinished)return;
    if(Network)
    {
        Network->Poll(Game,DeltaTime);
        if(!Network->IsClient())for(uint8 Owner:Network->TakeDepartures())
            for(const auto& E:Game.Objects())if(E.second.Native.Owner()==Owner&&!Game.State().IsDead(E.first))
                Game.Submit({Game.Tick()+1,Game.State().NextSequence(Owner),Owner,E.first,FatigueGame::Order::Stop,0,0,0});
        if(bNetworkSmoke)TestNetwork(DeltaTime);
        if(bFinished)return;
        if(Network->IsClient()){return;}
        if(bAwaitingGuest){
            if(!Network->GuestReceivedStart()){Network->Publish(Game);return;}
            bAwaitingGuest=false;
        }
        if(bNetworkFrozen||(bNetworkSmoke&&!bNetworkStarted)){Network->Publish(Game);return;}
    }
    // 30Hz is remake infrastructure tuning, not a recovered original tick rate.
    // Retain time debt during stalls: no simulation time is silently discarded.
    // Freeze the fractional render clock as well as authoritative ticks. Keeping
    // it cycling while paused would rewind interpolation on resume.
    if(!bSmoke&&Game.State().IsPaused())return;
    Accumulator+=FMath::Max(0.0,double(DeltaTime))*(FParse::Param(FCommandLine::Get(),TEXT("GameplayFunctionSmoke"))?GameplaySmokeSpeed:FParse::Param(FCommandLine::Get(),TEXT("TechnologyCapture"))?20.:1.);
    int Steps=0;
    while(Accumulator>=1.0/30.0&&Steps++<120)
    {
        if(Network&&bNetworkSmoke&&Game.Tick()>=180)break;
        Accumulator-=1.0/30.0;
        if(!bSmoke)
        {
            Game.Step();
            if(bIntegratedSmoke)
            {
                GameReplay.Step();bPassed &= Game.Hash()==GameReplay.Hash();
                if(Game.Tick()>60){GameRestored.Step();bPassed &= Game.Hash()==GameRestored.Hash();}
                if(Game.Tick()==60)
                {
                    const auto Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("integrated-match.pfm"));
                    Check(SaveMatch(Path),TEXT("integrated_disk_save"));
                    TArray<uint8> Bytes;Check(FFileHelper::LoadFileToArray(Bytes,*Path),TEXT("integrated_disk_read"));
                    Check(GameRestored.Load(std::vector<uint8_t>(Bytes.GetData(),Bytes.GetData()+Bytes.Num()))&&GameRestored.Hash()==Game.Hash(),TEXT("integrated_restore_all_state"));
                }
                if(Game.Tick()==150)
                {
                    Check(Game.CheckReplay()&&GameRestored.CheckReplay(),TEXT("complete_authoritative_event_replay"));
                    Check(Game.Positions().Find(5)->X>0&&Game.Positions().Find(6)->X>0,TEXT("offscreen_native_layers_move"));
                    Check(Game.Find(7)->Native.ConstructionPercentage()>0&&Game.Economy(0).Metajoules()<5000,TEXT("shared_native_construction_economy"));
                    const FString Report=FString::Printf(TEXT("{\"passed\":%s,\"tick\":150,\"entities\":%d,\"state_hash\":\"%llu\",\"scope\":\"Integrated native match/commands/three layers/economy/construction and complete implemented-state save/replay; remaining original gameplay not implemented\"}"),bPassed?TEXT("true"):TEXT("false"),int(Game.Objects().size()),(unsigned long long)Game.Hash());
                    bPassed &= FFileHelper::SaveStringToFile(Report,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("integrated-match.json")));
                    bFinished=true;FPlatformMisc::RequestExitWithStatus(false,bPassed?0:1);return;
                }
            }
            continue;
        }
        Simulation.Step();
        if(!bSmoke)continue;
        Replay.Step();
        bPassed &= Simulation.Hash()==Replay.Hash();
        if(Simulation.Tick()>30)
        {
            Restored.Step();bPassed &= Restored.Hash()==Simulation.Hash();
        }
        if(Simulation.Tick()==1)
            Check(Simulation.Find(1)->X==-95&&Simulation.Find(2)->X==3&&Simulation.Find(3)->X==-7,TEXT("three_layers_advance_same_tick"));
        if(Simulation.Tick()==30)
        {
            const auto Bytes=Simulation.Save();
            const FString Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("match-smoke.pfw"));
            const TArrayView<const uint8> View(Bytes.data(),int32(Bytes.size()));
            Check(FFileHelper::SaveArrayToFile(View,*Path),TEXT("write_match_snapshot"));
            TArray<uint8> Read;
            Check(FFileHelper::LoadFileToArray(Read,*Path),TEXT("read_match_snapshot"));
            const std::vector<uint8_t> Loaded(Read.GetData(),Read.GetData()+Read.Num());
            Check(Restored.Load(Loaded)&&Restored.Hash()==Simulation.Hash(),TEXT("disk_snapshot_round_trip"));
        }
        if(Simulation.Tick()==90){Finish();break;}
    }
    if(Network)Network->Publish(Game);
}
void UMatchSubsystem::StartDevelopmentMatch()
{
    if(bGameStarted)return;bGameStarted=true;
    const bool WorldResources=!FParse::Param(FCommandLine::Get(),TEXT("RTSControlsSmoke"))&&!FParse::Param(FCommandLine::Get(),TEXT("CombinedDemoSmoke"))&&!FParse::Param(FCommandLine::Get(),TEXT("IntegratedMatchSmoke"))&&!FParse::Param(FCommandLine::Get(),TEXT("MatchListen"))&&!FString(FCommandLine::Get()).Contains(TEXT("MatchJoin="));
    Game.Begin(FatigueGame::DevelopmentScenario(WorldResources,0,WorldResources?1:0));Accumulator=0;
    const bool Listen=FParse::Param(FCommandLine::Get(),TEXT("MatchListen"));FString Join;
    FParse::Value(FCommandLine::Get(),TEXT("MatchJoin="),Join);
    if((Listen||!Join.IsEmpty())&&FParse::Param(FCommandLine::Get(),TEXT("NetworkMatchSmoke")))
    {
        int32 Port=28740;FParse::Value(FCommandLine::Get(),TEXT("MatchPort="),Port);FString Bind=TEXT("127.0.0.1");FParse::Value(FCommandLine::Get(),TEXT("MatchBind="),Bind);
        Network=MakeUnique<FMatchTransport>();bNetworkSmoke=FParse::Param(FCommandLine::Get(),TEXT("NetworkMatchSmoke"));
        if(!Network->Start(Bind,Port,Join)){UE_LOG(LogFatigueMatch,Error,TEXT("Match network startup failed"));bFinished=true;FPlatformMisc::RequestExitWithStatus(false,1);return;}
        if(bNetworkSmoke&&Listen)
        {
            // Ownership/layout fixtures for two remote clients; no original
            // mission, multiplayer mode, layer eligibility or movement parity.
            Game.Spawn(2,0,Kind::Combot,Layer::Surface,FatigueGame::SymbolId("CRobot"),4000,0,30);
            Game.Spawn(1,0,Kind::GroundVehicle,Layer::Underground,FatigueGame::SymbolId("CHoverTruck"),0,0,30);
            Game.Spawn(2,0,Kind::Aircraft,Layer::Orbit,FatigueGame::SymbolId("CHoverJet"),0,0,40);
        }
    }
}
FatigueMatch::Result UMatchSubsystem::SubmitGameCommand(const FatigueGame::MatchCommand& C)
{
    if(!Network)return Game.Submit(C);
    if(!NetworkReady()||!FatigueGame::Wire::PlayableOrder(C.Action))return Result::InvalidOrder;
    if(Network->IsClient())return Network->Submit(C);
    auto Owned=C;Owned.Player=0;Owned.Tick=Game.Tick()+1;Owned.Sequence=Game.State().NextSequence(0);return Game.Submit(Owned);
}
bool UMatchSubsystem::NewLocalMatch(uint8 LocalFaction,uint8 EnemyFaction)
{
    if(Network||LocalFaction>=3||EnemyFaction>=3)return false;
    auto Grid=Game.State().Navigation();
    auto Previous=MakeUnique<FatigueGame::MatchSession>(MoveTemp(Game));
    Game.Begin(FatigueGame::DevelopmentScenario(true,LocalFaction,EnemyFaction));
    if(!ConfigureDevelopmentBattle(std::move(Grid),true,true,true)){
        Game=MoveTemp(*Previous);return false;
    }
    Accumulator=0;return true;
}
bool UMatchSubsystem::StartLAN(bool Host,const FString& Endpoint,uint8 LocalFaction,uint8 GuestFaction)
{
    if(Network)return false;
    FString Address=Endpoint.TrimStartAndEnd(),PortText;int32 Port=28740;
    if(Address.Split(TEXT(":"),&Address,&PortText))
    {
        if(PortText.IsEmpty()||!PortText.IsNumeric())return false;
        Port=FCString::Atoi(*PortText);
    }
    if(Port<1024||Port>65535||(!Host&&Address.IsEmpty()))return false;
    FatigueGame::MatchState Initial;
    if(Host&&!FatigueGame::MultiplayerScenario(Game.State().Navigation(),Initial,LocalFaction,GuestFaction))return false;
    auto Transport=MakeUnique<FMatchTransport>();
    if(!Transport->Start(TEXT("0.0.0.0"),Port,Host?FString():Address,2))return false;
    BeforeLAN=Game;bAwaitingGuest=Host;Network=MoveTemp(Transport);Accumulator=0;bNetworkFrozen=false;
    if(Host)Game.Begin(std::move(Initial));
    return true;
}
bool UMatchSubsystem::StartOnline(bool Host,const FString& Code,uint8 LocalFaction,uint8 GuestFaction)
{
    if(Network)return false;
    FatigueGame::MatchState Initial;
    if(Host&&!FatigueGame::MultiplayerScenario(Game.State().Navigation(),Initial,LocalFaction,GuestFaction)){LastConnectionError=TEXT("Could not prepare the online battlefield");return false;}
    auto Service=MakeShared<FEOSMatchService>();
    if(!Service->Start(Host,Code)){LastConnectionError=Service->Status();return false;}
    auto Transport=MakeUnique<FMatchTransport>();Transport->StartOnline(Service);
    BeforeLAN=Game;bAwaitingGuest=Host;Network=MoveTemp(Transport);Accumulator=0;bNetworkFrozen=false;LastConnectionError.Empty();
    if(Host)Game.Begin(std::move(Initial));return true;
}
void UMatchSubsystem::LeaveLAN()
{
    Network.Reset();Accumulator=0;bNetworkFrozen=false;bAwaitingGuest=false;
    Game=std::move(BeforeLAN);
}
bool UMatchSubsystem::SaveMatch(const FString& Path) const
{
    if(Network)return false; // Network save/pause negotiation is not implemented.
    const auto Bytes=Game.Save();const FString Temporary=Path+TEXT(".tmp");
    if(!FFileHelper::SaveArrayToFile(TArrayView<const uint8>(Bytes.data(),int32(Bytes.size())),*Temporary))return false;
    return IFileManager::Get().Move(*Path,*Temporary,true,true);
}
bool UMatchSubsystem::LoadMatch(const FString& Path)
{
    if(Network)return false;
    const int64 Size=IFileManager::Get().FileSize(*Path);if(Size<0||Size>96*1024*1024)return false;
    TArray<uint8> Bytes;if(!FFileHelper::LoadFileToArray(Bytes,*Path))return false;
    if(!Game.Load(std::vector<uint8_t>(Bytes.GetData(),Bytes.GetData()+Bytes.Num())))return false;
    Accumulator=0;return true;
}
void UMatchSubsystem::TestNetwork(float Delta)
{
    NetworkAge+=Delta;
    if(NetworkAge>35){FinishNetwork(false);return;}
    if(Network->IsClient())
    {
        if(Network->Ready()&&Network->ReceivedSnapshots()&&!bNetworkSent)
        {
            bNetworkSent=true;FatigueGame::MatchCommand Foreign;Foreign.Entity=1;Foreign.Action=FatigueGame::Order::Move;Foreign.X=3000;
            Network->Submit(Foreign); // Host must reject another player's entity.
            for(const auto& Pair:Game.Objects())if(Pair.second.Native.Owner()==Network->Player())
            {auto C=Foreign;C.Entity=Pair.first;C.X=-3000;C.Y=1200;Network->Submit(C);}
        }
        if(Game.Tick()>=180)
        {
            if(NetworkFinalAge==0)NetworkFinalAge=NetworkAge;
            if(NetworkAge-NetworkFinalAge>.5)FinishNetwork(Network->AcceptedCommands()>=2&&Network->RejectedCommands()==1&&Network->ReceivedSnapshots()>=5);
        }
        else if(Network->Failed())FinishNetwork(false);
    }
    else
    {
        // Wait for both clients' commands, not just socket handshakes. A
        // rendered client's first frame can be delayed by shader setup.
        if(!bNetworkStarted&&Network->Clients()==2&&Network->AcceptedCommands()>=4&&Network->RejectedCommands()>=2)
        {bNetworkStarted=true;Check(Game.Submit({1,1,0,1,FatigueGame::Order::Move,3000,1200,0})==Result::Accepted,TEXT("network_host_order"));}
        if(Game.Tick()>=180&&!bNetworkFrozen)
        {
            bNetworkFrozen=true;
            for(uint32 Id:{1u,4u,8u,9u,10u}){const auto* P=Game.Positions().Find(Id);Check(P&&P->Y==1200,TEXT("network_owned_unit_moves"));}
            Check(Game.Economy(0).Metajoules()<5000&&Game.Find(7)->Native.ConstructionPercentage()>0,TEXT("network_shared_economy_construction"));
            Check(Game.CheckReplay(),TEXT("network_authoritative_replay"));Network->Publish(Game,true);
        }
        if(bNetworkFrozen&&Network->MatchingClients(Game.Tick(),Game.Hash())==2)
            FinishNetwork(bPassed&&Network->AcceptedCommands()>=4&&Network->RejectedCommands()==2);
    }
}
void UMatchSubsystem::FinishNetwork(bool Passed)
{
    FString Path;FParse::Value(FCommandLine::Get(),TEXT("NetworkReport="),Path);
    const FString Report=FString::Printf(TEXT("{\"passed\":%s,\"client\":%s,\"player\":%u,\"tick\":%llu,\"hash\":\"%llu\",\"accepted\":%llu,\"rejected\":%llu,\"snapshots\":%llu,\"scope\":\"Real TCP authoritative UE match processes; early transport fixture, not original multiplayer modes or LAN qualification\"}"),Passed?TEXT("true"):TEXT("false"),Network->IsClient()?TEXT("true"):TEXT("false"),Network->Player(),(unsigned long long)Game.Tick(),(unsigned long long)Game.Hash(),(unsigned long long)Network->AcceptedCommands(),(unsigned long long)Network->RejectedCommands(),(unsigned long long)Network->ReceivedSnapshots());
    Passed &= !Path.IsEmpty()&&FFileHelper::SaveStringToFile(Report,*Path);
    UE_LOG(LogFatigueMatch,Display,TEXT("NetworkMatchSmoke %s"),Passed?TEXT("PASS"):TEXT("FAIL"));bFinished=true;FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);
}
void UMatchSubsystem::Finish()
{
    Check(Simulation.Find(1)->X==350&&Simulation.Find(2)->X==270&&Simulation.Find(3)->X==-630,TEXT("offscreen_layers_keep_advancing"));
    Check(Simulation.Hash()==Replay.Hash()&&Simulation.Hash()==Restored.Hash(),TEXT("replay_and_saved_match_converge"));
    const FString Report=FString::Printf(TEXT("{\"passed\":%s,\"tick\":%llu,\"layers\":3,\"entities\":3,\"state_hash\":\"%llu\",\"scope\":\"Remake simulation infrastructure fixture; no native parity, rendered layer maps or network transport\"}"),bPassed?TEXT("true"):TEXT("false"),(unsigned long long)Simulation.Tick(),(unsigned long long)Simulation.Hash());
    bPassed &= FFileHelper::SaveStringToFile(Report,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("match-smoke.json")));
    UE_LOG(LogFatigueMatch,Display,TEXT("MatchSmoke %s"),bPassed?TEXT("PASS"):TEXT("FAIL"));
    bFinished=true;
    FPlatformMisc::RequestExitWithStatus(false,bPassed?0:1);
}
