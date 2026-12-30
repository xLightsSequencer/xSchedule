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

#include <wx/wx.h>
#include <algorithm>
#include <list>
#include <map>
#include <mutex>
#include <optional>
#include <vector>

#include "BranchCondition.h"
#include "PlayListRequests.h"
#include "../UnknownXmlNodes.h"

class OutputManager;
class PlayListItemText;
class wxXmlNode;
class PlayListStep;
class wxWindow;
class Schedule;
class PlayListItem;
class ScheduleOptions;

class PlayList {
    friend struct PlayListTestAccess; // tests/unit
protected:
    // What decides which step plays after the current one, to work it out again when that changes while the step plays:
    // a jump is asked for, a song is queued, looping or shuffle is switched
    struct UpNext {
        const void* inOrder = nullptr;
        std::string forced;
        bool ending = false; // a branch back is followed until the playlist has to end

        // true if anything is different from the last time
        bool Update(const void* nowInOrder, const std::string& nowForced, bool nowEnding) {
            if (inOrder == nowInOrder && forced == nowForced && ending == nowEnding) return false;
            inOrder = nowInOrder;
            forced = nowForced;
            ending = nowEnding;
            return true;
        }
    };

    // Whether the playlist was told to end, and when
    struct Ending {
        bool jumpToEndSteps = false; // after the current step, and then a last step that plays only once
        bool lastLoop = false;       // at the end of this loop
        // the step that plays only once at the end has started, but the playlist goes on after it all the same
        bool goOnAfterLastStep = false;

        void AfterThisStep() {
            jumpToEndSteps = true;
            lastLoop = true;
            goOnAfterLastStep = false;
        }
        void AfterThisLoop() {
            lastLoop = true;
            goOnAfterLastStep = false;
        }
        void TakeBack() {
            jumpToEndSteps = false;
            lastLoop = false;
            goOnAfterLastStep = true;
        }
        // someone jumped to another step: the loop goes on from there, but past its last step it still ends
        void Jumped() {
            lastLoop = false;
            goOnAfterLastStep = false;
        }
        bool IsEnding() const { return jumpToEndSteps || lastLoop; }
    };

#pragma region Member Variables
    int _reentrancyCounter;
    wxUint32 _id;
    std::list<PlayListStep*> _steps;
    std::list<PlayListStep*> _everySteps;
    std::list<Schedule*> _schedules;
    UnknownXmlNodes _unknownNodes; // children of a type this version doesn't know, saved as they were
    int _lastSavedChangeCount;
    int _changeCount;
    std::string _name;
    bool _stopAtEndOfCurrentStep;
    StepEndCommands _commandsAtEndOfCurrentStep;
    bool _firstOnlyOnce;
    bool _lastOnlyOnce;
    bool _alwaysShuffle;
    PlayListStep* _currentStep;
    wxDateTime _pauseTime;
    wxDateTime _suspendTime;
    bool _looping;
    bool _loopStep;
    int _loops;
    bool _random;
    bool _suspendAtEndOfStep;
    bool _restartStepOnResume = false;
    int _loopNumber = 1; // the pass through the playlist, counting from 1
    std::optional<BranchTarget> _pendingBranchPlayList; // a playlist a branch asked to play before this one carries on
    Ending _ending;
    std::string _forceNextStep;
    std::list<wxUint32> _played;
    PlayListStep* _preloadedFor = nullptr; // the step that was playing when the next step's audio was last preloaded (compared only)
    UpNext _upNext;
#pragma endregion Member Variables

    void PreloadNextStep();
    void StaySuspended();

    int GetPos(PlayListStep* step);
    PlayListStep* GetPriorStep();
    void ForgetChildren();
    void DeleteChildren();
    static bool IsInSlaveMode();
    static bool IsInTimecodeSlaveMode();
    static bool IsTimecodeNoAdvance();
    bool JumpToStep(PlayListStep* pls);
    PlayListStep* NextStep(bool& didloop, bool peek);
    PlayListStep* NextStepIgnoringBranches(bool& didloop, bool peek);
    PlayListStep* StepAfter(PlayListStep* from, bool& didloop, bool peek);
    PlayListStep* FollowBranches(PlayListStep* step, bool& didloop, bool peek, PlayListStep* playing);
    PlayListStep* FindBranchStep(const BranchTarget& target);
    PlayListStep* GetForcedStep();
    // whether the playlist ends after its last step because that plays only once
    bool LastStepEnds() const {
        return _lastOnlyOnce && !_ending.goOnAfterLastStep;
    }
    // Let go of all audio that was loaded ahead: the playlist ends, or what plays next has to be worked out again
    // (on the next frame, if a step still plays)
    void DiscardPreloads();
    // copies all steps, or only onlyStep when it is not null
    PlayList(PlayList& playlist, bool newid, const PlayListStep* onlyStep);

public:
#pragma region Constructors and Destructors
    PlayList(OutputManager* outputManager, wxXmlNode* node);
    PlayList(PlayList& playlist, bool newid = false);
    // A copy holding just one step (plus the every-step steps), for an event to play; nullptr if the step doesn't exist
    static PlayList* CopyWithOnlyStep(PlayList& playlist, const std::string& step);
    PlayList();
    virtual ~PlayList();
#pragma endregion Constructors and Destructors

    bool operator==(const PlayList& rhs) const {
        return _id == rhs._id;
    }
    PlayList& operator=(PlayList& playlist);

#pragma region Getters and Setters
    void RemoveEmptySteps();
    void AddCommandAtEndOfCurrentStep(const std::string& command, const std::string& parameters) {
        _commandsAtEndOfCurrentStep.Add(command, parameters);
    }
    const StepEndCommands& GetCommandsAtEndOfCurrentStep() const {
        return _commandsAtEndOfCurrentStep;
    }
    void SetCommandsAtEndOfCurrentStep(const StepEndCommands& commands) {
        _commandsAtEndOfCurrentStep = commands;
    }
    wxUint32 GetId() const {
        return _id;
    }
    bool IsFinishingUp() const {
        return _ending.jumpToEndSteps;
    }
    void SetSuspendAtEndOfCurrentStep() {
        _suspendAtEndOfStep = true;
    }
    void ClearSuspendAtEndOfCurrentStep() {
        _suspendAtEndOfStep = false;
    }
    bool IsSuspendingAtEndOfCurrentStep() const {
        return _suspendAtEndOfStep;
    }
    // when next unsuspended, start the current step again from the beginning rather than carrying on
    void SetRestartStepOnResume(bool restart) {
        _restartStepOnResume = restart;
    }
    void JumpToStepAtEndOfCurrentStep(const std::string& step) {
        _forceNextStep = step;
    }
    std::string GetStepAtEndOfCurrentStep();
    PlayListStep* GetNextStep(bool& didloop) {
        return NextStep(didloop, false);
    }
    // The step that plays after the current one, for display. Unlike GetNextStep it changes nothing (step loop
    // counts, random history), so it is safe to call from status queries. Returns nullptr for random playlists.
    PlayListStep* PeekNextStep() {
        bool didloop;
        return NextStep(didloop, true);
    }
    PlayListStep* GetRunningStep() const {
        return _currentStep;
    }
    // the playlist a branch step asked to play before this one carries on, if any; taking it clears it
    std::optional<BranchTarget> TakePendingBranchPlayList() {
        auto pending = _pendingBranchPlayList;
        _pendingBranchPlayList.reset();
        return pending;
    }
    // Match the steps and playlists branch steps refer to by id, so they follow renames, and refresh the names kept
    // in the show file from those ids
    void ResolveBranchTargets(const std::list<PlayList*>& playlists);
    uint32_t GetRunningStepIndex() {
        return GetStepIndex(_currentStep);
    }
    std::list<PlayListStep*> GetSteps() const {
        return _steps;
    }
    std::list<PlayListStep*> GetEverySteps() const {
        return _everySteps;
    }
    int GetStepCount() const {
        return _steps.size();
    }
    std::string GetNextScheduledTime();
    std::list<Schedule*> GetSchedules() const {
        return _schedules;
    }
    size_t GetLengthMS();
    bool IsDirty();
    void ClearDirty();
    PlayListItem* FindRunProcessNamed(const std::string& item);
    int GetFrameMS();
    Schedule* GetSchedule(int id);
    Schedule* GetSchedule(const std::string& name);
    int GetChangeCount() const {
        return _changeCount;
    }
    bool SupportsRandom();
    void SetPosition(long secs);
    bool IsRandom() const {
        return _random || _alwaysShuffle;
    }
    bool SetRandom(bool random) {
        if (_random != random) {
            DiscardPreloads();
        }
        _random = random;
        if (random)
            _played.clear();
        return true;
    }
    bool SetLooping(bool looping) {
        _looping = looping;
        return true;
    }
    bool IsStepLooping() const {
        return _loopStep;
    }
    int GetLoopsLeft() const {
        return _loops;
    }
    void DoLoop() {
        ++_loopNumber;
        if (_loops <= 0) {
            return; // no limit
        }
        --_loops;
        if (_loops <= 1) {
            _loops = -1;
            _looping = false;
        }
    }
    void SetStepLooping(bool loop) {
        _loopStep = loop;
    }
    PlayListStep* GetStepAtTime(long ms, long& stepMS);
    size_t GetPosition();
    std::string GetName();
    std::string GetRawName() const {
        return _name;
    };
    std::string GetNameNoTime() const {
        if (_name == "")
            return "<unnamed>";
        else
            return _name;
    };
    void SetName(const std::string& name) {
        if (_name != name) {
            _name = name;
            _changeCount++;
        }
    }
    bool GetFirstOnce() const {
        return _firstOnlyOnce;
    }
    void SetFirstOnce(bool foo) {
        if (_firstOnlyOnce != foo) {
            _firstOnlyOnce = foo;
            _changeCount++;
        }
    }
    bool GetLastOnce() const {
        return _lastOnlyOnce;
    }
    bool GetShuffle() const {
        return _alwaysShuffle;
    }
    void SetLastOnce(bool foo) {
        if (_lastOnlyOnce != foo) {
            _lastOnlyOnce = foo;
            _changeCount++;
        }
    }
    void SetShuffle(bool foo) {
        if (_alwaysShuffle != foo) {
            _alwaysShuffle = foo;
            _changeCount++;
        }
    }
    bool Frame(uint8_t* buffer, size_t size, bool outputframe); // true if this was the last frame
    int GetPlayListSize() const {
        return _steps.size();
    }
    bool IsLooping() const {
        return _looping;
    }
    void StopAtEndOfThisLoop() {
        _ending.AfterThisLoop();
    }
    bool IsStoppingAtEndOfThisLoop() const {
        return _ending.lastLoop;
    }
    void ClearStopAtEndOfThisLoop() {
        _ending.lastLoop = false;
    }
    // the off time that made it end has been moved: carry on as before
    void TakeBackEnding() {
        _ending.TakeBack();
    }
    // the steps shuffling can choose: not the excluded or branch steps, nor a first or last step that plays only once
    template <typename Steps>
    static std::vector<typename Steps::value_type> RandomSteps(const Steps& steps, bool firstOnlyOnce, bool lastOnlyOnce) {
        std::vector<typename Steps::value_type> res;
        for (const auto& it : steps) {
            if (it->GetExcludeFromRandom() || it->GetBranch() != nullptr) continue;
            if (firstOnlyOnce && it == steps.front()) continue;
            if (lastOnlyOnce && it == steps.back()) continue;
            res.push_back(it);
        }
        return res;
    }
    // One of steps (at least two) that hasn't played since the last reset, and isn't the current one so nothing plays
    // twice in a row. It is added to played, which starts again once there are none left.
    template <typename Step>
    static Step* PickRandomStep(const std::vector<Step*>& steps, std::list<wxUint32>& played, const Step* current, unsigned int random) {
        std::vector<Step*> choices;
        auto choose = [&]() {
            for (const auto& it : steps) {
                if (it != current && std::find(played.begin(), played.end(), it->GetId()) == played.end()) choices.push_back(it);
            }
        };
        choose();
        if (choices.empty()) {
            played.clear();
            choose();
        }
        Step* res = choices[random % choices.size()];
        played.push_back(res->GetId());
        return res;
    }
    // One step for a command that asks for a random one. Shuffling needs at least four steps, but this takes any number.
    // Null if there are none. A playlist that doesn't run has no current step: the one picked last counts as that, so it
    // doesn't come twice in a row either.
    template <typename Steps>
    static typename Steps::value_type PickStepForCommand(const Steps& steps, bool firstOnlyOnce, bool lastOnlyOnce, std::list<wxUint32>& played, const typename Steps::value_type current, unsigned int random) {
        auto choices = RandomSteps(steps, firstOnlyOnce, lastOnlyOnce);
        if (choices.empty()) {
            choices.assign(steps.begin(), steps.end()); // only steps that shuffling leaves out, but one has to play
        }
        if (choices.size() < 2) {
            return choices.empty() ? nullptr : choices.front();
        }
        typename Steps::value_type last = current;
        if (last == nullptr && !played.empty()) {
            const auto it = std::find_if(choices.begin(), choices.end(), [&](const auto& step) { return step->GetId() == played.back(); });
            if (it != choices.end()) last = *it;
        }
        return PickRandomStep(choices, played, last, random);
    }
    // Lets go of the audio that was loaded ahead for any of steps but keep. A song takes about 0.5 MB a second.
    template <typename Steps>
    static void DiscardPreloadsExcept(const Steps& steps, const typename Steps::value_type keep) {
        for (const auto& it : steps) {
            if (it != keep) it->DiscardPreload();
        }
    }
    std::string GetStepStartTime(PlayListStep* step) const;
    std::string GetStepRemoteStartTime(PlayListStep* step) const;
    long GetStepStartTimeMS(size_t index) const;
    // the number of a step, counting from 0 the steps that are not "every step" steps (as StepStartTimeMS does); -1
    // if it isn't one of them
    int GetStepIndex(const PlayListStep* step) const;
    template <typename Steps, typename Step>
    static int StepIndex(const Steps& steps, const Step* step) {
        int index = 0;
        for (const auto& it : steps) {
            if (it->GetEveryStep()) continue;
            if (it == step) return index;
            ++index;
        }
        return -1;
    }
    // Whether something else than the playlist's order decides what plays after the step "from": the step asked for with
    // "jump at the end of the current step", if any, or null to end after a last step that plays only once. No value: the
    // order decides.
    template <typename Steps>
    static std::optional<typename Steps::value_type> JumpOrEnd(const Steps& steps, const typename Steps::value_type from, const typename Steps::value_type jump, bool lastStepEnds) {
        if (jump != nullptr) return jump;
        if (lastStepEnds && steps.back() == from) return nullptr;
        return std::nullopt;
    }
    // what decides the order when it isn't shuffled
    struct Order {
        bool loops = false;          // the playlist starts again after its last step
        bool firstOnlyOnce = false;  // starting again passes over the first step
        bool lastOnlyOnce = false;   // the last step only plays when the playlist ends
        bool jumpToEndSteps = false; // the playlist ends now
    };
    // The step that follows from; null when there is none, or when from isn't one of steps. didloop is set when the
    // playlist starts again.
    template <typename Steps>
    static typename Steps::value_type NextInOrder(const Steps& steps, const typename Steps::value_type from, const Order& order, bool& didloop) {
        didloop = false;
        auto it = std::find_if(steps.begin(), steps.end(), [&](const auto& step) { return step->GetId() == from->GetId(); });
        if (it == steps.end()) return nullptr;
        if (order.jumpToEndSteps) return order.lastOnlyOnce && steps.size() > 1 ? steps.back() : nullptr;
        ++it;
        if (order.loops && (it == steps.end() || (order.lastOnlyOnce && *it == steps.back()))) {
            didloop = true;
            if (!order.firstOnlyOnce) return steps.front();
            return steps.size() > 1 ? *std::next(steps.begin()) : nullptr;
        }
        return it != steps.end() ? *it : nullptr;
    }
    // Branch steps never play: step is replaced by the one pick gives for it (null: none), until that is one that plays.
    // A chain is cut short to stop branches that point at each other hanging the show; tooLong is set then.
    // With playing, the playlist finishes after that step: a branch that goes back to it or to an earlier step would start
    // another pass, so it ends the playlist, after a last step that plays only once.
    template <typename Steps, typename Pick>
    static typename Steps::value_type ResolveBranches(const Steps& steps, typename Steps::value_type step, const typename Steps::value_type playing, bool lastOnlyOnce, Pick pick, bool& tooLong) {
        static constexpr int MAX_BRANCH_HOPS = 16;
        tooLong = false;
        const auto goesBack = [&]() {
            for (const auto& it : steps) {
                if (it == step) return true; // also when it is playing itself
                if (it == playing) return false;
            }
            return true;
        };
        bool ended = false;
        for (int hops = 0; step != nullptr;) {
            if (step->GetBranch() != nullptr) {
                if (hops++ >= MAX_BRANCH_HOPS) {
                    tooLong = true;
                    return nullptr;
                }
                step = pick(step);
            } else if (hops == 0 || playing == nullptr || !goesBack()) {
                return step;
            } else if (lastOnlyOnce && !ended && steps.back() != playing) {
                ended = true;
                step = steps.back();
            } else {
                return nullptr;
            }
        }
        return nullptr;
    }
    // the start of the index-th step of steps, counting only the steps that are not "every step" steps: the total
    // length of the steps before it. Past the last step it is the length of them all.
    // the step (not counting "every step" steps) playing ms into the playlist, and how far into it that is; none for a
    // position before the start (negative: the sync control codes are -1 to -3) or past the end
    template <typename Steps>
    static auto StepAtTime(const Steps& steps, long ms, long& newMS) -> typename Steps::value_type {
        if (ms < 0) return nullptr;
        long at = 0;
        for (const auto& it : steps) {
            if (!it->GetEveryStep()) {
                if (at + (long)it->GetLengthMS() > ms) {
                    newMS = ms - at;
                    return it;
                }
                at += it->GetLengthMS();
            }
        }
        return nullptr;
    }
    template <typename Steps>
    static long StepStartTimeMS(const Steps& steps, size_t index) {
        long ms = 0;
        size_t counted = 0;
        for (const auto& it : steps) {
            if (counted >= index) {
                break;
            }
            if (!it->GetEveryStep()) {
                ms += it->GetLengthMS();
                ++counted;
            }
        }
        return ms;
    }
    bool IsSimple();
    std::string GetActiveSyncItemFSEQ();
    std::string GetActiveSyncItemMedia();
    void AddStep(PlayListStep* item, int pos);
    void RemoveStep(PlayListStep* item);
    void RemoveSchedule(Schedule* item);
    void MoveStepBeforeStep(PlayListStep* movethis, PlayListStep* beforethis);
    void AddSchedule(Schedule* schedule);
    bool IsRunning() const;
    void Start(bool loop = false, bool random = false, int loops = -1, const std::string& step = "");
    void StartSuspended(bool loop = false, bool random = false, int loops = -1, const std::string& step = "");
    int Suspend(bool suspend);
    bool IsSuspended() const;
    // startsAgain keeps the audio loaded for the next step, for when that is started straight away
    void Stop(bool startsAgain = false);
    void StopAtEndOfCurrentStep() {
        _stopAtEndOfCurrentStep = true;
    }
    bool IsStoppingAtEndOfCurrentStep() const {
        return _stopAtEndOfCurrentStep;
    }
    void ClearStopAtEndOfCurrentStep() {
        _stopAtEndOfCurrentStep = false;
    }
    // the last step plays only once and has started, but the playlist was told to go on after it
    bool IsGoingOnAfterLastStep() const {
        return _ending.goOnAfterLastStep;
    }
    void GoOnAfterLastStep() {
        _ending.goOnAfterLastStep = true;
    }
    void TogglePause();
    void RemoveAllSteps();
    bool IsPaused() const;
    // it stays where it is: paused by the user, or suspended by its master or behind another playlist
    bool IsStandingStill() const {
        return IsPaused() || IsSuspended();
    }
    bool JumpToNextStep();
    bool MoveToNextStep(bool suppressNext);
    bool JumpToPriorStep();
    bool JumpToStep(const std::string& step);
    bool JumpToEndStepsAtEndOfCurrentStep();
    void RestartCurrentStep();
    PlayListStep* GetStepContainingPlayListItem(wxUint32 id);
    PlayListStep* GetStep(const std::string& step);
    PlayListStep* GetStep(wxUint32 id);
    PlayListItem* GetItem(wxUint32 id);
    PlayListStep* GetStepWithFSEQ(const std::string fseqFile);
    PlayListStep* GetStepWithTimingName(const std::string timingName);
    PlayListStep* GetRandomStep(); // the next step of a shuffled playlist
    PlayListStep* GetRandomStepForCommand();
    bool LoopStep(const std::string step);
    PlayListItemText* GetRunningText(const std::string& name);
    bool IsFirstStepPlaying();
    bool IsLastStepPlaying();
    // whether an "every step" step plays alongside the current step
    bool PlaysWithCurrentStep(const PlayListStep* everyStep);
    void StartEveryStep(int loops);
    void StopEveryStep();
    void RestartEveryStep();
#pragma endregion Getters and Setters

    void ConsolidateEveryDay();
    void SeparateEveryDay();

    wxXmlNode* Save();
    void Load(OutputManager* outputManager, wxXmlNode* node);

#pragma region UI
    // returns nullptr if cancelled
    PlayList* Configure(wxWindow* parent, OutputManager* outputManager, ScheduleOptions* options, bool advanced);
#pragma endregion UI
};
