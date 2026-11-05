#include "Game/MatchState.h"
#include "Game/MatchSession.h"
#include "Game/MatchWire.h"
#include "Game/DevelopmentScenario.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
using namespace FatigueGame;
using FatigueMatch::Kind;using FatigueMatch::Layer;using FatigueMatch::Result;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
void Setup(MatchState& M)
{
    for(uint8_t Player=0;Player<8;++Player)CHECK(M.InitializePlayer(Player,100,5000,100,10000));
    CHECK(M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CGunTank"),0,0,10)==1);
    CHECK(M.Spawn(1,0,Kind::GroundVehicle,Layer::Underground,SymbolId("CHoverTruck"),0,0,20)==2);
    CHECK(M.Spawn(2,0,Kind::Aircraft,Layer::Orbit,SymbolId("CHoverJet"),0,0,30)==3);
    CHECK(M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CCryoFarm"),1000,1000,0,true,1)==4);
    CHECK(M.ApplyHit(1,SymbolId("TankBullet_UnitParams"),0));
}
int main()
{
    GridNavigation Grid;Grid.Width=20;Grid.Minimum=-3000;Grid.Blocked.resize(400);
    for(int Y=1;Y<19;++Y)Grid.Blocked[Y*20+10]=1;
    const auto Detour=Grid.Path({-1000,0},{1000,0});CHECK(Detour.size()>=2&&!Grid.Clear({-1000,0},{1000,0}));
    for(auto P:Detour)CHECK(Grid.Free(P.X,P.Y));CHECK(!Grid.Path({-1000,0},{150,150}).empty());
    // No acquisition at startup, on weapon change, or while moving near an enemy.
    {GridNavigation Open;Open.Width=40;Open.Minimum=-6000;Open.Blocked.resize(1600);auto M=DevelopmentScenario();CHECK(M.EnableDevelopmentBattle(Open));
        for(int I=0;I<180;++I)M.Step();for(int I=0;I<4;++I)CHECK(M.Battle().World.Fighters[I].Shots==0&&M.Battle().World.Fighters[I].Attacks==0);
        CHECK(M.Submit({M.Tick()+1,1,0,2,Order::Weapon,1})==Result::Accepted);for(int I=0;I<90;++I)M.Step();CHECK(M.Find(2)->Target==0&&M.Battle().World.Fighters[2].Shots==0);
        CHECK(M.Submit({M.Tick()+1,2,0,2,Order::Move,1000,300})==Result::Accepted);for(int I=0;I<240;++I)M.Step();CHECK(M.Find(2)->Target==0&&M.Battle().World.Fighters[2].Shots==0&&M.Battle().World.Fighters[1].Shots==0);
        CHECK(M.Submit({M.Tick()+1,3,0,2,Order::Target,0,0,4})==Result::Accepted);for(int I=0;I<160;++I)M.Step();CHECK(M.Battle().World.Fighters[2].Shots>0&&M.Find(4)->Target==2);
        const int BeforeMoveShots=M.Battle().World.Fighters[2].Shots;CHECK(M.Submit({M.Tick()+1,4,0,2,Order::Move,-2000,-1000})==Result::Accepted);for(int I=0;I<90;++I)M.Step();CHECK(M.Find(2)->Target==0&&M.Battle().World.Fighters[2].Shots==BeforeMoveShots);
        CHECK(M.Submit({M.Tick()+1,5,0,2,Order::Stop})==Result::Accepted);CHECK(M.Submit({M.Tick()+1,6,0,2,Order::Weapon,0})==Result::Accepted);M.Step();CHECK(M.Find(2)->Target==0&&M.Battle().World.Fighters[2].Held);
        const int Shots=M.Battle().World.Fighters[2].Shots;for(int I=0;I<60;++I)M.Step();CHECK(M.Battle().World.Fighters[2].Shots==Shots);
    }
    {GridNavigation Open;Open.Width=40;Open.Minimum=-6000;Open.Blocked.resize(1600);auto M=DevelopmentScenario();CHECK(M.EnableDevelopmentBattle(Open));const auto Enemy=M.Spawn(1,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CHoverTruck"),4000,3000,10);CHECK(Enemy>0);
        CHECK(M.Submit({1,1,0,1,Order::Target,0,0,Enemy})==Result::InvalidOrder);
        const auto Before=M.Save();auto BadTarget=Before;StateReader NativeLayout{BadTarget};NativeLayout.Offset=69;const auto SpatialLength=NativeLayout.Get(4);const size_t TargetOffset=NativeLayout.Offset+SpatialLength+8*7*4+8*8+4+61;for(int J=0;J<4;++J)BadTarget[TargetOffset+J]=uint8_t(Enemy>>(8*J));std::vector<uint8_t> Body(BadTarget.begin(),BadTarget.end()-8);const auto Footer=StateHash(Body);for(int J=0;J<8;++J)BadTarget[BadTarget.size()-8+J]=uint8_t(Footer>>(8*J));CHECK(!M.Load(BadTarget)&&M.Save()==Before);
        auto Defensive=M;const_cast<MatchState::Object*>(Defensive.Find(1))->Target=Enemy;Defensive.Step();CHECK(Defensive.Find(1)->Target==0);

        CHECK(M.Submit({1,1,0,5,Order::Move,3000,2000})==Result::Accepted);M.Step();CHECK(M.Find(5)->Route.size()>0);CHECK(M.ApplyHit(5,SymbolId("TankBullet_UnitParams"),0,1000));M.Step();const auto* P=M.Positions().Find(5);const int X=P->X,Y=P->Y;for(int I=0;I<60;++I)M.Step();CHECK(!P->Moving&&P->X==X&&P->Y==Y&&M.Find(5)->Route.empty()&&!M.Find(5)->UserMove);
    }
    // Reach the destination around a wall, with every blue mech, rather than
    // accepting a route that oscillates forever. Other units remain stopped.
    for(uint32_t Unit=1;Unit<=3;++Unit){auto M=DevelopmentScenario();CHECK(M.EnableDevelopmentBattle(Grid));uint64_t Sequence=0;
        for(uint32_t Id=1;Id<=3;++Id)CHECK(M.Submit({1,++Sequence,0,Id,Order::Stop})==Result::Accepted);
        CHECK(M.Submit({1,++Sequence,0,1,Order::Hold,1})==Result::Accepted);
        CHECK(M.Submit({1,++Sequence,0,Unit,Order::Move,1100,-700})==Result::Accepted);
        bool Arrived=false,Diagonal=false;int OldX=M.Positions().Find(Unit)->X,OldY=M.Positions().Find(Unit)->Y;
        for(int Frame=0;Frame<1800;++Frame){M.Step();const auto* P=M.Positions().Find(Unit);if(!Grid.Free(P->X,P->Y))std::fprintf(stderr,"blocked unit %u frame %d xy %d %d old %d %d route %zu\n",Unit,Frame,P->X,P->Y,OldX,OldY,M.Find(Unit)->Route.size());CHECK(Grid.Free(P->X,P->Y));if(P->X!=OldX&&P->Y!=OldY)Diagonal=true;OldX=P->X;OldY=P->Y;if(std::abs(P->X-1100)+std::abs(P->Y+700)<30){Arrived=true;break;}}
        CHECK(Arrived&&Diagonal);CHECK(M.Submit({M.Tick()+1,++Sequence,0,Unit,Order::Stop})==Result::Accepted);M.Step();
        CHECK(M.Submit({M.Tick()+1,++Sequence,0,Unit,Order::Weapon,1})==Result::Accepted);CHECK(M.Submit({M.Tick()+1,++Sequence,0,Unit,Order::Target,0,0,4})==Result::Accepted);
        for(int F=0;F<220;++F)M.Step();const auto& Fighter=M.Battle().World.Fighters[M.Battle().Index(Unit)];CHECK(!Fighter.Held&&Fighter.Mode==1&&Fighter.RangedWeapon==CombatSample::Weapon::Missile&&Fighter.Shots>0);
    }
    {GridNavigation Open;Open.Width=40;Open.Minimum=-6000;Open.Blocked.resize(1600);auto M=DevelopmentScenario();CHECK(M.EnableDevelopmentBattle(Open));uint64_t Sequence=0;
        CHECK(M.Submit({1,++Sequence,0,1,Order::Hold,1})==Result::Accepted);
        for(int Pass=0;Pass<3;++Pass){const int GX=Pass%2?-1800:-4500,GY=Pass%2?1500:-3500;
            for(uint32_t Id=1;Id<=3;++Id)CHECK(M.Submit({M.Tick()+1,++Sequence,0,Id,Order::Move,GX,GY+int(Id-1)*340})==Result::Accepted);
            for(int Frame=0;Frame<600;++Frame)M.Step();
            for(uint32_t Id=1;Id<=3;++Id){const auto* P=M.Positions().Find(Id);if(std::hypot(double(P->X-GX),double(P->Y-GY-int(Id-1)*340))>=60)std::fprintf(stderr,"group pass %d id %u xy %d,%d goal %d,%d route %zu user %d\n",Pass,Id,P->X,P->Y,GX,GY+int(Id-1)*340,M.Find(Id)->Route.size(),M.Find(Id)->UserMove);CHECK(std::hypot(double(P->X-GX),double(P->Y-GY-int(Id-1)*340))<60);CHECK(!M.Find(Id)->UserMove);}
        }
    }
    auto Combined=DevelopmentScenario();CHECK(Combined.EnableDevelopmentBattle(Grid));MatchSession Combat;Combat.Begin(Combined);
    CHECK(!Combat.ApplyHit(1,SymbolId("TankBullet_UnitParams"),0));
    for(int I=0;I<60;++I)Combat.Step();CHECK(Combat.State().Battle().World.Tick==60);
    CHECK(Combat.Submit({61,1,0,1,Order::Sever,0,0,0})==Result::Accepted);CHECK(Combat.Submit({61,2,0,1,Order::Sever,1,0,0})==Result::Accepted);CHECK(Combat.Submit({61,3,0,1,Order::Sever,2,0,0})==Result::Accepted);Combat.Step();
    CHECK(Combat.Find(1)->Detached==7);CHECK(Combat.Submit({62,4,0,1,Order::Move,0,0,0})==Result::InvalidOrder);
    const auto CombinedSave=Combat.Save();MatchSession CombinedLoaded;CHECK(CombinedLoaded.Load(CombinedSave)&&CombinedLoaded.Save()==CombinedSave&&CombinedLoaded.CheckReplay());
    CHECK(Combat.Submit({62,4,0,1,Order::Restart,0,0,0})==Result::Accepted);Combat.Step();CHECK(Combat.Find(1)->Detached==0&&Combat.CheckReplay());
    const MatchCommand PacketCommand{0,0,0,37,Order::Move,-123,456,0};
    const auto Payload=Wire::Command(1,PacketCommand);const auto Packet=Wire::Frame(Wire::Type::Command,Payload);
    Wire::Type PacketKind;std::vector<uint8_t> Decoded;
    for(size_t Size=0;Size<Packet.size();++Size){std::vector<uint8_t> Partial(Packet.begin(),Packet.begin()+Size);CHECK(Wire::Take(Partial,PacketKind,Decoded)==Wire::Parse::More);}
    auto Stream=Packet;Stream.insert(Stream.end(),Packet.begin(),Packet.end());
    CHECK(Wire::Take(Stream,PacketKind,Decoded)==Wire::Parse::Ready&&PacketKind==Wire::Type::Command&&Decoded==Payload&&Stream==Packet);
    uint64_t Request=0;MatchCommand DecodedCommand;CHECK(Wire::ReadCommand(Decoded,Request,DecodedCommand)&&Request==1&&DecodedCommand.Entity==37&&DecodedCommand.X==-123&&DecodedCommand.Y==456);
    CHECK(Wire::Take(Stream,PacketKind,Decoded)==Wire::Parse::Ready&&Stream.empty());
    auto Corrupt=Packet;Corrupt.back()^=1;CHECK(Wire::Take(Corrupt,PacketKind,Decoded)==Wire::Parse::Invalid);
    Corrupt=Packet;for(int I=8;I<12;++I)Corrupt[I]=255;CHECK(Wire::Take(Corrupt,PacketKind,Decoded)==Wire::Parse::Invalid);
    Corrupt=Packet;Corrupt[4]=2;CHECK(Wire::Take(Corrupt,PacketKind,Decoded)==Wire::Parse::Invalid);
    CHECK(!Wire::ReadCommand({},Request,DecodedCommand));
    MatchState A,B;Setup(A);Setup(B);const auto Initial=A.Save();
    MatchState Scheduling;Setup(Scheduling);
    CHECK(Scheduling.Submit({100,1,0,1,Order::Move,10,10,0})==Result::Accepted);
    CHECK(Scheduling.Submit({50,2,0,1,Order::Stop,0,0,0})==Result::Tick);
    CHECK(Scheduling.Submit({100,2,0,1,Order::Stop,0,0,0})==Result::Accepted);
    MatchCommand C0{1,1,0,1,Order::Move,3000,0,0};
    MatchCommand C1{1,1,1,2,Order::Move,3000,0,0};
    MatchCommand C2{1,1,2,3,Order::Move,3000,0,0};
    for(const auto& C:{C0,C1,C2})CHECK(A.Submit(C)==Result::Accepted);
    for(const auto& C:{C2,C0,C1})CHECK(B.Submit(C)==Result::Accepted);
    CHECK(A.Submit(C0)==Result::Sequence);
    CHECK(A.Submit({1,2,0,2,Order::Move,1,1,0})==Result::Ownership);
    CHECK(A.Submit({1,2,0,4,Order::Move,1,1,0})==Result::InvalidOrder);
    CHECK(A.Hash()==B.Hash());A.Step();B.Step();
    CHECK(A.Positions().Find(1)->X==10&&A.Positions().Find(2)->X==20&&A.Positions().Find(3)->X==30);
    CHECK(A.Find(1)->Native.HealthState().Health<95&&A.Economy(0).AvailableManpower()==95);
    CHECK(A.Submit({100,2,0,1,Order::Stop,0,0,0})==Result::Accepted);
    CHECK(B.Submit({100,2,0,1,Order::Stop,0,0,0})==Result::Accepted);
    for(int i=0;i<50;++i){A.Step();B.Step();}
    CHECK(A.Find(4)->Native.ConstructionPercentage()>0&&A.Economy(0).Metajoules()<5000);
    const auto Mid=A.Save();MatchState Restored;CHECK(Restored.Load(Mid));CHECK(Restored.Hash()==A.Hash());
    const auto Hash=Restored.Hash();
    for(size_t Size=0;Size<Mid.size();++Size)
    {auto Truncated=Mid;Truncated.resize(Size);CHECK(!Restored.Load(Truncated));CHECK(Restored.Hash()==Hash);}
    auto Bad=Mid;Bad[100]^=1;CHECK(!Restored.Load(Bad));CHECK(Restored.Hash()==Hash);
    Bad=Mid;Bad.push_back(1);CHECK(!Restored.Load(Bad));
    // Recompute the integrity footer to exercise semantic validation too.
    StateReader Layout{Mid};Layout.Offset=69;const auto SpatialBytes=Layout.Get(4);
    const size_t BanksStart=Layout.Offset+SpatialBytes;
    const size_t FirstNative=BanksStart+8*7*4+8*8+4;
    auto RepairFooter=[](std::vector<uint8_t>& Bytes)
    {std::vector<uint8_t> Body(Bytes.begin(),Bytes.end()-8);const uint64_t Footer=StateHash(Body);for(int i=0;i<8;++i)Bytes[Bytes.size()-8+i]=uint8_t(Footer>>(8*i));};
    Bad=Mid;for(int i=0;i<4;++i)Bad[FirstNative+4+i]=0xff;RepairFooter(Bad);CHECK(!Restored.Load(Bad)); // Unknown native class.
    Bad=Mid;Bad[BanksStart+2]=0x80;Bad[BanksStart+3]=0x7f;RepairFooter(Bad);CHECK(!Restored.Load(Bad)); // Infinite resource field.
    A.SetPaused(true);const auto Tick=A.Tick();const auto Paused=A.Save();MatchState PauseRestored;CHECK(PauseRestored.Load(Paused));
    A.Step();PauseRestored.Step();CHECK(A.Tick()==Tick&&A.Hash()==PauseRestored.Hash());A.SetPaused(false);
    for(int i=0;i<1800;++i){A.Step();B.Step();Restored.Step();CHECK(A.Hash()==B.Hash());CHECK(A.Hash()==Restored.Hash());}
    CHECK(A.Positions().Find(1)->X==990&&A.Positions().Find(2)->X==3000&&A.Positions().Find(3)->X==3000);
    CHECK(!A.Find(4)->Native.IsUnderConstruction());CHECK(A.Economy(0).Metajoules()==4550);
    MatchState Replay;CHECK(Replay.Load(Initial));for(const auto& C:A.CommandHistory())CHECK(Replay.Submit(C)==Result::Accepted);
    while(Replay.Tick()<A.Tick())Replay.Step();CHECK(Replay.Hash()==A.Hash());
    CHECK(A.Spawn(7,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CGunTank"),0,0,10)==5);
    const auto Final=A.Save();MatchState FinalRestored;CHECK(FinalRestored.Load(Final));CHECK(FinalRestored.Hash()==A.Hash());
    MatchState Seed;Setup(Seed);MatchSession Session;Session.Begin(Seed);
    CHECK(Session.Submit({1,1,0,1,Order::Move,2000,0,0})==Result::Accepted);
    for(int i=0;i<10;++i)Session.Step();
    const uint32_t Spawned=Session.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CGunTank"),0,0,10);CHECK(Spawned==5);
    CHECK(Session.ApplyHit(Spawned,SymbolId("TankBullet_UnitParams"),0));
    Session.SetPaused(true);const auto PausedTick=Session.Tick();for(int i=0;i<5;++i)Session.Step();CHECK(Session.Tick()==PausedTick&&Session.CheckReplay());
    Session.SetPaused(false);CHECK(Session.Submit({11,2,0,Spawned,Order::Move,500,500,0})==Result::Accepted);
    for(int i=0;i<3700;++i)Session.Step();
    CHECK(Session.Submit({Session.Tick()+1,3,0,Spawned,Order::Stop,0,0,0})==Result::Accepted);
    Session.Step();CHECK(Session.CheckReplay());
    const auto Tape=Session.Save();MatchSession SessionLoaded;CHECK(SessionLoaded.Load(Tape));CHECK(SessionLoaded.CheckReplay());CHECK(SessionLoaded.Save()==Tape);
    const auto SessionBefore=SessionLoaded.Save();auto BadTape=Tape;BadTape.back()^=1;CHECK(!SessionLoaded.Load(BadTape));CHECK(SessionLoaded.Save()==SessionBefore);
    std::printf("PASS repeated close-group destinations, all-blue wall arrival and stop-to-weapon attack; integrated three-layer native entities/health/economy/construction, authority, pending commands, %zu truncated saves, pause, replay and 1800 resumed ticks\n",Mid.size());
}
