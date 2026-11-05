#pragma once
#include "PartCatalog.h"
#include "../CombatSampleSim.h"
namespace FatigueGame {
// Parameter damage channels VERIFIED_RESOURCE. Arm/projectile name bindings
// and firing rates/ranges/speeds INFERRED, not recovered native attack code.
struct PartWeapons {
 static bool SpecialImplemented(uint32_t Type){return PartCatalog::Basic(Type)||Type==SymbolId("CReconTorso")||Type==SymbolId("CReconLegs")||Type==SymbolId("CEnergyBlasterArm")||Type==SymbolId("CHomingMissilesArm")||Type==SymbolId("CGattlingGunArm");}
 static bool Supported(uint32_t Type){return PartCatalog::Find(Type)!=nullptr;}
 static CombatSample::ArmWeapon Get(uint32_t Type,uint8_t Slot){CombatSample::ArmWeapon W;if(const auto* D=EntityTypeCatalog::Parameters(Type,Slot)){W.MeleeMechanical=D->MechanicalOffense;W.MeleeEnergy=D->EnergyOffense;}const char* Parameter=nullptr;
  if(Type==SymbolId("CEnergyBlasterArm")){Parameter="EnergyBlast_UnitParams";W.Kind=CombatSample::Weapon::Energy;W.Cooldown=15;W.Speed=150;W.Range=3300;}
  else if(Type==SymbolId("CHomingMissilesArm")){Parameter="HomingMissile_UnitParams";W.Kind=CombatSample::Weapon::Missile;W.Cooldown=65;W.Speed=95;W.Range=4500;}
  else if(Type==SymbolId("CGattlingGunArm")){Parameter="GattlingBullet_UnitParams";W.Kind=CombatSample::Weapon::Ballistic;W.Cooldown=6;W.Speed=220;W.Range=3000;}
  if(Parameter)if(const auto* D=UnitCatalog::Find(Parameter,Slot)){W.Enabled=true;W.Mechanical=D->MechanicalOffense;W.Energy=D->EnergyOffense;}return W;
 }
};
}
