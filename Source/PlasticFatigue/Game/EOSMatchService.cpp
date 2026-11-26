#include "EOSMatchService.h"
#include "MatchWire.h"
#include "EOSShared.h"
#include "EOSSharedTypes.h"
#include "IEOSSDKManager.h"
#include "Modules/ModuleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/Guid.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "eos_connect.h"
#include "eos_sdk.h"
#include "eos_lobby.h"
#include "eos_p2p.h"

struct FEOSMatchService::FImpl : TSharedFromThis<FEOSMatchService::FImpl>
{
    IEOSPlatformHandlePtr Platform;
    EOS_HConnect Connect=nullptr;EOS_HLobby Lobby=nullptr;EOS_HP2P P2P=nullptr;
    EOS_ProductUserId User=nullptr,Owner=nullptr;
    EOS_P2P_SocketId Socket{};
    EOS_NotificationId RequestNotify=EOS_INVALID_NOTIFICATIONID,ClosedNotify=EOS_INVALID_NOTIFICATIONID,MemberNotify=EOS_INVALID_NOTIFICATIONID,ExpireNotify=EOS_INVALID_NOTIFICATIONID,QueueNotify=EOS_INVALID_NOTIFICATIONID;
    FString Code,RequestedCode,Message=TEXT("Connecting to online services");
    bool Host=false,Online=false,Broken=false,Closed=false,SigningIn=false,SmokeFinished=false;
    float Age=0,MemberAfter=0;
    uint32 SmokeCapacity=0,SmokeFreeSeats=0;
    bool SmokeJoinByCode=false;
    TArray<FString> Members;TSet<FString> Departed;
    TMap<FString,std::vector<uint8_t>> Incoming;

    template<typename Info,typename Fn> auto Callback(Fn&& Function)
    {
        using FunctionType=void(EOS_CALL*)(const Info*);
        using Context=TEOSGlobalCallback<FunctionType,Info,FImpl>;
        auto C=MakeUnique<Context>(AsWeak());
        C->CallbackLambda=[this,F=Forward<Fn>(Function)](const Info* Data){if(!Closed)F(Data);};
        auto* Raw=C.Get();IEOSSDKManager::Get()->AddCallbackObject(MoveTemp(C));return Raw;
    }
    static FString Id(EOS_ProductUserId U)
    {
        char Buffer[EOS_PRODUCTUSERID_MAX_LENGTH+1]{};int32_t Length=sizeof(Buffer);
        return U&&EOS_ProductUserId_ToString(U,Buffer,&Length)==EOS_EResult::EOS_Success?UTF8_TO_TCHAR(Buffer):FString();
    }
    void Fail(const TCHAR* Operation,EOS_EResult Result=EOS_EResult::EOS_UnexpectedError)
    {Broken=true;Online=false;Message=FString::Printf(TEXT("%s: %s"),Operation,UTF8_TO_TCHAR(EOS_EResult_ToString(Result)));}
    bool Start(bool IsHost,const FString& Join)
    {
        Host=IsHost;RequestedCode=Join.TrimStartAndEnd();RequestedCode.RemoveFromStart(TEXT("EOS:"));
        if(!Host&&(RequestedCode.IsEmpty()||RequestedCode.Len()>EOS_LOBBY_MAX_LOBBYIDOVERRIDE_LENGTH)){Message=TEXT("Paste the host's online join code");return false;}
        FString File=FPaths::Combine(FPaths::ProjectDir(),TEXT(".local/EOS.ini"));
        FParse::Value(FCommandLine::Get(),TEXT("EOSConfig="),File);
        if(!IFileManager::Get().FileExists(*File)){Message=TEXT("Online configuration is unavailable; LAN is still available");return false;}
        FConfigFile Config;Config.Read(File);
        FEOSSDKPlatformConfig Settings;Settings.Name=TEXT("plasticFatigueOnline");
        Config.GetString(TEXT("PlasticFatigue.EOS"),TEXT("ProductId"),Settings.ProductId);
        Config.GetString(TEXT("PlasticFatigue.EOS"),TEXT("SandboxId"),Settings.SandboxId);
        Config.GetString(TEXT("PlasticFatigue.EOS"),TEXT("DeploymentId"),Settings.DeploymentId);
        Config.GetString(TEXT("PlasticFatigue.EOS"),TEXT("ClientId"),Settings.ClientId);
        Config.GetString(TEXT("PlasticFatigue.EOS"),TEXT("ClientSecret"),Settings.ClientSecret);
        if(Settings.ProductId.IsEmpty()||Settings.SandboxId.IsEmpty()||Settings.DeploymentId.IsEmpty()||Settings.ClientId.IsEmpty()||Settings.ClientSecret.IsEmpty())
        {Message=TEXT("Online configuration is incomplete; LAN is still available");return false;}
        Settings.bDisableOverlay=true;Settings.bDisableSocialOverlay=true;Settings.bEnableRTC=false;
        Settings.CacheDirectory=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("EOSCache")));
        IFileManager::Get().MakeDirectory(*Settings.CacheDirectory,true);
        FModuleManager::Get().LoadModule(TEXT("EOSShared"));auto* Manager=IEOSSDKManager::Get();
        if(!Manager||!Manager->IsInitialized()||!Manager->AddPlatformConfig(Settings,true)){Message=TEXT("Online services could not initialize");return false;}
        // Keep separate platform handles per world; the SDK manager ticks/releases them safely.
        Platform=Manager->CreatePlatform(Settings.Name,FName(*FGuid::NewGuid().ToString(EGuidFormats::Digits)));
        if(!Platform){Message=TEXT("Online services could not create a connection");return false;}
        const EOS_HPlatform Handle=*Platform;
        Connect=EOS_Platform_GetConnectInterface(Handle);Lobby=EOS_Platform_GetLobbyInterface(Handle);P2P=EOS_Platform_GetP2PInterface(Handle);
        if(!Connect||!Lobby||!P2P)return false;
        EOS_P2P_SetPacketQueueSizeOptions Queues{};Queues.ApiVersion=EOS_P2P_SETPACKETQUEUESIZE_API_LATEST;
        Queues.IncomingPacketQueueMaxSizeBytes=8*1024*1024;Queues.OutgoingPacketQueueMaxSizeBytes=8*1024*1024;
        if(EOS_P2P_SetPacketQueueSize(P2P,&Queues)!=EOS_EResult::EOS_Success){Message=TEXT("Online packet queue configuration failed");return false;}
        // A dropped chunk invalidates this ordered byte stream. Never continue a
        // match with a potentially truncated frame after the SDK queue fills.
        auto* Full=Callback<EOS_P2P_OnIncomingPacketQueueFullInfo>([this](const auto*){Fail(TEXT("Online receive queue overflow; start a new match"));});
        EOS_P2P_AddNotifyIncomingPacketQueueFullOptions FullOptions{};FullOptions.ApiVersion=EOS_P2P_ADDNOTIFYINCOMINGPACKETQUEUEFULL_API_LATEST;
        QueueNotify=EOS_P2P_AddNotifyIncomingPacketQueueFull(P2P,&FullOptions,Full,Full->GetCallbackPtr());
        if(QueueNotify==EOS_INVALID_NOTIFICATIONID){Message=TEXT("Online queue monitoring failed");return false;}
        EOS_P2P_SetRelayControlOptions Relay{};Relay.ApiVersion=EOS_P2P_SETRELAYCONTROL_API_LATEST;Relay.RelayControl=FParse::Param(FCommandLine::Get(),TEXT("EOSForceRelay"))?EOS_ERelayControl::EOS_RC_ForceRelays:EOS_ERelayControl::EOS_RC_AllowRelays;
        if(EOS_P2P_SetRelayControl(P2P,&Relay)!=EOS_EResult::EOS_Success){Message=TEXT("Online relay configuration failed");return false;}
        auto* C=Callback<EOS_Connect_CreateDeviceIdCallbackInfo>([this](const auto* D)
        {if(D->ResultCode==EOS_EResult::EOS_Success||D->ResultCode==EOS_EResult::EOS_DuplicateNotAllowed)Login();else Fail(TEXT("Online sign-in failed"),D->ResultCode);});
        EOS_Connect_CreateDeviceIdOptions Options{};Options.ApiVersion=EOS_CONNECT_CREATEDEVICEID_API_LATEST;Options.DeviceModel="Windows PC";
        EOS_Connect_CreateDeviceId(Connect,&Options,C,C->GetCallbackPtr());return true;
    }
    void Login()
    {
        if(SigningIn||Closed)return;SigningIn=true;
        EOS_Connect_Credentials Credentials{};Credentials.ApiVersion=EOS_CONNECT_CREDENTIALS_API_LATEST;Credentials.Type=EOS_EExternalCredentialType::EOS_ECT_DEVICEID_ACCESS_TOKEN;
        EOS_Connect_UserLoginInfo Name{};Name.ApiVersion=EOS_CONNECT_USERLOGININFO_API_LATEST;Name.DisplayName="Player";
        EOS_Connect_LoginOptions Options{};Options.ApiVersion=EOS_CONNECT_LOGIN_API_LATEST;Options.Credentials=&Credentials;Options.UserLoginInfo=&Name;
        auto* C=Callback<EOS_Connect_LoginCallbackInfo>([this](const auto* D)
        {
            SigningIn=false;
            if(D->ResultCode==EOS_EResult::EOS_Success){SignedIn(D->LocalUserId);return;}
            if(D->ResultCode!=EOS_EResult::EOS_InvalidUser||User){Fail(TEXT("Online sign-in failed"),D->ResultCode);return;}
            EOS_Connect_CreateUserOptions Create{};Create.ApiVersion=EOS_CONNECT_CREATEUSER_API_LATEST;Create.ContinuanceToken=D->ContinuanceToken;
            auto* Created=Callback<EOS_Connect_CreateUserCallbackInfo>([this](const auto* U)
            {if(U->ResultCode==EOS_EResult::EOS_Success)SignedIn(U->LocalUserId);else Fail(TEXT("Online player registration failed"),U->ResultCode);});
            EOS_Connect_CreateUser(Connect,&Create,Created,Created->GetCallbackPtr());
        });
        EOS_Connect_Login(Connect,&Options,C,C->GetCallbackPtr());
    }
    void SignedIn(EOS_ProductUserId U)
    {
        if(User){if(U!=User)Fail(TEXT("Online player identity changed"));return;}User=U;
        auto* Expire=Callback<EOS_Connect_AuthExpirationCallbackInfo>([this](const auto*){Login();});
        EOS_Connect_AddNotifyAuthExpirationOptions ExpireOptions{};ExpireOptions.ApiVersion=EOS_CONNECT_ADDNOTIFYAUTHEXPIRATION_API_LATEST;
        ExpireNotify=EOS_Connect_AddNotifyAuthExpiration(Connect,&ExpireOptions,Expire,Expire->GetCallbackPtr());
        auto* Member=Callback<EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo>([this](const auto* D)
        {
            if(Code!=UTF8_TO_TCHAR(D->LobbyId))return;
            if(D->CurrentStatus!=EOS_ELobbyMemberStatus::EOS_LMS_JOINED&&D->CurrentStatus!=EOS_ELobbyMemberStatus::EOS_LMS_PROMOTED)Departed.Add(Id(D->TargetUserId));
            if(D->TargetUserId==User&&D->CurrentStatus!=EOS_ELobbyMemberStatus::EOS_LMS_JOINED&&D->CurrentStatus!=EOS_ELobbyMemberStatus::EOS_LMS_PROMOTED){Fail(TEXT("Online match membership ended"));return;}
            RefreshMembers();
        });
        EOS_Lobby_AddNotifyLobbyMemberStatusReceivedOptions MemberOptions{};MemberOptions.ApiVersion=EOS_LOBBY_ADDNOTIFYLOBBYMEMBERSTATUSRECEIVED_API_LATEST;
        MemberNotify=EOS_Lobby_AddNotifyLobbyMemberStatusReceived(Lobby,&MemberOptions,Member,Member->GetCallbackPtr());
        if(Host)
        {
            // Backend bucket IDs are limited to 60 bytes. The full build hash
            // is still checked by the authoritative gameplay handshake.
            Message=TEXT("Creating online match");const auto Bucket=StringCast<UTF8CHAR>(*(TEXT("PF-")+FString(UTF8_TO_TCHAR(FatigueGame::NetworkBuildSha256)).Left(32)));
            EOS_Lobby_CreateLobbyOptions Options{};Options.ApiVersion=EOS_LOBBY_CREATELOBBY_API_LATEST;Options.LocalUserId=User;Options.MaxLobbyMembers=2;
            Options.PermissionLevel=EOS_ELobbyPermissionLevel::EOS_LPL_JOINVIAPRESENCE;Options.bDisableHostMigration=EOS_TRUE;Options.bEnableJoinById=EOS_TRUE;Options.BucketId=reinterpret_cast<const char*>(Bucket.Get());
            auto* C=Callback<EOS_Lobby_CreateLobbyCallbackInfo>([this](const auto* D)
            {if(D->ResultCode==EOS_EResult::EOS_Success)Joined(UTF8_TO_TCHAR(D->LobbyId));else Fail(TEXT("Could not host online match"),D->ResultCode);});
            EOS_Lobby_CreateLobby(Lobby,&Options,C,C->GetCallbackPtr());
        }
        else
        {
            Message=TEXT("Joining online match");const auto LobbyCode=StringCast<UTF8CHAR>(*RequestedCode);
            EOS_Lobby_JoinLobbyByIdOptions Options{};Options.ApiVersion=EOS_LOBBY_JOINLOBBYBYID_API_LATEST;Options.LocalUserId=User;Options.LobbyId=reinterpret_cast<const char*>(LobbyCode.Get());
            auto* C=Callback<EOS_Lobby_JoinLobbyByIdCallbackInfo>([this](const auto* D)
            {if(D->ResultCode==EOS_EResult::EOS_Success)Joined(UTF8_TO_TCHAR(D->LobbyId));else Fail(TEXT("Could not join online match"),D->ResultCode);});
            EOS_Lobby_JoinLobbyById(Lobby,&Options,C,C->GetCallbackPtr());
        }
    }
    void RefreshMembers()
    {
        if(Code.IsEmpty()||!User||Closed)return;const auto LobbyCode=StringCast<UTF8CHAR>(*Code);
        EOS_Lobby_CopyLobbyDetailsHandleOptions Copy{};Copy.ApiVersion=EOS_LOBBY_COPYLOBBYDETAILSHANDLE_API_LATEST;Copy.LocalUserId=User;Copy.LobbyId=reinterpret_cast<const char*>(LobbyCode.Get());
        EOS_HLobbyDetails Details=nullptr;const auto Result=EOS_Lobby_CopyLobbyDetailsHandle(Lobby,&Copy,&Details);
        if(Result!=EOS_EResult::EOS_Success){Fail(TEXT("Online match membership unavailable"),Result);return;}
        if(!SmokeCapacity && FParse::Param(FCommandLine::Get(),TEXT("EOSConnectionSmoke")))
        {
            EOS_LobbyDetails_CopyInfoOptions Read{};Read.ApiVersion=EOS_LOBBYDETAILS_COPYINFO_API_LATEST;
            EOS_LobbyDetails_Info* Info=nullptr;
            if(EOS_LobbyDetails_CopyInfo(Details,&Read,&Info)==EOS_EResult::EOS_Success)
            {
                SmokeCapacity=Info->MaxMembers;SmokeFreeSeats=Info->AvailableSlots;
                SmokeJoinByCode=Info->bAllowJoinById==EOS_TRUE;
                EOS_LobbyDetails_Info_Release(Info);
            }
        }
        EOS_LobbyDetails_GetLobbyOwnerOptions OwnerOptions{};OwnerOptions.ApiVersion=EOS_LOBBYDETAILS_GETLOBBYOWNER_API_LATEST;
        const auto CurrentOwner=EOS_LobbyDetails_GetLobbyOwner(Details,&OwnerOptions);
        if(Owner&&Owner!=CurrentOwner){EOS_LobbyDetails_Release(Details);Fail(TEXT("Online host left the match"));return;}Owner=CurrentOwner;
        Members.Empty();EOS_LobbyDetails_GetMemberCountOptions Count{};Count.ApiVersion=EOS_LOBBYDETAILS_GETMEMBERCOUNT_API_LATEST;
        const auto N=EOS_LobbyDetails_GetMemberCount(Details,&Count);
        for(uint32_t I=0;I<N&&I<2;++I){EOS_LobbyDetails_GetMemberByIndexOptions At{};At.ApiVersion=EOS_LOBBYDETAILS_GETMEMBERBYINDEX_API_LATEST;At.MemberIndex=I;const auto Member=EOS_LobbyDetails_GetMemberByIndex(Details,&At);if(Member&&Member!=User&&!Departed.Contains(Id(Member)))Members.Add(Id(Member));}
        EOS_LobbyDetails_Release(Details);
        if((Host&&Owner!=User)||(!Host&&Owner==User))Fail(TEXT("Online match role is invalid"));
        if(!Host&&Owner&&Departed.Contains(Id(Owner)))Fail(TEXT("Online host disconnected"));
    }
    void Joined(const FString& LobbyCode)
    {
        Code=LobbyCode;Socket.ApiVersion=EOS_P2P_SOCKETID_API_LATEST;
        // Separate P2P socket per lobby. Only authenticated lobby members are accepted.
        const FTCHARToUTF8 CodeBytes(*Code);const auto* Begin=reinterpret_cast<const uint8_t*>(CodeBytes.Get());
        const auto Digest=FatigueGame::StateHash(std::vector<uint8_t>(Begin,Begin+CodeBytes.Length()));
        const auto SocketName=StringCast<UTF8CHAR>(*FString::Printf(TEXT("PF%016llx"),static_cast<unsigned long long>(Digest)));
        FCStringAnsi::Strncpy(Socket.SocketName,reinterpret_cast<const char*>(SocketName.Get()),EOS_P2P_SOCKETID_SOCKETNAME_SIZE);
        RefreshMembers();if(Broken)return;if(!Owner){Fail(TEXT("Online match owner is unavailable"));return;}
        auto* Request=Callback<EOS_P2P_OnIncomingConnectionRequestInfo>([this](const auto* D)
        {
            RefreshMembers();if(Broken||!D->SocketId||FCStringAnsi::Strcmp(D->SocketId->SocketName,Socket.SocketName)||!Members.Contains(Id(D->RemoteUserId)))return;
            EOS_P2P_AcceptConnectionOptions Accept{};Accept.ApiVersion=EOS_P2P_ACCEPTCONNECTION_API_LATEST;Accept.LocalUserId=User;Accept.RemoteUserId=D->RemoteUserId;Accept.SocketId=&Socket;
            EOS_P2P_AcceptConnection(P2P,&Accept);
        });
        EOS_P2P_AddNotifyPeerConnectionRequestOptions RequestOptions{};RequestOptions.ApiVersion=EOS_P2P_ADDNOTIFYPEERCONNECTIONREQUEST_API_LATEST;RequestOptions.LocalUserId=User;RequestOptions.SocketId=&Socket;
        RequestNotify=EOS_P2P_AddNotifyPeerConnectionRequest(P2P,&RequestOptions,Request,Request->GetCallbackPtr());
        auto* Close=Callback<EOS_P2P_OnRemoteConnectionClosedInfo>([this](const auto* D)
        {if(D->SocketId&&!FCStringAnsi::Strcmp(D->SocketId->SocketName,Socket.SocketName)){Departed.Add(Id(D->RemoteUserId));if(!Host&&D->RemoteUserId==Owner)Fail(TEXT("Disconnected from online host"));}});
        EOS_P2P_AddNotifyPeerConnectionClosedOptions CloseOptions{};CloseOptions.ApiVersion=EOS_P2P_ADDNOTIFYPEERCONNECTIONCLOSED_API_LATEST;CloseOptions.LocalUserId=User;CloseOptions.SocketId=&Socket;
        ClosedNotify=EOS_P2P_AddNotifyPeerConnectionClosed(P2P,&CloseOptions,Close,Close->GetCallbackPtr());
        Online=true;Message=Host?TEXT("Online match ready; share the join code"):TEXT("Connected to online match");
    }
    void Tick(float Delta)
    {
        if(!SmokeFinished&&FParse::Param(FCommandLine::Get(),TEXT("EOSConnectionSmoke"))&&(Online||Broken||Age>65))
        {
            SmokeFinished=true;
            EOS_P2P_GetRelayControlOptions Read{};Read.ApiVersion=EOS_P2P_GETRELAYCONTROL_API_LATEST;
            EOS_ERelayControl Relay{};
            const bool ForcedRelay=P2P && EOS_P2P_GetRelayControl(P2P,&Read,&Relay)==EOS_EResult::EOS_Success && Relay==EOS_ERelayControl::EOS_RC_ForceRelays;
            const bool Passed=Online&&!Broken&&User&&Owner&&!Code.IsEmpty()&&SmokeCapacity==2&&SmokeJoinByCode&&ForcedRelay&&(!Host||SmokeFreeSeats==1);
            const FString Report=FString::Printf(TEXT("{\"passed\":%s,\"signed_in\":%s,\"lobby_ready\":%s,\"host\":%s,\"max_players\":%u,\"free_seats\":%u,\"join_by_code\":%s,\"forced_relay\":%s,\"peer_gameplay_tested\":false}"),Passed?TEXT("true"):TEXT("false"),User?TEXT("true"):TEXT("false"),Online?TEXT("true"):TEXT("false"),Host?TEXT("true"):TEXT("false"),SmokeCapacity,SmokeFreeSeats,SmokeJoinByCode?TEXT("true"):TEXT("false"),ForcedRelay?TEXT("true"):TEXT("false"));
            FString Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("eos-connection.json"));FParse::Value(FCommandLine::Get(),TEXT("EOSReport="),Path);
            const bool Saved=FFileHelper::SaveStringToFile(Report,*Path);
            UE_LOG(LogTemp,Display,TEXT("EOSConnectionSmoke %s: %s"),Passed?TEXT("PASS"):TEXT("FAIL"),*Message);
            FPlatformMisc::RequestExitWithStatus(false,Passed&&Saved?0:1);return;
        }
        Age+=FMath::Max(0.f,Delta);if(Closed||Broken)return;
        if(!Online){if(Age>60)Fail(TEXT("Online connection timed out"));return;}
        if(Age>=MemberAfter){MemberAfter=Age+1;RefreshMembers();}
        const uint8_t Channel=1;EOS_P2P_ReceivePacketOptions Options{};Options.ApiVersion=EOS_P2P_RECEIVEPACKET_API_LATEST;Options.LocalUserId=User;Options.MaxDataSizeBytes=EOS_P2P_MAX_PACKET_SIZE;Options.RequestedChannel=&Channel;
        for(int I=0;I<256;++I)
        {
            uint8_t Buffer[EOS_P2P_MAX_PACKET_SIZE]{};EOS_ProductUserId Remote=nullptr;EOS_P2P_SocketId ReceivedSocket{};ReceivedSocket.ApiVersion=EOS_P2P_SOCKETID_API_LATEST;uint8_t ReceivedChannel=0;uint32_t Count=0;
            const auto R=EOS_P2P_ReceivePacket(P2P,&Options,&Remote,&ReceivedSocket,&ReceivedChannel,Buffer,&Count);
            if(R==EOS_EResult::EOS_NotFound)break;if(R!=EOS_EResult::EOS_Success){Fail(TEXT("Online receive failed"),R);break;}
            const FString Peer=Id(Remote);if(ReceivedChannel!=Channel||FCStringAnsi::Strcmp(ReceivedSocket.SocketName,Socket.SocketName)||!Members.Contains(Peer)||Departed.Contains(Peer)||(!Host&&Remote!=Owner))continue;
            auto& Bytes=Incoming.FindOrAdd(Peer);
            if(Count>EOS_P2P_MAX_PACKET_SIZE||Bytes.size()+Count>FatigueGame::Wire::MaxPayload+FatigueGame::Wire::HeaderSize+262144){Departed.Add(Peer);continue;}
            Bytes.insert(Bytes.end(),Buffer,Buffer+Count);
        }
    }
    void Shutdown()
    {
        if(Closed)return;Closed=true;
        if(P2P&&User){EOS_P2P_CloseConnectionsOptions O{};O.ApiVersion=EOS_P2P_CLOSECONNECTIONS_API_LATEST;O.LocalUserId=User;O.SocketId=&Socket;EOS_P2P_CloseConnections(P2P,&O);}
        if(P2P&&RequestNotify!=EOS_INVALID_NOTIFICATIONID)EOS_P2P_RemoveNotifyPeerConnectionRequest(P2P,RequestNotify);
        if(P2P&&ClosedNotify!=EOS_INVALID_NOTIFICATIONID)EOS_P2P_RemoveNotifyPeerConnectionClosed(P2P,ClosedNotify);
        if(P2P&&QueueNotify!=EOS_INVALID_NOTIFICATIONID)EOS_P2P_RemoveNotifyIncomingPacketQueueFull(P2P,QueueNotify);
        if(Lobby&&MemberNotify!=EOS_INVALID_NOTIFICATIONID)EOS_Lobby_RemoveNotifyLobbyMemberStatusReceived(Lobby,MemberNotify);
        if(Connect&&ExpireNotify!=EOS_INVALID_NOTIFICATIONID)EOS_Connect_RemoveNotifyAuthExpiration(Connect,ExpireNotify);
        if(Lobby&&User&&!Code.IsEmpty())
        {
            const auto LobbyCode=StringCast<UTF8CHAR>(*Code);
            EOS_Lobby_LeaveLobbyOptions O{};O.ApiVersion=EOS_LOBBY_LEAVELOBBY_API_LATEST;O.LocalUserId=User;O.LobbyId=reinterpret_cast<const char*>(LobbyCode.Get());
            EOS_Lobby_LeaveLobby(Lobby,&O,nullptr,[](const EOS_Lobby_LeaveLobbyCallbackInfo*){});
        }
        Platform.Reset();
    }
};

FEOSMatchService::FEOSMatchService():Impl(MakeShared<FImpl>()){}
FEOSMatchService::~FEOSMatchService(){Impl->Shutdown();}
bool FEOSMatchService::Start(bool Host,const FString& Code){return Impl->Start(Host,Code);}
void FEOSMatchService::Tick(float Delta){Impl->Tick(Delta);}
bool FEOSMatchService::Ready()const{return Impl->Online&&!Impl->Broken;}
bool FEOSMatchService::Failed()const{return Impl->Broken;}
bool FEOSMatchService::IsHost()const{return Impl->Host;}
FString FEOSMatchService::Status()const{return Impl->Message;}
FString FEOSMatchService::JoinCode()const{return Impl->Code.IsEmpty()?FString():TEXT("EOS:")+Impl->Code;}
FString FEOSMatchService::HostId()const{return FImpl::Id(Impl->Owner);}
TArray<FString> FEOSMatchService::Peers()const{return Impl->Members;}
bool FEOSMatchService::PeerClosed(const FString& Peer)const{return Impl->Departed.Contains(Peer)||(!Impl->Members.Contains(Peer)&&Ready());}
void FEOSMatchService::ClosePeer(const FString& Peer)
{
    Impl->Departed.Add(Peer);Impl->Incoming.Remove(Peer);if(!Impl->P2P||!Impl->User)return;
    const auto Remote=StringCast<UTF8CHAR>(*Peer);EOS_P2P_CloseConnectionOptions O{};O.ApiVersion=EOS_P2P_CLOSECONNECTION_API_LATEST;O.LocalUserId=Impl->User;O.RemoteUserId=EOS_ProductUserId_FromString(reinterpret_cast<const char*>(Remote.Get()));O.SocketId=&Impl->Socket;EOS_P2P_CloseConnection(Impl->P2P,&O);
}
bool FEOSMatchService::Read(const FString& Peer,std::vector<uint8_t>& Bytes)
{auto* B=Impl->Incoming.Find(Peer);if(!B||B->empty())return false;Bytes=std::move(*B);Impl->Incoming.Remove(Peer);return true;}
int FEOSMatchService::Send(const FString& Peer,const uint8_t* Data,int Count)
{
    if(!Ready()||PeerClosed(Peer)||Count<=0)return 0;const auto Remote=StringCast<UTF8CHAR>(*Peer);
    EOS_P2P_SendPacketOptions O{};O.ApiVersion=EOS_P2P_SENDPACKET_API_LATEST;O.LocalUserId=Impl->User;O.RemoteUserId=EOS_ProductUserId_FromString(reinterpret_cast<const char*>(Remote.Get()));O.SocketId=&Impl->Socket;O.Channel=1;
    O.Data=Data;O.DataLengthBytes=FMath::Min(Count,int(EOS_P2P_MAX_PACKET_SIZE));O.Reliability=EOS_EPacketReliability::EOS_PR_ReliableOrdered;O.bAllowDelayedDelivery=EOS_TRUE;
    return EOS_P2P_SendPacket(Impl->P2P,&O)==EOS_EResult::EOS_Success?int(O.DataLengthBytes):0;
}
