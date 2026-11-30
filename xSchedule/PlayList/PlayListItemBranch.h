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

#include "BranchCondition.h"
#include "PlayListItem.h"

class wxXmlNode;

// A step holding a branch is never played: when the playlist reaches it, the branch picks the step that plays
// instead. If its condition holds it goes to a step, or plays another playlist and then carries on; otherwise it goes
// to another step or carries on with the step after the branch.
class PlayListItemBranch : public PlayListItem
{
public:
    // the order matches the condition choice in the panel
    enum class Condition { TimeOfDay, Loop, Always };

protected:
    Condition _condition = Condition::TimeOfDay;
    int _startTime = 21 * 60; // minutes after midnight
    int _endTime = 0;
    int _loopEvery = 2;
    int _loopFrom = 2;
    BranchTarget _trueStep;
    BranchTarget _truePlayList; // when set, a true result plays this playlist and then carries on
    BranchTarget _falseStep;    // unset carries on with the step after the branch

    void SetTarget(BranchTarget& target, const BranchTarget& value) {
        if (target != value) {
            target = value;
            _changeCount++;
        }
    }

public:
    PlayListItemBranch(wxXmlNode* node);
    PlayListItemBranch();
    virtual ~PlayListItemBranch() {};
    virtual PlayListItem* Copy(const bool isClone) const override;

    Condition GetCondition() const { return _condition; }
    void SetCondition(Condition condition) { if (_condition != condition) { _condition = condition; _changeCount++; } }
    int GetStartTime() const { return _startTime; }
    void SetStartTime(int minutes) { if (_startTime != minutes) { _startTime = minutes; _changeCount++; } }
    int GetEndTime() const { return _endTime; }
    void SetEndTime(int minutes) { if (_endTime != minutes) { _endTime = minutes; _changeCount++; } }
    int GetLoopEvery() const { return _loopEvery; }
    void SetLoopEvery(int every) { if (_loopEvery != every) { _loopEvery = every; _changeCount++; } }
    int GetLoopFrom() const { return _loopFrom; }
    void SetLoopFrom(int from) { if (_loopFrom != from) { _loopFrom = from; _changeCount++; } }
    const BranchTarget& GetTrueStep() const { return _trueStep; }
    void SetTrueStep(const BranchTarget& step) { SetTarget(_trueStep, step); }
    const BranchTarget& GetTruePlayList() const { return _truePlayList; }
    void SetTruePlayList(const BranchTarget& playlist) { SetTarget(_truePlayList, playlist); }
    const BranchTarget& GetFalseStep() const { return _falseStep; }
    void SetFalseStep(const BranchTarget& step) { SetTarget(_falseStep, step); }
    bool PlaysPlayList() const { return _truePlayList.IsSet(); }

    // Refresh a target's id and name (after loading, before saving) without marking the item changed
    void UpdateTrueStep(const BranchTarget& step) { _trueStep = step; }
    void UpdateTruePlayList(const BranchTarget& playlist) { _truePlayList = playlist; }
    void UpdateFalseStep(const BranchTarget& step) { _falseStep = step; }

    // minuteOfDay is minutes after midnight; loop is the playlist's pass, counting from 1
    bool IsTrue(int minuteOfDay, int loop) const;

    virtual size_t GetDurationMS() const override { return 0; }
    virtual std::string GetTitle() const override;
    virtual wxXmlNode* Save() override;
    void Load(wxXmlNode* node) override;
    virtual void Frame(uint8_t* buffer, size_t size, size_t ms, size_t framems, bool outputframe) override {}
    virtual void Configure(wxNotebook* notebook) override;
};
