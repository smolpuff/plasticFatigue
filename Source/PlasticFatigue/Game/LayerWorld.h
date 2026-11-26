#pragma once
#include "GridNavigation.h"
#include "../MatchWorld.h"
#include <array>
#include <map>
namespace FatigueGame {
// Persisted remake terrain. Manual evidence establishes diggable/non-diggable
// underground rock, orbital asteroids and elevator/outpost/air transfers.
// Grid resolution, excavation/transfer times and fixture layout are development
// settings, NOT recovered original algorithms, maps or balance.
enum class Ground : uint8_t {Open,Rock,Bedrock,Asteroid,Void};
enum class Passage : uint8_t {Elevator,Launch,Teleport};
struct LayerLink {
 uint32_t Id=0,Source=0,Destination=0;uint8_t Owner=0;Passage Mode=Passage::Elevator;
 FatigueMatch::Layer From=FatigueMatch::Layer::Surface,To=FatigueMatch::Layer::Underground;
 NavPoint Entry,Exit;uint32_t Duration=60;
};
struct LayerWork {
 uint32_t Entity=0,Link=0,Remaining=0,Stall=0;int32_t Cell=-1,Front=-1;
 uint8_t Kind=0,To=0; // 0 excavation; 1 passage; 2 aircraft layer transfer
 bool Started=false;uint32_t Destination=0;NavPoint Arrival;
};
class LayerWorld {
public:
 bool Enabled=false;uint64_t Revision=0;uint32_t DigTicks=30,FlightTicks=45,TeleportTicks=15;
 uint64_t Excavations=0,Transfers=0,FailedTransfers=0;std::array<uint32_t,8> Primary{};
 std::array<GridNavigation,3> Grids;
 std::array<std::vector<Ground>,3> Tiles;
 std::vector<LayerLink> Links;
 std::map<uint32_t,LayerWork> Work;
 static constexpr size_t MaxWork=100000;
 int Width()const{return Grids[0].Width;}int CellSize()const{return Grids[0].Cell;}
 bool Valid()const {
  if(!Enabled)return Links.empty()&&Work.empty();if(!Revision||!DigTicks||DigTicks>36000||!FlightTicks||FlightTicks>36000||!TeleportTicks||TeleportTicks>36000)return false;
  for(int L=0;L<3;++L){const auto& G=Grids[L];if(!G.Enabled()||!G.Valid()||G.Width!=Grids[0].Width||G.Cell!=Grids[0].Cell||G.Minimum!=Grids[0].Minimum||Tiles[L].size()!=G.Blocked.size())return false;
   for(size_t I=0;I<Tiles[L].size();++I){const auto T=Tiles[L][I];if(uint8_t(T)>4||(L==0&&T!=Ground::Open&&T!=Ground::Bedrock)||(L==1&&T!=Ground::Open&&T!=Ground::Rock&&T!=Ground::Bedrock)||(L==2&&T!=Ground::Asteroid&&T!=Ground::Void))return false;
    if(G.Blocked[I]!=uint8_t(T==Ground::Rock||T==Ground::Bedrock||(L==2&&T==Ground::Void)))return false;
    if(L!=0&&(G.Occluded.size()!=G.Blocked.size()||G.Occluded[I]!=uint8_t(T==Ground::Rock||T==Ground::Bedrock)))return false;}}
  if(Links.size()>1024||Work.size()>MaxWork)return false;uint32_t Previous=0;
  for(const auto& P:Links){if(P.Id<=Previous||!P.Source||P.Owner>=8||uint8_t(P.Mode)>2||uint8_t(P.From)>2||uint8_t(P.To)>2||(P.From==P.To&&P.Mode!=Passage::Teleport)||!P.Duration||P.Duration>36000||Grids[0].Index(P.Entry.X,P.Entry.Y)<0||Grids[0].Index(P.Exit.X,P.Exit.Y)<0)return false;Previous=P.Id;
   if(P.Mode==Passage::Elevator&&!(P.From==FatigueMatch::Layer::Surface&&P.To==FatigueMatch::Layer::Underground)&&!(P.To==FatigueMatch::Layer::Surface&&P.From==FatigueMatch::Layer::Underground))return false;
   if(P.Mode!=Passage::Elevator&&(P.From==FatigueMatch::Layer::Underground||P.To==FatigueMatch::Layer::Underground))return false;}
  for(const auto& Pair:Work){const auto& W=Pair.second;if(Pair.first!=W.Entity||!W.Entity||W.Kind>2||W.To>2||W.Remaining>36000||W.Stall>36000||W.Cell<-1||W.Cell>=Width()*Width()||W.Front<-1||W.Front>=Width()*Width())return false;if(W.Kind==0&&(W.Cell<0||W.Link||W.Started||W.Destination))return false;if(W.Kind==1&&!FindLink(W.Link))return false;if(W.Kind==2&&(W.Link||W.Destination||W.To==1))return false;if(W.Started&&Grids[W.To].Index(W.Arrival.X,W.Arrival.Y)<0)return false;}
  return true;
 }
 const LayerLink* FindLink(uint32_t Id)const {for(const auto& P:Links)if(P.Id==Id)return &P;return nullptr;}
 const GridNavigation& Navigation(FatigueMatch::Layer L)const{return Grids[size_t(L)];}
 Ground At(FatigueMatch::Layer L,int X,int Y)const {const int I=Grids[size_t(L)].Index(X,Y);return I<0?Ground::Bedrock:Tiles[size_t(L)][I];}
 bool InTransit(uint32_t Id)const {const auto I=Work.find(Id);return I!=Work.end()&&I->second.Kind!=0&&I->second.Started;}
 void Cancel(uint32_t Id){Work.erase(Id);}
 void Rebuild(int L){auto& G=Grids[L];for(size_t I=0;I<Tiles[L].size();++I){const auto T=Tiles[L][I];G.Blocked[I]=uint8_t(T==Ground::Rock||T==Ground::Bedrock||(L==2&&T==Ground::Void));if(L!=0)G.Occluded[I]=uint8_t(T==Ground::Rock||T==Ground::Bedrock);}++Revision;}
 void OpenArea(int L,NavPoint P,int Radius){auto& G=Grids[L];for(int I=0;I<G.Width*G.Width;++I){const auto C=G.Center(I);const int64_t X=C.X-P.X,Y=C.Y-P.Y;if(X*X+Y*Y<=int64_t(Radius)*Radius&&Tiles[L][I]!=Ground::Bedrock)Tiles[L][I]=L==2?Ground::Asteroid:Ground::Open;}Rebuild(L);}
 bool Excavate(int I,int Radius){if(!Enabled||I<0||I>=Width()*Width()||Tiles[1][I]!=Ground::Rock)return false;OpenArea(1,Grids[1].Center(I),Radius);++Excavations;return true;}
 int NextRock(NavPoint Start,int Goal)const {
  if(Goal<0||Goal>=Width()*Width()||Tiles[1][Goal]!=Ground::Rock)return -1;auto Dig=Grids[1];for(size_t I=0;I<Dig.Blocked.size();++I)Dig.Blocked[I]=uint8_t(Tiles[1][I]==Ground::Bedrock);
  const auto End=Dig.Center(Goal);const auto Path=Dig.Path(Start,End);if(Path.empty()||Path.back().X!=End.X||Path.back().Y!=End.Y)return -1;
  auto A=Start;for(auto B:Path){const int Steps=1+std::max(std::abs(B.X-A.X),std::abs(B.Y-A.Y))/std::max(10,Dig.Cell/4);for(int J=0;J<=Steps;++J){const int I=Dig.Index(A.X+int(int64_t(B.X-A.X)*J/Steps),A.Y+int(int64_t(B.Y-A.Y)*J/Steps));if(I>=0&&Tiles[1][I]==Ground::Rock)return I;}A=B;}return Goal;
 }
 static LayerWorld Development(const GridNavigation& Surface,bool mirrored=false) {
  LayerWorld W;if(!Surface.Enabled()||!Surface.Valid())return W;W.Enabled=true;W.Revision=1;
  for(int L=0;L<3;++L){W.Grids[L]=Surface;W.Grids[L].Occluded.resize(Surface.Blocked.size());W.Tiles[L].resize(Surface.Blocked.size());
   for(int I=0;I<Surface.Width*Surface.Width;++I){const auto P=Surface.Center(I);Ground T=Ground::Open;if(L==0)T=Surface.Blocked[I]?Ground::Bedrock:Ground::Open;
    if(L==1){T=(std::abs(P.X)<1200||std::abs(P.Y)<1200||std::abs(P.Y+3000)<750||(mirrored&&std::abs(P.Y-3000)<750))?Ground::Open:Ground::Rock;if(P.X>8500&&P.Y>2000&&P.Y<6000)T=Ground::Bedrock;}
    if(L==2){T=Ground::Void;for(auto C:{NavPoint{-6000,6000},NavPoint{5000,-5000},NavPoint{4500,4500}}){const int64_t X=P.X-C.X,Y=P.Y-C.Y;if(X*X+Y*Y<2600*2600)T=Ground::Asteroid;}}
    W.Tiles[L][I]=T;}W.Rebuild(L);}
  // Native actor references are assigned by the development scenario setup.
  return W;
 }
 void Write(StateWriter& W)const {W.Put(Enabled,1);if(!Enabled)return;W.Put(Revision,8);W.Put(DigTicks,4);W.Put(FlightTicks,4);W.Put(TeleportTicks,4);W.Put(Excavations,8);W.Put(Transfers,8);W.Put(FailedTransfers,8);for(auto Id:Primary)W.Put(Id,4);
  for(int L=0;L<3;++L){Grids[L].Write(W);W.Put(Tiles[L].size(),4);for(auto T:Tiles[L])W.Put(uint8_t(T),1);}
  W.Put(Links.size(),4);for(const auto& P:Links){for(uint32_t V:{P.Id,P.Source,P.Destination})W.Put(V,4);W.Put(P.Owner,1);W.Put(uint8_t(P.Mode),1);W.Put(uint8_t(P.From),1);W.Put(uint8_t(P.To),1);for(int V:{P.Entry.X,P.Entry.Y,P.Exit.X,P.Exit.Y})W.Put(uint32_t(V),4);W.Put(P.Duration,4);}
  W.Put(Work.size(),4);for(const auto& Pair:Work){const auto& J=Pair.second;for(uint32_t V:{J.Entity,J.Link,J.Remaining,J.Stall,uint32_t(J.Cell),uint32_t(J.Front)})W.Put(V,4);W.Put(J.Kind,1);W.Put(J.To,1);W.Put(J.Started,1);W.Put(J.Destination,4);W.Put(uint32_t(J.Arrival.X),4);W.Put(uint32_t(J.Arrival.Y),4);}
 }
 bool Read(StateReader& R){LayerWorld Candidate;if(!Candidate.Decode(R))return false;*this=std::move(Candidate);return true;}
 bool Decode(StateReader& R){const auto On=R.Get(1);if(On>1)return false;Enabled=On!=0;if(!Enabled)return R.Valid;Revision=R.Get(8);DigTicks=uint32_t(R.Get(4));FlightTicks=uint32_t(R.Get(4));TeleportTicks=uint32_t(R.Get(4));Excavations=R.Get(8);Transfers=R.Get(8);FailedTransfers=R.Get(8);for(auto& Id:Primary)Id=uint32_t(R.Get(4));
  for(int L=0;L<3;++L){if(!Grids[L].Read(R))return false;const auto N=R.Get(4);if(N!=Grids[L].Blocked.size())return false;for(uint64_t I=0;I<N;++I)Tiles[L].push_back(Ground(R.Get(1)));}
  const auto N=R.Get(4);if(N>1024)return false;for(uint64_t I=0;I<N;++I){LayerLink P;P.Id=uint32_t(R.Get(4));P.Source=uint32_t(R.Get(4));P.Destination=uint32_t(R.Get(4));P.Owner=uint8_t(R.Get(1));P.Mode=Passage(R.Get(1));P.From=FatigueMatch::Layer(R.Get(1));P.To=FatigueMatch::Layer(R.Get(1));P.Entry={R.Signed(),R.Signed()};P.Exit={R.Signed(),R.Signed()};P.Duration=uint32_t(R.Get(4));Links.push_back(P);}
  const auto Count=R.Get(4);if(Count>MaxWork)return false;uint32_t Previous=0;for(uint64_t I=0;I<Count;++I){LayerWork J;J.Entity=uint32_t(R.Get(4));J.Link=uint32_t(R.Get(4));J.Remaining=uint32_t(R.Get(4));J.Stall=uint32_t(R.Get(4));J.Cell=R.Signed();J.Front=R.Signed();J.Kind=uint8_t(R.Get(1));J.To=uint8_t(R.Get(1));const auto Started=R.Get(1);if(Started>1||J.Entity<=Previous)return false;J.Started=Started!=0;J.Destination=uint32_t(R.Get(4));J.Arrival={R.Signed(),R.Signed()};if(J.Started&&J.Kind!=0&&Grids[0].Index(J.Arrival.X,J.Arrival.Y)<0)return false;Previous=J.Entity;Work.emplace(J.Entity,J);}return R.Valid&&Valid();
 }
};
}
