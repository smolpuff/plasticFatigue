#pragma once
#include "PartCatalog.h"
#include "../CombatSampleSim.h"
namespace FatigueGame {
// Parameter damage channels VERIFIED_RESOURCE. Arm/projectile name bindings
// and firing rates/ranges/speeds INFERRED, not recovered native attack code.
struct PartWeapons {
 static CombatSample::ArmRole Role(uint32_t Type){
  using CombatSample::ArmRole;
  if(Type==SymbolId("CKatanaSwordArm"))return ArmRole::Katana;
  if(Type==SymbolId("CAxeArm"))return ArmRole::Axe;
  if(Type==SymbolId("CShieldArm"))return ArmRole::KineticShield;
  if(Type==SymbolId("CEnergyShieldArm"))return ArmRole::EnergyShield;
  if(Type==SymbolId("CArmorFistArm"))return ArmRole::ArmorFist;
  if(Type==SymbolId("CLaserSwordArm"))return ArmRole::LaserSword;
  if(Type==SymbolId("CHammerHandArm"))return ArmRole::HammerHand;
  if(Type==SymbolId("CBladeFistArm"))return ArmRole::BladeFist;
  if(Type==SymbolId("CRotaryBladeArm"))return ArmRole::RotaryBlade;
  if(Type==SymbolId("CElectroGripArm"))return ArmRole::ElectroGrip;
  if(Type==SymbolId("CPowerFistArm"))return ArmRole::PowerFist;
  if(Type==SymbolId("CCarpetBombArm"))return ArmRole::CarpetBomb;
  if(Type==SymbolId("CEnergyBlasterArm"))return ArmRole::EnergyBlaster;
  if(Type==SymbolId("CHomingMissilesArm"))return ArmRole::HomingMissiles;
  return ArmRole::Standard;
 }
 static bool SpecialImplemented(uint32_t Type){return Role(Type)!=CombatSample::ArmRole::Standard||PartCatalog::Basic(Type)||Type==SymbolId("CLongMissileArm")||Type==SymbolId("CPlasmaCannonArm")||Type==SymbolId("CSniperLaserArm")||Type==SymbolId("CJetPackTorso")||Type==SymbolId("CGRPCammoTorso")||Type==SymbolId("CPowerPulseLegs")||Type==SymbolId("CSelfRepairTorso")||Type==SymbolId("CHighSpeedLegs")||Type==SymbolId("CSonarLegs")||Type==SymbolId("CReconTorso")||Type==SymbolId("CReconLegs")||Type==SymbolId("CEnergyBlasterArm")||Type==SymbolId("CHomingMissilesArm")||Type==SymbolId("CGattlingGunArm");}
 static bool Supported(uint32_t Type){return PartCatalog::Find(Type)!=nullptr;}
 static CombatSample::ArmWeapon Get(uint32_t Type,uint8_t Slot){CombatSample::ArmWeapon W;W.Role=Role(Type);if(const auto* D=EntityTypeCatalog::Parameters(Type,Slot)){W.MeleeMechanical=D->MechanicalOffense;W.MeleeEnergy=D->EnergyOffense;}const char* Parameter=nullptr;
  if(Type==SymbolId("CEnergyBlasterArm")){Parameter="EnergyBlast_UnitParams";W.Kind=CombatSample::Weapon::Energy;W.Cooldown=15;W.Speed=150;W.Range=3300;}
  else if(Type==SymbolId("CHomingMissilesArm")){Parameter="HomingMissile_UnitParams";W.Kind=CombatSample::Weapon::Missile;W.Cooldown=65;W.Speed=95;W.Range=4500;}
  else if(Type==SymbolId("CGattlingGunArm")){Parameter="GattlingBullet_UnitParams";W.Kind=CombatSample::Weapon::Ballistic;W.Cooldown=6;W.Speed=220;W.Range=3000;}
  else if(Type==SymbolId("CLongMissileArm")){Parameter="LongMissile_UnitParams";W.Kind=CombatSample::Weapon::Missile;W.Cooldown=120;W.Speed=100;W.Range=7000;W.Guided=false;}
  else if(Type==SymbolId("CPlasmaCannonArm")){Parameter="PlasmaBullet_UnitParams";W.Kind=CombatSample::Weapon::Energy;W.Cooldown=45;W.Speed=600;W.Range=4800;}
  else if(Type==SymbolId("CSniperLaserArm")){Parameter="Llaser_UnitParams";W.Kind=CombatSample::Weapon::Energy;W.Cooldown=120;W.Speed=900;W.Range=6500;}
  else if(Type==SymbolId("CCarpetBombArm")){Parameter="CBombs_UnitParams";W.Kind=CombatSample::Weapon::Ballistic;W.Cooldown=75;W.Speed=100;W.Range=4200;W.Guided=false;}
  if(Parameter)if(const auto* D=UnitCatalog::Find(Parameter,Slot)){W.Enabled=true;W.Mechanical=D->MechanicalOffense;W.Energy=D->EnergyOffense;}return W;
 }
};
}
