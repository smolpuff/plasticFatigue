#include "Game/MultiplayerScenario.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
using namespace FatigueGame;
using FatigueMatch::Result;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
Result Send(MatchState& M,uint8_t P,uint32_t Id,Order A,int X=0,int Y=0,uint32_t T=0){return M.Submit({M.Tick()+1,M.NextSequence(P),P,Id,A,X,Y,T});}
int main(){
 GridNavigation G;G.Width=160;G.Cell=150;G.Blocked.resize(25600);G.Occluded.resize(25600);MatchState M;CHECK(MultiplayerScenario(G,M));
 uint32_t Truck=0;for(const auto& E:M.Objects())if(E.second.Native.Owner()==0&&E.second.Native.NativeType()==SymbolId("CHoverTruck")&&M.Positions().Find(E.first)->Battlefield==FatigueMatch::Layer::Surface)Truck=E.first;
 CHECK(Truck&&M.CanPlace(Truck,SymbolId("CMobileWall"),0,0));
 CHECK(Send(M,0,Truck,Order::Build,0,0,SymbolId("CMobileWall"))==Result::Accepted);M.Step();
 uint32_t A=0;for(const auto& E:M.Objects())if(E.second.Native.NativeType()==SymbolId("CMobileWall"))A=E.first;
 CHECK(A&&M.Find(A)->Native.IsUnderConstruction());CHECK(Send(M,0,A,Order::Move,1000,0)==Result::InvalidOrder);
 for(int T=0;T<4200&&M.Find(A)->Native.IsUnderConstruction();++T)M.Step();
 CHECK(!M.Find(A)->Native.IsUnderConstruction()&&M.Find(A)->Native.HealthState().Health==150);
 const auto B=M.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CMobileWall"),1400,0,0);
 CHECK(B&&M.WallSections().size()==1&&M.BuildingShielded(A));
 CHECK(!M.CombatLineOfSight({700,-1400},{700,1400},FatigueMatch::Layer::Surface));
 auto& P=const_cast<FatigueMatch::World&>(M.Positions());P.SetPosition(Truck,700,-1400);
 CHECK(Send(M,0,Truck,Order::Move,700,1400)==Result::Accepted);M.Step();CHECK(M.Find(Truck)->Route.size()>1);
 for(int T=0;T<900&&P.Find(Truck)->Y!=1400;++T){M.Step();const auto* At=P.Find(Truck);if(std::abs(At->Y)<100)CHECK(At->X<-430||At->X>1830);}
 CHECK(P.Find(Truck)->Y==1400);
 CHECK(Send(M,1,B,Order::Move,2800,0)==Result::Ownership);
 CHECK(Send(M,0,B,Order::Move,2800,0)==Result::Accepted);M.Step();
 CHECK(P.Find(B)->Moving&&M.WallSections().empty()&&!M.BuildingShielded(B));
 const auto BeforeA=M.Find(A)->Native.HealthState().Health,BeforeB=M.Find(B)->Native.HealthState().Health;
 CHECK(M.ApplyHit(A,SymbolId("EnergyBlast_UnitParams"),0));CHECK(M.ApplyHit(B,SymbolId("EnergyBlast_UnitParams"),0));
 CHECK(BeforeB-M.Find(B)->Native.HealthState().Health>BeforeA-M.Find(A)->Native.HealthState().Health);
 MatchState Restored;CHECK(Restored.Load(M.Save())&&Restored.Hash()==M.Hash());
 for(int T=0;T<250;++T){M.Step();Restored.Step();CHECK(M.Hash()==Restored.Hash());}
 CHECK(P.Find(B)->X==2800&&!P.Find(B)->Moving&&M.BuildingShielded(B));
 CHECK(Send(M,0,B,Order::Move,1400,0)==Result::Accepted);M.Step();
 CHECK(Send(M,0,B,Order::Stop)==Result::Accepted);M.Step();CHECK(!P.Find(B)->Moving);
 CHECK(Send(M,0,B,Order::Move,1400,0)==Result::Accepted);for(int T=0;T<400;++T)M.Step();
 CHECK(M.WallSections().size()==1);
 for(int T=0;T<20&&!M.IsDead(B);++T)CHECK(M.ApplyHit(B,SymbolId("EnergyBlast_UnitParams"),0));
 CHECK(M.IsDead(B)&&M.WallSections().empty());
 std::puts("PASS explicit native wall construction/movement/Stop/ownership, connectors, route/projectile blocking, moving vulnerability and snapshot continuation");
}
