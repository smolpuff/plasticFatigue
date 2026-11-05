#pragma once
#include "GridNavigation.h"
#include "ReconVision.h"
#include "StateCodec.h"
namespace FatigueGame {
// Remake-only bounded exploration grid. Each bit records one owner's discovery.
// Manual PDF15: underground shroud becomes fog after exploration. Cell size is INFERRED.
struct ExplorationState {
 int Width=0,Minimum=0;static constexpr int Cell=400;
 uint64_t Revision=0;std::vector<uint8_t> Owners;
 void Initialize(const GridNavigation& G){Minimum=G.Minimum;Width=(G.Width*G.Cell+Cell-1)/Cell;Owners.assign(size_t(Width)*Width,0);Revision=1;}
 int Index(int X,int Y)const{if(X<Minimum||Y<Minimum)return -1;const int64_t CX=(int64_t(X)-Minimum)/Cell,CY=(int64_t(Y)-Minimum)/Cell;return CX<Width&&CY<Width?int(CY*Width+CX):-1;}
 bool Seen(uint8_t Owner,int X,int Y)const{const int I=Index(X,Y);return Owner<8&&I>=0&&(Owners[size_t(I)]&(1u<<Owner));}
 void Mark(uint8_t Owner,const std::vector<ReconVision::Source>& Sources){bool Changed=false;for(int I=0;I<Width*Width;++I)if(!(Owners[size_t(I)]&(1u<<Owner))&&ReconVision::Covers(Sources,Minimum+(I%Width)*Cell+Cell/2,Minimum+(I/Width)*Cell+Cell/2)){Owners[size_t(I)]|=uint8_t(1u<<Owner);Changed=true;}if(Changed)++Revision;}
 bool Matches(const GridNavigation& G)const{return Width==(G.Width*G.Cell+Cell-1)/Cell&&Minimum==G.Minimum&&Width>0&&Width<=256&&Owners.size()==size_t(Width)*Width&&Revision>0;}
 void Write(StateWriter& W)const{W.Put(uint32_t(Width),4);W.Put(uint32_t(Minimum),4);W.Put(Revision,8);W.Put(Owners.size(),4);for(auto B:Owners)W.Put(B,1);}
 bool Read(StateReader& R){Width=int(R.Get(4));Minimum=R.Signed();Revision=R.Get(8);const auto N=R.Get(4);if(Width<0||Width>256||N!=uint64_t(Width)*Width||std::abs(int64_t(Minimum))>100000||((Width==0)!=(Revision==0)))return false;Owners.resize(size_t(N));for(auto& B:Owners)B=uint8_t(R.Get(1));return R.Valid;}
};
}
