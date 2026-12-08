// Selected read-only helpers from upstream bluetooth.cpp; repair/rebind code omitted.
#include "sony_head_tracker/windows_prelude.hpp"
#include "sony_head_tracker/bluetooth.hpp"
#include <algorithm>
#include <cstdint>
#include <cwctype>
#include <ranges>
#include <string>
#include <vector>
namespace sony {
namespace {
struct FindDeviceHandle {
    HBLUETOOTH_DEVICE_FIND value{};
    ~FindDeviceHandle(){if(value)BluetoothFindDeviceClose(value);}
};
bool addressFromBthenumId(std::wstring_view id,BLUETOOTH_ADDRESS& address){
    std::wstring text(id);std::ranges::transform(text,text.begin(),[](wchar_t c){return static_cast<wchar_t>(towupper(c));});
    const auto isHex=[](wchar_t c){return (c>=L'0'&&c<=L'9')||(c>=L'A'&&c<=L'F');};
    const auto tryParse=[&](std::size_t pos){
        if(pos+12>text.size())return false;
        for(std::size_t i=0;i<12;++i)if(!isHex(text[pos+i]))return false;
        if(pos+12<text.size()&&isHex(text[pos+12]))return false;
        std::uint64_t value{};for(std::size_t i=0;i<12;++i){const auto c=text[pos+i];value=(value<<4)|static_cast<std::uint64_t>(c<=L'9'?c-L'0':c-L'A'+10);}
        if(!value)return false;address.ullLong=value;return true;
    };
    if(const auto dev=text.find(L"DEV_");dev!=std::wstring::npos&&tryParse(dev+4))return true;
    for(auto pos=text.find(L'&');pos!=std::wstring::npos;pos=text.find(L'&',pos+1))if(tryParse(pos+1))return true;
    return false;
}

// Enumerates paired Classic Bluetooth devices across all local radios.
std::vector<BLUETOOTH_DEVICE_INFO> pairedClassicDevices(){
    std::vector<BLUETOOTH_DEVICE_INFO> result;
    BLUETOOTH_DEVICE_SEARCH_PARAMS search{};search.dwSize=sizeof(search);search.fReturnAuthenticated=TRUE;search.fReturnRemembered=TRUE;search.fReturnConnected=TRUE;
    BLUETOOTH_DEVICE_INFO device{};device.dwSize=sizeof(device);
    FindDeviceHandle find;find.value=BluetoothFindFirstDevice(&search,&device);
    if(!find.value)return result;
    do{result.push_back(device);device={};device.dwSize=sizeof(device);}while(BluetoothFindNextDevice(find.value,&device));
    return result;
}


} // namespace
std::wstring bluetoothNameForHidInstance(std::wstring_view instanceId){
    if(instanceId.empty())return {};
    std::wstring id(instanceId);DEVINST node{};
    if(CM_Locate_DevNodeW(&node,id.data(),CM_LOCATE_DEVNODE_NORMAL)!=CR_SUCCESS)return {};
    BLUETOOTH_ADDRESS address{};bool resolved{};
    for(int depth=0;depth<6&&!resolved;++depth){
        DEVINST parent{};if(CM_Get_Parent(&parent,node,0)!=CR_SUCCESS)break;node=parent;
        wchar_t parentId[MAX_DEVICE_ID_LEN]{};if(CM_Get_Device_IDW(node,parentId,MAX_DEVICE_ID_LEN,0)!=CR_SUCCESS)continue;
        const std::wstring_view text(parentId);
        if(!text.starts_with(L"BTHENUM\\"))continue;
        resolved=addressFromBthenumId(text,address);
    }
    if(!resolved)return {};
    for(const auto& device:pairedClassicDevices())if(device.Address.ullLong==address.ullLong)return device.szName;
    return {};
}


} // namespace sony
