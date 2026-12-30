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

#include <cstdint>
#include <string>

class OSCOptions;
enum class OSCTIME;
enum class OSCFRAME;

typedef enum {
    OSCNONE,
    OSCINT,
    OSCFLOAT,
    OSCSTRING
} OSCTYPE;

class OSCPacket {
    uint8_t* _buffer = nullptr;
    int _buffsize = 0;
    bool _isSync = false;
    bool _isWrongKindOfNumber = false;
    bool _isOk = false;
    std::string _stepName;
    std::string _timingName;
    int _ms = 0;
    int32_t _frame = -1;
    float _progress = 0;
    std::string _path;

    std::string GetTypeChar(OSCTYPE type);
    std::string GetP(int p) const;

public:
    OSCPacket(const std::string& path);
    OSCPacket(const std::string& path, int32_t value);
    OSCPacket(const std::string& path, float value);
    OSCPacket(uint8_t* buffer, int buffsize, const OSCOptions* options);
    void AddParameter(OSCTYPE type, const std::string value);
    bool IsSync() const {
        return _isSync;
    }
    // timecode with a whole number where the chosen format needs a decimal one, or the other way round
    bool IsWrongKindOfNumber() const {
        return _isWrongKindOfNumber;
    }
    bool IsOk() const {
        return _isOk;
    }
    std::string GetStepName() const {
        return _stepName;
    }
    std::string GetTimingName() const {
        return _timingName;
    }
    // the position, unless the packet gives a frame or a progress
    int GetMS() const {
        return _ms;
    }
    // a frame number at the step's own frame rate, which only the main thread can look up. Negative when there is none.
    int32_t GetFrame() const {
        return _frame;
    }
    // how far through the step, from 0 to 1. Negative when there is none.
    float GetProgress() const {
        return _progress;
    }
    virtual ~OSCPacket();
    uint8_t* GetBuffer() const {
        return _buffer;
    }
    int GetBuffSize() const {
        return _buffsize;
    };
    void Send(const std::string& ip, int port, const std::string& localIP);
    std::string GetPath() const {
        return _path;
    }
    static bool IsPathValid(const std::string& path);
    // whether timecode in this format is a decimal number, rather than a whole one
    static bool IsDecimal(bool isTime, OSCTIME time, OSCFRAME frame);
    std::string GetP1() const;
    std::string GetP2() const;
    std::string GetP3() const;
};
