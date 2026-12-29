/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ListenerE131.h"
#include <log.h>
#include <wx/socket.h>
#include "../xlights/src-core/outputs/E131Output.h"
#include "ListenerManager.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"

#include <sys/types.h>
#ifdef __WXMSW__
#include <iphlpapi.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <ifaddrs.h>
#include <arpa/inet.h>
#endif

bool ListenerE131::IsValidHeader(uint8_t* buffer)
{
    return
        buffer[0] == 0x00 &&
        buffer[1] == 0x10 &&
        buffer[4] == 'A' &&
        buffer[5] == 'S' &&
        buffer[6] == 'C' &&
        buffer[7] == '-' &&
        buffer[8] == 'E' &&
        buffer[9] == '1' &&
        buffer[10] == '.' &&
        buffer[11] == '1' &&
        buffer[12] == '7';
}

ListenerE131::ListenerE131(ListenerManager* listenerManager, const std::string& localIP) : ListenerBase(listenerManager, localIP)
{
    _socket = nullptr;
}

void ListenerE131::Start()
{
    spdlog::debug("E131 listener starting.");
    _thread = new ListenerThread(this, _localIP);
}

void ListenerE131::Stop()
{
    if (!_stop)
    {
        spdlog::debug("E131 listener stopping.");
        // the socket belongs to the listener thread, which checks for a stop every STOP_CHECK_MS
        if (_thread != nullptr)
        {
            _stop = true;
            _thread->Stop();
            _thread->Delete();
            delete _thread;
            _thread = nullptr;
        }
    }
}

void ListenerE131::StartProcess(const std::string& localIP)
{
    wxIPV4address localaddr;
    if (localIP == "")
    {
        localaddr.AnyAddress();
    }
    else
    {
        localaddr.Hostname(localIP);
    }
    localaddr.Service(E131_PORT);

    // wxSOCKET_BLOCK: the socket belongs to this thread alone. Without it the main thread's event loop watches it too.
    _socket = new wxDatagramSocket(localaddr, wxSOCKET_BLOCK | wxSOCKET_BROADCAST);
    if (_socket == nullptr)
    {
        spdlog::error("Error opening datagram for E131 reception. {}", localaddr.IPAddress().ToStdString());
    }
    else if (!_socket->IsOk())
    {
        spdlog::error("Error opening datagram for E131 reception. {} OK : FALSE", localaddr.IPAddress().ToStdString());
        DeleteSocket();
    }
    else if (_socket->Error())
    {
        spdlog::error("Error opening datagram for E131 reception. {} : {} {}", (int)_socket->LastError(), DecodeIPError(_socket->LastError()), localaddr.IPAddress().ToStdString());
        DeleteSocket();
    }
    else
    {
        _socket->SetTimeout(1);
        _socket->Notify(false);
        spdlog::info("E131 reception datagram opened successfully.");
        _isOk = true;
    }

    std::vector<uint16_t> universes;
    {
        std::lock_guard<std::mutex> lock(_multicastLock);
        universes = _multicastUniverses;
        _pendingSubscribe.clear();
    }
    for (const auto it : universes) {
        Subscribe(it);
    }
}

void ListenerE131::DeleteSocket()
{
    if (_socket != nullptr) {
        _socket->Close();
        delete _socket;
        _socket = nullptr;
    }
}

void ListenerE131::Subscribe(uint16_t universe)
{
    if (_socket == nullptr) return;

    wxString ip = wxString::Format("%d.%d.%d.%d", 239, 255, (universe >> 8) & 0xFF, universe & 0xFF);

#ifdef __WXMSW__
    ULONG ulOutBufLen = sizeof(IP_ADAPTER_INFO);
    PIP_ADAPTER_INFO pAdapterInfo = (IP_ADAPTER_INFO*)malloc(sizeof(IP_ADAPTER_INFO));
    if (pAdapterInfo == nullptr) {
        spdlog::error("ListenerE131::Subscribe Error getting adapter info.");
        return;
    }

    if (GetAdaptersInfo(pAdapterInfo, &ulOutBufLen) == ERROR_BUFFER_OVERFLOW) {
        free(pAdapterInfo);
        pAdapterInfo = (IP_ADAPTER_INFO*)malloc(ulOutBufLen);
        if (pAdapterInfo == nullptr) {
            spdlog::error("ListenerE131::Subscribe Error getting adapter info.");
            return;
        }
    }

    int receiveSock = _socket->GetSocket();
    PIP_ADAPTER_INFO pAdapter = nullptr;
    DWORD dwRetVal = 0;
    struct ip_mreq mreq;
    memset(&mreq, 0, sizeof(mreq));
    mreq.imr_multiaddr.s_addr = inet_addr(ip.c_str());
    //inet_pton(AF_INET, MULTISYNC_MULTICAST_ADDRESS, &mreq.imr_multiaddr.s_addr);

    if ((dwRetVal = GetAdaptersInfo(pAdapterInfo, &ulOutBufLen)) == NO_ERROR) {
        pAdapter = pAdapterInfo;
        while (pAdapter) {

            auto ip = &pAdapter->IpAddressList;
            while (ip != nullptr) {
                auto ipc = wxSplit(ip->IpAddress.String, '.');
                if (ipc.size() == 4 && wxString(ip->IpAddress.String) != "0.0.0.0") {
                    uint8_t* p = (uint8_t*)&mreq.imr_interface.s_addr;
                    for (auto it : ipc) {
                        *p = (uint8_t)wxAtoi(it);
                        p++;
                    }

                    spdlog::debug("ListenerE131::Subscribe Subscribing on adapter {}.", ip->IpAddress.String);

                    if (setsockopt(receiveSock, IPPROTO_IP, IP_ADD_MEMBERSHIP, (const char*)&mreq, sizeof(mreq)) < 0) {
                        spdlog::warn("   Could not setup Multicast Group for interface {}\n", pAdapter->IpAddressList.IpAddress.String);
                    }
                }
                ip = ip->Next;
            }

            pAdapter = pAdapter->Next;
        }
    }

    free(pAdapterInfo);
#else
    struct ip_mreq mreq;
    struct ifaddrs* interfaces, * tmp;
    getifaddrs(&interfaces);
    memset(&mreq, 0, sizeof(mreq));
    mreq.imr_multiaddr.s_addr = inet_addr(ip.c_str());
    tmp = interfaces;
    int receiveSock = _socket->GetSocket();
    //loop through all the interfaces and subscribe to the group
    while (tmp) {
        //struct sockaddr_in *sin = (struct sockaddr_in *)tmp->ifa_addr;
        //strcpy(address, inet_ntoa(sin->sin_addr));
        if (tmp->ifa_addr && tmp->ifa_addr->sa_family == AF_INET) {
            struct sockaddr_in* address = (struct sockaddr_in*)tmp->ifa_addr;
            mreq.imr_interface.s_addr = address->sin_addr.s_addr;
            if (setsockopt(receiveSock, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq)) < 0) {
                spdlog::warn("   ListenerE131::Subscribe Could not setup Multicast Group for interface {}\n", tmp->ifa_name);
            }
        }
        else if (tmp->ifa_addr && tmp->ifa_addr->sa_family == AF_INET6) {
            //FIXME for ipv6 multicast
            //LogDebug(VB_SYNC, "   Inet6 interface %s\n", tmp->ifa_name);
        }
        tmp = tmp->ifa_next;
    }
    freeifaddrs(interfaces);
#endif   

}

void ListenerE131::StopProcess()
{
    if (_socket != nullptr) {
        spdlog::info("E131 Listener closed.");
        DeleteSocket();
    }
    _isOk = false;
}

void ListenerE131::Poll()
{


    if (_socket != nullptr)
    {
        std::vector<uint16_t> pending;
        {
            std::lock_guard<std::mutex> lock(_multicastLock);
            pending.swap(_pendingSubscribe);
        }
        for (const auto it : pending) {
            Subscribe(it);
        }

        unsigned char buffer[2048];
        memset(buffer, 0x00, sizeof(buffer));

        //wxStopWatch sw;
        //logger_base.debug("Trying to read E131 packet.");
        // Read() waits up to a second for a packet, so wait here instead, where a stop is noticed soon
        if (!_socket->WaitForRead(0, STOP_CHECK_MS) || _stop)
            return;
        _socket->Read(&buffer[0], sizeof(buffer));
        if (_stop) return;
        //logger_base.debug(" Read done. %ldms", sw.Time());

        if (_socket->GetLastIOReadSize() != 0)
        {
            // The DMX values start at offset 126 (after the 0x00 start code at 125). The root layer length counts
            // from offset 16 to the end of the packet, so the number of values is length - 110. Never trust it
            // beyond what was actually received.
            long readSize = (long)_socket->GetLastIOReadSize();
            if (readSize > 126 && IsValidHeader(buffer))
            {
                long size = (((buffer[16] << 8) + buffer[17]) & 0x0FFF) - 110;
                size = std::min(size, readSize - 126);
                size = std::min(size, 512L);
                int universe = (buffer[113] << 8) + buffer[114];
                if (size > 0) {
                    _listenerManager->ProcessPacket(GetType(), universe, &buffer[126], size);
                }
            }
        }
    }
}

void ListenerE131::AddMulticast(uint16_t universe)
{
    // Called on the main thread: the listener thread does the subscribing on its socket (see Poll)
    std::lock_guard<std::mutex> lock(_multicastLock);
    if (std::find(begin(_multicastUniverses), end(_multicastUniverses), universe) == end(_multicastUniverses)) {
        _multicastUniverses.push_back(universe);
        _pendingSubscribe.push_back(universe);
    }
}
