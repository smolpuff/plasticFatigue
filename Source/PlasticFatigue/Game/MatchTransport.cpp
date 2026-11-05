#include "MatchTransport.h"
#include "Sockets.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "EOSMatchService.h"
#include "Misc/Compression.h"
using namespace FatigueGame;
using Wire::Type;
DEFINE_LOG_CATEGORY_STATIC(LogMatchNetwork,Log,All);
FMatchTransport::~FMatchTransport()
{
    for(auto& P:Peers)Close(P);
    if(Listener){Listener->Close();ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(Listener);}
}
void FMatchTransport::Close(Peer& P)
{if(Online&&!P.Remote.IsEmpty())Online->ClosePeer(P.Remote);if(P.Socket){P.Socket->Close();ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(P.Socket);P.Socket=nullptr;}P.Dead=true;P.Rx.clear();P.Tx.clear();}
bool FMatchTransport::Start(const FString& BindIp,int Port,const FString& JoinIp,uint8 MaxPlayers)
{
    auto* S=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);if(!S||Port<1024||Port>65535)return false;
    PlayerLimit=FMath::Clamp<uint8>(MaxPlayers,2,8);bClient=!JoinIp.IsEmpty();auto Address=S->CreateInternetAddr();bool Valid=false;Address->SetIp(*(bClient?JoinIp:BindIp),Valid);Address->SetPort(Port);if(!Valid)return false;
    FSocket* Socket=S->CreateSocket(NAME_Stream,TEXT("PlasticFatigueMatch"),FNetworkProtocolTypes::IPv4);if(!Socket)return false;
    Socket->SetNonBlocking(true);Socket->SetNoDelay(true);
    if(bClient)
    {
        const bool Connected=Socket->Connect(*Address);const auto Error=S->GetLastErrorCode();
        if(!Connected&&Error!=SE_EWOULDBLOCK&&Error!=SE_EINPROGRESS){Socket->Close();S->DestroySocket(Socket);return false;}
        Peer P;P.Socket=Socket;Peers.push_back(std::move(P));Message=TEXT("Connecting to match host");
        Queue(Peers[0],Type::Hello,Wire::Compatibility());
    }
    else
    {
        if(!Socket->Bind(*Address)||!Socket->Listen(7)){Socket->Close();S->DestroySocket(Socket);return false;}
        Listener=Socket;LocalPlayer=0;bReady=true;Message=FString::Printf(TEXT("Match host %s:%d"),*BindIp,Port);
    }
    UE_LOG(LogMatchNetwork,Display,TEXT("NetworkStart %s"),*Message);return true;
}
bool FMatchTransport::StartOnline(TSharedRef<FEOSMatchService> Service)
{Online=Service;bClient=!Service->IsHost();PlayerLimit=2;LocalPlayer=bClient?255:0;Message=Service->Status();return true;}
FString FMatchTransport::OnlineCode()const{return Online?Online->JoinCode():FString();}
void FMatchTransport::Queue(Peer& P,Type Kind,const std::vector<uint8_t>& Bytes)
{
    if(P.Dead)return;
    auto Frame=Wire::Frame(Kind,Bytes);
    if(Frame.empty()||P.Tx.size()-P.Sent+Frame.size()>2*(Wire::MaxPayload+Wire::HeaderSize)){Close(P);return;}
    if(P.Sent){P.Tx.erase(P.Tx.begin(),P.Tx.begin()+P.Sent);P.Sent=0;}
    P.Tx.insert(P.Tx.end(),Frame.begin(),Frame.end());
}
bool FMatchTransport::Pump(Peer& P,MatchSession& Game)
{
    if(P.Dead)return false;
    if(Online)
    {
        if(Online->Failed()||Online->PeerClosed(P.Remote))return false;
        std::vector<uint8_t> Bytes;if(Online->Read(P.Remote,Bytes))
        {
            if(P.Rx.size()+Bytes.size()>Wire::MaxPayload+Wire::HeaderSize+262144)return false;
            P.Rx.insert(P.Rx.end(),Bytes.begin(),Bytes.end());P.LastReceive=Age;
        }
    }
    else
    {
    auto* S=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if(P.Socket->GetConnectionState()==SCS_ConnectionError)return false;
    // Frame budgets keep a peer from monopolizing the simulation thread.
    for(int I=0;I<16;++I)
    {
        uint32 Pending=0;if(!P.Socket->HasPendingData(Pending))
        {
            if(P.Socket->Wait(ESocketWaitConditions::WaitForRead,FTimespan::Zero()))
            {
                uint8 Byte;int32 Read=0;const bool Ok=P.Socket->Recv(&Byte,1,Read,ESocketReceiveFlags::Peek);
                if((Ok&&Read==0)||(!Ok&&S->GetLastErrorCode()!=SE_EWOULDBLOCK&&S->GetLastErrorCode()!=SE_EINPROGRESS))return false;
            }
            break;
        }
        const size_t Count=FMath::Min<uint32>(Pending,16384);
        // Allow one read budget beyond a full frame so a following frame's
        // coalesced bytes never cause a valid maximum-size frame to be dropped.
        if(P.Rx.size()+Count>Wire::MaxPayload+Wire::HeaderSize+262144)return false;
        uint8 Buffer[16384];int32 Read=0;if(!P.Socket->Recv(Buffer,int32(Count),Read)||Read<=0)return false;
        P.Rx.insert(P.Rx.end(),Buffer,Buffer+Read);P.LastReceive=Age;
    }
    }
    for(int I=0;I<64;++I)
    {
        Type Kind;std::vector<uint8_t> Payload;const auto Result=Wire::Take(P.Rx,Kind,Payload);
        if(Result==Wire::Parse::More)break;if(Result==Wire::Parse::Invalid)return false;
        Handle(P,Kind,Payload,Game);if(P.Dead)return false;
    }
    if(P.Sent<P.Tx.size())
    {
        int32 Sent=0;
        if(Online)
        {
            for(int I=0;I<128&&P.Sent+Sent<P.Tx.size();++I)
            {const int N=Online->Send(P.Remote,P.Tx.data()+P.Sent+Sent,int(FMath::Min<size_t>(P.Tx.size()-P.Sent-Sent,1170)));if(N<=0)break;Sent+=N;}
        }
        else
        {
            const bool Ok=P.Socket->Send(P.Tx.data()+P.Sent,int32(FMath::Min<size_t>(P.Tx.size()-P.Sent,262144)),Sent);
            const auto Error=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLastErrorCode();
            if(!Ok&&Error!=SE_EWOULDBLOCK&&Error!=SE_EINPROGRESS)return false;
        }
        P.Sent+=FMath::Max(Sent,0);if(P.Sent==P.Tx.size()){P.Tx.clear();P.Sent=0;}
    }
    return Age-P.LastReceive<30;
}
void FMatchTransport::Handle(Peer& P,Type Kind,const std::vector<uint8_t>& Bytes,MatchSession& Game)
{
    auto Invalid=[&](){UE_LOG(LogMatchNetwork,Warning,TEXT("Rejected malformed/role-invalid packet"));Close(P);};
    if(!bClient)
    {
        if(Kind==Type::Hello&&!P.Hello)
        {
            const auto Expected=Wire::Compatibility();
            if(Bytes!=Expected){Invalid();return;}
            for(uint8 Slot=1;Slot<PlayerLimit;++Slot)if(!UsedSlots[Slot]){P.Slot=Slot;UsedSlots[Slot]=true;break;}
            if(!P.Slot){Invalid();return;}P.Hello=true;Message=FString::Printf(TEXT("%s host / player %u connected"),Online?TEXT("Online"):TEXT("LAN"),P.Slot+1);Queue(P,Type::Welcome,{P.Slot});LastPublished=UINT64_MAX;
            UE_LOG(LogMatchNetwork,Display,TEXT("NetworkJoined player=%u"),P.Slot);return;
        }
        if(!P.Hello){Invalid();return;}
        if(Kind==Type::Command)
        {
            uint64 Req=0;MatchCommand C;if(!Wire::ReadCommand(Bytes,Req,C)||Req!=P.Request+1){Invalid();return;}P.Request=Req;
            C.Player=P.Slot;C.Tick=Game.Tick()+1;C.Sequence=Game.State().NextSequence(P.Slot);
            const auto Result=Wire::PlayableOrder(C.Action)?Game.Submit(C):FatigueMatch::Result::InvalidOrder;if(Result==FatigueMatch::Result::Accepted)++Accepted;else ++Rejected;
            StateWriter W;W.Put(Req,8);W.Put(uint8(Result),1);Queue(P,Type::Ack,W.Bytes);
            UE_LOG(LogMatchNetwork,Display,TEXT("NetworkCommand player=%u request=%llu result=%u entity=%u"),P.Slot,(unsigned long long)Req,uint8(Result),C.Entity);return;
        }
        if(Kind==Type::StateAck&&Bytes.size()==24)
        {
            StateReader R{Bytes};const uint64 Id=R.Get(8),T=R.Get(8),H=R.Get(8);const auto It=Published.find(Id);
            if(Id==0||Id>Publication){Invalid();return;}
            if(It==Published.end())return; // Delayed ack older than the bounded validation window.
            if(It->second!=std::make_pair(T,H)){Invalid();return;}
            if(Id>P.AckPublication){P.AckPublication=Id;P.AckTick=T;P.AckHash=H;}return;
        }
    }
    else
    {
        if(Kind==Type::Welcome&&!P.Hello&&Bytes.size()==1&&Bytes[0]>0&&Bytes[0]<8)
        {LocalPlayer=Bytes[0];P.Hello=true;Message=FString::Printf(TEXT("Connected as player %u"),LocalPlayer+1);UE_LOG(LogMatchNetwork,Display,TEXT("NetworkWelcome player=%u"),LocalPlayer);return;}
        if(!P.Hello){Invalid();return;}
        if((Kind==Type::Snapshot||Kind==Type::CompressedSnapshot)&&Bytes.size()>24)
        {
            StateReader R{Bytes};const uint64 Id=R.Get(8),T=R.Get(8),H=R.Get(8);std::vector<uint8_t> StateBytes;
            if(Kind==Type::CompressedSnapshot)
            {
                const auto Size=R.Get(4);if(!R.Valid||Bytes.size()<=28||!Size||Size>Wire::MaxPayload-24){Invalid();return;}
                StateBytes.resize(size_t(Size));
                if(!FCompression::UncompressMemory(NAME_Zlib,StateBytes.data(),int64(Size),Bytes.data()+28,int64(Bytes.size()-28))){Invalid();return;}
            }
            else StateBytes.assign(Bytes.begin()+24,Bytes.end());
            MatchState State;
            if(Id<=Publication||!State.Load(StateBytes)||State.Tick()!=T||State.Hash()!=H||(Snapshots&&T<Game.Tick())){Invalid();return;}
            Publication=Id;Game.Begin(std::move(State));bReady=true;++Snapshots;StateWriter W;W.Put(Id,8);W.Put(T,8);W.Put(H,8);Queue(P,Type::StateAck,W.Bytes);return;
        }
        if(Kind==Type::Ack&&Bytes.size()==9)
        {
            StateReader R{Bytes};const uint64 Req=R.Get(8),Result=R.Get(1);
            if(Req==0||Req>Request||Result>uint8(FatigueMatch::Result::InvalidOrder)){Invalid();return;}
            if(Result==uint8(FatigueMatch::Result::Accepted))++Accepted;else ++Rejected;
            Message=FString::Printf(TEXT("Player %u / command %llu %s"),LocalPlayer+1,(unsigned long long)Req,Result==0?TEXT("accepted"):TEXT("rejected"));return;
        }
    }
    Invalid();
}
void FMatchTransport::Poll(MatchSession& Game,float Delta)
{
    Age+=FMath::Max(0.f,Delta);
    if(Online)
    {
        Online->Tick(Delta);
        if(Online->Failed()){bFailed=true;bReady=false;Message=Online->Status();for(auto& P:Peers)if(!P.Dead)Close(P);}
        else if(!Online->Ready()){Message=Online->Status();return;}
        else
        {
            if(!OnlineBooted)
            {
                OnlineBooted=true;Message=Online->Status();
                if(!bClient)bReady=true;
                else {Peer P;P.Remote=Online->HostId();P.LastReceive=P.ConnectedAt=Age;Peers.push_back(std::move(P));Queue(Peers.back(),Type::Hello,Wire::Compatibility());}
            }
            if(!bClient)for(const auto& Remote:Online->Peers())
            {
                bool Exists=false;for(const auto& P:Peers)if(P.Remote==Remote)Exists=true;
                if(!Exists&&Peers.size()<1&&!Online->PeerClosed(Remote)){Peer P;P.Remote=Remote;P.LastReceive=P.ConnectedAt=Age;Peers.push_back(std::move(P));}
            }
        }
    }
    if(Listener)
    {
        bool Pending=false;for(int I=0;I<7&&Listener->HasPendingConnection(Pending)&&Pending;++I)
        {
            FSocket* Socket=Listener->Accept(TEXT("MatchPlayer"));if(!Socket)break;
            if(Peers.size()>=7){Socket->Close();ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(Socket);continue;}
            Socket->SetNonBlocking(true);Socket->SetNoDelay(true);Peer P;P.Socket=Socket;P.LastReceive=P.ConnectedAt=Age;Peers.push_back(std::move(P));
        }
    }
    for(auto& P:Peers)
    {
        if(!P.Dead&&((!P.Hello&&Age-P.ConnectedAt>(Online?30:5))||!Pump(P,Game)))Close(P);
        if(P.Dead&&!P.Notified)
        {
            P.Notified=true;
            if(P.Hello&&!bClient){Departures.push_back(P.Slot);Message=TEXT("Other player disconnected; their units stopped. Host a new match to play again.");}
            UE_LOG(LogMatchNetwork,Display,TEXT("NetworkDisconnected player=%u"),P.Slot);
            if(bClient){bFailed=true;bReady=false;Message=Online&&Online->Failed()?Online->Status():TEXT("Disconnected from match host");}
        }
    }
    if(!bClient)std::erase_if(Peers,[](const Peer& P){return P.Dead;});
    if(bClient&&!bReady&&!bFailed&&Age>(Online?90:30)){bFailed=true;Message=TEXT("Match connection timed out");}
}
void FMatchTransport::Publish(const MatchSession& Game,bool Force)
{
    if(bClient||(!Force&&Game.Tick()==LastPublished)||(!Force&&LastPublished!=UINT64_MAX&&Game.Tick()%3))return;
    if(Online&&!bReady)return;
    StateWriter W;W.Put(++Publication,8);W.Put(Game.Tick(),8);W.Put(Game.Hash(),8);const auto Bytes=Game.State().Save();
    auto Kind=Type::Snapshot;
    if(Online)
    {
        int32 Size=FCompression::CompressMemoryBound(NAME_Zlib,int32(Bytes.size()));std::vector<uint8_t> Compressed(size_t(Size),0);
        if(FCompression::CompressMemory(NAME_Zlib,Compressed.data(),Size,Bytes.data(),int32(Bytes.size()))&&size_t(Size)+4<Bytes.size())
        {Kind=Type::CompressedSnapshot;W.Put(Bytes.size(),4);W.Bytes.insert(W.Bytes.end(),Compressed.begin(),Compressed.begin()+Size);}
        else W.Bytes.insert(W.Bytes.end(),Bytes.begin(),Bytes.end());
    }
    else W.Bytes.insert(W.Bytes.end(),Bytes.begin(),Bytes.end());
    Published[Publication]={Game.Tick(),Game.Hash()};while(Published.size()>128)Published.erase(Published.begin());
    for(auto& P:Peers)if(P.Hello&&!P.Dead)Queue(P,Kind,W.Bytes);LastPublished=Game.Tick();
}
FatigueMatch::Result FMatchTransport::Submit(const MatchCommand& C)
{
    if(!bClient||!bReady||Peers.empty()||Peers[0].Dead||Request==UINT64_MAX)return FatigueMatch::Result::InvalidOrder;
    Queue(Peers[0],Type::Command,Wire::Command(++Request,C));return Peers[0].Dead?FatigueMatch::Result::InvalidOrder:FatigueMatch::Result::Accepted;
}
int FMatchTransport::Clients() const {int N=0;for(const auto& P:Peers)if(P.Hello&&!P.Dead)++N;return N;}
int FMatchTransport::MatchingClients(uint64 Tick,uint64 Hash) const {int N=0;for(const auto& P:Peers)if(P.Hello&&!P.Dead&&P.AckTick==Tick&&P.AckHash==Hash)++N;return N;}
