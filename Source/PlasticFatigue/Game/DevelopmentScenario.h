#pragma once
#include "MatchState.h"
namespace FatigueGame
{
// Development starting layout only. Native class/stat definitions are real;
// starting balances, positions, speed tuning and faction slots are fixtures,
// not a claim that an original mission or legal Combot assembly is recovered.
inline MatchState DevelopmentScenario(bool WorldResources=false,uint8_t LocalSlot=0,uint8_t EnemySlot=0)
{
    MatchState Match;
    for(uint8_t Player=0;Player<8;++Player)Match.InitializePlayer(Player,WorldResources?10000.f:100.f,WorldResources?1000000.f:5000.f,WorldResources?10000.f:100.f,WorldResources?1000000.f:10000.f);
    using FatigueMatch::Kind;using FatigueMatch::Layer;
    Match.Spawn(0,LocalSlot,Kind::Combot,Layer::Surface,SymbolId("CRobot"),-1800,-900,30);
    Match.Spawn(0,LocalSlot,Kind::Combot,Layer::Surface,SymbolId("CRobot"),-1800,300,30);
    Match.Spawn(0,LocalSlot,Kind::Combot,Layer::Surface,SymbolId("CRobot"),-1800,1500,30);
    Match.Spawn(1,EnemySlot,Kind::Combot,Layer::Surface,SymbolId("CRobot"),2200,300,30);
    Match.Spawn(0,LocalSlot,Kind::GroundVehicle,Layer::Underground,SymbolId("CHoverTruck"),0,0,30);
    Match.Spawn(0,LocalSlot,Kind::Aircraft,Layer::Orbit,SymbolId("CHoverJet"),0,0,40);
    // Normal player matches start with a completed preplaced structure, not
    // an invisible automatic builder. Legacy smoke fixtures retain their
    // explicitly test-only construction workload.
    Match.Spawn(0,LocalSlot,Kind::GroundVehicle,Layer::Surface,SymbolId("CCryoFarm"),-3500,-2000,0,!WorldResources,WorldResources?0:1);
    return Match;
}
}
