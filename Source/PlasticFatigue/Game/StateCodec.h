#pragma once
#include <bit>
#include <cstdint>
#include <vector>
namespace FatigueGame
{
struct StateWriter
{
    std::vector<uint8_t> Bytes;
    void Put(uint64_t Value,int Count){for(int i=0;i<Count;++i)Bytes.push_back(uint8_t(Value>>(8*i)));}
    void Float(float Value){Put(std::bit_cast<uint32_t>(Value),4);}
};
struct StateReader
{
    const std::vector<uint8_t>& Bytes;
    size_t Offset=0;
    bool Valid=true;
    uint64_t Get(int Count)
    {
        if(Count<0||Count>8||Offset+Count>Bytes.size()){Valid=false;return 0;}
        uint64_t Value=0;for(int i=0;i<Count;++i)Value|=uint64_t(Bytes[Offset++])<<(8*i);return Value;
    }
    float Float(){return std::bit_cast<float>(uint32_t(Get(4)));}
    int32_t Signed(){const uint64_t U=Get(4);return U<=INT32_MAX?int32_t(U):int32_t(int64_t(U)-4294967296LL);}
};
inline uint64_t StateHash(const std::vector<uint8_t>& Bytes)
{uint64_t Hash=14695981039346656037ULL;for(uint8_t Byte:Bytes){Hash^=Byte;Hash*=1099511628211ULL;}return Hash;}
}
