// Explicit, administrator-only recovery for one exact Sony tracker collection.
// Never called by the renderer or installer; records the hardware ID to stdout.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <newdev.h>
#include <cwchar>
#include <cstdio>
#include <string>
#include <vector>
int wmain(int argc,wchar_t **argv) {
    if(argc!=2 || (wcscmp(argv[1],L"--inspect") && wcscmp(argv[1],L"--apply") && wcscmp(argv[1],L"--restore"))) {
        std::fprintf(stderr,"xm5-sensor-recovery --inspect|--apply|--restore\nExplicit inbox driver binding for a single Sony tracker only. Requires administrator for changes.\n");return 2;
    }
    HDEVINFO set=SetupDiGetClassDevsW(nullptr,nullptr,nullptr,DIGCF_PRESENT|DIGCF_ALLCLASSES);
    if(set==INVALID_HANDLE_VALUE)return 3;
    unsigned matches=0,firstIdMatches=0;std::wstring exactId;ULONG selectedProblem=0;
    for(DWORD index=0;;++index) {
        SP_DEVINFO_DATA device{};device.cbSize=sizeof(device);
        if(!SetupDiEnumDeviceInfo(set,index,&device))break;
        DWORD type=0,needed=0;
        SetupDiGetDeviceRegistryPropertyW(set,&device,SPDRP_HARDWAREID,&type,nullptr,0,&needed);
        if(!needed)continue;
        std::vector<BYTE> ids(needed+sizeof(wchar_t));
        if(!SetupDiGetDeviceRegistryPropertyW(set,&device,SPDRP_HARDWAREID,&type,ids.data(),needed,nullptr))continue;
        const wchar_t *list=reinterpret_cast<const wchar_t*>(ids.data());
        bool sony=false,tracker=false;
        for(const wchar_t *id=list;*id;id+=wcslen(id)+1) {
            std::wstring upper(id);for(auto &c:upper)c=static_cast<wchar_t>(towupper(c));
            if(upper.find(L"VID&0002054C_PID&0DF0")!=std::wstring::npos)sony=true;
            if(upper.find(L"UP:0020_U:00E1")!=std::wstring::npos)tracker=true;
        }
        if(!sony || !tracker)continue;
        DEVINST parent;wchar_t parentId[MAX_DEVICE_ID_LEN]{};
        if(CM_Get_Parent(&parent,device.DevInst,0)!=CR_SUCCESS || CM_Get_Device_IDW(parent,parentId,MAX_DEVICE_ID_LEN,0)!=CR_SUCCESS ||
           wcsncmp(parentId,L"BTHENUM\\",8)!=0)continue;
        ++matches;exactId=list;ULONG status=0;CM_Get_DevNode_Status(&status,&selectedProblem,device.DevInst,0);
    }
    if(matches==1)for(DWORD index=0;;++index) {
        SP_DEVINFO_DATA device{};device.cbSize=sizeof(device);if(!SetupDiEnumDeviceInfo(set,index,&device))break;
        DWORD type=0,needed=0;SetupDiGetDeviceRegistryPropertyW(set,&device,SPDRP_HARDWAREID,&type,nullptr,0,&needed);
        if(!needed)continue;std::vector<BYTE> ids(needed+sizeof(wchar_t));
        if(!SetupDiGetDeviceRegistryPropertyW(set,&device,SPDRP_HARDWAREID,&type,ids.data(),needed,nullptr))continue;
        for(const wchar_t *id=reinterpret_cast<const wchar_t*>(ids.data());*id;id+=wcslen(id)+1)
            if(_wcsicmp(id,exactId.c_str())==0){++firstIdMatches;break;}
    }
    SetupDiDestroyDeviceInfoList(set);
    std::printf("Sony tracker collections: %u; exact hardware-ID matches: %u; problem: %lu\n",matches,firstIdMatches,selectedProblem);
    if(matches!=1||firstIdMatches!=1){std::fprintf(stderr,"Ambiguous/missing target; no changes made\n");return 3;}
    if(wcscmp(argv[1],L"--inspect")==0)return 0;
    bool restore=wcscmp(argv[1],L"--restore")==0;
    if(!restore && selectedProblem!=10){std::fprintf(stderr,"Apply requires the observed Code 10 state; no changes made\n");return 3;}
    wchar_t windows[MAX_PATH]{};GetWindowsDirectoryW(windows,MAX_PATH);
    std::wstring inf=std::wstring(windows)+(restore?L"\\INF\\sensorshidclassdriver.inf":L"\\INF\\input.inf");
    BOOL reboot=FALSE;
    std::printf("Changing only the uniquely matched Sony tracker collection to the selected inbox INF.\n");
    if(!UpdateDriverForPlugAndPlayDevicesW(nullptr,exactId.c_str(),inf.c_str(),INSTALLFLAG_FORCE|INSTALLFLAG_NONINTERACTIVE,&reboot)) {
        std::fprintf(stderr,"Inbox binding failed: %lu\n",GetLastError());return 4;
    }
    std::printf("Inbox binding completed; reboot required: %s\n",reboot?"yes":"no");return reboot?3010:0;
}
