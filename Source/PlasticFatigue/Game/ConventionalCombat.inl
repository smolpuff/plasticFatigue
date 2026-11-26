// MatchState private members. All task selection stays in the command bus.
    bool UnitBusy(uint32_t Id)const{
        const auto* O=Find(Id);if(!O)return true;
        return Base.Jobs.contains(Id)||Parts.Jobs.contains(Id)||Tech.Jobs.contains(Id)||Terrain.Work.contains(Id)||Refits.Field.contains(Id)||Refits.Bays.contains(Id)||(O->Target&&Find(O->Target)&&Find(O->Target)->Native.Owner()==O->Native.Owner());
    }
    bool UnitSight(uint32_t Id,uint32_t Target)const{
        const auto* P=Space.Find(Id);const auto* Q=Space.Find(Target);
        if(Airborne(Id)||Airborne(Target))return true;
        return CombatLineOfSight({P->X,P->Y},{Q->X,Q->Y},P->Battlefield,Id,Target);
    }
    bool UnitReach(uint32_t Id,uint32_t Target)const{
        if(!UnitTargetAllowed(Id,Target,false))return false;const auto* P=Space.Find(Id);const auto* Q=Space.Find(Target);const auto W=UnitCombat::Get(Find(Id)->Native.NativeType());
        const double D=std::hypot(double(P->X-Q->X),double(P->Y-Q->Y));return D>=W.Minimum&&D<=W.Range+Footprint(Target)&&UnitSight(Id,Target);
    }
    void OfferImpactResponse(uint32_t Victim,uint32_t Source){
        auto* V=Find(Victim);if(!V||!Find(Source)||V->Target||IsDead(Victim))return;
        const int I=Demo.Index(Victim);if(I>=0){if(ReturnFireAllowed(Victim,Source)){Entities.at(Victim).Target=Source;Entities.at(Victim).ReturningFire=true;Demo.World.Fighters[I].Held=false;}return;}
        if(!Base.Enabled||!UnitCombat::Supported(V->Native.NativeType())||UnitBusy(Victim)||!Operable(Victim)||V->UserMove||!V->Route.empty()||!UnitReach(Victim,Source)||((PlayerControlledMask&(1u<<V->Native.Owner()))&&!VisibleTo(V->Native.Owner(),Source)))return;
        Entities.at(Victim).Target=Source;Conventional.Shooters[Victim].Defending=true;
    }
    void HitDirectChannels(uint32_t Id,DamageChannels Damage,uint32_t Source=0){
        if(IsDead(Id))return;const int I=Demo.Index(Id);
        if(I>=0)Demo.World.ExternalHit(I,CombatSample::Part::Torso,float(Damage.Mechanical),float(Damage.Energy));
        else if(IsBuilding(Id))HitBuildingChannels(Id,Damage);
        else {auto& O=Entities.at(Id);O.Native.ReceiveChannels(Damage,true,DefenseBonus(O.Native.Owner()));if(IsDead(Id)){O.Native.ReleaseManpower(Players[O.Native.Owner()],false);O.Target=0;Stop(Id);}}
        if(Source)OfferImpactResponse(Id,Source);
    }
    bool ValidUnitCombat()const{
        if(!Base.Enabled&&(!Conventional.Shooters.empty()||!Conventional.Shots.empty()))return false;
        for(const auto& S:Conventional.Shooters){const auto* O=Find(S.first);if(!O||!UnitCombat::Supported(O->Native.NativeType())||S.second.Cooldown>UnitCombat::Get(O->Native.NativeType()).Reload)return false;if(S.second.Defending&&(!O->Target||!Find(O->Target)||Find(O->Target)->Native.Owner()==O->Native.Owner()))return false;}
        for(const auto& S:Conventional.Shots){const auto* O=Find(S.Source);if(!O||!Find(S.Target)||!UnitCombat::Supported(O->Native.NativeType())||O->Native.Owner()!=S.Owner||UnitCombat::Get(O->Native.NativeType()).Kind!=S.Kind)return false;}
        return true;
    }
    void FireUnit(uint32_t Id,uint32_t Target,const UnitCombat::Spec& W){
        if(Conventional.Shots.size()+W.Salvo>512)return;auto& Record=Conventional.Shooters.at(Id);if(Record.Shots>30000000u-uint32_t(W.Salvo))return;
        const auto* O=Find(Id);const auto* P=Space.Find(Id);const auto* Q=Space.Find(Target);const auto* D=W.Payload?UnitCatalog::Find(W.Payload,O->Native.FactionSlot()):O->Native.Parameters();if(!D)return;
        const float Bonus=1+AttackBonus(O->Native.Owner());const int Z=P->Type==FatigueMatch::Kind::Aircraft?AircraftHeight(P->Battlefield):300,EndZ=CombatHeight(Target);
        for(int K=0;K<W.Salvo;++K){const int Offset=W.Salvo==2?(K?-80:80):0,Duration=std::max(1,int(std::ceil(std::hypot(double(Q->X-P->X),double(Q->Y-P->Y),double(EndZ-Z))/W.Speed)));
            Conventional.Shots.push_back({Id,Target,O->Native.Owner(),uint8_t(P->Battlefield),W.Kind,P->X,P->Y+Offset,Z,Q->X,Q->Y,EndZ,0,Duration,W.Radius,D->MechanicalOffense*Bonus,D->EnergyOffense*Bonus});++Record.Shots;}
        Record.Cooldown=W.Reload;
    }
    void PrepareUnitOrders(){
        for(auto& E:Entities){const auto Id=E.first;auto& O=E.second;if(!UnitCombat::Supported(O.Native.NativeType()))continue;auto& R=Conventional.Shooters[Id];if(R.Cooldown)--R.Cooldown;
            if(IsDead(Id)){R.Defending=false;continue;}const auto* P=Space.Find(Id);const auto W=UnitCombat::Get(O.Native.NativeType());
            if(P->Moving){const int Heading=int(std::lround(std::atan2(double(P->GoalY-P->Y),double(P->GoalX-P->X))*180/3.141592653589793));R.Yaw=Heading;}
            if(UnitBusy(Id)||!Operable(Id)||!O.Target)continue;
            if(!UnitTargetAllowed(Id,O.Target,!R.Defending||(PlayerControlledMask&(1u<<O.Native.Owner()))!=0)||(R.Defending&&!UnitReach(Id,O.Target))){O.Target=0;R.Defending=false;Stop(Id);continue;}
            const auto* Q=Space.Find(O.Target);const double DX=Q->X-P->X,DY=Q->Y-P->Y,D=std::hypot(DX,DY);const bool InReach=UnitReach(Id,O.Target);
            if(!InReach){if(R.Defending)continue;NavPoint Goal{Q->X,Q->Y};if(D<W.Minimum){const double Length=std::max(1.,D);Goal={Q->X-int(std::lround(DX/Length*(W.Minimum+300))),Q->Y-int(std::lround(DY/Length*(W.Minimum+300)))};}if(O.Route.empty()||std::abs(O.Destination.X-Goal.X)+std::abs(O.Destination.Y-Goal.Y)>300)Route(Id,Goal);continue;}
            Stop(Id);const int Yaw=int(std::lround(std::atan2(DY,DX)*180/3.141592653589793)),Turn=((Yaw-R.Yaw+180)%360+360)%360-180;
            R.Yaw=((R.Yaw+std::clamp(Turn,-8,8)+180)%360+360)%360-180;
            if(O.Native.NativeType()==SymbolId("CMobileArtillery")&&std::abs(Turn)>45)continue;
            if(!R.Cooldown)FireUnit(Id,O.Target,W);
        }
    }
    bool InterceptUnitBomb(const UnitCombat::Shot& S){
        if(S.Kind!=UnitCombat::Bomb)return false;
        for(auto& D:Rails.Defenses){const auto* O=Find(D.first);const auto* P=Space.Find(D.first);if(D.second.Discs>0&&O->Native.Owner()!=S.Owner&&int(P->Battlefield)==S.Layer&&Operable(D.first)&&std::hypot(double(S.X-P->X),double(S.Y-P->Y),double(S.Z))<=RailSystems::DefenseRadius){--D.second.Discs;++D.second.Interceptions;return true;}}return false;
    }
    void AdvanceUnitProjectiles(){
        for(auto I=Conventional.Shots.begin();I!=Conventional.Shots.end();){auto& S=*I;const auto* Q=Space.Find(S.Target);if(!Q||int(Q->Battlefield)!=S.Layer||Terrain.InTransit(S.Target)||(IsDead(S.Target)&&!S.Radius)){I=Conventional.Shots.erase(I);continue;}
            if(S.Kind==UnitCombat::Missile){S.EndX=Q->X;S.EndY=Q->Y;S.EndZ=CombatHeight(S.Target);}
            const int BeforeX=S.X,BeforeY=S.Y,Remaining=std::max(1,S.Duration-S.Age);S.X+=(S.EndX-S.X)/Remaining;S.Y+=(S.EndY-S.Y)/Remaining;S.Z+=(S.EndZ-S.Z)/Remaining;++S.Age;
            const int Height=S.Z+(S.Kind==UnitCombat::Shell?int(std::sin(double(S.Age)/S.Duration*3.141592653589793)*1500):0);
            if(InterceptUnitBomb(S)||(Height<900&&!CombatLineOfSight({BeforeX,BeforeY},{S.X,S.Y},FatigueMatch::Layer(S.Layer),S.Source,S.Target))){I=Conventional.Shots.erase(I);continue;}
            if(S.Age<S.Duration){++I;continue;}
            if(S.Radius){std::set<uint32_t> Roots;for(const auto& E:Entities){const auto* P=Space.Find(E.first);if(IsDead(E.first)||Terrain.InTransit(E.first)||int(P->Battlefield)!=S.Layer||Airborne(E.first)||std::hypot(double(P->X-S.EndX),double(P->Y-S.EndY))>S.Radius)continue;if(IsBuilding(E.first)&&!Roots.insert(Shafts.Root(E.first)).second)continue;HitDirectChannels(E.first,{S.Mechanical,S.Energy},S.Source);}}
            else if(std::hypot(double(Q->X-S.EndX),double(Q->Y-S.EndY),double(CombatHeight(S.Target)-S.EndZ))<=Footprint(S.Target)+130)HitDirectChannels(S.Target,{S.Mechanical,S.Energy},S.Source);
            Demo.Add({CombatSample::EventType::ProjectileHit,0,Demo.Index(S.Target)+1,int(std::lround(S.Mechanical+S.Energy)),{S.EndX,S.EndY,S.EndZ},CombatSample::Part::Torso,int(S.Layer),S.Kind==UnitCombat::Laser?0:S.Kind==UnitCombat::Bullet?2:1});I=Conventional.Shots.erase(I);
        }
    }
