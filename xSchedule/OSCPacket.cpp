/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "OSCPacket.h"
#include "RemoteSync.h"
#include "ScheduleOptions.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../xlights/src-core/outputs/IPOutput.h"
#include "../xlights/src-core/utils/ip_utils.h"
#include <log.h>
#include <wx/sckaddr.h>
#include <wx/socket.h>
#include <chrono>

std::string OSCPacket::GetTypeChar(OSCTYPE type) {
    switch (type) {
    case OSCTYPE::OSCINT:
        return "i";
    case OSCTYPE::OSCFLOAT:
        return "f";
    case OSCTYPE::OSCSTRING:
        return "s";
    default:
        break;
    }

    return "i";
}

// Reads 4 big endian bytes
static uint32_t ReadBE32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

// A time from 0 up as an int, also when it is too large for one
static int ToMS(double ms) {
    return ms >= RemoteSync::MAX_POSITION_MS ? RemoteSync::MAX_POSITION_MS : (int)ms;
}

std::string OSCPacket::GetP(int p) const {
    // Layout: path (NUL padded to 4), type tags ",ifs" (NUL padded to 4), then the arguments. Everything is read
    // within _buffsize: a received packet may be truncated or malformed.
    if (_buffer == nullptr || p < 1) return "";

    int pathsize = roundTo4(_path.size() + 1);
    if (pathsize >= _buffsize) return "";
    if (_buffer[pathsize] != ',') return "";

    size_t tagRoom = _buffsize - pathsize;
    size_t tagLen = strnlen((const char*)&_buffer[pathsize], tagRoom);
    if (tagLen == tagRoom) return ""; // type tags not terminated

    int parmcount = (int)tagLen - 1;
    if (parmcount < p) return "";

    size_t pos = pathsize + roundTo4(tagLen + 1);

    for (int i = 0; i < p; i++) {
        char type = (char)_buffer[pathsize + 1 + i];

        switch (type) {
        case 'i':
        case 'f': {
            if (pos + 4 > (size_t)_buffsize) return "";
            if (i == p - 1) {
                uint32_t v = ReadBE32(&_buffer[pos]);
                if (type == 'i') {
                    int32_t ii;
                    memcpy(&ii, &v, sizeof(ii));
                    return wxString::Format("%d", ii).ToStdString();
                }
                float f;
                memcpy(&f, &v, sizeof(f));
                return wxString::Format("%f", f).ToStdString();
            }
            pos += 4;
        } break;
        case 's': {
            if (pos >= (size_t)_buffsize) return "";
            size_t room = _buffsize - pos;
            size_t len = strnlen((const char*)&_buffer[pos], room);
            if (len == room) return ""; // string not terminated
            if (i == p - 1) {
                return std::string((const char*)&_buffer[pos], len);
            }
            pos += roundTo4(len + 1); // the terminator is part of the padded string
        } break;
        default:
            // an argument type we can't size, so the arguments after it can't be found
            return "";
        }
    }

    return "";
}

OSCPacket::OSCPacket(const std::string& path) {
    _isSync = false;
    _isOk = false;
    _path = path;
    _stepName = "";
    _timingName = "";
    _ms = 0;
    _progress = -2;
    _buffsize = roundTo4(path.size() + 1);
    _buffer = (uint8_t*)malloc(_buffsize);
    memset(_buffer, 0x00, _buffsize);
    strcpy((char*)_buffer, path.c_str());
    _isOk = IsPathValid(path);
}

OSCPacket::OSCPacket(const std::string& path, int32_t value) {
    _isOk = false;
    _path = path;
    _stepName = "";
    _timingName = "";
    _ms = 0;
    _progress = -2;
    _buffsize = roundTo4(path.size() + 1);
    _buffer = (uint8_t*)malloc(_buffsize);
    memset(_buffer, 0x00, _buffsize);
    strcpy((char*)_buffer, path.c_str());
    AddParameter(OSCTYPE::OSCINT, wxString::Format("%d", value).ToStdString());
    _isOk = IsPathValid(path);
}

OSCPacket::OSCPacket(const std::string& path, float value) {
    _isOk = false;
    _path = path;
    _stepName = "";
    _timingName = "";
    _ms = 0;
    _progress = -2;
    _buffsize = roundTo4(path.size() + 1);
    _buffer = (uint8_t*)malloc(_buffsize);
    memset(_buffer, 0x00, _buffsize);
    strcpy((char*)_buffer, path.c_str());
    AddParameter(OSCTYPE::OSCFLOAT, wxString::Format("%f", value).ToStdString());
    _isOk = IsPathValid(path);
    _isSync = false;
}

OSCPacket::OSCPacket(uint8_t* buffer, int buffsize, const OSCOptions* options) {
    _isOk = false;
    _isSync = false;
    _stepName = "";
    _timingName = "";
    _ms = 0;
    _progress = -2;
    if (buffer == nullptr || buffsize <= 0)
        return;
    _buffsize = roundTo4(buffsize);
    _buffer = (uint8_t*)malloc(_buffsize);
    if (_buffer == nullptr) {
        _buffsize = 0;
        return;
    }
    memset(_buffer, 0x00, _buffsize);
    memcpy(_buffer, buffer, buffsize);
    // the path must be terminated within the packet
    size_t pathLen = strnlen((const char*)buffer, buffsize);
    if (pathLen == (size_t)buffsize)
        return;
    std::string path((const char*)buffer, pathLen);
    _path = path;

    if (pathLen >= 10 && path.substr(0, 10) == "/Timecode/") {
        // the rest of the path is the name, which may have slashes of its own: the master sends names as they are
        if (options->GetRemotePath() == "/Timecode/%STEPNAME%") {
            _stepName = path.substr(10);
        } else {
            _timingName = path.substr(10);
        }

        // without a number that the options can use there is no position to go to, and it is no sync
        const bool isFloat = IsDecimal(options->IsTime(), options->GetTimeCode(), options->GetFrameCode());
        const size_t tags = roundTo4(path.size() + 1);
        if (tags >= (size_t)buffsize || buffer[tags] != ',')
            return;
        const size_t tagLen = strnlen((const char*)&buffer[tags], buffsize - tags);
        const size_t number = tags + roundTo4(tagLen + 1); // the first argument, behind all the type tags
        const char type = tagLen > 1 ? (char)buffer[tags + 1] : 0;
        if ((type != 'i' && type != 'f') || number + 4 > (size_t)buffsize)
            return;
        if (type != (isFloat ? 'f' : 'i')) {
            _isWrongKindOfNumber = true;
            return;
        }

        // -1 is a stop in every format
        bool stop = false;
        int32_t i = 0;
        float f = 0;
        const uint32_t value = ReadBE32(&buffer[number]);
        if (isFloat) {
            memcpy(&f, &value, sizeof(f));
            stop = f == -1.0f;
            if (!(f >= 0) && !stop) // or not a number at all
                return;
        } else {
            memcpy(&i, &value, sizeof(i));
            stop = i == -1;
            // -2 and -3 ms are a pause and resume, as they are for the other listeners
            const bool isMS = options->IsTime() && options->GetTimeCode() == OSCTIME::TIME_MILLISECONDS;
            if (i < 0 && !stop && !(isMS && RemoteSync::IsCode(i)))
                return;
        }
        _isSync = true;

        if (stop) {
            _ms = -1;
        } else if (options->IsTime()) {
            switch (options->GetTimeCode()) {
            case OSCTIME::TIME_SECONDS:
                _ms = ToMS(f * 1000);
                break;
            case OSCTIME::TIME_MILLISECONDS:
                _ms = i;
                break;
            }
        } else {
            switch (options->GetFrameCode()) {
            case OSCFRAME::FRAME_DEFAULT:
                _frame = i;
                break;
            case OSCFRAME::FRAME_24:
                _ms = ToMS(i * 1000.0 / 24);
                break;
            case OSCFRAME::FRAME_25:
                _ms = ToMS(i * 1000.0 / 25);
                break;
            case OSCFRAME::FRAME_2997:
                _ms = ToMS((float)i * 1000.0 / 29.97);
                break;
            case OSCFRAME::FRAME_30:
                _ms = ToMS(i * 1000.0 / 30);
                break;
            case OSCFRAME::FRAME_60:
                _ms = ToMS(i * 1000.0 / 60);
                break;
            case OSCFRAME::FRAME_PROGRESS:
                _progress = f;
                break;
            }
        }
    } else if (path.substr(0, 1) == "/") {
        _isOk = true;
    }
}

void OSCPacket::AddParameter(OSCTYPE type, const std::string value) {
    if (type == OSCTYPE::OSCNONE)
        return;

    int pathsize = roundTo4(_path.size() + 1);
    int parmcount = 0;
    int currentParmSize = 0;
    int newParmSize = roundTo4(2);

    if (pathsize != _buffsize) {
        parmcount = strlen((char*)&_buffer[pathsize]) - 1;
        currentParmSize = roundTo4(parmcount + 2);
        newParmSize = roundTo4(parmcount + 2 + 1);
    }

    uint8_t* old_buffer = _buffer;
    int old_buffsize = _buffsize;

    if (newParmSize != currentParmSize) {
        // make space for parameter
        _buffsize += 4; // it can only go up by 4 adding one parameter
        _buffer = (uint8_t*)malloc(_buffsize);
        memset(_buffer, 0x00, _buffsize);
        if (old_buffsize != 0) {
            memcpy(_buffer, old_buffer, pathsize + currentParmSize);
            memcpy(&_buffer[pathsize + newParmSize], &old_buffer[pathsize + currentParmSize], old_buffsize - pathsize - currentParmSize);
        }

        if (parmcount == 0) {
            strcpy((char*)&_buffer[pathsize], ",");
        }
        free(old_buffer);
    }
    strncat((char*)&_buffer[pathsize], GetTypeChar(type).c_str(), 1);

    switch (type) {
    case OSCTYPE::OSCINT: {
        uint8_t* obuffer = _buffer;
        int obuffsize = _buffsize;
        _buffsize += 4; // it can only go up by 4 adding one parameter
        _buffer = (uint8_t*)malloc(_buffsize);
        memset(_buffer, 0x00, _buffsize);
        memcpy(_buffer, obuffer, obuffsize);
        free(obuffer);
        int32_t i = wxAtoi(value);
        *(_buffer + _buffsize - sizeof(i)) = *((int8_t*)&i + 3);
        *(_buffer + _buffsize - sizeof(i) + 1) = *((int8_t*)&i + 2);
        *(_buffer + _buffsize - sizeof(i) + 2) = *((int8_t*)&i + 1);
        *(_buffer + _buffsize - sizeof(i) + 3) = *((int8_t*)&i);
    } break;
    case OSCTYPE::OSCFLOAT: {
        uint8_t* obuffer = _buffer;
        int obuffsize = _buffsize;
        _buffsize += 4; // it can only go up by 4 adding one parameter
        _buffer = (uint8_t*)malloc(_buffsize);
        memset(_buffer, 0x00, _buffsize);
        memcpy(_buffer, obuffer, obuffsize);
        free(obuffer);
        float f = wxAtof(value);
        *(_buffer + _buffsize - sizeof(f)) = *((int8_t*)&f + 3);
        *(_buffer + _buffsize - sizeof(f) + 1) = *((int8_t*)&f + 2);
        *(_buffer + _buffsize - sizeof(f) + 2) = *((int8_t*)&f + 1);
        *(_buffer + _buffsize - sizeof(f) + 3) = *((int8_t*)&f);
    } break;
    case OSCTYPE::OSCSTRING: {
        uint8_t* obuffer = _buffer;
        int obuffsize = _buffsize;
        _buffsize += roundTo4(value.size() + 1);
        _buffer = (uint8_t*)malloc(_buffsize);
        memset(_buffer, 0x00, _buffsize);
        memcpy(_buffer, obuffer, obuffsize);
        free(obuffer);
        strcpy((char*)&_buffer[obuffsize], value.c_str());
    } break;
    default:
        break;
    }
}

OSCPacket::~OSCPacket() {
    if (_buffer != nullptr)
        free(_buffer);
}

void OSCPacket::Send(const std::string& ip, int port, const std::string& localIP) {

    if (!ip_utils::IsIPValidOrHostname(ip)) {
        spdlog::warn("OSCPacket send failed due to invalid IP address {}.", (const char*)ip.c_str());
        return;
    } else if (port < 1 || port > 65535) {
        spdlog::warn("OSCPacket send failed due to invalid port {}.", port);
        return;
    } else if (!IsOk()) {
        spdlog::warn("OSCPacket invalid {}.", (const char*)_path.c_str());
        return;
    }

    wxIPV4address localaddr;
    if (localIP == "") {
        localaddr.AnyAddress();
    } else {
        localaddr.Hostname(localIP);
    }

    wxDatagramSocket socket(localaddr, wxSOCKET_NOWAIT | wxSOCKET_BROADCAST);

    if (!socket.IsOk()) {
        spdlog::error("Error opening datagram for OSC send. OK : FALSE");
        return;
    } else if (socket.Error()) {
        spdlog::error("Error opening datagram for OSC send. {} : {}",
                          socket.LastError(),
                          (const char*)DecodeIPError(socket.LastError()).c_str());
        return;
    }

    wxIPV4address remoteAddr;
    // remoteAddr.BroadcastAddress();
    remoteAddr.Hostname(ip);
    remoteAddr.Service(port);

    socket.SendTo(remoteAddr, GetBuffer(), GetBuffSize());

    socket.Close();
}

bool OSCPacket::IsDecimal(bool isTime, OSCTIME time, OSCFRAME frame) {
    return isTime ? time == OSCTIME::TIME_SECONDS : frame == OSCFRAME::FRAME_PROGRESS;
}

bool OSCPacket::IsPathValid(const std::string& path) {
    wxString p(path);
    return p.StartsWith("/") && !p.EndsWith("/");
}

std::string OSCPacket::GetP1() const {
    return GetP(1);
}

std::string OSCPacket::GetP2() const {
    return GetP(2);
}

std::string OSCPacket::GetP3() const {
    return GetP(3);
}
