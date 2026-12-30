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

#include <algorithm>
#include <cstdlib>
#include <list>
#include <string>
#include <wx/wx.h>
#include <mutex>

#include "../UnknownXmlNodes.h"
#include "StepClock.h"

class OutputManager;
class PlayListItemText;
class wxXmlNode;
class PlayListItem;
class PlayListItemBranch;
class wxWindow;
class AudioManager;
class PlayList;
class ScheduleOptions;

class PlayListStep
{
protected:

#pragma region Member Variables
    mutable int _reentrancyCounter;
    std::list<PlayListItem*> _items;
    int _lastSavedChangeCount;
    int _changeCount;
    std::string _name;
    bool _excludeFromRandom;
    size_t _framecount;
    size_t _currentFrame = 0;
    StepClock _clock; // on steady clock milliseconds (see NowMS() in PlayListStep.cpp)
    wxUint32 _id;
    int _baseTimeCodeTime = -1; // This is stored in seconds
    int _loops = 0;
    bool _everyStep = false;
    bool _everyStepExcludeFirst = false;
    bool _everyStepExcludeLast = false;
    UnknownXmlNodes _unknownItems; // items of a type this version doesn't know: never played, saved as they were
#pragma endregion Member Variables

    std::string FormatTime(size_t timems, bool ms = false) const;
    AudioManager* GetAudioManager(PlayListItem* pli) const;
    void MoveOtherSounds(const PlayListItem* timesource, size_t toleranceMS);

public:

#pragma region Constructors and Destructors
    PlayListStep(OutputManager* outputManager, wxXmlNode* node);
    PlayListStep();
    virtual ~PlayListStep();
    PlayListStep(const PlayListStep& step);
    PlayListStep* Clone() const;
#pragma endregion Constructors and Destructors

    bool operator==(const PlayListStep& rhs) const { return _id == rhs._id; }
    static int GetStepIdFromName(const std::string& step);
    static std::string GetStepNameWithId(int id);
    
#pragma region Getters and Setters
    PlayListItemText* GetTextItem(const std::string& name);
    wxUint32 GetId() const { return _id; }
    PlayListItem* GetTimeSource(size_t& ms) const;
    std::list<PlayListItem*> GetItems();
    size_t GetCurrentFrame() const { return _currentFrame; }
    bool IsDirty();
    void ClearDirty();
    void SetDirty() { ++_changeCount; }
    std::string GetStatus(bool ms = false);
    bool GetExcludeFromRandom() const { return _excludeFromRandom; }
    // the branch item when this is a branch step (one that never plays but picks the step that does), else nullptr
    PlayListItemBranch* GetBranch() const;
    void SetExcludeFromRandom(bool efr) { if (_excludeFromRandom != efr) { _excludeFromRandom = efr; ++_changeCount; } }
    std::string GetStartTime(PlayList* pl);
    std::string GetRemoteStartTime(PlayList* pl);
    std::string GetName(PlayList* pl);
    std::string GetNameNoTime();
    std::string GetRawName() const { return _name; }
    void SetName(const std::string& name) { if (_name != name) { _name = name; ++_changeCount; } }
    void SetBaseTimeCodeTime(int time) {
        if (_baseTimeCodeTime != time) {
            _baseTimeCodeTime = time;
            ++_changeCount;
        }
    }
    int GetBaseTimeCodeTime() const {
        return _baseTimeCodeTime;
    }
    bool IsBaseTimeCodeOverride() const {
        return _baseTimeCodeTime >= 0;
    }
    void Start(int _loops);
    bool IsSimple();
    int GetLoopsLeft() const { return _loops; }
    void DoLoop() { --_loops; }
    bool IsMoreLoops() const { return _loops > 0; }
    void SetLoops(int loops) { _loops = loops; }
    void SetEveryStep(bool everyStep) { if (_everyStep != everyStep) { _everyStep = everyStep; ++_changeCount; } }
    bool GetEveryStep(void) const { return _everyStep; }
    void SetEveryStepExcludeFirst(bool excludeFirst)
    {
        if (_everyStepExcludeFirst != excludeFirst) {
            _everyStepExcludeFirst = excludeFirst;
            ++_changeCount;
        }
    }
    bool GetEveryStepExcludeFirst(void) const
    {
        return _everyStepExcludeFirst;
    }
    void SetEveryStepExcludeLast(bool excludeLast)
    {
        if (_everyStepExcludeLast != excludeLast) {
            _everyStepExcludeLast = excludeLast;
            ++_changeCount;
        }
    }
    bool GetEveryStepExcludeLast(void) const
    {
        return _everyStepExcludeLast;
    }
    bool IsPaused() const
    {
        return _clock.IsPaused();
    }
    void Stop();
    void Suspend(bool suspend);
    void Restart();
    void Pause(bool pause);
    virtual void Advance(int seconds);
    std::string GetFSEQTimeStamp() const;
    std::string GetActiveSyncItemFSEQ() const;
    std::string GetActiveSyncItemMedia() const;
    int GetPlayStepSize() const { return _items.size(); }
    void AddItem(PlayListItem* item);
    // Items with a higher priority come first, the others stay in the order they are in
    template <typename Items>
    static void SortByPriority(Items& items) {
        items.sort([](const auto& a, const auto& b) { return a->GetPriority() > b->GetPriority(); });
    }
    template <typename Items>
    static void InsertByPriority(Items& items, typename Items::value_type item) {
        items.push_back(item);
        SortByPriority(items);
    }
    void RemoveItem(PlayListItem* item);
    bool Frame(uint8_t* buffer, size_t size, bool outputframe);
    size_t GetPosition();
    PlayListItem* GetItem(const std::string item);
    PlayListItem* GetItem(const wxUint32 id);
    size_t GetLengthMS();
    // The length of a step that no item times: that of its longest item, or one frame. An item that fills the rest of
    // the step doesn't count: its duration is the step's length as last worked out, so the step could never get shorter.
    template <typename Items>
    static size_t LongestItem(const Items& items, size_t msPerFrame) {
        size_t len = 0;
        for (const auto& it : items) {
            // duration has to look valid
            if (!it->GetRestOfStep() && it->GetDurationMS() < 999999999) len = std::max(len, it->GetDurationMS());
        }
        if (len == 0) {
            for (const auto& it : items) {
                if (!it->GetRestOfStep()) len = std::max(len, it->GetDurationMS(msPerFrame));
            }
        }
        return len == 0 ? msPerFrame : len;
    }
    // true once frameMS reaches the last frame of a step lengthMS long; a step shorter than one frame is done at
    // once (lengthMS - frameLenMS would wrap around and the step would never end)
    static bool IsLastFrame(size_t frameMS, size_t lengthMS, size_t frameLenMS) {
        return lengthMS <= frameLenMS || frameMS >= lengthMS - frameLenMS;
    }
    // Is a sequence over, seen after a frame was drawn? Without sound the position counts the frames that were drawn, so
    // it is already that of the next one, and the last frame has been drawn once it reaches the end.
    static bool IsSequenceOver(size_t positionMS, size_t lengthMS, size_t frameLenMS, bool hasSound) {
        return hasSound ? IsLastFrame(positionMS, lengthMS, frameLenMS) : positionMS >= lengthMS;
    }
    // where the last frame of a step or item lengthMS long starts. Moving to lengthMS itself would put out an empty frame.
    static size_t LastFrameMS(size_t lengthMS, size_t frameLenMS) {
        if (lengthMS == 0 || frameLenMS == 0) return lengthMS;
        return (lengthMS - 1) / frameLenMS * frameLenMS;
    }
    // what is left at positionMS; none once a step held open (by a process it waits for, say) runs past its length
    static size_t GetTimeLeft(size_t lengthMS, size_t positionMS) {
        return positionMS >= lengthMS ? 0 : lengthMS - positionMS;
    }
    size_t GetFrameMS();
    // let go of audio loaded by PreloadAudio() that isn't needed after all
    void DiscardPreload();
    // start decoding the audio of this step's items in the background ahead of the step starting
    void PreloadAudio();
    bool IsRunningFSEQ(const std::string& fseqFile);
    void SetSyncPosition(size_t ms, size_t acceptableJitter, bool force = false);
    // true when a step posDiff ms ahead (or, negative, behind) has to jump rather than be corrected frame by frame
    static bool IsFarOut(long posDiff, size_t acceptableJitter) {
        return std::abs(posDiff) > (long)(acceptableJitter * 2);
    }
    // where a small correction goes: the next start of a frame in the direction of the master, which can be less than
    // a frame past it. Counted from the position, not from the item's frame count: with sound, the position is where
    // the step is and need not be a whole number of frames.
    static size_t CorrectedFrame(size_t positionMS, long posDiff, size_t frameLenMS) {
        if (posDiff < 0) return positionMS / frameLenMS + 1;
        return positionMS == 0 ? 0 : (positionMS - 1) / frameLenMS;
    }
    // how far the step's other sounds may be from the item the step is timed by. Moving a sound can be heard, so
    // unless that item jumped they are left alone until they are clearly off.
    static size_t SoundTolerance(bool jumped, size_t acceptableJitter, size_t frameLenMS) {
        return std::max(acceptableJitter, jumped ? frameLenMS : (size_t)200);
    }
    PlayListItem* FindRunProcessNamed(const std::string& item);
    AudioManager* GetAudioManager();
    bool SetPosition(size_t frame, size_t ms);
    #pragma endregion Getters and Setters

    wxXmlNode* Save();
    void Load(OutputManager* outputManager, wxXmlNode * node);
};
