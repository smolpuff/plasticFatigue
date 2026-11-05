#pragma once
#include "NativeGameData.h"
namespace FatigueGame {
enum class BuildingRole { AI,AircraftFactory,Artillery,Assembly,AttackEnhancer,ConstructionEnhancer,Core,DefenseEnhancer,Elevator,Interception,Outpost,Parts,Recon,ReconEnhancer,Relay,Research,Solar,Storage,Unknown,VehicleFactory,Wall,Workforce };
struct BuildingDefinition {uint32_t Type;const char* NativeClass;const char* Name;BuildingRole Role;bool HasDescribedRole;};
class BuildingCatalog {public:
 static const BuildingDefinition* Begin(){static const BuildingDefinition Entries[]={
{15572816u,"CPointDefenseSystem","Point Defense",BuildingRole::Interception,true},
{63698336u,"CMobileWall","Mobile Wall",BuildingRole::Wall,true},
{466393959u,"CRobotPartFactory","Combot Parts Factory",BuildingRole::Parts,true},
{577291991u,"CRailGun","Rail Gun",BuildingRole::Artillery,true},
{810604847u,"CMatterConverter","Matter Converter",BuildingRole::Core,true},
{1124734906u,"CSolarPanel","Solar Panel",BuildingRole::Solar,true},
{1200021952u,"CConstructionEnhancer","Construction Enhancer",BuildingRole::ConstructionEnhancer,true},
{1419166130u,"CAIFacility","AIL Facility",BuildingRole::AI,true},
{1541739341u,"CCrewTrainingFacility","Crew Training Facility",BuildingRole::Unknown,false},
{1736662434u,"CAircraftHanger","Aircraft Hangar",BuildingRole::AircraftFactory,true},
{1815722742u,"CEnergyBank","Energy Bank",BuildingRole::Storage,true},
{2006043491u,"CDataRelay","Defense Relay",BuildingRole::Relay,true},
{2049469058u,"CReconEnhancer","Recon Enhancer",BuildingRole::ReconEnhancer,true},
{2251031149u,"CDefenseEnhancer","Defense Enhancer",BuildingRole::DefenseEnhancer,true},
{2333289782u,"CVehicleFactory","Vehicle Factory",BuildingRole::VehicleFactory,true},
{2599104682u,"CRobotAssemblyBay","Combot Assembly Bay",BuildingRole::Assembly,true},
{2687055613u,"CImagingPole","Imaging Pole",BuildingRole::Recon,true},
{2751433188u,"COutpost","Outpost",BuildingRole::Outpost,true},
{3188986123u,"CUndergroundElevator","Underground Elevator",BuildingRole::Elevator,true},
{3222970762u,"CPrison","Prison",BuildingRole::Unknown,false},
{3347163033u,"CResearchFacility","Research Facility",BuildingRole::Research,true},
{3393842352u,"CAttackEnhancer","Attack Enhancer",BuildingRole::AttackEnhancer,true},
{3400515978u,"CSurfaceElevator","Surface Elevator",BuildingRole::Elevator,true},
{3424898157u,"CCryoFarm","Cryo Farm",BuildingRole::Workforce,true},
{3552813643u,"CArcheologyStation","Archeology Station",BuildingRole::Unknown,false},
};return Entries;}
 static constexpr size_t Count(){return 25;}
 static const BuildingDefinition* Find(uint32_t Type){for(size_t I=0;I<Count();++I)if(Begin()[I].Type==Type)return Begin()+I;return nullptr;}
};
}
