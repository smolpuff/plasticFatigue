#include "MatchWorld.h"
#include <cstdio>
#include <cstdlib>
using namespace FatigueMatch;
#define CHECK(condition) do { if(!(condition)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#condition);std::exit(1);} } while(false)
int main()
{
    World a,b;
    for(World* w:{&a,&b})
    {
        CHECK(w->Spawn(0,Kind::Combot,Layer::Surface,-100,0,5)==1);
        CHECK(w->Spawn(1,Kind::Crew,Layer::Underground,0,0,3)==2);
        CHECK(w->Spawn(2,Kind::Aircraft,Layer::Orbit,0,0,7)==3);
        CHECK(w->Spawn(0,Kind::Combot,Layer::Underground,0,0,5)==0);
        CHECK(w->Spawn(0,Kind::Aircraft,Layer::Underground,0,0,5)==0);
    }
    Command surface{1,1,0,1,Action::Move,100,0};
    Command underground{1,1,1,2,Action::Move,100,100};
    Command orbit{1,1,2,3,Action::Move,-100,100};
    CHECK(a.Submit(surface)==Result::Accepted);CHECK(a.Submit(underground)==Result::Accepted);CHECK(a.Submit(orbit)==Result::Accepted);
    CHECK(b.Submit(orbit)==Result::Accepted);CHECK(b.Submit(surface)==Result::Accepted);CHECK(b.Submit(underground)==Result::Accepted);
    CHECK(a.Hash()==b.Hash());
    CHECK(a.Submit(surface)==Result::Sequence);
    CHECK(a.Submit({2,2,0,2,Action::Stop,0,0})==Result::Ownership);
    CHECK(a.Submit({0,2,0,1,Action::Stop,0,0})==Result::Tick);
    CHECK(a.Submit({2,2,0,999,Action::Stop,0,0})==Result::Entity);
    CHECK(a.Submit({2,2,0,1,Action(99),0,0})==Result::InvalidOrder);
    CHECK(a.Submit({2,2,8,1,Action::Stop,0,0})==Result::InvalidPlayer);
    CHECK(a.Submit({2,2,0,1,Action::Move,INT32_MAX,0})==Result::InvalidOrder);
    a.Step();b.Step();
    CHECK(a.Find(1)->X==-95&&a.Find(2)->X==3&&a.Find(3)->X==-7);
    CHECK(a.Hash()==b.Hash());
    CHECK(a.Submit({10,2,0,1,Action::Stop,0,0})==Result::Accepted);
    CHECK(b.Submit({10,2,0,1,Action::Stop,0,0})==Result::Accepted);
    const auto saved=a.Save();World loaded;CHECK(loaded.Load(saved));CHECK(loaded.Hash()==a.Hash());
    const auto originalHash=loaded.Hash();
    for(size_t length=0;length<saved.size();++length)
    {
        auto truncated=saved;truncated.resize(length);CHECK(!loaded.Load(truncated));CHECK(loaded.Hash()==originalHash);
    }
    auto corrupt=saved;corrupt.push_back(0);CHECK(!loaded.Load(corrupt));CHECK(loaded.Hash()==originalHash);
    corrupt=saved;corrupt[0]^=1;CHECK(!loaded.Load(corrupt));
    // Corrupt owner, enum, id and movement flag in first serialized entity.
    for(size_t offset:{size_t(84),size_t(88),size_t(89),size_t(90),size_t(111)})
    {corrupt=saved;corrupt[offset]=255;CHECK(!loaded.Load(corrupt));CHECK(loaded.Hash()==originalHash);}
    for(int i=0;i<300;++i){a.Step();b.Step();loaded.Step();CHECK(a.Hash()==b.Hash());CHECK(a.Hash()==loaded.Hash());}
    CHECK(a.Find(1)->X==-55&&!a.Find(1)->Moving);
    CHECK(a.Find(2)->X==100&&a.Find(3)->X==-100);
    CHECK(a.Spawn(7,Kind::Crew,Layer::Surface,0,0,0)==4);
    std::printf("PASS simultaneous layers, command authority/order/replay, stable IDs, transactional save/load, %zu truncations, 300 resumed ticks; hash=%llu\n",saved.size(),(unsigned long long)loaded.Hash());
}
