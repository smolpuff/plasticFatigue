#include "Game/MultiplayerScenario.h"
#include "Game/MatchWire.h"
#include <cstdio>
#include <cstdlib>
using namespace FatigueGame;
using FatigueMatch::Result;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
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
    MatchState M;CHECK(MultiplayerScenario(G,M));CHECK(M.PlayerControlled()==3);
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
    auto Legacy=M.Save();Legacy.erase(Legacy.end()-8-M.Objects().size(),Legacy.end()-8);Legacy.erase(Legacy.end()-9);Legacy[3]=0x4b;
    Legacy.resize(Legacy.size()-8);StateWriter Footer;Footer.Put(StateHash(Legacy),8);Legacy.insert(Legacy.end(),Footer.Bytes.begin(),Footer.Bytes.end());
    CHECK(Restored.Load(Legacy)&&Restored.PlayerControlled()==1);
    // Director correction: an idle remote player returns fire after an impact.
    auto& Space=const_cast<FatigueMatch::World&>(M.Positions());Space.SetPosition(1,-1000,0);Space.SetPosition(3,0,0);
    CHECK(Send(0,1,Order::Target,0,0,3)==Result::Accepted);
    const int Index=M.Battle().Index(3),Before=M.Battle().World.Fighters[Index].Health[3];
    for(int T=0;T<300;++T)M.Step();
    CHECK(M.Battle().World.Fighters[Index].Shots>0||M.Battle().World.Fighters[Index].Attacks>0);
    CHECK(M.Battle().World.Fighters[Index].Health[3]<Before||M.Battle().World.Fighters[Index].Health[1]<M.Battle().World.Fighters[Index].MaximumHealth[1]);
    CHECK(Restored.Load(M.Save())&&Restored.Hash()==M.Hash());
    std::puts("PASS LAN gameplay command catalog, ownership, two-player seed, arm eject, v21/v20 snapshots and explicit remote-player control");
}
