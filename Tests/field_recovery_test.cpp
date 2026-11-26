#include "Game/DevelopmentScenario.h"
#include "Game/FieldRecoveryFixture.h"
#include <cstdio>
#include <cstdlib>
using namespace FatigueGame;using FatigueMatch::Layer;using FatigueMatch::Kind;using FatigueMatch::Result;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
Result Send(MatchState& M,uint32_t Id,Order O,int X=0,int Y=0,uint32_t T=0){return M.Submit({M.Tick()+1,M.NextSequence(0),0,Id,O,X,Y,T});}
template<class P>void Until(MatchState& M,P Pred,int Max=6000){for(int I=0;I<Max&&!Pred();++I)M.Step();CHECK(Pred());}
MatchState Fixture(){GridNavigation G;G.Width=80;G.Cell=300;G.Minimum=-12000;G.Blocked.resize(6400);G.Occluded.resize(6400);auto M=DevelopmentScenario(true);CHECK(M.EnableDevelopmentBattle(G)&&M.EnableLayerWorld());CHECK(M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CHoverTruck"),-1000,-3500,30));CHECK(M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CMatterConverter"),-6000,-7000,0));CHECK(M.EnableBaseSystems()&&ConfigureFieldRecoveryFixture(M));return M;}
void TestActualBattlefieldRecovery(){auto M=Fixture();uint32_t Enemy=0;for(const auto& U:M.AssemblyState().Units)if(M.Find(U.first)->Native.Owner()==1)Enemy=U.first;CHECK(Enemy);CHECK(Send(M,1,Order::Target,0,0,Enemy)==Result::Accepted);Until(M,[&]{return !M.PartsState().Parts.empty();});CHECK(Send(M,1,Order::Stop)==Result::Accepted);M.Step();const auto Part=M.PartsState().Parts.begin()->first;const auto Sample=*M.PartsState().Find(Part);const Workshop::Recipe Foreign{SymbolId("CHomingMissilesArm"),1};CHECK(Sample.Part==Foreign&&Sample.SourceUnit==Enemy&&Sample.Owner==1);CHECK(Send(M,1,Order::FieldFit,1,0,Part)==Result::InvalidOrder);CHECK(Send(M,1,Order::EjectArm,0)==Result::Accepted);M.Step();CHECK(!M.Battle().World.Fighters[0].ArmAttached);bool FullEject=false;for(const auto& P:M.PartsState().Parts)if(P.second.SourceUnit==1&&P.second.SourcePart==0)FullEject=P.second.Health==EntityTypeCatalog::Parameters(P.second.Part.Type,P.second.Part.Slot)->MaximumHealth;CHECK(FullEject);CHECK(Send(M,1,Order::FieldFit,0,0,Part)==Result::Accepted);M.Step();MatchState Copy;CHECK(Copy.Load(M.Save())&&Copy.FieldFitTarget(1)==Part);for(int I=0;I<3000&&M.PartsState().Find(Part);++I){M.Step();Copy.Step();}CHECK(!M.PartsState().Find(Part)&&Copy.Hash()==M.Hash()&&M.AssemblyState().Units.at(1).Parts[0]==Foreign&&M.Battle().World.Fighters[0].Health[0]==int(Sample.Health)&&M.VisualState().For(1)[0]==2&&!M.DockDestination(1));for(const auto& C:M.CommandHistory())CHECK(C.Action!=Order::Dock&&C.Action!=Order::Deliver&&C.Action!=Order::Research);const int HP=M.Battle().World.Fighters[1].Health[0];CHECK(M.Find(1)->Target==0&&Send(M,1,Order::Target,0,0,4)==Result::Accepted);Until(M,[&]{return M.Battle().World.Fighters[1].Health[0]<HP;});CHECK(Send(M,1,Order::Stop)==Result::Accepted);M.Step();const auto* P=M.Positions().Find(1);const auto Lab=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CResearchFacility"),P->X-1500,P->Y-1500,0);CHECK(Lab&&M.ResearchChoices(Lab).empty());const auto Bay=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotAssemblyBay"),P->X+1500,P->Y,0);CHECK(Bay&&Send(M,1,Order::Dock,0,0,Bay)==Result::Accepted);Until(M,[&]{return M.DockedAt(1)==Bay;});CHECK(!M.ResearchChoices(Lab).empty());}
void TestStopAndContention(){auto M=Fixture();auto& P=const_cast<Workshop&>(M.PartsState());const auto Part=P.Add({SymbolId("CGattlingGunArm"),2},1,0,-4000,-6500);CHECK(Send(M,1,Order::EjectArm,0)==Result::Accepted);M.Step();CHECK(Send(M,1,Order::FieldFit,0,0,Part)==Result::Accepted);M.Step();CHECK(M.FieldFitTarget(1)==Part);CHECK(Send(M,1,Order::Stop)==Result::Accepted);M.Step();CHECK(!M.FieldFitTarget(1)&&P.Find(Part));auto& S=const_cast<FatigueMatch::World&>(M.Positions());S.SetPosition(13,-4000,-6500);S.SetGoal(13,-4000,-6500,false);CHECK(Send(M,1,Order::FieldFit,0,0,Part)==Result::Accepted);CHECK(Send(M,13,Order::Pickup,0,0,Part)==Result::Accepted);M.Step();CHECK(P.Cargo(13)&&!M.FieldFitTarget(1)&&!M.Battle().World.Fighters[0].ArmAttached);const auto Legs=P.Add({SymbolId("CBasicLegs"),1},1,0,-4000,-6500);CHECK(Send(M,1,Order::FieldFit,0,0,Legs)==Result::InvalidOrder);}
void TestOwnArmRecovery()
{
    auto Match = Fixture();
    constexpr uint32_t Unit = 1;
    CHECK(Send(Match, Unit, Order::EjectArm, 1) == Result::Accepted);
    Match.Step();
    uint32_t Part = 0;
    for (const auto& Entry : Match.PartsState().Parts)
        if (Entry.second.SourceUnit == Unit && Entry.second.SourcePart == 1)
            Part = Entry.first;
    CHECK(Part && !Match.Battle().World.Fighters[0].LeftArmAttached);
    const auto Appearance = Match.VisualState().CargoAppearance(Part);
    CHECK((Appearance & CombotVisuals::LeftArm) && (Appearance & CombotVisuals::SalvageLook));
    MatchState Loaded;
    CHECK(Loaded.Load(Match.Save()) && Loaded.VisualState().CargoAppearance(Part) == Appearance);
    CHECK(Send(Loaded, Unit, Order::FieldFit, 1, 0, Part) == Result::Accepted);
    Until(Loaded, [&] { return !Loaded.PartsState().Find(Part); });
    CHECK(Loaded.Battle().World.Fighters[0].LeftArmAttached);
}
void TestUnarmedPickupAndSwap()
{
    auto M=Fixture();
    CHECK(Send(M,1,Order::EjectArm,0)==Result::Accepted);
    CHECK(Send(M,1,Order::EjectArm,1)==Result::Accepted);
    M.Step();
    CHECK(!M.Battle().World.Attached(0,0)&&!M.Battle().World.Attached(0,1));
    std::array<uint32_t,2> Dropped{};
    for(const auto& Entry:M.PartsState().Parts)
        if(Entry.second.SourceUnit==1)Dropped[Entry.second.SourcePart]=Entry.first;
    for(int Slot:{1,0})
    {
        CHECK(Dropped[Slot]&&M.FieldArmSide(Dropped[Slot])==Slot);
        CHECK(Send(M,1,Order::FieldFit,1-Slot,0,Dropped[Slot])==Result::InvalidOrder);
        CHECK(Send(M,1,Order::FieldFit,Slot,0,Dropped[Slot])==Result::Accepted);
        Until(M,[&]{return !M.PartsState().Find(Dropped[Slot]);});
        CHECK(M.Battle().World.Attached(0,Slot));
    }
    auto& Parts=const_cast<Workshop&>(M.PartsState());
    const auto* Position=M.Positions().Find(1);
    const auto Incoming=Parts.Add({SymbolId("CHomingMissilesArm"),2},1,0,Position->X,Position->Y);
    const auto Old=M.AssemblyState().Units.at(1).Parts[0];
    const auto Next=Parts.NextId;
    CHECK(Incoming&&Send(M,1,Order::FieldFit,0,0,Incoming)==Result::Accepted);
    Until(M,[&]{return !Parts.Find(Incoming);});
    CHECK(Parts.Find(Next)&&Parts.Find(Next)->Part==Old&&M.FieldArmSide(Next)==0);
    CHECK(M.AssemblyState().Units.at(1).Parts[0].Type==SymbolId("CHomingMissilesArm"));
    MatchState Check;CHECK(Check.Load(M.Save())&&Check.Hash()==M.Hash());
}
int main(){TestUnarmedPickupAndSwap();TestOwnArmRecovery();TestActualBattlefieldRecovery();TestStopAndContention();std::puts("PASS both empty slots, fixed arm sides, field swaps, actual combat-severed foreign arm -> explicit eject -> field approach/attach without truck/bay/research -> captured weapon hit, condition/profile preserved, pending save/replay, Stop/contested pickup, arms-only and return-to-base research");}
