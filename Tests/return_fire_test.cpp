#include "Game/MultiplayerScenario.h"
#include <cstdio>
#include <cstdlib>
using namespace FatigueGame;
using FatigueMatch::Result;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
MatchState Scenario()
{
    GridNavigation G;G.Width=160;G.Cell=150;G.Blocked.resize(25600);G.Occluded.resize(25600);
    MatchState M;CHECK(MultiplayerScenario(G,M));
    auto& Space=const_cast<FatigueMatch::World&>(M.Positions());
    Space.SetPosition(1,-1800,0);Space.SetPosition(3,0,0);return M;
}
Result Send(MatchState& M,uint8_t Player,uint32_t Unit,Order Action,int X=0,int Y=0,uint32_t Target=0)
{return M.Submit({M.Tick()+1,M.NextSequence(Player),Player,Unit,Action,X,Y,Target});}
void UntilHit(MatchState& M)
{
    CHECK(Send(M,0,1,Order::Target,0,0,3)==Result::Accepted);
    for(int T=0;T<300&&!M.Find(3)->ReturningFire;++T)M.Step();
    CHECK(M.Find(3)->ReturningFire&&M.Find(3)->Target==1);
}
int main()
{
    auto M=Scenario();
    for(int T=0;T<90;++T)M.Step();
    CHECK(!M.Find(3)->Target&&M.Battle().World.Fighters[M.Battle().Index(3)].Shots==0);
    CHECK(Send(M,1,3,Order::Stop)==Result::Accepted);M.Step();
    UntilHit(M);
    const auto* At=M.Positions().Find(3);const int X=At->X,Y=At->Y;
    MatchState Saved;CHECK(Saved.Load(M.Save())&&Saved.Hash()==M.Hash()&&Saved.Find(3)->ReturningFire);
    for(int T=0;T<60;++T){M.Step();Saved.Step();CHECK(M.Hash()==Saved.Hash());}
    CHECK(M.Battle().World.Fighters[M.Battle().Index(3)].Shots>0);
    CHECK(M.Positions().Find(3)->X==X&&M.Positions().Find(3)->Y==Y);
    // The attacker leaving range ends defensive fire without pursuit/acquisition.
    auto& Space=const_cast<FatigueMatch::World&>(M.Positions());Space.SetPosition(1,-6000,0);M.Step();
    CHECK(!M.Find(3)->ReturningFire&&!M.Find(3)->Target&&!M.Positions().Find(3)->Moving);
    M=Scenario();UntilHit(M);
    CHECK(Send(M,1,3,Order::Move,1000,0)==Result::Accepted);M.Step();
    CHECK(!M.Find(3)->ReturningFire&&!M.Find(3)->Target&&M.Find(3)->UserMove);
    M=Scenario();
    const_cast<FatigueMatch::World&>(M.Positions()).SetPosition(2,1800,0);M.Step();
    CHECK(Send(M,1,3,Order::Target,0,0,2)==Result::Accepted);
    CHECK(Send(M,0,1,Order::Target,0,0,3)==Result::Accepted);
    for(int T=0;T<90;++T)M.Step();
    CHECK(!M.Find(3)->ReturningFire&&M.Find(3)->Target==2);
    M=Scenario();CHECK(Send(M,1,3,Order::Move,0,5000)==Result::Accepted);
    CHECK(Send(M,0,1,Order::Target,0,0,3)==Result::Accepted);
    for(int T=0;T<90;++T)M.Step();
    CHECK(!M.Find(3)->ReturningFire&&!M.Find(3)->Target);
    std::puts("PASS impact-triggered return fire, stationary defense, no spontaneous attack/chase, move/target priority and snapshot continuation");
}
