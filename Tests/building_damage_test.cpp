#include "Game/BuildingDamage.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace FatigueGame;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
int main(){CHECK(BuildingDamageStage(1400,1400)==0);CHECK(BuildingDamageStage(1051,1400)==0);CHECK(BuildingDamageStage(1050,1400)==1);CHECK(BuildingDamageStage(701,1400)==1);CHECK(BuildingDamageStage(700,1400)==2);CHECK(BuildingDamageStage(351,1400)==2);CHECK(BuildingDamageStage(350,1400)==3);CHECK(BuildingDamageStage(1,1400)==3);CHECK(BuildingDamageStage(0,1400)==4);CHECK(BuildingDamageStage(1,1400,true)==0);CHECK(BuildingDamageStage(0,1400,true)==4);CHECK(BuildingDamageStage(2000,1400)==0);CHECK(BuildingDamageStage(std::numeric_limits<float>::quiet_NaN(),1400)==0);CHECK(BuildingDamageStage(1,0)==0);
 const int Expected[]={0,2,4,7,9};for(int Stage=0;Stage<5;++Stage){int Count=0;for(int Piece=0;Piece<9;++Piece)Count+=FarmPieceDetached(Stage,Piece)?1:0;CHECK(Count==Expected[Stage]);}CHECK(!FarmPieceDetached(3,0)&&!FarmPieceDetached(3,1));std::puts("PASS 25/50/75/death boundaries, construction exclusion, finite input guards and progressive 0/2/4/7/9 component loss");}
