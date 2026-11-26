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
    // A scouted enemy can be shot beyond its own 2400cm sight radius.
    // The actual hit must still let an AI defender identify and shoot its source.
    M=Scenario();M.SetPlayerControlled(1);
    const auto Attacker=M.AddDevelopmentCombot(1,0,0);
    const auto Defender=M.AddDevelopmentCombot(0,3000,0,1);
    CHECK(Attacker&&Defender);
    auto& Positions=const_cast<FatigueMatch::World&>(M.Positions());
    for(const auto& E:M.Objects())if(E.first!=Attacker&&E.first!=Defender)Positions.SetPosition(E.first,-9000,-9000);
    Positions.SetPosition(2,3000,1800);auto& TestDiscovery=const_cast<ExplorationState&>(M.ExplorationData(FatigueMatch::Layer::Surface));std::fill(TestDiscovery.Owners.begin(),TestDiscovery.Owners.end(),uint8_t(0));M.Step();
    CHECK(M.VisibleTo(0,Defender)&&!M.VisibleTo(1,Attacker));
    const auto AI=M.Battle().Index(Attacker),DI=M.Battle().Index(Defender);
    const auto InitialHP=M.Battle().World.Fighters[AI].Health;
    CHECK(Send(M,0,Attacker,Order::Target,0,0,Defender)==Result::Accepted);
    for(int T=0;T<90&&!M.Find(Defender)->ReturningFire;++T)M.Step();
    CHECK(M.Find(Defender)->ReturningFire&&M.Find(Defender)->Target==Attacker);
    CHECK(!M.VisibleTo(1,Attacker));
    MatchState AIReplay;CHECK(AIReplay.Load(M.Save())&&AIReplay.Hash()==M.Hash());
    for(int T=0;T<120;++T){M.Step();AIReplay.Step();CHECK(M.Hash()==AIReplay.Hash());}
    const auto& HitPlayer=M.Battle().World.Fighters[AI];
    CHECK(M.Battle().World.Fighters[DI].Shots>0&&HitPlayer.Health[0]<InitialHP[0]);
    CHECK(!M.Battle().World.Fighters[DI].Held); // Ending defensive fire must not permanently freeze the AI.
    CHECK(HitPlayer.Health[3]==InitialHP[3]&&HitPlayer.HealthFraction()<1.f);
    CHECK(Positions.Find(Defender)->X==3000&&Positions.Find(Defender)->Y==0);
    CHECK(!M.Find(2)->Target); // The player's uninvolved scout never auto-acquires.
    CombatSample::Fighter Dead;Dead.HullHealth=0;CHECK(Dead.HealthFraction()==0.f);
    std::puts("PASS impact-triggered return fire, stationary defense, no spontaneous attack/chase, move/target priority and snapshot continuation");
    std::puts("PASS AI return fire beyond sight after actual hit, real player limb damage, aggregate health bar and AI save continuation");
}
