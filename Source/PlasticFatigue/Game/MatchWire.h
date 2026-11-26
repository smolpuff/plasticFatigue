#pragma once
#include "MatchState.h"
#include "NetworkBuild.h"
#include <string>
namespace FatigueGame::Wire
{
// Remake protocol, not the original LAN protocol. Explicit LE framing handles
// partial/coalesced TCP reads and bounds every allocation before decoding.
constexpr size_t HeaderSize=20,MaxPayload=32*1024*1024;
enum class Type:uint8_t {Hello=1,Welcome,Snapshot,Command,Ack,StateAck,CompressedSnapshot};
inline bool PlayableOrder(Order Action)
{
    return Action!=Order::Builders&&Action!=Order::Sever&&Action!=Order::Hold&&Action!=Order::Restart&&Action!=Order::EndPrebuild;
}
inline std::vector<uint8_t> Compatibility()
{
    const std::string Key=std::string("PF-online-state33-zlib1:")+NetworkBuildSha256;
    return {Key.begin(),Key.end()};
}
inline std::vector<uint8_t> Frame(Type Kind,const std::vector<uint8_t>& Payload)
{
    if(Payload.size()>MaxPayload)return {};
    StateWriter W;W.Put(0x314e4650,4);W.Put(1,2);W.Put(uint8_t(Kind),1);W.Put(0,1);W.Put(Payload.size(),4);W.Put(StateHash(Payload),8);
    W.Bytes.insert(W.Bytes.end(),Payload.begin(),Payload.end());return W.Bytes;
}
enum class Parse {More,Ready,Invalid};
inline Parse Take(std::vector<uint8_t>& Buffer,Type& Kind,std::vector<uint8_t>& Payload)
{
    if(Buffer.size()<HeaderSize)return Parse::More;
    StateReader R{Buffer};const auto Magic=R.Get(4),Version=R.Get(2),K=R.Get(1),Reserved=R.Get(1),Size=R.Get(4),Hash=R.Get(8);
    if(Magic!=0x314e4650||Version!=1||K<1||K>7||Reserved||Size>MaxPayload)return Parse::Invalid;
    if(Buffer.size()<HeaderSize+Size)return Parse::More;
    Payload.assign(Buffer.begin()+HeaderSize,Buffer.begin()+HeaderSize+Size);
    if(StateHash(Payload)!=Hash)return Parse::Invalid;
    Kind=Type(K);Buffer.erase(Buffer.begin(),Buffer.begin()+HeaderSize+Size);return Parse::Ready;
}
inline std::vector<uint8_t> Command(uint64_t Request,const MatchCommand& C)
{
    // Player identity and execution tick come from the host, never the packet.
    StateWriter W;W.Put(Request,8);W.Put(C.Entity,4);W.Put(uint8_t(C.Action),1);W.Put(uint32_t(C.X),4);W.Put(uint32_t(C.Y),4);W.Put(C.Target,4);return W.Bytes;
}
inline bool ReadCommand(const std::vector<uint8_t>& Bytes,uint64_t& Request,MatchCommand& C)
{
    if(Bytes.size()!=25)return false;StateReader R{Bytes};Request=R.Get(8);C.Entity=uint32_t(R.Get(4));C.Action=Order(R.Get(1));C.X=R.Signed();C.Y=R.Signed();C.Target=uint32_t(R.Get(4));
    return R.Valid&&Request>0&&uint8_t(C.Action)<=LastOrder;
}
}
