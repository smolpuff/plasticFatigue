// Development helper: start the tested host and client on the interactive
// desktop inherited from this launcher. Does not issue any gameplay commands.
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <filesystem>
#include <string>
bool Launch(const std::filesystem::path& Exe,const std::wstring& Args)
{
    auto Command=L"\""+Exe.wstring()+L"\" "+Args;
    STARTUPINFOW Start{};Start.cb=sizeof(Start);Start.dwFlags=STARTF_USESHOWWINDOW;Start.wShowWindow=SW_SHOWNORMAL;
    PROCESS_INFORMATION Child{};
    if(!CreateProcessW(Exe.c_str(),Command.data(),nullptr,nullptr,FALSE,0,nullptr,Exe.parent_path().c_str(),&Start,&Child))return false;
    CloseHandle(Child.hThread);CloseHandle(Child.hProcess);return true;
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int)
{
    wchar_t Path[32768]{};if(!GetModuleFileNameW(nullptr,Path,32768))return 1;
    const auto Root=std::filesystem::path(Path).parent_path().parent_path().parent_path();
    const auto Suffix=std::filesystem::path(L"Windows/PlasticFatigue/Binaries/Win64/PlasticFatigue.exe");
    if(!Launch(Root/L"Builds/Development"/Suffix,L"-MatchListen -MatchPort=28746 -windowed -ExecCmds=\"t.MaxFPS 30\""))return 2;
    WSADATA Data{};if(WSAStartup(MAKEWORD(2,2),&Data))return 3;
    bool Ready=false;
    for(int I=0;I<150&&!Ready;++I)
    {
        const SOCKET Probe=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        sockaddr_in Address{};Address.sin_family=AF_INET;Address.sin_port=htons(28746);Address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        Ready=connect(Probe,reinterpret_cast<sockaddr*>(&Address),sizeof(Address))==0;closesocket(Probe);
        if(!Ready)Sleep(200);
    }
    WSACleanup();if(!Ready)return 4;
    return Launch(Root/L"Builds/CombatHUDCandidate"/Suffix,L"-MatchJoin=127.0.0.1 -MatchPort=28746 -windowed -ExecCmds=\"t.MaxFPS 30\"")?0:5;
}
