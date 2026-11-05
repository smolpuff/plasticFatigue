#pragma once
#include <algorithm>
#include <cmath>
namespace FatigueGame {
// Health-derived presentation, not new native component-health rules. A new
// construction site's low HP is construction progress, not accumulated damage.
inline int BuildingDamageStage(float Health,float Maximum,bool Construction=false){
 if(!std::isfinite(Health)||!std::isfinite(Maximum)||Maximum<=0)return 0;
 if(Health<1)return 4;if(Construction)return 0;
 return std::clamp(int(std::clamp((Maximum-Health)/Maximum,0.f,1.f)*4+.00001f),0,3);
}
inline bool FarmPieceDetached(int Stage,int Piece){return Stage>=4||(Stage>=1&&(Piece==2||Piece==3))||(Stage>=2&&(Piece==4||Piece==5))||(Stage>=3&&(Piece==6||Piece==7||Piece==8));}
}
