#pragma once
#include "CoreMinimal.h"
#include <vector>

// EOS handles identity, lobby membership and reliable P2P delivery. The existing
// MatchTransport still owns protocol validation, ownership and authoritative state.
class FEOSMatchService
{
public:
    FEOSMatchService();
    ~FEOSMatchService();
    bool Start(bool Host,const FString& JoinCode);
    void Tick(float Delta);
    bool Ready()const;
    bool Failed()const;
    bool IsHost()const;
    FString Status()const;
    FString JoinCode()const;
    FString HostId()const;
    TArray<FString> Peers()const;
    bool PeerClosed(const FString& Peer)const;
    void ClosePeer(const FString& Peer);
    bool Read(const FString& Peer,std::vector<uint8_t>& Bytes);
    int Send(const FString& Peer,const uint8_t* Data,int Count);
private:
    struct FImpl;
    TSharedPtr<FImpl> Impl;
};
