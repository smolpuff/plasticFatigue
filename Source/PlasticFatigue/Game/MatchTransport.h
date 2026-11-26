#pragma once
#include "CoreMinimal.h"
#include "MatchSession.h"
#include "MatchWire.h"
#include <vector>
#include <map>
class FSocket;
class FEOSMatchService;
// Authoritative gameplay over LAN TCP or EOS lobby/P2P transport. Clients submit
// orders; the host owns simulation state. Reconnect and full modes remain later work.
class FMatchTransport
{
public:
    ~FMatchTransport();
    bool Start(const FString& BindIp,int Port,const FString& JoinIp,uint8 MaxPlayers=8);
    bool StartOnline(TSharedRef<FEOSMatchService> Service);
    bool IsOnline()const{return Online.IsValid();}
    FString OnlineCode()const;
    void Poll(FatigueGame::MatchSession& Game,float Delta);
    void Publish(const FatigueGame::MatchSession& Game,bool Force=false);
    FatigueMatch::Result Submit(const FatigueGame::MatchCommand& C);
    bool IsClient() const {return bClient;}
    bool GuestReceivedStart() const {for(const auto& peer:Peers)if(!peer.Dead&&peer.AckPublication)return true;return false;}
    bool Ready() const {return bReady;}
    bool Failed() const {return bFailed;}
    uint8 Player() const {return LocalPlayer;}
    int Clients() const;
    std::vector<uint8> TakeDepartures(){auto R=Departures;Departures.clear();return R;}
    int MatchingClients(uint64 Tick,uint64 Hash) const;
    uint64 ReceivedSnapshots() const {return Snapshots;}
    uint64 AcceptedCommands() const {return Accepted;}
    uint64 RejectedCommands() const {return Rejected;}
    const FString& Status() const {return Message;}
private:
    struct Peer
    {
        FSocket* Socket=nullptr;FString Remote;uint8 Slot=0;bool Hello=false,Dead=false,Notified=false;
        std::vector<uint8_t> Rx,Tx;size_t Sent=0;
        uint64 Request=0,AckTick=0,AckHash=0,AckPublication=0;double LastReceive=0,ConnectedAt=0;
    };
    TSharedPtr<FEOSMatchService> Online;
    bool OnlineBooted=false;
    FSocket* Listener=nullptr;
    std::vector<Peer> Peers;
    std::map<uint64,std::pair<uint64,uint64>> Published;
    std::array<bool,8> UsedSlots{};
    bool bClient=false,bReady=false,bFailed=false;
    uint8 LocalPlayer=255,PlayerLimit=8;
    std::vector<uint8> Departures;
    uint64 Request=0,Snapshots=0,Accepted=0,Rejected=0,LastPublished=UINT64_MAX,Publication=0;
    double Age=0;
    FString Message;
    void Close(Peer& P);
    void Queue(Peer& P,FatigueGame::Wire::Type Kind,const std::vector<uint8_t>& Bytes);
    void Handle(Peer& P,FatigueGame::Wire::Type Kind,const std::vector<uint8_t>& Bytes,FatigueGame::MatchSession& Game);
    bool Pump(Peer& P,FatigueGame::MatchSession& Game);
};
