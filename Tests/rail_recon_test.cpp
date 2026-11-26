#include "Game/MultiplayerScenario.h"
#include <cstdio>
#include <cstdlib>
using namespace FatigueGame;
using FatigueMatch::Result;
using FatigueMatch::Kind;
using FatigueMatch::Layer;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
Result Send(MatchState& M,uint8_t P,uint32_t Id,Order O,int X=0,int Y=0,uint32_t T=0){return M.Submit({M.Tick()+1,M.NextSequence(P),P,Id,O,X,Y,T});}
MatchState Scenario(){GridNavigation G;G.Width=160;G.Cell=150;G.Blocked.resize(25600);G.Occluded.resize(25600);MatchState M;CHECK(MultiplayerScenario(G,M));const_cast<PlayerEconomy&>(M.Economy(0)).IncreaseMetajoules(5000);return M;}
uint32_t ReadyRail(MatchState& M){const auto Id=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRailGun"),0,0,0);CHECK(Id&&M.CanInstallRecon(Id));CHECK(Send(M,0,Id,Order::InstallReconTurret)==Result::Accepted);for(int T=0;T<2000;++T)M.Step();CHECK(M.RailState().Mounts.at(Id).Progress==1);CHECK(std::abs(M.RailState().Mounts.at(Id).Paid-400)<.02f);return Id;}
int main(){
 {
  auto M=Scenario();uint32_t Truck=0;for(const auto& E:M.Objects())if(E.second.Native.Owner()==0&&E.second.Native.NativeType()==SymbolId("CHoverTruck")&&M.Positions().Find(E.first)->Battlefield==Layer::Surface)Truck=E.first;
  CHECK(Truck&&M.CanPlace(Truck,SymbolId("CRailGun"),0,0)&&M.CanPlace(Truck,SymbolId("CPointDefenseSystem"),1500,0));
  CHECK(!M.CanPlace(5,SymbolId("CRailGun"),0,0));
  CHECK(Send(M,0,Truck,Order::Build,0,0,SymbolId("CRailGun"))==Result::Accepted);M.Step();
  uint32_t Rail=0;for(const auto& E:M.Objects())if(E.second.Native.NativeType()==SymbolId("CRailGun"))Rail=E.first;
  CHECK(Rail&&M.Find(Rail)->Native.IsUnderConstruction()&&!M.CanInstallRecon(Rail));MatchState R;CHECK(R.Load(M.Save())&&R.Hash()==M.Hash());
 }
 {
  auto M=Scenario();const auto Rail=ReadyRail(M);CHECK(!M.VisibleAt(0,Layer::Surface,6000,0));
  CHECK(M.RailState().Poles.empty());CHECK(Send(M,1,Rail,Order::ReconSalvo,6000,0)==Result::Ownership);
  CHECK(Send(M,0,Rail,Order::ReconSalvo,1000,0)==Result::InvalidOrder);
  CHECK(Send(M,0,Rail,Order::ReconSalvo,6000,0)==Result::Accepted);M.Step();CHECK(M.RailState().Poles.size()==RailSystems::SalvoSize);
  CHECK(Send(M,0,Rail,Order::ReconSalvo,6000,0)==Result::InvalidOrder);
  MatchState R;CHECK(R.Load(M.Save())&&R.Hash()==M.Hash());
  for(int T=0;T<70;++T){M.Step();R.Step();CHECK(M.Hash()==R.Hash());}
  CHECK(M.RailState().Poles.empty()&&M.VisibleAt(0,Layer::Surface,6000,0));
  std::vector<uint32_t> Poles;for(const auto& E:M.Objects())if(E.second.Native.NativeType()==SymbolId("CImagingPole"))Poles.push_back(E.first);
  CHECK(!Poles.empty());for(auto Id:Poles)CHECK(Send(M,0,Id,Order::Demolish)==Result::Accepted);M.Step();
  CHECK(M.VisibleAt(0,Layer::Surface,6000,0)); // Director: discovered terrain stays revealed.
 }
 {
  auto M=Scenario();const auto Rail=ReadyRail(M);const auto Defense=M.Spawn(1,1,Kind::GroundVehicle,Layer::Surface,SymbolId("CPointDefenseSystem"),6000,0,0);CHECK(Defense);M.Step();
  CHECK(M.RailState().Defenses.at(Defense).Discs==3);
  CHECK(Send(M,0,Rail,Order::ReconSalvo,6000,0)==Result::Accepted);for(int T=0;T<80;++T)M.Step();
  CHECK(M.RailState().Defenses.at(Defense).Discs==0&&M.RailState().Defenses.at(Defense).Interceptions==3&&M.RailState().Poles.empty());
  for(int T=0;T<100;++T)M.Step();CHECK(M.RailState().Defenses.at(Defense).Discs==0&&M.RailState().Defenses.at(Defense).Queue==0);
  CHECK(Send(M,0,Defense,Order::DefenseDisc,1)==Result::Ownership);
  CHECK(Send(M,1,Defense,Order::DefenseDisc,1)==Result::Accepted);M.Step();MatchState R;CHECK(R.Load(M.Save())&&R.Hash()==M.Hash());
  for(int T=0;T<700;++T){M.Step();R.Step();CHECK(M.Hash()==R.Hash());}
  CHECK(M.RailState().Defenses.at(Defense).Discs==1&&M.RailState().Defenses.at(Defense).Queue==0);
  for(int I=0;I<5;++I){CHECK(Send(M,1,Defense,Order::DefenseDisc,1)==Result::Accepted);M.Step();}
  CHECK(Send(M,1,Defense,Order::DefenseDisc,1)==Result::InvalidOrder);
  CHECK(Send(M,1,Defense,Order::DefenseDisc,-1)==Result::Accepted);M.Step();CHECK(M.RailState().Defenses.at(Defense).Queue==4);
 }
 {
  auto M=Scenario();const auto Rail=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRailGun"),0,0,0);
  CHECK(Send(M,0,Rail,Order::InstallReconTurret)==Result::Accepted);for(int T=0;T<90;++T)M.Step();CHECK(M.RailState().Mounts.at(Rail).Paid>0);
  CHECK(Send(M,0,Rail,Order::Stop)==Result::Accepted);M.Step();CHECK(!M.RailState().Mounts.contains(Rail));
  CHECK(Send(M,0,Rail,Order::InstallReconTurret)==Result::Accepted);M.Step();CHECK(Send(M,0,Rail,Order::CancelReconTurret)==Result::Accepted);M.Step();CHECK(!M.RailState().Mounts.contains(Rail));
 }
 std::puts("PASS native rail/PDS construction eligibility, explicit recon installation/salvo, minimum range/cooldown, pole visibility, PDS initial3/max6/single-use/manual replacement and snapshot continuation");
}
