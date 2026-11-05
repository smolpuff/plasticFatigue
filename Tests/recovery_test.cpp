#include "Game/DevelopmentScenario.h"
#include <cstdio>
#include <cstdlib>
using namespace FatigueGame;using FatigueMatch::Layer;using FatigueMatch::Kind;using FatigueMatch::Result;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
Result Send(MatchState& M,uint32_t Id,Order O,int X=0,int Y=0,uint32_t T=0){return M.Submit({M.Tick()+1,M.NextSequence(0),0,Id,O,X,Y,T});}
template<class P>void Until(MatchState& M,P Pred,int Max=7000){for(int I=0;I<Max&&!Pred();++I)M.Step();
CHECK(Pred());}
MatchState Fixture(){GridNavigation G;G.Width=80;G.Cell=300;G.Minimum=-12000;G.Blocked.resize(6400);G.Occluded.resize(6400);auto M=DevelopmentScenario(true);
CHECK(M.EnableDevelopmentBattle(G)&&M.EnableLayerWorld());
CHECK(M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CHoverTruck"),-1000,-3500,30)==13);
CHECK(M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CMatterConverter"),-6000,-7000,0));
CHECK(M.EnableBaseSystems());return M;}
void TestPermanentDiscovery(){auto M=Fixture();
CHECK(!M.VisibleAt(0,Layer::Surface,8000,-8500));
CHECK(Send(M,13,Order::Move,8000,-8500)==Result::Accepted);Until(M,[&]{return M.ExplorationData(Layer::Surface).Seen(0,8000,-8500);});
CHECK(Send(M,13,Order::Move,-1000,-3500)==Result::Accepted);Until(M,[&]{return M.Positions().Find(13)->X<0;});
CHECK(!ReconVision::Covers(M.VisionSources(0),8000,-8500)&&M.VisibleAt(0,Layer::Surface,8000,-8500)&&!M.VisibleAt(2,Layer::Surface,8000,-8500));auto& Space=const_cast<FatigueMatch::World&>(M.Positions());Space.SetPosition(5,6000,0);Space.SetGoal(5,6000,0,false);M.Step();Space.SetPosition(5,0,0);Space.SetGoal(5,0,0,false);M.Step();
CHECK(M.VisibleAt(0,Layer::Underground,6000,0)&&!ReconVision::Covers(M.VisionSources(0,Layer::Underground),6000,0));MatchState Copy;
CHECK(Copy.Load(M.Save())&&Copy.VisibleAt(0,Layer::Surface,8000,-8500)&&Copy.VisibleAt(0,Layer::Underground,6000,0));}
void TestCapturedRefitAndResearch(){auto M=Fixture();const auto Bay=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotAssemblyBay"),0,-3500,0),Lab=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CResearchFacility"),2200,-3500,0),Factory=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotPartFactory"),4400,-3500,0);
CHECK(Bay&&Lab&&Factory);auto& P=const_cast<Workshop&>(M.PartsState());const Workshop::Recipe Foreign{SymbolId("CHomingMissilesArm"),1};const auto Part=P.Add(Foreign,1,0,-1000,-3200);const_cast<CombotVisuals&>(M.VisualState()).Cargo[Part]=2;P.Parts.at(Part).Health=31;
CHECK(!P.Knows(0,0,Foreign));
CHECK(Send(M,13,Order::Pickup,0,0,Part)==Result::Accepted);Until(M,[&]{return M.PartsState().Cargo(13)!=nullptr;});
CHECK(Send(M,13,Order::Deliver,0,0,Bay)==Result::Accepted);Until(M,[&]{return M.PartsState().Find(Part)->Bay==Bay;});
CHECK(!M.ResearchChoices(Lab).empty());
CHECK(Send(M,1,Order::Refit,0,0,Part)==Result::InvalidOrder);
CHECK(Send(M,1,Order::Dock,0,0,Bay)==Result::Accepted);M.Step();MatchState DockCopy;
CHECK(DockCopy.Load(M.Save())&&DockCopy.DockDestination(1)==Bay);Until(M,[&]{return M.DockedAt(1)==Bay;});
const auto WorkforceBefore=M.Economy(0).AvailableManpower();
CHECK(Send(M,1,Order::Refit,0,0,Part)==Result::Accepted);M.Step();
CHECK(M.Economy(0).AvailableManpower()==WorkforceBefore);
CHECK(!P.Find(Part)&&M.AssemblyState().Units.at(1).Parts[0]==Foreign&&M.VisualState().For(1)[0]==2&&M.Battle().World.Fighters[0].Health[0]==31&&!P.Knows(0,0,Foreign));
CHECK(P.Parts.size()==1&&P.Parts.begin()->second.Bay==Bay&&P.Parts.begin()->second.Part.Type==SymbolId("CEnergyBlasterArm"));
CHECK(!M.ResearchChoices(Lab).empty());
CHECK(Send(M,Lab,Order::Research,1,1,Foreign.Type)==Result::Accepted);Until(M,[&]{return M.PartsState().Knows(0,0,Foreign);});
CHECK(Send(M,Factory,Order::PartQueue,1,1,Foreign.Type)==Result::Accepted);Until(M,[&]{for(const auto& C:P.Parts)if(C.second.Part==Foreign)return true;return false;});
for(const auto& C:P.Parts)if(C.second.Part==Foreign)CHECK(M.VisualState().Part(C.first)==2);
CHECK(M.Find(1)->Target==0&&M.DockedAt(1)==Bay);MatchState Copy;
CHECK(Copy.Load(M.Save())&&Copy.AssemblyState().Units.at(1).Parts[0]==Foreign&&Copy.DockedAt(1)==Bay);
CHECK(Send(M,1,Order::Stop)==Result::Accepted);M.Step();
CHECK(!M.DockDestination(1));}
void TestAllPartsAndMissingLegs(){auto M=Fixture();const auto Bay=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotAssemblyBay"),-2000,-2000,0);
CHECK(Bay&&Send(M,1,Order::Dock,0,0,Bay)==Result::Accepted);Until(M,[&]{return M.DockedAt(1)==Bay;});auto& P=const_cast<Workshop&>(M.PartsState());for(size_t I=0;I<PartCatalog::Count();++I){const auto& D=PartCatalog::Begin()[I];for(uint8_t Variant=0;Variant<3;++Variant){const int Slot=D.Kind==0?(Variant%2):D.Kind==1?2:3;const auto Part=P.Add({D.Type,Variant},0,0,-2000,-2000);
CHECK(Part);P.Parts.at(Part).Bay=Bay;
CHECK(M.CanRefit(1,Slot,Part)&&Send(M,1,Order::Refit,Slot,0,Part)==Result::Accepted);M.Step();const Workshop::Recipe Expected{D.Type,Variant};
CHECK(M.AssemblyState().Units.at(1).Parts[Slot]==Expected&&!P.Find(Part));}}CHECK(M.AssemblyState().Crews.size()==1);
CHECK(Send(M,1,Order::Sever,2)==Result::Accepted);M.Step();const auto Legs=P.Add({SymbolId("CBasicLegs"),1},0,0,-2000,-2000);P.Parts.at(Legs).Bay=Bay;
CHECK(Send(M,1,Order::Refit,2,0,Legs)==Result::Accepted);M.Step();
CHECK(!(M.Find(1)->Detached&4)&&M.Battle().World.Fighters[0].LegsAttached);MatchState Copy;
CHECK(Copy.Load(M.Save()));
CHECK(Send(M,1,Order::Restart)==Result::Accepted);M.Step();
CHECK(Copy.Load(M.Save())&&M.AssemblyState().Units.contains(1));}
void TestDockStopAndOwnership(){auto M=Fixture();const auto Bay=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotAssemblyBay"),7000,-6500,0),Enemy=M.Spawn(1,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotAssemblyBay"),-2000,-2000,0);
CHECK(Send(M,1,Order::Dock,0,0,Enemy)==Result::InvalidOrder);
CHECK(Send(M,1,Order::Dock,0,0,Bay)==Result::Accepted);M.Step();
CHECK(M.DockDestination(1)==Bay);
CHECK(Send(M,1,Order::Stop)==Result::Accepted);M.Step();
CHECK(!M.DockDestination(1)&&!M.Positions().Find(1)->Moving);}
int main(){TestPermanentDiscovery();TestCapturedRefitAndResearch();TestAllPartsAndMissingLegs();TestDockStopAndOwnership();std::puts("PASS permanent owner/layer discovery, actual captured-part pickup/delivery/refit-before-research, installed-sample research/manufacture, all 51 x 3 native part variants, legacy refit and missing legs, explicit Stop/ownership; unsupported specials remain pending");}
