#include "Game/NativeGameData.h"
#include "Game/GameEntity.h"
#include "Game/PlayerEconomy.h"
#include "Game/ConstructionProgress.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
using namespace FatigueGame;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
bool Near(double a,double b){return std::abs(a-b)<0.00001;}
int main(int argc,char** argv)
{
    CHECK(UnitCatalog::Validate());CHECK(UnitCatalog::Count()==411);
    CHECK(EntityTypeCatalog::Validate());CHECK(EntityTypeCatalog::Count()==202);
    CHECK(SymbolId("")==0xffffffffu);
    CHECK(SymbolId("CTbdValidate")==0x016b79b8u);
    CHECK(SymbolId("GunTank_UnitParams")==0x3c853995u);
    CHECK(!UnitCatalog::Find("Unknown_UnitParams",0));
    CHECK(!UnitCatalog::Find("GunTank_UnitParams",3));
    for(const auto* Def=UnitCatalog::Begin();Def!=UnitCatalog::End();++Def)
        CHECK(UnitCatalog::Find(Def->ParameterSymbol,Def->FactionSlot)==Def);
    const auto* Tank=UnitCatalog::Find("GunTank_UnitParams",0);
    const auto* Bullet=UnitCatalog::Find("TankBullet_UnitParams",0);
    CHECK(Tank&&Bullet);CHECK(Tank->BaseCost==150);CHECK(Tank->InitialHealth==95);
    CHECK(Bullet->MechanicalOffense==5&&Bullet->EnergyOffense==2);
    CHECK(EntityTypeCatalog::Parameters(SymbolId("CGunTank"),0)==Tank);
    CHECK(!EntityTypeCatalog::Parameters(SymbolId("NoSuchNativeClass"),0));
    for(const auto* Type=EntityTypeCatalog::Begin();Type!=EntityTypeCatalog::End();++Type)
        CHECK(EntityTypeCatalog::Find(Type->TypeKey)==Type);
    GameEntity Unit;
    CHECK(!Unit.Initialize(0,SymbolId("CGunTank"),0,0));
    CHECK(!Unit.Initialize(123,SymbolId("CGunTank"),8,0));
    CHECK(Unit.Initialize(123,SymbolId("CGunTank"),0,0));
    CHECK(Unit.StableId()==123&&Unit.NativeType()==SymbolId("CGunTank")&&Unit.Parameters()==Tank);
    CHECK(Near(Unit.ReceiveBasicHit(*Bullet,0,0,1),5.6));
    CHECK(Near(Unit.HealthState().Health,89.4));
    Unit.Heal(100);CHECK(Unit.HealthState().Health==95);
    CHECK(PurchaseCost(*Tank,1.0f)==150);CHECK(PurchaseCost(*Tank,0.5f)==75);
    CHECK(Tank->BaseManpower==5);
    CHECK(Tank->PointerCapabilities==0x102);
    CHECK(Tank->BaseBuildTime==16);CHECK(BuildDuration(*Tank,0.25f)==12);
    CHECK(ManpowerRequirement(*Tank,0)==5);
    CHECK(ManpowerRequirement(*Tank,0.25f)==4); // trunc(1.25), not a fractional 3.75 worker cost.
    CHECK(ManpowerRequirement(*Tank,0.25f,10)==8);
    PlayerEconomy Economy;
    Economy.Initialize(10,150,20,200);
    CHECK(Economy.CanAfford(ManpowerRequirement(*Tank,0),PurchaseCost(*Tank,1)));
    CHECK(!Economy.CanAfford(11,150));CHECK(!Economy.CanAfford(5,151));
    CHECK(Economy.Metajoules()==150); // Affordability checks do not spend.
    CHECK(Economy.SpendMetajoules(150));CHECK(Economy.Metajoules()==0);
    CHECK(!Economy.SpendMetajoules(1));CHECK(Economy.Metajoules()==0);
    Economy.IncreaseMetajoules(300);CHECK(Economy.Metajoules()==200);
    Economy.IncreaseMetajoules(-50);CHECK(Economy.Metajoules()==200);
    Economy.IncreaseMetajoules(50,true);CHECK(Economy.Metajoules()==250);
    Economy.CheckMaximumMetajoules(true);CHECK(Economy.Metajoules()==250);
    Economy.CheckMaximumMetajoules(false,true);CHECK(Economy.Metajoules()==250);
    Economy.CheckMaximumMetajoules();CHECK(Economy.Metajoules()==200);
    Economy.IncreaseMaximumMetajoules(100);Economy.IncreaseMetajoules(100);CHECK(Economy.Metajoules()==300);
    Economy.Initialize(-1,0,20,200);CHECK(Economy.AvailableManpower()==0);
    const auto* Farm=UnitCatalog::Find("CryoFarm_UnitParams",0);CHECK(Farm&&Farm->BaseCost==450&&Farm->BaseBuildTime==54&&Farm->MaximumHealth==1400);
    PlayerEconomy Labor;Labor.Initialize(10,450,20,500);
    auto Assignment=Unit.AllocateManpower(Labor);
    CHECK(Assignment.Accepted&&Assignment.ResourceState==1&&Labor.AvailableManpower()==5);
    CHECK(!Unit.AllocateManpower(Labor).Accepted&&Labor.AvailableManpower()==5);
    Assignment=Labor.AllocateManpower(1,6);
    CHECK(Assignment.Accepted&&Assignment.ResourceState==3&&Assignment.RedistributionRequired&&Labor.AvailableManpower()==0);
    CHECK(Labor.BeingUsedManpower()==11);
    CHECK(!Labor.AllocateManpower(0x10,1).Accepted);
    ConstructionProgress Construction;
    CHECK(Construction.Initialize(*Farm,1));
    Economy.Initialize(10,450,20,500);
    CHECK(!Construction.Advance(0.5f,1,Economy).Progressed);
    auto Step=Construction.Advance(0.5f,1,Economy);
    CHECK(Step.Progressed&&Step.Spent==8&&Economy.Metajoules()==442);
    CHECK(Near(Construction.State().Percentage,100.0/54)&&Near(Construction.State().Health,1+1400.0/54));
    for(int i=0;i<80&&!Step.Complete;++i)Step=Construction.Advance(1,1,Economy);
    CHECK(Step.Complete&&Near(Construction.State().Paid,450)&&Construction.State().Health==1400);
    CHECK(Near(Economy.Metajoules(),0));
    ConstructionProgress Poor;CHECK(Poor.Initialize(*Farm,1));Economy.Initialize(10,1,20,500);
    Step=Poor.Advance(1,1,Economy);
    CHECK(Step.Progressed&&Step.InsufficientEnergy&&Step.Spent==1&&Economy.Metajoules()==0);
    CHECK(Near(Poor.State().Percentage,2.0/9.0));
    const auto BeforeStarve=Poor.State();Step=Poor.Advance(1,1,Economy);
    CHECK(!Step.Progressed&&Step.InsufficientEnergy&&Poor.State().Paid==BeforeStarve.Paid);
    Economy.IncreaseMetajoules(150);CHECK(Poor.Advance(0,1,Economy).Progressed); // Starved time debt is retained.
    ConstructionProgress Unattended;CHECK(Unattended.Initialize(*Farm,1));Economy.Initialize(10,450,20,500);
    Unattended.Advance(1,1,Economy);const auto BeforeLoss=Unattended.State();Step=Unattended.Advance(1,0,Economy);
    CHECK(Unattended.State().Paid==BeforeLoss.Paid-1&&Unattended.State().Percentage<BeforeLoss.Percentage);
    CHECK(Unattended.State().TimeDebt==0.8f&&Economy.Metajoules()==442);
    GameEntity Building;CHECK(Building.InitializeConstruction(124,SymbolId("CCryoFarm"),0,0));
    CHECK(Building.IsUnderConstruction()&&Building.HealthState().Health==1&&Building.ConstructionPercentage()==0);
    CHECK(!GameEntity{}.InitializeConstruction(125,SymbolId("CGunTank"),0,0));
    Economy.Initialize(10,450,20,500);CHECK(Building.AdvanceConstruction(1,1,Economy).Progressed);
    const float BeforeDamage=Building.HealthState().Health;
    Building.ReceiveBasicHit(*Bullet,0,0,1);const float AfterDamage=Building.HealthState().Health;CHECK(AfterDamage<BeforeDamage);
    CHECK(Building.AdvanceConstruction(1,1,Economy).Progressed);
    CHECK(Near(Building.HealthState().Health,AfterDamage+1400.0/54));
    GameEntity Destroyed;CHECK(Destroyed.InitializeConstruction(126,SymbolId("CCryoFarm"),0,0));
    Destroyed.ReceiveBasicHit(*Bullet,0,0,1);CHECK(Destroyed.HealthState().DeathThresholdReached());
    const float EnergyBeforeDeath=Economy.Metajoules();CHECK(!Destroyed.AdvanceConstruction(1,1,Economy).Progressed&&Economy.Metajoules()==EnergyBeforeDeath);
    auto Vitals=UnitVitals::FromDefinition(*Tank);
    auto Damage=Vitals.ApplyDamage({EffectiveOffense(Bullet->MechanicalOffense,0),EffectiveOffense(Bullet->EnergyOffense,0)},EffectiveShield(Tank->MechanicalShield,0),EffectiveShield(Tank->EnergyShield,0),1);
    CHECK(Near(Damage,5.6)&&Near(Vitals.Health,89.4));
    Vitals.Heal(100);CHECK(Vitals.Health==95);
    CHECK(Near(EffectiveOffense(5,0.5f),7.5));
    CHECK(EffectiveShield(0.8f,1.0f)==double(0.9f));
    CHECK(EffectiveShield(-0.1f,0)==double(-0.1f)); // No invented lower clamp.
    UnitVitals Threshold{1.0f,95};CHECK(!Threshold.DeathThresholdReached());
    Threshold.ApplyDamage({0.5,0},0,0,1);CHECK(Threshold.DeathThresholdReached());
    UnitVitals Channels{100,100};CHECK(Channels.ApplyDamage({10,20},0.5,0.25,2)==40);CHECK(Channels.Health==60);
    if(argc==3)
    {
        // All compiled fields are exported for comparison with independently
        // decoded source metadata, catching code-generation/transposition errors.
        std::ofstream Out(argv[1]);CHECK(Out.good());Out<<std::setprecision(9);
        for(const auto* Def=UnitCatalog::Begin();Def!=UnitCatalog::End();++Def)
            Out<<Def->ParameterKey<<','<<int(Def->FactionSlot)<<','<<Def->ParameterSymbol<<','<<Def->BaseCost<<','<<Def->InitialHealth<<','<<Def->MaximumHealth<<','<<Def->MechanicalShield<<','<<Def->EnergyShield<<','<<Def->MechanicalOffense<<','<<Def->EnergyOffense<<','<<Def->BaseManpower<<','<<Def->BaseBuildTime<<','<<Def->PointerCapabilities<<'\n';
        CHECK(Out.good());
        std::ofstream Types(argv[2]);CHECK(Types.good());
        for(const auto* Type=EntityTypeCatalog::Begin();Type!=EntityTypeCatalog::End();++Type)
            Types<<Type->TypeKey<<','<<Type->NativeClass<<','<<Type->ParameterKey<<'\n';
        CHECK(Types.good());
    }
    std::printf("PASS 411 native parameter definitions, 202 class registrations, recovered combat/resource/workforce rules, native construction payments/starvation/completion and damage during construction; no original runtime parity claim\n");
}
