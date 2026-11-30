#pragma once

/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ListenerBase.h"
#include <mutex>
#include <string>
#include <vector>
#include <wx/wx.h>

class wxSocketEvent;
class wxDatagramSocket;

class ListenerE131 : public ListenerBase
{
    // _socket is created, used and deleted on the listener thread only
    wxDatagramSocket* _socket;
    // Universes are added on the main thread; the listener thread subscribes them on its own socket.
    std::mutex _multicastLock;
    std::vector<uint16_t> _multicastUniverses;
    std::vector<uint16_t> _pendingSubscribe;

    bool IsValidHeader(uint8_t* buffer);
    void Subscribe(uint16_t universe);
    void DeleteSocket();

	public:
        ListenerE131(ListenerManager* _listenerManager, const std::string& localIP);
		virtual ~ListenerE131() {}
		virtual void Start() override;
        virtual void Stop() override;
        virtual std::string GetType() const override { return "E131"; }
        virtual void StartProcess(const std::string& localIP) override;
        virtual void StopProcess() override;
        virtual void Poll() override;
        void AddMulticast(uint16_t universe);
};
