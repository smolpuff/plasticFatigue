#pragma once
#include "MatchState.h"
namespace FatigueGame
{
// Two-player development battlefield, not a recovered original map or mode.
inline bool MultiplayerScenario(GridNavigation Grid,MatchState& Out,uint8_t BlueSlot=0,uint8_t RedSlot=0)
{
    using FatigueMatch::Kind;using FatigueMatch::Layer;
    if(BlueSlot>=3||RedSlot>=3)return false;
    MatchState M;
    for(uint8_t P=0;P<8;++P)M.InitializePlayer(P,120,3000,120,8000);
    M.Spawn(0,BlueSlot,Kind::Combot,Layer::Surface,SymbolId("CRobot"),-5500,-6000,14);
    M.Spawn(0,BlueSlot,Kind::Combot,Layer::Surface,SymbolId("CRobot"),-4500,-6000,14);
    M.Spawn(1,RedSlot,Kind::Combot,Layer::Surface,SymbolId("CRobot"),5500,6000,14);
    M.Spawn(1,RedSlot,Kind::Combot,Layer::Surface,SymbolId("CRobot"),4500,6000,14);
    M.Spawn(0,BlueSlot,Kind::GroundVehicle,Layer::Underground,SymbolId("CHoverTruck"),-1800,0,30);
    M.Spawn(1,RedSlot,Kind::Aircraft,Layer::Orbit,SymbolId("CHoverJet"),6000,-6000,40);
    const auto Farm=Grid.Inflated(430).Nearest({-7500,-7500});
    M.Spawn(0,BlueSlot,Kind::GroundVehicle,Layer::Surface,SymbolId("CCryoFarm"),Farm.X,Farm.Y,0);
    if(!M.EnableDevelopmentBattle(std::move(Grid))||!M.EnableLayerWorld(true)||!M.EnableBaseSystems())return false;
    M.SetPlayerControlled(3);
    M.EquipFactionStarters();
    auto Spawn=[&](uint8_t P,const char* Type,Kind K,Layer L,NavPoint Goal,int Radius,int Speed)
    {
        const auto Q=M.Navigation(L).Inflated(Radius).Nearest(Goal);
        return M.Spawn(P,P?RedSlot:BlueSlot,K,L,SymbolId(Type),Q.X,Q.Y,Speed);
    };
    for(uint8_t P=0;P<2;++P)
    {
        const int Sign=P?1:-1;
        if(!Spawn(P,"CMatterConverter",Kind::GroundVehicle,Layer::Surface,{Sign*7500,Sign*6000},430,0)||
           !Spawn(P,"CHoverTruck",Kind::GroundVehicle,Layer::Surface,{Sign*5500,Sign*7500},200,30)||
           !Spawn(P,"CVehicleFactory",Kind::GroundVehicle,Layer::Surface,{Sign*7500,Sign*4500},430,0))return false;
    }
    if(!Spawn(1,"CCryoFarm",Kind::GroundVehicle,Layer::Surface,{7500,7500},430,0)||
       !Spawn(1,"CHoverTruck",Kind::GroundVehicle,Layer::Underground,{1800,0},200,30)||
       !Spawn(1,"CDrillTruck",Kind::GroundVehicle,Layer::Underground,{900,0},200,25)||
       !Spawn(0,"CHoverJet",Kind::Aircraft,Layer::Orbit,{-6000,6000},0,40))return false;
    if(!M.AddStartingLayerFacilities(1,RedSlot,{-6000,3000},{6000,-6000}))return false;
    M.AddOpposingStartingDeposits();
    // No commands or targets are seeded. Both players must choose every task.
    MatchState Check;if(!Check.Load(M.Save()))return false;
    Out=std::move(M);return true;
}
}
