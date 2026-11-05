#pragma once
#include "MatchState.h"
namespace FatigueGame
{
// Authoritative input journal. Captures mutations outside the queued player
// command bus as well, so replay includes spawns, damage and pause/resume.
class MatchSession
{
    enum class EventKind : uint8_t {Command,Pause,Spawn,Hit};
    struct Event
    {
        uint64_t At=0;EventKind Kind=EventKind::Command;
        MatchCommand Command;
        std::array<int64_t,11> Args{};
        float Scalar=0;
    };
public:
    MatchSession(){Begin(MatchState{});}
    void Begin(MatchState Initial){World=std::move(Initial);Base=World.Save();Journal.clear();}
    const MatchState& State() const {return World;}
    uint64_t Tick() const {return World.Tick();}
    uint64_t Hash() const {return World.Hash();}
    const FatigueMatch::World& Positions() const {return World.Positions();}
    const std::map<uint32_t,MatchState::Object>& Objects() const {return World.Objects();}
    const MatchState::Object* Find(uint32_t Id) const {return World.Find(Id);}
    const PlayerEconomy& Economy(uint8_t Player) const {return World.Economy(Player);}
    void Step(){World.Step();}
    FatigueMatch::Result Submit(const MatchCommand& Command)
    {
        if(Journal.size()>=MaxEvents)return FatigueMatch::Result::InvalidOrder;
        const auto Result=World.Submit(Command);
        if(Result==FatigueMatch::Result::Accepted){Event E;E.At=World.Tick();E.Command=Command;Journal.push_back(E);}return Result;
    }
    void SetPaused(bool Value)
    {
        if(Value==World.IsPaused()||Journal.size()>=MaxEvents)return;
        Event E;E.At=World.Tick();E.Kind=EventKind::Pause;E.Args[0]=Value;Journal.push_back(E);World.SetPaused(Value);
    }
    uint32_t Spawn(uint8_t Owner,uint8_t Slot,FatigueMatch::Kind Kind,FatigueMatch::Layer Layer,uint32_t Type,int32_t X,int32_t Y,int32_t Speed,bool Construction=false,int Builders=0)
    {
        if(Journal.size()>=MaxEvents)return 0;
        const uint32_t Id=World.Spawn(Owner,Slot,Kind,Layer,Type,X,Y,Speed,Construction,Builders);
        if(Id){Event E;E.At=World.Tick();E.Kind=EventKind::Spawn;E.Args={Owner,Slot,uint8_t(Kind),uint8_t(Layer),Type,X,Y,Speed,Construction,Builders,Id};Journal.push_back(E);}return Id;
    }
    bool ApplyHit(uint32_t Id,uint32_t Weapon,uint8_t Slot,float Factor=1)
    {
        if(Journal.size()>=MaxEvents||!World.ApplyHit(Id,Weapon,Slot,Factor))return false;
        Event E;E.At=World.Tick();E.Kind=EventKind::Hit;E.Args[0]=Id;E.Args[1]=Weapon;E.Args[2]=Slot;E.Scalar=Factor;Journal.push_back(E);return true;
    }
    bool CheckReplay(uint64_t MaxTicks=7200000) const
    {
        MatchState Replay;if(!Replay.Load(Base)||World.Tick()<Replay.Tick()||World.Tick()-Replay.Tick()>MaxTicks)return false;
        for(const auto& E:Journal)
        {
            if(E.At<Replay.Tick()||E.At>World.Tick())return false;
            while(Replay.Tick()<E.At){if(Replay.IsPaused())return false;Replay.Step();}
            if(!Apply(Replay,E))return false;
        }
        while(Replay.Tick()<World.Tick()){if(Replay.IsPaused())return false;Replay.Step();}
        return Replay.Save()==World.Save();
    }
    std::vector<uint8_t> Save() const
    {
        StateWriter W;W.Put(0x31534650,4);const auto Current=World.Save();
        W.Put(Current.size(),4);W.Bytes.insert(W.Bytes.end(),Current.begin(),Current.end());
        W.Put(Base.size(),4);W.Bytes.insert(W.Bytes.end(),Base.begin(),Base.end());W.Put(Journal.size(),4);
        for(const auto& E:Journal)
        {
            W.Put(E.At,8);W.Put(uint8_t(E.Kind),1);const auto& C=E.Command;
            W.Put(C.Tick,8);W.Put(C.Sequence,8);W.Put(C.Player,1);W.Put(C.Entity,4);W.Put(uint8_t(C.Action),1);W.Put(uint32_t(C.X),4);W.Put(uint32_t(C.Y),4);W.Put(C.Target,4);
            for(int64_t A:E.Args)W.Put(uint64_t(A),8);W.Float(E.Scalar);
        }
        W.Put(StateHash(W.Bytes),8);return W.Bytes;
    }
    bool Load(const std::vector<uint8_t>& Bytes)
    {
        if(Bytes.size()<8||Bytes.size()>96*1024*1024)return false;
        StateReader Footer{Bytes};Footer.Offset=Bytes.size()-8;
        const std::vector<uint8_t> Body(Bytes.begin(),Bytes.end()-8);if(Footer.Get(8)!=StateHash(Body))return false;
        StateReader R{Body};if(R.Get(4)!=0x31534650)return false;
        MatchSession Candidate;
        auto ReadBlob=[&](std::vector<uint8_t>& Out)
        {const auto Count=R.Get(4);if(!R.Valid||Count>32*1024*1024||R.Offset+Count>Body.size())return false;Out.assign(Body.begin()+R.Offset,Body.begin()+R.Offset+Count);R.Offset+=Count;return true;};
        std::vector<uint8_t> Current;
        if(!ReadBlob(Current)||!Candidate.World.Load(Current)||!ReadBlob(Candidate.Base))return false;
        MatchState Initial;if(!Initial.Load(Candidate.Base)||Initial.Tick()>Candidate.World.Tick())return false;
        const auto Count=R.Get(4);if(Count>MaxEvents)return false;
        uint64_t Previous=Initial.Tick();
        for(uint64_t i=0;i<Count;++i)
        {
            Event E;E.At=R.Get(8);E.Kind=EventKind(R.Get(1));auto& C=E.Command;
            C.Tick=R.Get(8);C.Sequence=R.Get(8);C.Player=uint8_t(R.Get(1));C.Entity=uint32_t(R.Get(4));C.Action=Order(R.Get(1));C.X=R.Signed();C.Y=R.Signed();C.Target=uint32_t(R.Get(4));
            for(auto& A:E.Args){const uint64_t U=R.Get(8);A=std::bit_cast<int64_t>(U);}E.Scalar=R.Float();
            if(!R.Valid||uint8_t(E.Kind)>3||E.At<Previous||E.At>Candidate.World.Tick()||!std::isfinite(E.Scalar))return false;
            if(E.Kind==EventKind::Command&&(C.Player>=8||C.Sequence==0||uint8_t(C.Action)>LastOrder||C.Tick<=E.At||C.Tick-E.At>3600))return false;
            if(E.Kind==EventKind::Pause&&(E.Args[0]<0||E.Args[0]>1))return false;
            if(E.Kind==EventKind::Spawn&&(E.Args[0]<0||E.Args[0]>=8||E.Args[1]<0||E.Args[1]>=3||E.Args[2]<0||E.Args[2]>3||E.Args[3]<0||E.Args[3]>2||E.Args[4]<=0||E.Args[4]>UINT32_MAX||E.Args[5]<-100000000||E.Args[5]>100000000||E.Args[6]<-100000000||E.Args[6]>100000000||E.Args[7]<0||E.Args[7]>1000000||E.Args[8]<0||E.Args[8]>1||E.Args[9]<0||E.Args[9]>1000||E.Args[10]<=0||E.Args[10]>UINT32_MAX))return false;
            if(E.Kind==EventKind::Hit&&(E.Args[0]<=0||E.Args[0]>UINT32_MAX||E.Args[1]<=0||E.Args[1]>UINT32_MAX||E.Args[2]<0||E.Args[2]>2||E.Scalar<0||E.Scalar>1000))return false;
            Previous=E.At;Candidate.Journal.push_back(E);
        }
        if(!R.Valid||R.Offset!=Body.size())return false;
        *this=std::move(Candidate);return true;
    }
private:
    static constexpr size_t MaxEvents=100000;
    MatchState World;
    std::vector<uint8_t> Base;
    std::vector<Event> Journal;
    static bool Apply(MatchState& M,const Event& E)
    {
        if(E.Kind==EventKind::Command)return M.Submit(E.Command)==FatigueMatch::Result::Accepted;
        if(E.Kind==EventKind::Pause){M.SetPaused(E.Args[0]!=0);return true;}
        if(E.Kind==EventKind::Hit)return M.ApplyHit(uint32_t(E.Args[0]),uint32_t(E.Args[1]),uint8_t(E.Args[2]),E.Scalar);
        return M.Spawn(uint8_t(E.Args[0]),uint8_t(E.Args[1]),FatigueMatch::Kind(E.Args[2]),FatigueMatch::Layer(E.Args[3]),uint32_t(E.Args[4]),int32_t(E.Args[5]),int32_t(E.Args[6]),int32_t(E.Args[7]),E.Args[8]!=0,int(E.Args[9]))==uint32_t(E.Args[10]);
    }
};
}
