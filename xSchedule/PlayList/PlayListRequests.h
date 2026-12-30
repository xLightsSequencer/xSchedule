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
#include <list>
#include <string>
#include <utility>

// The commands to run when the step that plays ends, in the order they were asked for
class StepEndCommands {
    std::list<std::pair<std::string, std::string>> _commands; // each with its parameters

public:
    // One that waits already moves to the end rather than run twice: an event can ask for the same in every frame.
    void Add(const std::string& command, const std::string& parameters) {
        std::pair<std::string, std::string> added{ command, parameters };
        _commands.remove(added);
        _commands.push_back(std::move(added));
    }
    std::list<std::pair<std::string, std::string>> Take() {
        return std::exchange(_commands, {});
    }
    // true if one of them requests a song, which plays straight after the step
    bool IsQueuingSong() const {
        return std::any_of(_commands.begin(), _commands.end(), [](const auto& it) { return it.first == "Enqueue playlist step"; });
    }
};

// What was asked of a playlist while it plays: how it ends, what plays next and what happens then. "Refresh current
// playlist" hands it to the playlist that takes its place.
struct PlayListRequests {
    bool stopAtEndOfStep = false;
    bool finishingUp = false;
    bool stopAtEndOfLoop = false;
    bool loopStep = false;
    bool suspendAtEndOfStep = false;
    bool goOnAfterLastStep = false;
    std::string nextStep;
    StepEndCommands commands;

    // PL is PlayList, or a stand-in for it in the unit tests
    template <typename PL>
    static PlayListRequests Of(PL& playlist) {
        return { .stopAtEndOfStep = playlist.IsStoppingAtEndOfCurrentStep(),
                 .finishingUp = playlist.IsFinishingUp(),
                 .stopAtEndOfLoop = playlist.IsStoppingAtEndOfThisLoop(),
                 .loopStep = playlist.IsStepLooping(),
                 .suspendAtEndOfStep = playlist.IsSuspendingAtEndOfCurrentStep(),
                 .goOnAfterLastStep = playlist.IsGoingOnAfterLastStep(),
                 .nextStep = playlist.GetStepAtEndOfCurrentStep(),
                 .commands = playlist.GetCommandsAtEndOfCurrentStep() };
    }
    // For a playlist that was just started. sameStep is false when the step that was playing is gone, and another one
    // plays instead.
    template <typename PL>
    void ApplyTo(PL& playlist, bool sameStep) const {
        if (finishingUp) playlist.JumpToEndStepsAtEndOfCurrentStep(); // first, as it takes back a looping step and a jump
        if (stopAtEndOfStep) playlist.StopAtEndOfCurrentStep();
        if (stopAtEndOfLoop) playlist.StopAtEndOfThisLoop();
        if (loopStep && sameStep) playlist.SetStepLooping(true);
        if (suspendAtEndOfStep) playlist.SetSuspendAtEndOfCurrentStep();
        if (goOnAfterLastStep && sameStep) playlist.GoOnAfterLastStep();
        playlist.JumpToStepAtEndOfCurrentStep(nextStep);
        playlist.SetCommandsAtEndOfCurrentStep(commands);
    }
};
