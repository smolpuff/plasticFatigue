#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "RHI.h"
#include "CanvasItem.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
using namespace FatigueGame;

void AGameMatchHUD::DrawMechanicalHUD(AGameMatchPawn* Pawn){
 CrewPortraitSubject=0;
 const auto L=Pawn->HUDLayout();const float S=L.S;const auto& State=Pawn->Match()->GameState();const auto& Battle=State.Battle();
 const FLinearColor Ink(.008f,.01f,.012f,1),Steel(.018f,.041f,.085f,1),Edge(.20f,.32f,.46f,1),Paper(.78f,.81f,.79f,1),Muted(.38f,.43f,.43f,1),Amber(.83f,.55f,.19f,1),Green(.35f,.67f,.34f,1);
 UFont* Font=GEngine->GetMediumFont();
 auto Fill=[&](HUDRect R,FLinearColor C){DrawRect(C,R.X,R.Y,R.W,R.H);};
 // A blue anodized housing with lit bevels, recessed black glass and fasteners.
 auto Frame=[&](HUDRect R,bool Deep=false){Fill(R,Ink);for(int Y=1;Y<int(R.H)-1;++Y){const float T=float(Y)/FMath::Max(1.f,R.H);const float Light=Deep?.35f:(.82f+.34f*FMath::Cos(T*3.14159f));Fill({R.X+1,R.Y+float(Y),R.W-2,1},FLinearColor(.023f*Light,.065f*Light,.14f*Light,1));}DrawLine(R.X,R.Y,R.X+R.W,R.Y,Edge,1);DrawLine(R.X+1,R.Y+1,R.X+R.W-1,R.Y+1,FLinearColor(.09f,.19f,.32f,1),1);DrawLine(R.X,R.Y,R.X,R.Y+R.H,Edge,1);DrawLine(R.X+R.W,R.Y,R.X+R.W,R.Y+R.H,Ink,2);DrawLine(R.X,R.Y+R.H,R.X+R.W,R.Y+R.H,Ink,2);};
 auto Screw=[&](float X,float Y){Fill({X-2*S,Y-2*S,4*S,4*S},Ink);DrawLine(X-1*S,Y-1*S,X+1*S,Y+1*S,Edge,S);};
 auto Poly=[&](std::initializer_list<FVector2D> Points,FLinearColor Color){TArray<FVector2D> P(Points);for(int I=1;I+1<P.Num();++I){FCanvasTriangleItem T(P[0],P[I],P[I+1],GWhiteTexture);T.SetColor(Color);T.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(T);}};
 auto Icon=[&](HUDRect R,int Kind,FLinearColor C){const float X=R.X,Y=R.Y,W=R.W,H=R.H;auto Line=[&](float A,float B,float D,float E){DrawLine(X+A*W,Y+B*H,X+D*W,Y+E*H,C,1.5f*S);};auto Box=[&](float A,float B,float D,float E){Line(A,B,D,B);Line(D,B,D,E);Line(D,E,A,E);Line(A,E,A,B);};
  auto Shape=[&](std::initializer_list<FVector2D> Points,FLinearColor Color){TArray<FVector2D> P;for(auto V:Points)P.Add(FVector2D(X+V.X*W,Y+V.Y*H));for(int I=1;I+1<P.Num();++I){FCanvasTriangleItem T(P[0],P[I],P[I+1],GWhiteTexture);T.SetColor(Color);T.BlendMode=SE_BLEND_Translucent;Canvas->DrawItem(T);}};
  const FLinearColor Top(.38f,.48f,.54f,1),Side(.12f,.20f,.28f,1),Front(.26f,.34f,.39f,1),Blue(.05f,.29f,.49f,1),Gold(.65f,.39f,.10f,1);

  if(Kind>=10&&Kind<=25){
   // Individually authored isometric project illustrations, not repeated category glyphs.
   auto Block=[&](float A,float B,float BW,float BH,float Z,FLinearColor Roof){Shape({{A,B},{A+BW,B-.16f},{A+BW+BH,B+BH-.16f},{A+BH,B+BH}},Roof);Shape({{A,B},{A+BH,B+BH},{A+BH,B+BH+Z},{A,B+Z}},Front);Shape({{A+BH,B+BH},{A+BW+BH,B+BH-.16f},{A+BW+BH,B+BH-.16f+Z},{A+BH,B+BH+Z}},Side);};
   if(Kind==12){for(int I=0;I<3;++I){const float B=.25f+I*.18f;Block(.08f,B,.54f,.16f,.05f,Blue);Line(.25f,B-.03f,.4f,B+.1f);Line(.44f,B-.08f,.6f,B+.05f);}Line(.45f,.78f,.45f,.95f);}
   else if(Kind==22){Line(.5f,.2f,.5f,.9f);Line(.45f,.2f,.55f,.2f);Line(.38f,.3f,.62f,.3f);Line(.3f,.4f,.7f,.4f);Block(.3f,.84f,.22f,.13f,.05f,Top);Shape({{.47f,.08f},{.55f,.08f},{.58f,.22f},{.44f,.22f}},Gold);}
   else if(Kind==23){for(int I=0;I<3;++I)Block(.07f+I*.20f,.46f,.16f,.14f,.28f,Top);}
   else if(Kind==24){Block(.15f,.64f,.45f,.18f,.18f,Blue);Shape({{.44f,.6f},{.55f,.62f},{.87f,.1f},{.77f,.06f}},Top);Line(.43f,.6f,.78f,.08f);}
   else if(Kind==25){Block(.2f,.67f,.38f,.18f,.12f,Top);Shape({{.2f,.25f},{.8f,.25f},{.65f,.5f},{.35f,.5f}},Blue);Line(.5f,.5f,.5f,.74f);Line(.5f,.17f,.5f,.38f);}
   else if(Kind==10){Block(.08f,.46f,.55f,.2f,.23f,Top);for(int I=0;I<3;++I)Block(.16f+I*.17f,.38f,.10f,.09f,.12f,Blue);}
   else if(Kind==11){Block(.15f,.37f,.5f,.2f,.36f,Top);for(int I=0;I<3;++I)Line(.3f+I*.11f,.63f,.3f+I*.11f,.84f);}
   else if(Kind==13){Block(.2f,.52f,.4f,.2f,.27f,Blue);Block(.38f,.26f,.16f,.1f,.3f,Top);Shape({{.42f,.23f},{.52f,.2f},{.55f,.45f},{.45f,.47f}},Gold);}
   else if(Kind==14||Kind==18){Block(.06f,.46f,.56f,.22f,.26f,Top);Block(.12f,.14f,.15f,.10f,.3f,Blue);Line(.53f,.64f,.53f,.86f);Line(.65f,.61f,.65f,.83f);}
   else if(Kind==15||Kind==20||Kind==21){Block(.18f,.5f,.42f,.2f,.22f,Blue);Line(.5f,.47f,.5f,.12f);Line(.3f,.24f,.7f,.24f);Line(.4f,.15f,.6f,.15f);if(Kind==20){Line(.33f,.37f,.67f,.37f);Line(.37f,.31f,.63f,.31f);}}
   else if(Kind==17){Block(.04f,.4f,.6f,.23f,.3f,Top);Shape({{.2f,.68f},{.54f,.59f},{.54f,.86f},{.2f,.95f}},Ink);Line(.22f,.67f,.55f,.58f);}
   else {Block(.12f,.43f,.5f,.23f,.24f,Top);Block(.3f,.25f,.24f,.14f,.1f,Blue);Line(.28f,.68f,.55f,.6f);}
   return;
  }
  if(Kind==0){Line(.18f,.8f,.8f,.2f);Line(.4f,.2f,.8f,.2f);Line(.8f,.2f,.8f,.6f);Line(.18f,.6f,.18f,.8f);Line(.18f,.8f,.4f,.8f);}
  else if(Kind==1){Box(.23f,.23f,.77f,.77f);Line(.3f,.32f,.7f,.32f);}
  else if(Kind==2){Box(.28f,.28f,.72f,.72f);Line(.5f,.03f,.5f,.37f);Line(.5f,.63f,.5f,.97f);Line(.03f,.5f,.37f,.5f);Line(.63f,.5f,.97f,.5f);}
  else if(Kind==3){Line(.15f,.15f,.8f,.8f);Line(.8f,.15f,.15f,.8f);Line(.12f,.12f,.35f,.12f);Line(.12f,.12f,.12f,.35f);Box(.65f,.65f,.86f,.86f);}
  else if(Kind==4){Box(.12f,.38f,.88f,.85f);Box(.32f,.16f,.68f,.38f);for(int I=0;I<3;++I){Box(.22f+I*.22f,.52f,.32f+I*.22f,.72f);}Line(.1f,.9f,.9f,.9f);}
  else if(Kind==5){Box(.3f,.18f,.72f,.5f);Box(.25f,.56f,.78f,.8f);Line(.12f,.42f,.3f,.35f);Line(.12f,.42f,.12f,.7f);Line(.85f,.42f,.72f,.35f);Line(.85f,.42f,.85f,.7f);Line(.36f,.8f,.3f,.95f);Line(.65f,.8f,.72f,.95f);}
  else if(Kind==6){Shape({{.12f,.26f},{.28f,.13f},{.62f,.17f},{.77f,.34f},{.58f,.53f},{.2f,.47f}},Top);Shape({{.2f,.47f},{.58f,.53f},{.62f,.78f},{.31f,.91f},{.16f,.73f}},Side);Shape({{.3f,.4f},{.59f,.43f},{.64f,.74f},{.32f,.82f}},Blue);Shape({{.62f,.25f},{.96f,.19f},{.96f,.34f},{.69f,.4f}},Front);Line(.32f,.55f,.55f,.58f);Line(.32f,.64f,.55f,.67f);}
  else if(Kind==7){Line(.2f,.85f,.8f,.25f);Line(.8f,.25f,.55f,.25f);Line(.8f,.25f,.8f,.5f);Line(.15f,.2f,.15f,.5f);Line(.15f,.5f,.4f,.5f);}
  else if(Kind==26){Line(.5f,.18f,.5f,.82f);Line(.18f,.5f,.82f,.5f);Box(.12f,.12f,.88f,.88f);}
  else if(Kind==8){Box(.25f,.15f,.75f,.85f);Box(.35f,.2f,.65f,.4f);Box(.35f,.6f,.65f,.8f);}
  else {for(int I=0;I<3;++I){Line(.15f,.25f+I*.25f,.85f,.25f+I*.25f);Line(.3f+I*.2f,.12f,.3f+I*.2f,.88f);}}
 };
 auto Text=[&](const FString& Label,float X,float Y,float Scale,FLinearColor Color){DrawText(Label,Color,X,Y,Font,Scale*S);};
 auto Fit=[&](const FString& Label,HUDRect R,float Scale,FLinearColor Color){float W=0,H=0;GetTextSize(Label,W,H,Font,Scale*S);const float F=FMath::Min(1.f,(R.W-8*S)/FMath::Max(1.f,W));DrawText(Label,Color,R.X+4*S,R.Y+(R.H-H*F)*.5f,Font,Scale*S*F);};
 const FVector2D Mouse=Pawn->Pointer();
 auto Button=[&](HUDRect R,FString Label,bool Active=false){const bool Hover=R.Contains(float(Mouse.X),float(Mouse.Y));Frame(R,true);if(Hover)Fill({R.X+2,R.Y+2,R.W-4,R.H-4},FLinearColor(.035f,.105f,.20f,1));if(Active)Fill({R.X+2,R.Y+2,2*S,R.H-4},Amber);int Cut=INDEX_NONE;if(Label.FindChar('[',Cut))Label=Label.Left(Cut).TrimEnd();Label.RemoveFromStart(TEXT("* "));float W=0,H=0;GetTextSize(Label,W,H,Font,.65f*S);if(W>R.W-10*S){int Space=INDEX_NONE;for(int I=Label.Len()/2;I<Label.Len();++I)if(Label[I]==' '){Space=I;break;}if(Space!=INDEX_NONE){Fit(Label.Left(Space),{R.X,R.Y+2*S,R.W,R.H*.48f},.61f,Active?Amber:Paper);Fit(Label.Mid(Space+1),{R.X,R.Y+R.H*.48f,R.W,R.H*.48f},.61f,Paper);return;}}Fit(Label,R,.65f,Active?Amber:Paper);};
 // Opaque machined frame surrounds (but does not cover) the already drawn map.
 const auto Map=L.Map();Fill({L.SideX,0,L.SideW,Map.Y},Steel);Fill({L.SideX,Map.Y,Map.X-L.SideX,Map.H},Steel);Fill({Map.X+Map.W,Map.Y,L.Width-Map.X-Map.W,Map.H},Steel);Fill({L.SideX,Map.Y+Map.H,L.SideW,L.Height-Map.Y-Map.H},Steel);
 for(int I=0;I<9;++I){const float X=L.SideX+I*S;DrawLine(X,0,X,L.Height,FLinearColor(.025f+I*.008f,.06f+I*.008f,.12f+I*.009f,1),S);}for(int I=0;I<7;++I){const float X=L.Width-(I+1)*S;DrawLine(X,0,X,L.Height,FLinearColor(.02f+I*.005f,.04f+I*.006f,.08f+I*.008f,1),S);}DrawLine(L.SideX,0,L.SideX,L.Height,Edge,2);DrawLine(Map.X-1,Map.Y-1,Map.X+Map.W+1,Map.Y-1,Edge,1);DrawLine(Map.X-1,Map.Y-1,Map.X-1,Map.Y+Map.H+1,Ink,2);
 const TCHAR* SeatNames[]={TEXT("RIMTECH"),TEXT("MILAGRO"),TEXT("NEUROPA")};
 uint8 SeatFaction=0;for(const auto& E:State.Objects())if(E.second.Native.Owner()==Pawn->Match()->LocalPlayer()){SeatFaction=E.second.Native.FactionSlot();break;}
 Text(SeatNames[FMath::Min<int>(SeatFaction,2)],L.SideX+13*S,5*S,.92f,Paper);Text(TEXT("COMMAND INTERFACE"),L.SideX+109*S,9*S,.48f,Muted);
 const TCHAR* Globals[]={State.IsPaused()?TEXT("Play"):TEXT("Pause"),TEXT("Save"),TEXT("Load"),TEXT("Link"),TEXT("FPS")};for(int I=0;I<5;++I)Button(L.Global(I),Globals[I],I==0&&State.IsPaused());
 const TCHAR* LayerCodes[]={TEXT("S"),TEXT("U"),TEXT("O")};for(int I=0;I<3;++I)Button(L.Layer(I),LayerCodes[I],Pawn->Layer()==I);
 Text(Pawn->Layer()==0?TEXT("SURFACE"):Pawn->Layer()==1?TEXT("UNDERGROUND"):TEXT("ORBIT"),Map.X,Map.Y-12*S,.5f,Muted);
 Frame(L.Resources());const auto& Economy=State.Economy(Pawn->Match()->LocalPlayer());
 auto Meter=[&](float X,const FString& Label,float Fraction,FLinearColor Color){Fit(Label,{X,3*S,220*S,22*S},.67f,Paper);Fill({X+4*S,27*S,210*S,5*S},Ink);Fill({X+4*S,27*S,210*S*FMath::Clamp(Fraction,0.f,1.f),5*S},Color);};
 Meter(8*S,FString::Printf(TEXT("METAJOULES  %.0f / %.0f"),Economy.Metajoules(),Economy.MaximumMetajoules()),Economy.Metajoules()/FMath::Max(1.f,Economy.MaximumMetajoules()),FLinearColor(.62f,.18f,.12f,1));
 Meter(244*S,FString::Printf(TEXT("PERSONNEL  %.0f FREE / %.0f"),Economy.AvailableManpower(),Economy.TotalManpower()),Economy.TotalManpower()/FMath::Max(1.f,Economy.MaximumManpower()),FLinearColor(.67f,.54f,.2f,1));
 Fill({248*S,27*S,210*S*float(Economy.BeingUsedManpower()/FMath::Max(1.f,Economy.MaximumManpower())),5*S},FLinearColor(.67f,.29f,.12f,1));
 const uint64 Seconds=State.Tick()/30;Text(FString::Printf(TEXT("%02llu:%02llu%s"),Seconds/60,Seconds%60,State.IsPaused()?TEXT("  PAUSED"):TEXT("")),490*S,10*S,.74f,State.IsPaused()?Amber:Paper);
 const auto Portrait=L.Portrait();Frame(Portrait,true);Text(TEXT("COMBOT SYSTEMS"),Portrait.X+8*S,Portrait.Y+6*S,.55f,FLinearColor(.10f,.7f,.86f,1));
 TArray<uint32> Selected=Pawn->Selection().Array();Selected.Sort();uint32 Primary=0;for(auto Id:Selected)if(State.Find(Id)&&State.VisibleTo(Pawn->Match()->LocalPlayer(),Id)){Primary=Id;break;}StatsDrawn=0;
 if(!Primary){Text(TEXT("NO UNIT SELECTED"),Portrait.X+12*S,Portrait.Y+47*S,.8f,Paper);Text(TEXT("Select units on the battlefield."),Portrait.X+12*S,Portrait.Y+78*S,.6f,Muted);}
 else {const auto* Object=State.Find(Primary);const auto* Position=State.Positions().Find(Primary);const int Index=Battle.Index(Primary);Fit(Selected.Num()>1?FString::Printf(TEXT("%d UNITS / %s"),Selected.Num(),*Pawn->EntityLabel(Object->Native.NativeType())):Pawn->EntityLabel(Object->Native.NativeType()),{Portrait.X+6*S,Portrait.Y+20*S,264*S,23*S},.83f,Paper);
  FString Activity=State.TerrainState().InTransit(Primary)?TEXT("IN TRANSIT"):State.SurfaceJetFlight(Primary)?TEXT("HOVER / FLIGHT"):Object->ReturningFire?TEXT("DEFENSIVE FIRE"):Position&&Position->Moving?TEXT("MOVING"):State.DockedAt(Primary)?TEXT("ASSEMBLY / REFIT"):Object->Native.IsUnderConstruction()?TEXT("CONSTRUCTION"):Object->Target?TEXT("ORDER ACTIVE"):TEXT("READY");
  if (!State.TerrainState().InTransit(Primary))
  {
   if (const auto Travel=State.TerrainState().Work.find(Primary);Travel!=State.TerrainState().Work.end())
    Activity=Travel->second.Kind==0?TEXT("EXCAVATING"):Travel->second.Kind==1?TEXT("APPROACHING TRANSPORT"):TEXT("PREPARING LAYER FLIGHT");
   else if (const auto Job=State.BaseState().Jobs.find(Primary);Job!=State.BaseState().Jobs.end())
   {
    const TCHAR* Service[] = {TEXT("ENERGY EXTRACTION"),TEXT("DISMANTLING"),TEXT("FIELD REPAIR"),TEXT("RETURN TO HANGAR")};
    if (Job->second.Kind<UE_ARRAY_COUNT(Service)) Activity=Service[Job->second.Kind];
   }
   else if (const auto CargoJob=State.PartsState().Jobs.find(Primary);CargoJob!=State.PartsState().Jobs.end())
    Activity=CargoJob->second.Kind==0?TEXT("COLLECTING PART"):TEXT("DELIVERING PART");
   else if (State.FieldFitTarget(Primary))
    Activity=TEXT("RECOVERING ARM");
   else if (State.PartsState().Cargo(Primary)&&(!Position||!Position->Moving))
    Activity=TEXT("CARRYING SALVAGE");
  }
  if(Index>=0){const auto& F=Battle.World.Fighters[Index];++StatsDrawn;const float X=Portrait.X+12*S,Y=Portrait.Y+48*S;const FLinearColor Cyan(.035f,.58f,.72f,1),Trace(.08f,.27f,.34f,1);const float GX=X+4*S,GY=Y-1*S;
   // An articulated technical portrait: armor, actuators, four independently live components.
   for(int I=0;I<9;++I)DrawLine(GX,GY+I*9*S,GX+88*S,GY+I*9*S,Trace,.5f);
   for(int I=0;I<10;++I)DrawLine(GX+I*9*S,GY,GX+I*9*S,GY+80*S,Trace,.5f);
   auto Armor=[&](float A,float B,float W,float H,int K){const auto C=F.Health[K]>0?Cyan:FLinearColor(.6f,.09f,.02f,1);Poly({{GX+(A+2)*S,GY+B*S},{GX+(A+W-2)*S,GY+B*S},{GX+(A+W)*S,GY+(B+3)*S},{GX+(A+W)*S,GY+(B+H-2)*S},{GX+(A+W-3)*S,GY+(B+H)*S},{GX+A*S,GY+(B+H)*S},{GX+A*S,GY+(B+2)*S}},FLinearColor(C.R*.25f,C.G*.25f,C.B*.25f,1));DrawLine(GX+A*S,GY+B*S,GX+(A+W)*S,GY+B*S,C,S);DrawLine(GX+A*S,GY+B*S,GX+A*S,GY+(B+H)*S,C,S);DrawLine(GX+(A+W)*S,GY+B*S,GX+(A+W)*S,GY+(B+H)*S,C,S);DrawLine(GX+A*S,GY+(B+H)*S,GX+(A+W)*S,GY+(B+H)*S,C,S);};
   Armor(35,0,17,10,3);Armor(29,12,29,26,3);Armor(33,15,21,4,3);Armor(37,23,13,11,3);Armor(26,39,35,7,2);Armor(9,12,17,13,0);Armor(62,12,17,13,1);Armor(12,27,12,10,0);Armor(63,27,12,10,1);Armor(7,39,18,19,0);Armor(62,39,18,19,1);Armor(10,59,13,7,0);Armor(64,59,13,7,1);Armor(29,49,12,15,2);Armor(47,49,12,15,2);Armor(27,67,16,13,2);Armor(45,67,16,13,2);Armor(24,80,20,5,2);Armor(44,80,20,5,2);
   const TCHAR* Names[]={TEXT("R ARM"),TEXT("L ARM"),TEXT("LEGS"),TEXT("TORSO")};const auto Unit=State.AssemblyState().Units.find(Primary);
   for(int K=0;K<4;++K){FString Name=Names[K];if(Unit!=State.AssemblyState().Units.end())if(Unit->second.Parts[K].Type)Name=UTF8_TO_TCHAR(PartCatalog::DisplayName(Unit->second.Parts[K].Type,Unit->second.Parts[K].Slot));const float RowY=Y+K*20*S;Fit(Name,{Portrait.X+108*S,RowY,156*S,12*S},.55f,Cyan);const float Ratio=FMath::Clamp(float(F.Health[K])/FMath::Max(1,F.MaximumHealth[K]),0.f,1.f);for(int J=0;J<16;++J)Fill({Portrait.X+(110+J*7)*S,RowY+13*S,5*S,3*S},float(J)/16<Ratio?Cyan:Trace);}

  }else {const auto& HP=Object->Native.HealthState();
   if(Position && Position->Type==FatigueMatch::Kind::Crew){
    if(!CrewPortrait) CrewPortrait=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Crew/CrewPortrait.CrewPortrait"));
    if(CrewPortrait && CrewPortrait->GetResource()){
     FCanvasTileItem Tile(FVector2D(Portrait.X+10*S,Portrait.Y+44*S),CrewPortrait->GetResource(),FVector2D(92*S,92*S),FLinearColor::White);
     Tile.BlendMode=SE_BLEND_Opaque;Canvas->DrawItem(Tile);CrewPortraitSubject=Primary;
    }
   }else if(auto* Subject=Pawn->HUDSubject(Primary)){
    if(!PortraitCamera){PortraitTexture=NewObject<UTextureRenderTarget2D>(this);PortraitTexture->ClearColor=FLinearColor(.006f,.012f,.02f,1);PortraitTexture->InitAutoFormat(256,256);PortraitCamera=NewObject<USceneCaptureComponent2D>(this);PortraitCamera->RegisterComponent();PortraitCamera->TextureTarget=PortraitTexture;PortraitCamera->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;PortraitCamera->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;PortraitCamera->bCaptureEveryFrame=false;PortraitCamera->bAlwaysPersistRenderingState=true;PortraitCamera->bMainViewFamily=true;PortraitCamera->bInheritMainViewCameraPostProcessSettings=true;PortraitCamera->bCaptureOnMovement=false;PortraitCamera->FOVAngle=32;auto& Exposure=PortraitCamera->PostProcessSettings;Exposure.bOverride_AutoExposureMethod=true;Exposure.AutoExposureMethod=AEM_Manual;Exposure.bOverride_AutoExposureApplyPhysicalCameraExposure=true;Exposure.AutoExposureApplyPhysicalCameraExposure=true;Exposure.bOverride_CameraShutterSpeed=true;Exposure.CameraShutterSpeed=125;Exposure.bOverride_CameraISO=true;Exposure.CameraISO=200;Exposure.bOverride_DepthOfFieldFstop=true;Exposure.DepthOfFieldFstop=8;Exposure.bOverride_AutoExposureBias=true;Exposure.AutoExposureBias=0;Exposure.bOverride_BloomIntensity=true;Exposure.BloomIntensity=0;PortraitCamera->ShowFlags.SetAtmosphere(false);PortraitCamera->ShowFlags.SetFog(false);PortraitCamera->ShowFlags.SetTemporalAA(false);PortraitCamera->ShowFlags.SetMotionBlur(false);}
    if(GetWorld()->GetRealTimeSeconds()>PortraitNext){FVector Center,Extent;Subject->GetActorBounds(false,Center,Extent);const FVector Eye=Center+FVector(1,-1,.85f).GetSafeNormal()*FMath::Max(150.,Extent.Size()*3.8);PortraitCamera->SetWorldLocationAndRotation(Eye,(Center-Eye).Rotation());PortraitCamera->ShowOnlyActors.Empty();PortraitCamera->ShowOnlyActorComponents(Subject);PortraitCamera->CaptureSceneDeferred();PortraitNext=GetWorld()->GetRealTimeSeconds()+.25;}
    FCanvasTileItem Tile(FVector2D(Portrait.X+10*S,Portrait.Y+44*S),PortraitTexture->GetResource(),FVector2D(92*S,92*S),FLinearColor::White);Tile.BlendMode=SE_BLEND_Opaque;Canvas->DrawItem(Tile);
   }
   Text(TEXT("INTEGRITY"),Portrait.X+111*S,Portrait.Y+55*S,.56f,Muted);Text(FString::Printf(TEXT("%.0f / %.0f"),HP.Health,HP.MaximumHealth),Portrait.X+111*S,Portrait.Y+74*S,.8f,Paper);for(int J=0;J<18;++J)Fill({Portrait.X+(112+J*8)*S,Portrait.Y+99*S,6*S,5*S},float(J)/18<HP.Health/FMath::Max(1.f,HP.MaximumHealth)?Green:FLinearColor(.025f,.05f,.06f,1));
   if(auto Factory=State.BaseState().Factories.find(Primary);Factory!=State.BaseState().Factories.end()&&!Factory->second.Queue.empty())Activity=FString::Printf(TEXT("PRODUCTION %.0f%% / QUEUE %d"),Factory->second.Progress*100,int(Factory->second.Queue.size()));else if(State.IsBuilding(Primary))Text(FString::Printf(TEXT("STAFF %.0f%%"),State.Staffing(Primary)*100),Portrait.X+111*S,Portrait.Y+111*S,.55f,Muted);}

  if (const auto Training=State.AssemblyState().Farms.find(Primary);Training!=State.AssemblyState().Farms.end()&&Training->second.Count)
   Activity=FString::Printf(TEXT("CREW TRAINING %.0f%% / QUEUE %u"),Training->second.Progress*100,Training->second.Count);
  if (const auto Assembly=State.AssemblyState().Bays.find(Primary);Assembly!=State.AssemblyState().Bays.end()&&Assembly->second.Running)
   Activity=FString::Printf(TEXT("ASSEMBLING %.0f%%"),Assembly->second.Progress*100);
  if (const auto Facility=State.BaseState().Facilities.find(Primary);Facility!=State.BaseState().Facilities.end()&&Facility->second.Evacuated)
   Activity=TEXT("EVACUATED / OFFLINE");
  if(const auto Unit=State.AssemblyState().Units.find(Primary);Unit!=State.AssemblyState().Units.end()&&Unit->second.Crew)
   Activity+=FString::Printf(TEXT(" / CREW #%u"),Unit->second.Crew);
  if(State.PoweredDown(Primary))Activity=TEXT("POWERED DOWN / NO CREW");
  if(const auto* Crew=State.FieldCrew(Primary))Activity=FString::Printf(TEXT("CREW #%u / %s"),Crew->Id,State.TerrainState().InTransit(Primary)?TEXT("IN TRANSIT"):Crew->Destination?TEXT("ENTERING"):Position&&Position->Moving?TEXT("MOVING"):TEXT("AWAITING ORDERS"));
  const int Target=Object->Target?Battle.Index(Object->Target):-1;if(Target>=0&&State.VisibleTo(Pawn->Match()->LocalPlayer(),Object->Target)){++StatsDrawn;Fit(FString::Printf(TEXT("TGT %.0f%%"),Battle.World.Fighters[Target].HealthFraction()*100),{Portrait.X+190*S,Portrait.Y+126*S,76*S,18*S},.55f,Paper);}
  Fit(Activity,{Portrait.X+6*S,Portrait.Y+126*S,Target>=0?180*S:264*S,18*S},.58f,Amber);
 }
 const TCHAR* Orders[]={TEXT("MOVE"),TEXT("STOP"),TEXT("ATTACK"),TEXT("PROJECTS")};for(int I=0;I<4;++I){const auto R=L.Order(I);Button(R,TEXT(""),(I==0&&Pawn->MoveArmed())||(I==2&&Pawn->AttackArmed()));Icon({R.X+R.W*.36f,R.Y+3*S,R.W*.28f,17*S},I,Paper);Fit(Orders[I],{R.X,R.Y+21*S,R.W,10*S},.48f,Paper);}
 Text(TEXT("ORDERS / EQUIPMENT"),L.SideX+12*S,519*S,.57f,Muted);
 const auto Buttons=Pawn->BaseButtons();FString Hint=Pawn->Notification();
 for(int I=0;I<Buttons.Num();++I)if(Pawn->CommandVisible(I)){const auto R=Pawn->BaseButtonRect(I);const HUDRect B{float(R.Min.X),float(R.Min.Y),float(R.GetSize().X),float(R.GetSize().Y)};const bool Active=Buttons[I].Label.StartsWith(TEXT("* "));Frame(B,true);if(Active)Fill({B.X+2*S,B.Y+2*S,2*S,B.H-4*S},Amber);const float IW=FMath::Min(36*S,B.H-5*S);int Kind=9;const auto& Entry=Buttons[I];if(Entry.Action==0){const char* Types[]={"CCryoFarm","CEnergyBank","CSolarPanel","CMatterConverter","CVehicleFactory","CDataRelay","COutpost","CAircraftHanger","CRobotPartFactory","CRobotAssemblyBay","CResearchFacility","CAIFacility","CImagingPole","CMobileWall","CRailGun","CPointDefenseSystem"};Kind=4;for(int K=0;K<16;++K)if(Entry.Type==SymbolId(Types[K]))Kind=10+K;}else if(Entry.Action==4)Kind=5;else if(Entry.Action==45)Kind=26;else if(Entry.Action==51||Entry.Action==49||Entry.Action==24||Entry.Action==28||Entry.Action==29||Entry.Action==8||Entry.Action==10)Kind=6;else if(Entry.Action==20||Entry.Action==22)Kind=5;else if(Entry.Action==41||Entry.Action==42||Entry.Action==47||Entry.Action==48)Kind=7;else if(Entry.Action==53||Entry.Action==54||Entry.Action==55||Entry.Action==3||Entry.Action==18||Entry.Action==21)Kind=8;Icon({B.X+5*S,B.Y+(B.H-IW)*.5f,IW,IW},Kind,Active?Amber:FLinearColor(.4f,.67f,.82f,1));FString Label=Entry.Label;Label.RemoveFromStart(TEXT("* "));int Cut=INDEX_NONE;if(Label.FindChar('[',Cut))Label=Label.Left(Cut).TrimEnd();HUDRect Caption{B.X+IW+7*S,B.Y,B.W-IW-9*S,B.H};int Space=INDEX_NONE;if(Label.Len()>11)for(int J=Label.Len()/2;J<Label.Len();++J)if(Label[J]==' '){Space=J;break;}if(Space!=INDEX_NONE){Fit(Label.Left(Space),{Caption.X,Caption.Y+2*S,Caption.W,Caption.H*.48f},.56f,Paper);Fit(Label.Mid(Space+1),{Caption.X,Caption.Y+Caption.H*.48f,Caption.W,Caption.H*.48f},.56f,Paper);}else Fit(Label,Caption,.56f,Paper);if(B.Contains(float(Mouse.X),float(Mouse.Y))){Hint=Buttons[I].Label;if(Buttons[I].Type&&(Buttons[I].Action==0||Buttons[I].Action==4||Buttons[I].Action==8||Buttons[I].Action==10)){const auto* SelectedObject=State.Find(Primary);const uint8 Slot=(Buttons[I].Action==8||Buttons[I].Action==10)?Buttons[I].Slot:SelectedObject?SelectedObject->Native.FactionSlot():0;if(const auto* P=EntityTypeCatalog::Parameters(Buttons[I].Type,Slot))Hint+=FString::Printf(TEXT("  |  %.0f MJ  /  %.0f PERSONNEL  /  %.0fs"),P->BaseCost,P->BaseManpower,P->BaseBuildTime);}}}
 if(Buttons.IsEmpty())Text(State.PoweredDown(Primary)?TEXT("Order a crew to re-enter this Combot."):Primary?TEXT("Use Move, Stop or Attack above."):TEXT("Commands follow your selection."),L.SideX+12*S,550*S,.57f,Muted);
 if(Buttons.Num()>L.Slots()){Button(L.Page(0),TEXT("< Previous"));Button(L.Page(1),TEXT("Next >"));}
 Frame(L.Info(),true);if(Hint.IsEmpty())Hint=TEXT("WASD / arrows pan. Right-click to order. B attack / T stop. Hover commands for details.");Fit(Hint,L.Info(),.66f,Paper);
 for(float Y: {Map.Y-5*S,Map.Y+Map.H+5*S,Portrait.Y-5*S,Portrait.Y+Portrait.H+5*S}){DrawLine(L.SideX+6*S,Y,L.Width-6*S,Y,Edge,S);Screw(L.SideX+6*S,Y);Screw(L.Width-6*S,Y);}for(int I=0;I<23;++I)Fill({L.SideX+(15+I*12)*S,L.Height-17*S,7*S,3*S},Ink);
 if(Pawn->PerformanceVisible()){const float FrameMS=GetWorld()->GetDeltaSeconds()*1000;HUDRect R{12*S,50*S,250*S,44*S};Frame(R,true);Text(FString::Printf(TEXT("FRAME %.1fms  /  %.0f FPS"),FrameMS,FrameMS>0?1000/FrameMS:0),R.X+8*S,R.Y+7*S,.65f,Paper);Text(FString::Printf(TEXT("ENTITIES %d / TICK %llu"),int(State.Objects().size()),State.Tick()),R.X+8*S,R.Y+25*S,.55f,Muted);}
}
