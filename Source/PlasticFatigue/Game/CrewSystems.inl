// Included inside MatchState. DOCUMENTED_MANUAL PDF31-32: deployed crews,
// bay ejection, evacuation shuts down a Combot until a crew re-enters.
// PDF31 (printed 29): destruction survivors immediately head for the nearest
// Assembly Bay, or wait for an order if none exists.
// INFERRED: 3-person visual group, 40HP, 12cm/tick, 650cm boarding reach,
// deterministic safe exits and guaranteed initial escape (no native odds known).
    CombotAssembly::Crew* MutableFieldCrew(uint32_t Entity){
        if(!Entity)return nullptr;
        for(auto& C:Assembly.Crews)if(C.second.Field==Entity)return &C.second;
        return nullptr;
    }
    bool CrewExit(uint32_t Source,NavPoint& Exit,bool Emergency)const{
        const auto* P=Space.Find(Source);if(!P)return false;
        if(IsBuilding(Source)&&!Emergency)return FactoryExit(Source,SymbolId("CRobotCrew"),Exit);
        const auto G=Navigation(P->Battlefield).Inflated(35);
        const auto Origin=G.Nearest({P->X,P->Y});
        for(int Ring=0;Ring<=12;++Ring)for(int Y=-Ring;Y<=Ring;++Y)for(int X=-Ring;X<=Ring;++X){
            if(std::max(std::abs(X),std::abs(Y))!=Ring)continue;
            const NavPoint Q{Origin.X+X*100,Origin.Y+Y*100};if(!Coordinate(Q.X)||!Coordinate(Q.Y)||(G.Enabled()&&!G.Free(Q.X,Q.Y)))continue;
            bool Free=true;
            for(const auto& E:Space.Entities())if(E.Battlefield==P->Battlefield&&!IsDead(E.Id)&&!Terrain.InTransit(E.Id)&&!Airborne(E.Id)
                &&std::hypot(double(E.X-Q.X),double(E.Y-Q.Y))<Footprint(E.Id)+35)Free=false;
            for(const auto& W:WallSections())if(W.Layer==uint8_t(P->Battlefield)
                &&MobileWalls::DistanceSquared(Q,W.From,W.To)<(35+MobileWalls::HalfThickness)*(35+MobileWalls::HalfThickness))Free=false;
            if(Free){Exit=Q;return true;}
        }
        return false; // Keep crew attached/reserved and retry after an emergency.
    }
    bool DeployCrew(uint32_t CrewId,uint32_t Source,bool Emergency){
        auto C=Assembly.Crews.find(CrewId);NavPoint Exit;
        if(C==Assembly.Crews.end()||C->second.Field||C->second.Lost||!Space.CanSpawnCount(1)||!CrewExit(Source,Exit,Emergency))return false;
        // Spawn can reallocate spatial storage. Copy all source values first.
        const auto Layer=Space.Find(Source)->Battlefield;const auto Slot=Find(Source)->Native.FactionSlot();
        const auto Entity=Spawn(C->second.Owner,Slot,FatigueMatch::Kind::Crew,Layer,SymbolId("CRobotCrew"),Exit.X,Exit.Y,12);
        if(!Entity)return false;
        Entities.at(Entity).Native.Dismantle(40-C->second.Health);
        C->second.Unit=0;C->second.Field=Entity;C->second.Destination=0;
        C->second.StoredBay=0;C->second.Retreat=false;
        return true;
    }
    bool CrewShelter(uint32_t Bay,uint8_t Owner,FatigueMatch::Layer Layer)const{
        const auto* B=Find(Bay);
        return B&&B->Native.NativeType()==SymbolId("CRobotAssemblyBay")
            &&B->Native.Owner()==Owner&&Operable(Bay)
            &&Space.Find(Bay)->Battlefield==Layer;
    }
    uint32_t NearestCrewShelter(uint32_t Source,uint8_t Owner)const{
        const auto* Position=Space.Find(Source);
        int64_t Best=INT64_MAX;
        uint32_t Destination=0;
        for(const auto& Entry:Entities){
            if(!CrewShelter(Entry.first,Owner,Position->Battlefield))continue;
            const auto* Bay=Space.Find(Entry.first);
            const int64_t X=int64_t(Bay->X)-Position->X,Y=int64_t(Bay->Y)-Position->Y;
            const int64_t Distance=X*X+Y*Y;
            // Entries are ordered by stable entity ID, including distance ties.
            if(Distance<Best){Best=Distance;Destination=Entry.first;}
        }
        return Destination;
    }
    void SeekCrewShelter(CombotAssembly::Crew& Crew){
        Crew.Destination=NearestCrewShelter(Crew.Field,Crew.Owner);
        Crew.Retreat=Crew.Destination!=0;
    }
    void ShutDownCombot(uint32_t Id){
        auto& O=Entities.at(Id);Stop(Id);O.Target=0;O.ReturningFire=false;O.StructureAge=0;
        Terrain.Cancel(Id);Refits.Bays.erase(Id);Refits.Field.erase(Id);Base.Jobs.erase(Id);Parts.Jobs.erase(Id);
        auto& F=Demo.World.Fighters[Demo.Index(Id)];F.Held=true;F.MoveOrder=false;F.AttackAge=-1;F.VX=F.VY=0;
        Demo.World.CommandTargets[Demo.Index(Id)]=-1;Space.SetSpeed(Id,0);
    }
    void EjectCrew(uint32_t Source){
        if(!CanEjectCrew(Source))return;
        if(IsBuilding(Source)){
            auto& B=Assembly.Bays.at(Source);
            if(DeployCrew(B.Crew,Source,false))B.Crew=0;
        }else{
            PromoteLegacyCombot(Source);auto& U=Assembly.Units.at(Source);
            if(DeployCrew(U.Crew,Source,false)){U.Crew=0;ShutDownCombot(Source);}
        }
    }
    bool ValidCrews()const{
        std::set<uint32_t> FieldEntities;
        for(const auto& Entry:Assembly.Crews){const auto& C=Entry.second;
            if(C.StoredBay){
                const auto* Bay=Find(C.StoredBay);
                if(!Bay||Bay->Native.NativeType()!=SymbolId("CRobotAssemblyBay")
                    ||Bay->Native.Owner()!=C.Owner||C.Unit||C.Field||C.Lost)return false;
            }
            if(C.Retreat&&(!C.Destination||!C.Field||C.Lost||!Find(C.Destination)
                ||Find(C.Destination)->Native.NativeType()!=SymbolId("CRobotAssemblyBay")))return false;
            if(C.Lost&&(!C.Field||C.Unit||C.Destination||C.Health))return false;
            if(!C.Field){if(C.Destination)return false;continue;}
            const auto* O=Find(C.Field);const auto* P=Space.Find(C.Field);
            if(!Base.Enabled||!O||!P||O->Native.NativeType()!=SymbolId("CRobotCrew")||P->Type!=FatigueMatch::Kind::Crew
                ||O->Native.Owner()!=C.Owner||C.Unit||O->Native.ManpowerState()||O->Native.ManpowerReserved()
                ||!FieldEntities.insert(C.Field).second||(C.Lost&&!IsDead(C.Field)))return false;
            for(const auto& B:Assembly.Bays)if(B.second.Crew==C.Id)return false;
            if(C.Destination){const auto* Target=Find(C.Destination);
                if(!Target||Target->Native.Owner()!=C.Owner||
                    (Target->Native.NativeType()!=SymbolId("CRobotAssemblyBay")&&Demo.Index(C.Destination)<0))return false;}
        }
        for(const auto& E:Entities)if(E.second.Native.NativeType()==SymbolId("CRobotCrew")&&!IsDead(E.first)&&!FieldEntities.contains(E.first))return false;
        return true;
    }
    void AdvanceCrews(){
        // Older/sample Combots acquire a traceable crew only when needed.
        // These preexisting crews do not claim additional economy manpower.
        for(int I=0;Demo.Enabled&&I<Demo.World.ActiveCount;++I){const auto Id=Demo.Entity(I);
            if(IsDead(Id)&&!Assembly.Units.contains(Id)&&Assembly.NextCrew<1000000&&Assembly.Crews.size()<10000)PromoteLegacyCombot(Id);
        }
        for(auto& U:Assembly.Units)if(IsDead(U.first)&&U.second.Crew){
            auto& C=Assembly.Crews.at(U.second.Crew);
            if(C.Unit==U.first){if(DeployCrew(C.Id,U.first,true)){U.second.Crew=0;SeekCrewShelter(C);}}
            else U.second.Crew=0; // Migrate a legacy dead-unit roster reference.
        }
        // THIRD_PARTY: a destroyed Assembly Bay releases the trained crews
        // actually inside it. Preserve an unavailable exit as pending storage.
        for(auto& Entry:Assembly.Bays){
            if(!IsDead(Entry.first))continue;
            auto& Bay=Entry.second;
            if(Bay.Crew)Assembly.Crews.at(Bay.Crew).StoredBay=Entry.first;
            Bay={};
        }
        for(auto& Entry:Assembly.Crews){auto& C=Entry.second;
            if(C.StoredBay&&IsDead(C.StoredBay))DeployCrew(C.Id,C.StoredBay,true);
            if(!C.Field||C.Lost)continue;
            C.Health=std::clamp(Find(C.Field)->Native.HealthState().Health,0.f,40.f);
            if(IsDead(C.Field)){
                Stop(C.Field);Terrain.Cancel(C.Field);C.Destination=0;C.Retreat=false;C.Lost=true;C.Health=0;
                if(!C.Preexisting)Players[C.Owner].ReleaseManpower(1,CombotAssembly::CrewPeople,false);
                continue;
            }
            if(!C.Destination)continue;
            if(C.Retreat&&!CrewShelter(C.Destination,C.Owner,Space.Find(C.Field)->Battlefield)){
                Stop(C.Field);Entities.at(C.Field).Target=0;SeekCrewShelter(C);
                if(!C.Destination)continue;
            }else if(!C.Retreat&&!CanEnterCrew(C.Field,C.Destination)){
                Stop(C.Field);Entities.at(C.Field).Target=0;C.Destination=0;continue;
            }
            const auto* P=Space.Find(C.Field);const auto* Q=Space.Find(C.Destination);
            if(std::hypot(double(P->X-Q->X),double(P->Y-Q->Y))>650
                ||!CombatLineOfSight({P->X,P->Y},{Q->X,Q->Y},P->Battlefield,C.Field,C.Destination)){
                auto& O=Entities.at(C.Field);O.Target=C.Destination;
                if(O.Route.empty()||std::hypot(double(O.Destination.X-Q->X),double(O.Destination.Y-Q->Y))>100)Route(C.Field,{Q->X,Q->Y});
                continue;
            }
            const auto Target=C.Destination;Stop(C.Field);Entities.at(C.Field).Target=0;
            // Retain the inactive spatial/native tombstone for command history.
            Entities.at(C.Field).Native.Destroy();C.Field=C.Destination=0;C.Retreat=false;
            if(IsBuilding(Target)){
                C.StoredBay=Target;
                auto& Bay=Assembly.Bays[Target];
                if(!Bay.Crew)Bay.Crew=C.Id;
            }
            else {Assembly.Units.at(Target).Crew=C.Id;C.Unit=Target;
                auto& F=Demo.World.Fighters[Demo.Index(Target)];F.Held=true;F.AttackAge=-1;F.MoveOrder=false;
                Space.SetSpeed(Target,(Entities.at(Target).Detached&4)?0:Assembly.Units.at(Target).Parts[2].Type==SymbolId("CHighSpeedLegs")?28:14);
            }
        }
        for(const auto& U:Assembly.Units)if(PoweredDown(U.first))ShutDownCombot(U.first);
    }
