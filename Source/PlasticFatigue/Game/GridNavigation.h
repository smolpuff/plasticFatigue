#pragma once
#include "StateCodec.h"
#include <algorithm>
#include <queue>
#include <cstdlib>
namespace FatigueGame {
struct NavPoint {int32_t X=0,Y=0;};
// Development navigation, not a recovered Metal Fatigue algorithm. Grid cells
// represent static geometry plus agent clearance; deterministic eight-way A* with corner-safe line-of-sight smoothing.
class GridNavigation {
public:
 int Width=0,Cell=300,Minimum=-12000;std::vector<uint8_t> Blocked,Occluded;
 bool Enabled()const{return Width>0;}
 bool Valid()const{return Width==0?Blocked.empty()&&Occluded.empty():Width>=4&&Width<=256&&Cell>=50&&Cell<=1000&&Minimum>=-100000&&Minimum<=100000&&Blocked.size()==size_t(Width*Width)&&(Occluded.empty()||Occluded.size()==Blocked.size())&&std::all_of(Blocked.begin(),Blocked.end(),[](uint8_t V){return V<=1;})&&std::all_of(Occluded.begin(),Occluded.end(),[](uint8_t V){return V<=1;});}
 int Index(int X,int Y)const {if(!Enabled()||X<Minimum||Y<Minimum||X>=Minimum+Width*Cell||Y>=Minimum+Width*Cell)return -1;return (Y-Minimum)/Cell*Width+(X-Minimum)/Cell;}
 NavPoint Center(int I)const{return {Minimum+(I%Width)*Cell+Cell/2,Minimum+(I/Width)*Cell+Cell/2};}
 bool Free(int X,int Y)const {const int I=Index(X,Y);return I>=0&&!Blocked[I];}
 bool Clear(NavPoint A,NavPoint B)const {
  if(!Enabled())return true;const int Steps=1+std::max(std::abs(B.X-A.X),std::abs(B.Y-A.Y))/50;
  int Previous=Index(A.X,A.Y);if(Previous<0||Blocked[Previous])return false;
  for(int I=1;I<=Steps;++I){const int N=Index(A.X+int(int64_t(B.X-A.X)*I/Steps),A.Y+int(int64_t(B.Y-A.Y)*I/Steps));if(N<0||Blocked[N])return false;
   if(N%Width!=Previous%Width&&N/Width!=Previous/Width&&(Blocked[N/Width*Width+Previous%Width]||Blocked[Previous/Width*Width+N%Width]))return false;Previous=N;}return true;
 }
 bool Visible(NavPoint A,NavPoint B)const {
  if(Occluded.empty())return Clear(A,B);const int Steps=1+std::max(std::abs(B.X-A.X),std::abs(B.Y-A.Y))/50;
  for(int I=0;I<=Steps;++I){const int N=Index(A.X+int(int64_t(B.X-A.X)*I/Steps),A.Y+int(int64_t(B.Y-A.Y)*I/Steps));if(N<0||Occluded[N])return false;}return true;
 }
 NavPoint Nearest(NavPoint P)const {
  if(!Enabled()||Free(P.X,P.Y))return P;int Best=-1;int64_t Distance=INT64_MAX;
  for(int I=0;I<Width*Width;++I)if(!Blocked[I]){const auto C=Center(I);const int64_t DX=int64_t(C.X)-P.X,DY=int64_t(C.Y)-P.Y,D=DX*DX+DY*DY;if(D<Distance){Distance=D;Best=I;}}
  return Best<0?P:Center(Best);
 }
 void BlockCircle(NavPoint P,int Radius) {
  if(!Enabled())return;const int X0=std::max(0,(P.X-Radius-Minimum)/Cell),Y0=std::max(0,(P.Y-Radius-Minimum)/Cell);
  const int X1=std::min(Width-1,(P.X+Radius-Minimum)/Cell),Y1=std::min(Width-1,(P.Y+Radius-Minimum)/Cell);
  for(int Y=Y0;Y<=Y1;++Y)for(int X=X0;X<=X1;++X){const auto C=Center(Y*Width+X);const int64_t DX=C.X-P.X,DY=C.Y-P.Y;if(DX*DX+DY*DY<int64_t(Radius)*Radius)Blocked[Y*Width+X]=1;}
 }

 GridNavigation Inflated(int Radius)const {
  auto G=*this;if(!Enabled()||Radius<=0)return G;const int Reach=(Radius+Cell-1)/Cell;
  for(int I=0;I<Width*Width;++I)if(Blocked[I])for(int DY=-Reach;DY<=Reach;++DY)for(int DX=-Reach;DX<=Reach;++DX){const int X=I%Width+DX,Y=I/Width+DY;if(X<0||X>=Width||Y<0||Y>=Width)continue;
   const int GapX=std::max(0,std::abs(DX)*Cell-Cell/2),GapY=std::max(0,std::abs(DY)*Cell-Cell/2);if(GapX*GapX+GapY*GapY<=Radius*Radius)G.Blocked[Y*Width+X]=1;}
  return G;
 }
 std::vector<NavPoint> Path(NavPoint Start,NavPoint Goal)const {
  if(!Enabled())return {Goal};const int S=Index(Start.X,Start.Y),T=Index(Goal.X,Goal.Y);if(S<0||T<0||Blocked[S])return {};
  std::vector<int> Cost(Width*Width,INT32_MAX),Parent(Width*Width,-1);using Entry=std::pair<int,int>;std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> Open;
  auto H=[&](int I){const int X=std::abs(I%Width-T%Width),Y=std::abs(I/Width-T/Width);return 10*std::max(X,Y)+4*std::min(X,Y);};Cost[S]=0;Open.push({H(S),S});int Closest=S;int64_t Best=INT64_MAX;
  while(!Open.empty()){const auto [Score,I]=Open.top();Open.pop();if(Score!=Cost[I]+H(I))continue;
   const auto C=Center(I);const int64_t DX=int64_t(C.X)-Goal.X,DY=int64_t(C.Y)-Goal.Y,D=DX*DX+DY*DY;if(D<Best||(D==Best&&Cost[I]<Cost[Closest])){Best=D;Closest=I;}if(I==T){Closest=T;break;}
   for(int DY2=-1;DY2<=1;++DY2)for(int DX2=-1;DX2<=1;++DX2){if(!DX2&&!DY2)continue;const int X=I%Width+DX2,Y=I/Width+DY2;if(X<0||X>=Width||Y<0||Y>=Width)continue;const int N=Y*Width+X;
    if(Blocked[N]||(DX2&&DY2&&(Blocked[(I/Width)*Width+X]||Blocked[Y*Width+I%Width])))continue;const int New=Cost[I]+(DX2&&DY2?14:10);if(New<Cost[N]){Cost[N]=New;Parent[N]=I;Open.push({New+H(N),N});}}
  }
  if(Closest==S&&S!=T)return {};std::vector<NavPoint> Raw;
  for(int I=Closest;I!=S&&I>=0;I=Parent[I])Raw.push_back(Center(I));std::reverse(Raw.begin(),Raw.end());
  const NavPoint End=Closest==T&&!Blocked[T]&&Clear(Center(T),Goal)?Goal:Center(Closest);if(Raw.empty()||Raw.back().X!=End.X||Raw.back().Y!=End.Y)Raw.push_back(End);
  if(!Raw.empty()&&!Clear(Start,Raw.front()))Raw.insert(Raw.begin(),Center(S));
  // Never insert the start-cell center behind a moving unit. Pull the path
  // taut through visible waypoints for continuous arbitrary-angle travel.
  std::vector<NavPoint> Result;NavPoint From=Start;size_t I=0;while(I<Raw.size()){size_t Last=I;while(Last+1<Raw.size()&&Clear(From,Raw[Last+1]))++Last;Result.push_back(Raw[Last]);From=Raw[Last];I=Last+1;}
  return Result;
 }
 void Write(StateWriter& W)const {W.Put(Width,2);W.Put(Cell,2);W.Put(uint32_t(Minimum),4);W.Put(Blocked.size(),4);W.Bytes.insert(W.Bytes.end(),Blocked.begin(),Blocked.end());W.Put(Occluded.size(),4);W.Bytes.insert(W.Bytes.end(),Occluded.begin(),Occluded.end());}
 bool Read(StateReader& R,bool HasCover=true){Width=int(R.Get(2));Cell=int(R.Get(2));Minimum=R.Signed();auto N=R.Get(4);if(N>256*256)return false;Blocked.clear();for(uint64_t I=0;I<N;++I)Blocked.push_back(uint8_t(R.Get(1)));Occluded.clear();if(HasCover){N=R.Get(4);if(N>256*256)return false;for(uint64_t I=0;I<N;++I)Occluded.push_back(uint8_t(R.Get(1)));}return R.Valid&&Valid();}
};
}
