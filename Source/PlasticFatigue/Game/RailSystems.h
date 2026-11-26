#pragma once
#include "StateCodec.h"
#include "NativeGameData.h"
#include <map>
#include <vector>
#include <cmath>
namespace FatigueGame {
// DOCUMENTED_MANUAL PDF26: explicit rail targets/minimum range, scattered recon
// poles, PDS initial3/max6/single-use/manual replacement. PDF27 documents
// common orbital bombs and underground-targeted, two-layer tectonic blasts.
// Faction-exclusive payloads remain gated pending native slot identity. Scalars are
// INFERRED until recovered; purchase/duration scalars come from native records.
struct RailSystems {
 static constexpr int MinimumRange=3000,MaximumRange=18000,SalvoSize=3,Scatter=500,Speed=180,Reload=300,DefenseRadius=3000;
 struct Mount {float Paid=0,Progress=0;int Cooldown=0;uint8_t Kind=0;};
 struct Defense {int Discs=3,Queue=0;float Paid=0,Progress=0;uint32_t Interceptions=0,AirDenials=0;};
 struct Pole {uint32_t Source=0;uint8_t Owner=0,Slot=0,Layer=0;int StartX=0,StartY=0,X=0,Y=0,EndX=0,EndY=0,Age=0,Duration=1;};
 struct Shell {uint32_t Source=0;uint8_t Owner=0,Slot=0,From=0,To=0,Kind=1;int X=0,Y=0,EndX=0,EndY=0,Age=0,Duration=1;float Mechanical=0,Energy=0;};
 static uint32_t Turret(uint8_t Kind){return SymbolId(Kind==1?"COrbitalBombTurret":Kind==2?"CTectonicTorpedoTurret":"CImagingPoleSalvoTurret");}
 static uint8_t Kind(uint32_t Type){return Type==Turret(0)?0:Type==Turret(1)?1:Type==Turret(2)?2:255;}
 static const char* Payload(uint8_t Kind){return Kind==1?"OrbitalBomb_UnitParams":"TectonicTorpedo_UnitParams";}
 static int ShellLayer(const Shell& S){return S.Age*2<S.Duration?S.From:S.To;}
 static int ShellHeight(const Shell& S){return S.Kind==2&&ShellLayer(S)==1?100:100+int(std::sin(double(S.Age)/S.Duration*3.141592653589793)*2500);}
 static constexpr int BlastRadius=1000;
 std::vector<Shell> Shells;
 std::map<uint32_t,Mount> Mounts;
 std::map<uint32_t,Defense> Defenses;
 std::vector<Pole> Poles;
 uint32_t NextSalvo=1;
 static int Height(const Pole& P){return 100+int(std::sin(double(P.Age)/P.Duration*3.141592653589793)*2500);}
 static bool Fraction(float F){return std::isfinite(F)&&F>=0&&F<=1;}
 void Write(StateWriter& W)const{
  W.Put(NextSalvo,4);W.Put(Mounts.size(),4);for(const auto& P:Mounts){W.Put(P.first,4);W.Float(P.second.Paid);W.Float(P.second.Progress);W.Put(uint32_t(P.second.Cooldown),4);W.Put(P.second.Kind,1);}
  W.Put(Defenses.size(),4);for(const auto& P:Defenses){const auto& D=P.second;W.Put(P.first,4);W.Put(D.Discs,1);W.Put(D.Queue,1);W.Float(D.Paid);W.Float(D.Progress);W.Put(D.Interceptions,4);W.Put(D.AirDenials,4);}
  W.Put(Poles.size(),4);for(const auto& P:Poles){W.Put(P.Source,4);W.Put(P.Owner,1);W.Put(P.Slot,1);W.Put(P.Layer,1);for(int V:{P.StartX,P.StartY,P.X,P.Y,P.EndX,P.EndY,P.Age,P.Duration})W.Put(uint32_t(V),4);}
  W.Put(Shells.size(),4);for(const auto& S:Shells){W.Put(S.Source,4);for(auto V:{S.Owner,S.Slot,S.From,S.To,S.Kind})W.Put(V,1);for(int V:{S.X,S.Y,S.EndX,S.EndY,S.Age,S.Duration})W.Put(uint32_t(V),4);W.Float(S.Mechanical);W.Float(S.Energy);}
 }
 bool Read(StateReader& R,bool Extended=true){
  NextSalvo=uint32_t(R.Get(4));if(!NextSalvo||NextSalvo>10000000)return false;
  auto N=R.Get(4);if(N>16384)return false;uint32_t Last=0;
  for(uint64_t I=0;I<N;++I){const auto Id=uint32_t(R.Get(4));Mount M;M.Paid=R.Float();M.Progress=R.Float();M.Cooldown=R.Signed();if(Extended)M.Kind=uint8_t(R.Get(1));const auto* D=EntityTypeCatalog::Parameters(Turret(M.Kind),0);if(Id<=Last||!std::isfinite(M.Paid)||M.Paid<0||M.Kind>2||!D||M.Paid>D->BaseCost||!Fraction(M.Progress)||M.Cooldown<0||M.Cooldown>Reload)return false;Last=Id;Mounts.emplace(Id,M);}
  N=R.Get(4);if(N>16384)return false;Last=0;
  for(uint64_t I=0;I<N;++I){const auto Id=uint32_t(R.Get(4));Defense D;D.Discs=int(R.Get(1));D.Queue=int(R.Get(1));D.Paid=R.Float();D.Progress=R.Float();D.Interceptions=uint32_t(R.Get(4));if(Extended)D.AirDenials=uint32_t(R.Get(4));if(Id<=Last||D.Discs>6||D.Queue>6-D.Discs||!std::isfinite(D.Paid)||D.Paid<0||D.Paid>500||!Fraction(D.Progress)||(!D.Queue&&(D.Paid||D.Progress))||D.Interceptions>30000000||D.AirDenials>30000000)return false;Last=Id;Defenses.emplace(Id,D);}
  N=R.Get(4);if(N>512)return false;
  for(uint64_t I=0;I<N;++I){Pole P;P.Source=uint32_t(R.Get(4));P.Owner=uint8_t(R.Get(1));P.Slot=uint8_t(R.Get(1));P.Layer=uint8_t(R.Get(1));P.StartX=R.Signed();P.StartY=R.Signed();P.X=R.Signed();P.Y=R.Signed();P.EndX=R.Signed();P.EndY=R.Signed();P.Age=R.Signed();P.Duration=R.Signed();if(!P.Source||P.Owner>=8||P.Slot>2||(P.Layer!=0&&P.Layer!=2)||P.Age<0||P.Duration<1||P.Duration>2000||P.Age>=P.Duration)return false;for(int V:{P.StartX,P.StartY,P.X,P.Y,P.EndX,P.EndY})if(std::abs(int64_t(V))>100000)return false;Poles.push_back(P);}
  if(Extended){N=R.Get(4);if(N>512)return false;for(uint64_t I=0;I<N;++I){Shell S;S.Source=uint32_t(R.Get(4));S.Owner=uint8_t(R.Get(1));S.Slot=uint8_t(R.Get(1));S.From=uint8_t(R.Get(1));S.To=uint8_t(R.Get(1));S.Kind=uint8_t(R.Get(1));S.X=R.Signed();S.Y=R.Signed();S.EndX=R.Signed();S.EndY=R.Signed();S.Age=R.Signed();S.Duration=R.Signed();S.Mechanical=R.Float();S.Energy=R.Float();if(!S.Source||S.Owner>=8||S.Slot>2||(S.From!=0&&S.From!=2)||S.To>2||S.Kind<1||S.Kind>2||(S.Kind==1&&S.To==1)||(S.Kind==2&&S.To!=1)||S.Duration<1||S.Duration>2000||S.Age<0||S.Age>=S.Duration||!std::isfinite(S.Mechanical)||S.Mechanical<0||S.Mechanical>10000||!std::isfinite(S.Energy)||S.Energy<0||S.Energy>10000)return false;for(int V:{S.X,S.Y,S.EndX,S.EndY})if(std::abs(int64_t(V))>100000)return false;Shells.push_back(S);}}
  return R.Valid;
 }
};
}
