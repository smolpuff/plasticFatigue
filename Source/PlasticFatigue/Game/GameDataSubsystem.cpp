#include "GameDataSubsystem.h"
#include "GameEntity.h"
#include "PlayerEconomy.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformMisc.h"

DEFINE_LOG_CATEGORY_STATIC(LogFatigueGameData,Log,All);
void UGameDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    using namespace FatigueGame;
    bCatalogValid=UnitCatalog::Validate()&&EntityTypeCatalog::Validate();
    UE_LOG(LogFatigueGameData,Display,TEXT("NativeUnitCatalog %s records=%d build=%hs"),bCatalogValid?TEXT("PASS"):TEXT("FAIL"),int(UnitCatalog::Count()),OriginalBuildSha256.data());
    if(!FParse::Param(FCommandLine::Get(),TEXT("ValidateNativeData")))return;
    const auto* Tank=UnitCatalog::Find("GunTank_UnitParams",0);
    const auto* Bullet=UnitCatalog::Find("TankBullet_UnitParams",0);
    bool Passed=bCatalogValid&&Tank&&Bullet;
    float Remaining=0;
    if(Tank&&Bullet)
    {
        UnitVitals Vitals=UnitVitals::FromDefinition(*Tank);
        Vitals.ApplyDamage({EffectiveOffense(Bullet->MechanicalOffense,0),EffectiveOffense(Bullet->EnergyOffense,0)},EffectiveShield(Tank->MechanicalShield,0),EffectiveShield(Tank->EnergyShield,0),1);
        Remaining=Vitals.Health;
        Passed &= Tank->BaseCost==150&&Tank->InitialHealth==95&&FMath::IsNearlyEqual(Remaining,89.4f,0.00001f);
        GameEntity Entity;
        Passed &= Entity.Initialize(1,SymbolId("CGunTank"),0,0);
        Entity.ReceiveBasicHit(*Bullet,0,0,1);
        Passed &= Entity.Parameters()==Tank&&Entity.HealthState().Health==Remaining;
        PlayerEconomy Economy;
        Economy.Initialize(10,150,20,200);
        Passed &= Economy.CanAfford(ManpowerRequirement(*Tank,0),PurchaseCost(*Tank,1));
        Passed &= Entity.AllocateManpower(Economy).Accepted&&Economy.AvailableManpower()==5;
        Passed &= Economy.SpendMetajoules(PurchaseCost(*Tank,1))&&Economy.Metajoules()==0;
    }
    GameEntity Building;
    PlayerEconomy ConstructionEconomy;
    ConstructionEconomy.Initialize(10,450,20,500);
    bool ConstructionPassed=Building.InitializeConstruction(2,SymbolId("CCryoFarm"),0,0);
    ConstructionPassed &= Building.IsUnderConstruction()&&Building.HealthState().Health==1;
    for(int Second=0;Second<80&&Building.IsUnderConstruction();++Second)Building.AdvanceConstruction(1,1,ConstructionEconomy);
    ConstructionPassed &= !Building.IsUnderConstruction()&&Building.ConstructionPercentage()>=100&&Building.HealthState().Health==1400&&ConstructionEconomy.Metajoules()==0;
    Passed &= ConstructionPassed;
    const FString Report=FString::Printf(TEXT("{\"passed\":%s,\"records\":%d,\"native_families\":%d,\"native_types\":%d,\"construction_passed\":%s,\"gun_tank_cost\":150,\"gun_tank_initial_hp\":95,\"tank_bullet_hit_remaining_hp\":%.9g,\"scope\":\"Native definitions, scalar combat/resource/workforce and construction integrated in Unreal; original runtime parity and playable game incomplete\"}"),Passed?TEXT("true"):TEXT("false"),int(UnitCatalog::Count()),int(UnitCatalog::Count()/3),int(EntityTypeCatalog::Count()),ConstructionPassed?TEXT("true"):TEXT("false"),Remaining);
    Passed &= FFileHelper::SaveStringToFile(Report,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("native-game-data.json")));
    UE_LOG(LogFatigueGameData,Display,TEXT("NativeGameDataValidation %s"),Passed?TEXT("PASS"):TEXT("FAIL"));
    FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);
}
