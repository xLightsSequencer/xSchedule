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

#include <wx/notebook.h>
#include <wx/wx.h>
#include <list>
#include <string>
#include <vector>
#include <cstdint>

class wxXmlNode;
class AudioManager;
class ScheduleOptions;

class PlayListItem {
protected:
#pragma region Member Variables
    wxUint32 _id;
    std::string _type;
    int _lastSavedChangeCount;
    int _changeCount;
    std::string _name;
    size_t _frames;
    int _msPerFrame;
    size_t _delay;
    size_t _priority;
    int _volume;
    int _currentFrame;
    long _stepLengthMS = 0;
    bool _restOfStep; // while not used in every item it could be common
#pragma endregion Member Variables

    void Save(wxXmlNode* node);
    void Copy(PlayListItem* to, const bool isClone) const;
    bool IsInSlaveMode() const;
    bool IsSuppressAudioOnSlaves() const;
    // unescape: turn \n, \t and \\ typed in s into newline, tab and backslash (not wanted in paths or command lines).
    // forCommandLine: strip characters a shell or cmd.exe treats specially from substituted names and mp3 tags,
    // which come from files rather than from the user.
    std::string ReplaceTags(const std::string s, bool unescape = true, bool forCommandLine = false) const;

public:
    static std::string GetTagHint();
    // Turns \xAA (or \xA) into the byte 0xAA and \\ into a backslash; any other backslash is dropped.
    static std::vector<uint8_t> DecodeEscapedData(const std::string& s);

#pragma region Constructors and Destructors
    PlayListItem(wxXmlNode* node);
    PlayListItem();
    virtual ~PlayListItem(){};
    PlayListItem* Clone() const;
    virtual PlayListItem* Copy(const bool isClone) const = 0;
#pragma endregion Constructors and Destructors

#pragma region Getters and Setters
    std::string GetType() const {
        return _type;
    }
    bool GetRestOfStep() const {
        return _restOfStep;
    }
    void SetRestOfStep(bool restOfStep) {
        if (_restOfStep != restOfStep) {
            _restOfStep = restOfStep;
            _changeCount++;
        }
    }
    virtual bool HasIP() const {
        return false;
    }
    wxUint32 GetId() const {
        return _id;
    }
    virtual size_t GetDurationMS() const {
        if (_restOfStep)
            return _stepLengthMS > (long)_delay ? _stepLengthMS - _delay : 0;
        else
            return _delay;
    }
    virtual size_t GetDurationMS(size_t frameMS) const {
        return GetDurationMS();
    }
    bool IsDirty() const {
        return _lastSavedChangeCount != _changeCount;
    }
    void ClearDirty() {
        _lastSavedChangeCount = _changeCount;
    }
    void SetDirty() {
        _changeCount++;
    }
    std::string GetName() const;
    std::string GetRawName() const {
        return _name;
    }
    virtual std::string GetNameNoTime() const;
    void SetName(const std::string& name) {
        if (_name != name) {
            _name = name;
            _changeCount++;
        }
    }
    virtual long GetLength() {
        return _frames;
    }
    long GetDelay() const {
        return _delay;
    }
    int GetCurrentFrame() const {
        return _currentFrame;
    }
    void SetDelay(long delay) {
        if (_delay != (size_t)delay) {
            _delay = delay;
            _changeCount++;
        }
    }
    int GetVolume() const {
        return _volume;
    }
    void SetVolume(int volume) {
        if (_volume != volume) {
            _volume = volume;
            _changeCount++;
        }
    }
    virtual bool ControlsTiming() const {
        return false;
    }
    virtual size_t GetPositionMS() const {
        return 0;
    }
    virtual size_t GetFrameMS() const {
        return 50;
    }
    size_t GetPriority() const {
        return _priority;
    }
    void SetPriority(size_t priority) {
        if (_priority != priority) {
            _priority = priority;
            _changeCount++;
        }
    }
    virtual bool Done() const {
        return false;
    }
    // while an item is busy (e.g. waiting for a process it launched) its step keeps running past its length
    virtual bool IsBusy() const {
        return false;
    }
    virtual void Frame(uint8_t* buffer, size_t size, size_t ms, size_t framems, bool outputframe) = 0;
    virtual std::string GetSyncItemFSEQ() const {
        return "";
    }
    virtual std::string GetSyncItemMedia() {
        return "";
    }
    virtual std::string GetTitle() const = 0;
    virtual std::list<std::string> GetMissingFiles() {
        return std::list<std::string>();
    }
    virtual long GetFSEQChannels() const {
        return 0;
    }
    void SetStepLength(long stepLengthMS) {
        _stepLengthMS = stepLengthMS;
    }
    virtual bool SetPosition(size_t frame, size_t ms);
    ScheduleOptions* GetOptions() const;
    std::string GetLocalIP() const;
#pragma endregion Getters and Setters

    virtual wxXmlNode* Save() = 0;
    virtual void Load(wxXmlNode* node);

#pragma region Playing
    virtual void Start(long stepLengthMS) {
        _stepLengthMS = stepLengthMS;
    }
    virtual void Stop() {
    }
    // the step starts again from its beginning while it plays: an item that does something once does it again
    virtual void Restart() {
    }
    virtual void Pause(bool pause) {
    }
    // starts decoding the audio this item will play on a background thread, so starting it later doesn't stall output
    virtual void PreloadAudio() {
    }
    // lets go of audio loaded by PreloadAudio() that isn't needed after all; an item with fast start audio keeps it
    virtual void DiscardPreload() {
    }
    virtual void Suspend(bool suspend) {
    }
    virtual bool Advance(int seconds) {
        return false;
    }
#pragma endregion Playing

#pragma region UI
    // returns nullptr if cancelled
    virtual void Configure(wxNotebook* notebook) = 0;
#pragma endregion UI
};
