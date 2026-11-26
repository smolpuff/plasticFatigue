#include "Game/MultiplayerScenario.h"
#include "Game/MatchWire.h"
#include <cstdio>
#include <cstdlib>
#include <tuple>
#include <memory>
using namespace FatigueGame;
using FatigueMatch::Result;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
// Encode the v20 fixture's legacy battle bytes independently of the current
// snapshot footer. New guidance bytes occur in every weapon and live payload.
std::vector<uint8_t> Legacy20(const MatchState& M){
 auto Bytes=M.Save();
 StateWriter CurrentAppearance, LegacyAppearance;
 M.VisualState().Write(CurrentAppearance);
 auto LegacyVisuals=M.VisualState();
 for(auto& Entry:LegacyVisuals.Cargo)Entry.second&=3;
 LegacyVisuals.Write(LegacyAppearance);
 if(CurrentAppearance.Bytes!=LegacyAppearance.Bytes){
     auto VisualStart=std::search(Bytes.begin(),Bytes.end(),CurrentAppearance.Bytes.begin(),CurrentAppearance.Bytes.end());
     CHECK(VisualStart!=Bytes.end());
     std::copy(LegacyAppearance.Bytes.begin(),LegacyAppearance.Bytes.end(),VisualStart);
 }
 StateWriter Battle;M.Battle().Write(Battle);const auto& D=M.Battle();
 auto Start=std::search(Bytes.begin(),Bytes.end(),Battle.Bytes.begin(),Battle.Bytes.end());CHECK(Start!=Bytes.end());const size_t At=size_t(Start-Bytes.begin());
 std::vector<size_t> Guidance;size_t Cursor=43+8*D.World.ActiveCount+4*std::max(0,D.World.ActiveCount-4);
 for(int I=0;I<D.World.ActiveCount;++I){Guidance.push_back(Cursor+185);Guidance.push_back(Cursor+216);Cursor+=224;}
 Cursor+=4;for(size_t I=0;I<D.World.Projectiles.size();++I){Guidance.push_back(Cursor+85);Cursor+=86;}
 Cursor+=4+D.Cues.size()*39;Cursor+=4;for(size_t I=0;I<D.StructureShots.size();++I){Guidance.push_back(Cursor+83);Cursor+=84;}
 CHECK(Cursor==Battle.Bytes.size());for(auto I=Guidance.rbegin();I!=Guidance.rend();++I)Bytes.erase(Bytes.begin()+At+*I);
 StateWriter Extensions;M.WallTurretState().Write(Extensions);M.RailState().Write(Extensions);M.UnitCombatState().Write(Extensions);M.AbilityState().Write(Extensions);M.AssemblyState().WriteField(Extensions);
 Bytes.resize(Bytes.size()-8-Extensions.Bytes.size()-M.Objects().size()-1);Bytes[3]=0x4b;
 StateWriter Footer;Footer.Put(StateHash(Bytes),8);Bytes.insert(Bytes.end(),Footer.Bytes.begin(),Footer.Bytes.end());return Bytes;
}
void CheckStartingFormation(const MatchState& M,uint8_t HostSlot,uint8_t GuestSlot)
{
    using FatigueMatch::Layer;
    using UnitKey=std::pair<uint32_t,Layer>;
    std::array<std::map<UnitKey,int>,2> Inventory;
    for(const auto& Entry:M.Objects()){
        const auto& Native=Entry.second.Native;
        CHECK(Native.Owner()<2);
        const auto Slot=Native.Owner()?GuestSlot:HostSlot;
        CHECK(Native.FactionSlot()==Slot);
        const auto* P=M.Positions().Find(Entry.first);
        CHECK(P&&!M.IsDead(Entry.first)&&!P->Moving&&!Entry.second.Target);
        ++Inventory[Native.Owner()][{Native.NativeType(),P->Battlefield}];
    }
    const std::map<UnitKey,int> Expected={
        {{SymbolId("CRobot"),Layer::Surface},2},{{SymbolId("CHoverTruck"),Layer::Surface},1},
        {{SymbolId("CHoverTruck"),Layer::Underground},1},{{SymbolId("CDrillTruck"),Layer::Underground},1},
        {{SymbolId("CHoverJet"),Layer::Orbit},1},{{SymbolId("CCryoFarm"),Layer::Surface},1},
        {{SymbolId("CMatterConverter"),Layer::Surface},1},{{SymbolId("CVehicleFactory"),Layer::Surface},1},
        {{SymbolId("CSurfaceElevator"),Layer::Surface},1},{{SymbolId("CUndergroundElevator"),Layer::Underground},1},
        {{SymbolId("COutpost"),Layer::Surface},1},{{SymbolId("COutpost"),Layer::Orbit},1}
    };
    CHECK(Inventory[0]==Expected&&Inventory[1]==Expected);
    // The open test map permits exact mirrored surface deployments.
    for(const auto& Blue:M.Objects()){
        const auto* P=M.Positions().Find(Blue.first);
        if(P->Owner||P->Battlefield!=Layer::Surface)continue;
        const auto Mirror=std::find_if(M.Objects().begin(),M.Objects().end(),[&](const auto& Red){
            const auto* Q=M.Positions().Find(Red.first);
            return Q->Owner==1&&Q->Battlefield==P->Battlefield&&Q->X==-P->X&&Q->Y==-P->Y&&
                   Red.second.Native.NativeType()==Blue.second.Native.NativeType();
        });
        CHECK(Mirror!=M.Objects().end());
    }
    CHECK(M.Economy(0).Snapshot()==M.Economy(1).Snapshot());
    CHECK(M.AssemblyState().Units.size()==4&&M.AssemblyState().Crews.size()==4);
    std::set<uint32_t> Crews;
    std::array<unsigned,2> StarterIndex{};
    for(const auto& Entry:M.AssemblyState().Units){
        const auto Id=Entry.first;
        const auto Owner=M.Find(Id)->Native.Owner();
        const auto Slot=Owner?GuestSlot:HostSlot;
        const auto& U=Entry.second;
        const auto& F=M.Battle().World.Fighters[M.Battle().Index(Id)];
        CHECK(U.Crew&&Crews.insert(U.Crew).second);
        const auto& Crew=M.AssemblyState().Crews.at(U.Crew);
        CHECK(Crew.Unit==Id&&Crew.Owner==Owner&&!Crew.Lost&&!Crew.Field&&Crew.Health==40);
        CHECK(F.NativeParts&&F.ArmAttached&&F.LeftArmAttached&&F.LegsAttached);
        const auto Arms=PartCatalog::StartingArms(Slot,StarterIndex[Owner]++);
        const std::array<uint32_t,4> Loadout={Arms[0],Arms[1],
                                             SymbolId("CBasicLegs"),SymbolId("CBasicTorso")};
        for(size_t K=0;K<Loadout.size();++K){
            CHECK(U.Parts[K].Type==Loadout[K]&&U.Parts[K].Slot==Slot);
            if(K<2)CHECK(PartCatalog::Starter(Loadout[K],Slot));
            CHECK(F.Health[K]==F.MaximumHealth[K]&&F.Health[K]==EntityTypeCatalog::Parameters(Loadout[K],Slot)->MaximumHealth);
        }
        CHECK(F.Health[0]==F.ArmHealth&&F.Health[3]==F.HullHealth);
    }
    const auto& Links=M.TerrainState().Links;
    CHECK(Links.size()==8);
    using Route=std::tuple<Passage,Layer,Layer,uint32_t>;
    std::array<std::multiset<Route>,2> Routes;
    for(const auto& L:Links){
        CHECK(L.Owner<2&&M.Find(L.Source)->Native.Owner()==L.Owner);
        CHECK(M.Positions().Find(L.Source)->Battlefield==L.From);
        if(L.Mode==Passage::Elevator){
            CHECK(M.Find(L.Destination)&&M.Find(L.Destination)->Native.Owner()==L.Owner);
            CHECK(M.Positions().Find(L.Destination)->Battlefield==L.To);
        }
        Routes[L.Owner].emplace(L.Mode,L.From,L.To,L.Duration);
    }
    CHECK(Routes[0]==Routes[1]&&Routes[0].size()==4);
    std::set<std::tuple<Passage,Layer,Layer>> Directions;
    for(const auto& [Mode,From,To,Duration]:Routes[0]){
        CHECK(Duration>0);Directions.emplace(Mode,From,To);
    }
    CHECK(Directions.contains({Passage::Elevator,Layer::Surface,Layer::Underground}));
    CHECK(Directions.contains({Passage::Elevator,Layer::Underground,Layer::Surface}));
    CHECK(Directions.contains({Passage::Launch,Layer::Surface,Layer::Orbit}));
    CHECK(Directions.contains({Passage::Launch,Layer::Orbit,Layer::Surface}));
    const auto& Primary=M.TerrainState().Primary;
    CHECK(bool(Primary[0])==bool(Primary[1]));
    if(Primary[0]){
        CHECK(M.Find(Primary[0])->Native.Owner()==0&&M.Find(Primary[1])->Native.Owner()==1);
        CHECK(M.Positions().Find(Primary[0])->Battlefield==M.Positions().Find(Primary[1])->Battlefield);
    }
    auto Travel=std::make_unique<MatchState>(M);
    std::array<uint32_t,2> Chosen{};
    for(const auto& L:Links)if(L.Mode==Passage::Launch&&L.From==Layer::Orbit){
        Chosen[L.Owner]=L.Source;
        CHECK(Travel->Submit({Travel->Tick()+1,Travel->NextSequence(L.Owner),L.Owner,L.Source,Order::Primary})==Result::Accepted);
    }
    Travel->Step();
    CHECK(Chosen[0]&&Chosen[1]&&Travel->TerrainState().Primary[0]==Chosen[0]&&Travel->TerrainState().Primary[1]==Chosen[1]);
    const auto& Deposits=M.BaseState().Deposits;
    CHECK(Deposits.size()==4);
    for(auto L:{Layer::Surface,Layer::Underground}){
        std::vector<BaseSystems::Deposit> Pair;
        for(const auto& D:Deposits)if(D.Layer==L)Pair.push_back(D);
        CHECK(Pair.size()==2&&Pair[0].Stock>0&&Pair[0].Stock==Pair[1].Stock&&Pair[0].Capacity==Pair[1].Capacity);
        const auto Opposite=M.Navigation(L).Inflated(200).Nearest({-Pair[0].X,-Pair[0].Y});
        CHECK(Pair[1].X==Opposite.X&&Pair[1].Y==Opposite.Y);
    }
}

int main()
{
    // EOS carries the same framed stream in reliable ordered <=1170-byte packets.
    // Include compressed snapshot envelopes, coalesced frames and a lost chunk.
    {
        const std::vector<uint8_t> Payload(6000,0x5a);
        const auto Frame=Wire::Frame(Wire::Type::CompressedSnapshot,Payload);
        std::vector<uint8_t> Stream,Decoded;Wire::Type Kind{};
        for(size_t At=0;At<Frame.size();At+=1170)
        {
            const auto End=std::min(At+1170,Frame.size());
            Stream.insert(Stream.end(),Frame.begin()+At,Frame.begin()+End);
            const auto Result=Wire::Take(Stream,Kind,Decoded);
            CHECK(Result==(End==Frame.size()?Wire::Parse::Ready:Wire::Parse::More));
        }
        CHECK(Kind==Wire::Type::CompressedSnapshot&&Decoded==Payload&&Stream.empty());
        Stream=Frame;Stream.insert(Stream.end(),Frame.begin(),Frame.end());
        CHECK(Wire::Take(Stream,Kind,Decoded)==Wire::Parse::Ready&&Stream==Frame);
        CHECK(Wire::Take(Stream,Kind,Decoded)==Wire::Parse::Ready&&Stream.empty());
        Stream=Frame;Stream.erase(Stream.begin()+1170,Stream.begin()+2340);
        Stream.insert(Stream.end(),Frame.begin(),Frame.end());
        CHECK(Wire::Take(Stream,Kind,Decoded)==Wire::Parse::Invalid);
    }
    GridNavigation G;G.Width=160;G.Cell=150;G.Blocked.resize(25600);G.Occluded.resize(25600);
    {
        MatchState Custom;CHECK(MultiplayerScenario(G,Custom,2,0));
        CheckStartingFormation(Custom,2,0);
        MatchState Restored;CHECK(Restored.Load(Custom.Save())&&Restored.Hash()==Custom.Hash());
        CHECK(!MultiplayerScenario(G,Custom,3,0)&&!MultiplayerScenario(G,Custom,0,3));
        CHECK(MultiplayerScenario(G,Custom,1,2));CheckStartingFormation(Custom,1,2);
    }
    MatchState M;CHECK(MultiplayerScenario(G,M));CHECK(M.PlayerControlled()==3);CheckStartingFormation(M,0,0);
    CHECK(M.HasCore(0)&&M.HasCore(1));CHECK(M.Battle().Enabled&&M.BaseState().Enabled&&M.TerrainState().Enabled);
    for(const auto& E:M.Objects())CHECK(E.second.Target==0&&!M.Positions().Find(E.first)->Moving);
    for(uint8_t A=0;A<=LastOrder;++A)
    {
        MatchCommand C{123,456,7,1,Order(A),-5000,6500,3},Decoded;
        uint64_t Request=0;const auto B=Wire::Command(12,C);CHECK(Wire::ReadCommand(B,Request,Decoded));
        CHECK(Request==12&&Decoded.Entity==1&&Decoded.Action==C.Action&&Decoded.X==-5000&&Decoded.Y==6500&&Decoded.Target==3);
        CHECK(Decoded.Player==0&&Decoded.Tick==0&&Decoded.Sequence==0);
    }
    auto Bad=Wire::Command(1,{});Bad[12]=255;MatchCommand C;uint64_t Req=0;CHECK(!Wire::ReadCommand(Bad,Req,C));
    CHECK(!Wire::PlayableOrder(Order::Restart)&&!Wire::PlayableOrder(Order::Sever)&&!Wire::PlayableOrder(Order::Hold));
    CHECK(Wire::PlayableOrder(Order::PowerPulse));CHECK(Wire::PlayableOrder(Order::JetFlight));
    CHECK(Wire::PlayableOrder(Order::InstallRailTurret)&&Wire::PlayableOrder(Order::RailShot));
    CHECK(Wire::PlayableOrder(Order::InstallReconTurret)&&Wire::PlayableOrder(Order::CancelReconTurret)&&Wire::PlayableOrder(Order::ReconSalvo)&&Wire::PlayableOrder(Order::DefenseDisc));
    CHECK(Wire::PlayableOrder(Order::InstallWallTurret)&&Wire::PlayableOrder(Order::CancelWallTurret));
    CHECK(Wire::PlayableOrder(Order::FieldFit)&&Wire::PlayableOrder(Order::Build)&&Wire::PlayableOrder(Order::Queue));
    auto Send=[&](uint8_t Player,uint32_t Id,Order Action,int X=0,int Y=0,uint32_t Target=0)
    {return M.Submit({M.Tick()+1,M.NextSequence(Player),Player,Id,Action,X,Y,Target});};
    CHECK(Send(0,5,Order::Move,-2400,0)==Result::Accepted);
    CHECK(Send(1,20,Order::Move,2400,0)==Result::Accepted);
    CHECK(Send(1,6,Order::Move,6000,-5000)==Result::Accepted);
    CHECK(Send(0,22,Order::Move,-5000,6000)==Result::Accepted);
    for(int T=0;T<100;++T)M.Step();
    CHECK(M.Positions().Find(5)->X==-2400&&M.Positions().Find(20)->X==2400);
    CHECK(M.Positions().Find(6)->X==6000&&M.Positions().Find(22)->X==-5000);
    CHECK(Send(1,1,Order::Move)==Result::Ownership);
    CHECK(Send(0,3,Order::Move)==Result::Ownership);
    CHECK(Send(0,1,Order::EjectArm,0)==Result::Accepted);
    CHECK(Send(1,3,Order::EjectArm,0)==Result::Accepted);M.Step();
    CHECK(!M.Positions().Find(2)->Moving&&!M.Positions().Find(4)->Moving);
    CHECK(M.Find(1)->Detached&1);CHECK(M.Find(3)->Detached&1);
    CHECK(M.PartsState().Parts.size()==2);
    MatchState Restored;CHECK(Restored.Load(M.Save())&&Restored.PlayerControlled()==3&&Restored.Hash()==M.Hash());
    // v20 snapshots have no player mask and must retain the prior local-player rule.
    auto Legacy=Legacy20(M);
    CHECK(Restored.Load(Legacy)&&Restored.PlayerControlled()==1);
    // Director correction: an idle remote player returns fire after an impact.
    auto& Space=const_cast<FatigueMatch::World&>(M.Positions());Space.SetPosition(1,-1000,0);Space.SetPosition(3,0,0);
    CHECK(Send(0,1,Order::Target,0,0,3)==Result::Accepted);
    const int Index=M.Battle().Index(3),Before=M.Battle().World.Fighters[Index].Health[3];
    for(int T=0;T<300;++T)M.Step();
    CHECK(M.Battle().World.Fighters[Index].Shots>0||M.Battle().World.Fighters[Index].Attacks>0);
    CHECK(M.Battle().World.Fighters[Index].Health[3]<Before||M.Battle().World.Fighters[Index].Health[1]<M.Battle().World.Fighters[Index].MaximumHealth[1]);
    CHECK(Restored.Load(M.Save())&&Restored.Hash()==M.Hash());
    std::puts("PASS LAN gameplay command catalog, ownership, mirrored inventories, economies, fully equipped/crewed Combots, layer routes, deposits, faction selection, arm eject, v21/v20 snapshots and explicit remote-player control");
}
