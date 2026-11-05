#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>
#include <cmath>

// Remake infrastructure, not a recovered original algorithm. Integer coordinates
// are centimetres; speed is centimetres/tick. Native timing/pathing remain UNKNOWN.
namespace FatigueMatch
{
enum class Layer : uint8_t { Surface, Underground, Orbit };
enum class Kind : uint8_t { Combot, Crew, GroundVehicle, Aircraft };
enum class Action : uint8_t { Move, Stop };
enum class Result : uint8_t { Accepted, InvalidPlayer, Sequence, Tick, Entity, Ownership, InvalidOrder };
struct Entity
{
    uint32_t Id=0;
    uint8_t Owner=0;
    Layer Battlefield=Layer::Surface;
    Kind Type=Kind::Crew;
    int32_t X=0,Y=0,GoalX=0,GoalY=0,Speed=0;
    bool Moving=false;
};
struct Command
{
    uint64_t Tick=0,Sequence=0;
    uint8_t Player=0;
    uint32_t EntityId=0;
    Action Order=Action::Stop;
    int32_t X=0,Y=0;
};
class World
{
public:
    static constexpr uint32_t MaxEntities=100000, MaxCommands=100000;
    static constexpr int32_t CoordinateLimit=100000000;
    uint64_t Tick() const { return Clock; }
    const std::vector<Entity>& Entities() const { return Objects; }
    bool CanSpawnCount(uint32_t Count)const{return Count>0&&Objects.size()+Count<=MaxEntities&&NextId<=UINT32_MAX-Count;}
    bool HasExternalCommands() const
    {return !Pending.empty()||std::any_of(Sequences.begin(),Sequences.end(),[](uint64_t V){return V!=0;});}
    const Entity* Find(uint32_t id) const
    {
        auto it=std::lower_bound(Objects.begin(),Objects.end(),id,[](const Entity& e,uint32_t v){return e.Id<v;});
        return it!=Objects.end()&&it->Id==id?&*it:nullptr;
    }
    // Internal authoritative integration API. Player ownership/sequence checks
    // belong to the owning MatchState command bus, not to renderer actors.
    bool SetGoal(uint32_t id,int32_t x,int32_t y,bool moving)
    {
        Entity* e=const_cast<Entity*>(Find(id));
        if(!e||!Coordinate(x)||!Coordinate(y))return false;
        e->GoalX=x;e->GoalY=y;e->Moving=moving;return true;
    }
    bool SetPosition(uint32_t id,int32_t x,int32_t y)
    {auto* e=const_cast<Entity*>(Find(id));if(!e||!Coordinate(x)||!Coordinate(y))return false;e->X=x;e->Y=y;return true;}
    bool SetOwner(uint32_t id,uint8_t owner){auto* e=const_cast<Entity*>(Find(id));if(!e||owner>=8)return false;e->Owner=owner;return true;}
    bool SetLayer(uint32_t id,Layer layer){auto* e=const_cast<Entity*>(Find(id));if(!e||!Eligible(e->Type,layer))return false;e->Battlefield=layer;e->Moving=false;e->GoalX=e->X;e->GoalY=e->Y;return true;}
    bool SetSpeed(uint32_t id,int32_t speed)
    {auto* e=const_cast<Entity*>(Find(id));if(!e||speed<0||speed>1000000)return false;e->Speed=speed;return true;}
    // Manual p27/29: Combots cannot enter underground; aircraft cannot either.
    // This is documented eligibility only, not recovered transit/pathing logic.
    static bool Eligible(Kind kind,Layer layer)
    {
        if(uint8_t(kind)>3||uint8_t(layer)>2)return false;
        if(kind==Kind::Aircraft)return layer!=Layer::Underground;
        if(kind==Kind::Combot)return layer!=Layer::Underground;
        return true; // Remaining native eligibility must be resolved in game data.
    }
    uint32_t Spawn(uint8_t owner,Kind kind,Layer layer,int32_t x,int32_t y,int32_t speed)
    {
        if(owner>=8||!Eligible(kind,layer)||!Coordinate(x)||!Coordinate(y)||speed<0||speed>1000000||Objects.size()>=MaxEntities||NextId==UINT32_MAX)return 0;
        const uint32_t id=NextId++;
        Objects.push_back({id,owner,layer,kind,x,y,x,y,speed,false});
        return id;
    }
    Result Submit(const Command& command)
    {
        if(command.Player>=8)return Result::InvalidPlayer;
        if(command.Sequence!=Sequences[command.Player]+1||command.Sequence==0)return Result::Sequence;
        if(command.Tick<=Clock||command.Tick-Clock>3600)return Result::Tick;
        const Entity* entity=Find(command.EntityId);
        if(!entity)return Result::Entity;
        if(entity->Owner!=command.Player)return Result::Ownership;
        if(uint8_t(command.Order)>1||!Coordinate(command.X)||!Coordinate(command.Y)||Pending.size()>=MaxCommands)return Result::InvalidOrder;
        // Accepted sequence numbers prevent duplicates; deterministic ordering is
        // independent of packet arrival order across players. No transport yet.
        Sequences[command.Player]=command.Sequence;
        Pending.push_back(command);
        std::sort(Pending.begin(),Pending.end(),Before);
        return Result::Accepted;
    }
    void Step(bool Continuous=false)
    {
        if(Clock==UINT64_MAX)return;
        ++Clock;
        size_t consumed=0;
        while(consumed<Pending.size()&&Pending[consumed].Tick==Clock)
        {
            const Command& c=Pending[consumed++];
            Entity* e=const_cast<Entity*>(Find(c.EntityId));
            if(!e||e->Owner!=c.Player)continue;
            e->Moving=c.Order==Action::Move;
            e->GoalX=c.X;e->GoalY=c.Y;
        }
        Pending.erase(Pending.begin(),Pending.begin()+consumed);
        // Every layer is stepped here; camera/view state is absent by design.
        // Axis stepping is temporary foundation movement, not native navigation.
        for(Entity& e:Objects)if(e.Moving)
        {
            if(Continuous){const double DX=double(e.GoalX)-e.X,DY=double(e.GoalY)-e.Y,D=std::hypot(DX,DY);if(D<=e.Speed){e.X=e.GoalX;e.Y=e.GoalY;}else if(D>0){e.X+=int32_t(std::lround(DX/D*e.Speed));e.Y+=int32_t(std::lround(DY/D*e.Speed));}}
            else {e.X=Approach(e.X,e.GoalX,e.Speed);e.Y=Approach(e.Y,e.GoalY,e.Speed);}
            e.Moving=e.X!=e.GoalX||e.Y!=e.GoalY;
        }
    }
    std::vector<uint8_t> Save() const
    {
        std::vector<uint8_t> bytes;
        auto put=[&](uint64_t value,int count){for(int i=0;i<count;++i)bytes.push_back(uint8_t(value>>(i*8)));};
        put(0x31574650,4);put(Clock,8);put(NextId,4);
        for(auto value:Sequences)put(value,8);
        put(Objects.size(),4);
        for(const Entity& e:Objects)
        {
            put(e.Id,4);put(e.Owner,1);put(uint8_t(e.Battlefield),1);put(uint8_t(e.Type),1);
            put(uint32_t(e.X),4);put(uint32_t(e.Y),4);put(uint32_t(e.GoalX),4);put(uint32_t(e.GoalY),4);put(uint32_t(e.Speed),4);put(e.Moving,1);
        }
        put(Pending.size(),4);
        for(const Command& c:Pending)
        {
            put(c.Tick,8);put(c.Sequence,8);put(c.Player,1);put(c.EntityId,4);put(uint8_t(c.Order),1);put(uint32_t(c.X),4);put(uint32_t(c.Y),4);
        }
        return bytes;
    }
    bool Load(const std::vector<uint8_t>& bytes)
    {
        if(bytes.size()>8*1024*1024)return false;
        size_t offset=0;bool valid=true;
        auto get=[&](int count)->uint64_t
        {
            if(offset+count>bytes.size()){valid=false;return 0;}
            uint64_t value=0;for(int i=0;i<count;++i)value|=uint64_t(bytes[offset++])<<(8*i);return value;
        };
        auto signed32=[&]()->int32_t {const uint64_t u=get(4);return u<=INT32_MAX?int32_t(u):int32_t(int64_t(u)-4294967296LL);};
        if(get(4)!=0x31574650)return false;
        World candidate;candidate.Clock=get(8);candidate.NextId=uint32_t(get(4));
        if(candidate.NextId==0)return false;
        for(auto& sequence:candidate.Sequences)sequence=get(8);
        const uint64_t count=get(4);if(count>MaxEntities)return false;
        uint32_t previous=0;
        for(uint64_t i=0;i<count;++i)
        {
            Entity e;e.Id=uint32_t(get(4));e.Owner=uint8_t(get(1));e.Battlefield=Layer(get(1));e.Type=Kind(get(1));
            e.X=signed32();e.Y=signed32();e.GoalX=signed32();e.GoalY=signed32();e.Speed=signed32();const auto moving=get(1);e.Moving=moving!=0;
            if(!valid||e.Id<=previous||e.Id>=candidate.NextId||e.Owner>=8||!Eligible(e.Type,e.Battlefield)||!Coordinate(e.X)||!Coordinate(e.Y)||!Coordinate(e.GoalX)||!Coordinate(e.GoalY)||e.Speed<0||e.Speed>1000000||moving>1)return false;
            previous=e.Id;candidate.Objects.push_back(e);
        }
        const auto queued=get(4);if(queued>MaxCommands)return false;
        std::array<std::vector<uint64_t>,8> seen;
        for(uint64_t i=0;i<queued;++i)
        {
            Command c;c.Tick=get(8);c.Sequence=get(8);c.Player=uint8_t(get(1));c.EntityId=uint32_t(get(4));c.Order=Action(get(1));c.X=signed32();c.Y=signed32();
            const Entity* e=candidate.Find(c.EntityId);
            if(!valid||c.Player>=8||!e||e->Owner!=c.Player||c.Sequence==0||c.Sequence>candidate.Sequences[c.Player]||c.Tick<=candidate.Clock||c.Tick-candidate.Clock>3600||uint8_t(c.Order)>1||!Coordinate(c.X)||!Coordinate(c.Y))return false;
            if(!candidate.Pending.empty()&&!Before(candidate.Pending.back(),c))return false;
            auto& sequences=seen[c.Player];sequences.push_back(c.Sequence);
            candidate.Pending.push_back(c);
        }
        for(auto& sequences:seen)
        {
            std::sort(sequences.begin(),sequences.end());
            if(std::adjacent_find(sequences.begin(),sequences.end())!=sequences.end())return false;
        }
        if(!valid||offset!=bytes.size())return false;
        *this=std::move(candidate);return true; // Transactional: failed loads change nothing.
    }
    uint64_t Hash() const
    {
        uint64_t value=14695981039346656037ULL;
        for(uint8_t byte:Save()){value^=byte;value*=1099511628211ULL;}
        return value; // Diagnostic state hash, not a cryptographic signature.
    }
private:
    uint64_t Clock=0;
    uint32_t NextId=1;
    std::array<uint64_t,8> Sequences{};
    std::vector<Entity> Objects;
    std::vector<Command> Pending;
    static bool Coordinate(int32_t v){return v>=-CoordinateLimit&&v<=CoordinateLimit;}
    static int32_t Approach(int32_t value,int32_t goal,int32_t step)
    {return value<goal?int32_t(std::min(int64_t(goal),int64_t(value)+step)):int32_t(std::max(int64_t(goal),int64_t(value)-step));}
    static bool Before(const Command& a,const Command& b)
    {return a.Tick!=b.Tick?a.Tick<b.Tick:a.Player!=b.Player?a.Player<b.Player:a.Sequence<b.Sequence;}
};
}
