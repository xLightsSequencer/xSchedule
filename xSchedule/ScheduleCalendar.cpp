/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ScheduleCalendar.h"

#include "Holidays.h"
#include "PlayList/BranchCondition.h"
#include "Schedule.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>

namespace ScheduleCalendar {

namespace {

long long Ms(const wxDateTime& t)
{
    return t.GetValue().GetValue();
}

wxDateTime At(long long ms)
{
    return wxDateTime(wxLongLong(ms));
}

bool Overlap(const Window& a, const Window& b)
{
    return std::max(a.start, b.start) < std::min(a.end, b.end);
}

} // namespace

std::vector<Window> WindowsOn(const Show& show, const wxDateTime& night, bool includeInactive)
{
    std::vector<Window> res;
    for (int i = 0; i < (int)show.schedules.size(); ++i) {
        const Schedule* s = show.schedules[i].schedule;
        if (s == nullptr || (!s->GetEnabled() && !includeInactive)) continue;
        Window w;
        if (!s->GetWindowStartingOn(night, w.start, w.end, w.skipped)) continue;
        w.entry = i;
        w.enabled = s->GetEnabled();
        res.push_back(w);
    }
    std::stable_sort(res.begin(), res.end(), [](const Window& a, const Window& b) { return a.start < b.start; });
    return res;
}

std::string HolidaysOn(const wxDateTime& date)
{
    std::string res;
    for (const auto& h : Holidays::All()) {
        if (!Holidays::IsShown(h)) continue;
        wxDateTime d = Holidays::DateFor(h.id, date.GetYear());
        if (!d.IsValid() || !d.IsSameDate(date)) continue;
        // "Thanksgiving (US, 4th Thu in Nov)" -> "Thanksgiving": the rule is no use on the day itself
        std::string name = h.name.substr(0, h.name.find(" ("));
        if (!res.empty()) res += ", ";
        res += name;
    }
    return res;
}

namespace {

// Night::samePriority
std::vector<std::pair<int, int>> SamePriority(const Show& show, const std::vector<Window>& windows)
{
    std::vector<std::pair<int, int>> res;
    for (int a = 0; a < (int)windows.size(); ++a) {
        for (int b = a + 1; b < (int)windows.size(); ++b) {
            const auto& wa = windows[a];
            const auto& wb = windows[b];
            if (!wa.Competes() || !wb.Competes() || !Overlap(wa, wb)) continue;
            const Schedule& sa = *show.schedules[wa.entry].schedule;
            const Schedule& sb = *show.schedules[wb.entry].schedule;
            if (!Schedule::PlaysBefore(sa, sb) && !Schedule::PlaysBefore(sb, sa)) res.emplace_back(a, b);
        }
    }
    return res;
}

} // namespace

Night NightOf(const Show& show, const wxDateTime& date, bool includeInactive)
{
    Night n;
    n.date = date.GetDateOnly();
    n.holidays = HolidaysOn(n.date);
    n.windows = WindowsOn(show, n.date, includeInactive);
    n.samePriority = SamePriority(show, n.windows);
    return n;
}

int DaysBetween(const wxDateTime& from, const wxDateTime& to)
{
    // not the time between them: with the day the clocks go forward in it, that is an hour short of whole days
    return (int)std::lround(to.GetDateOnly().GetJDN() - from.GetDateOnly().GetJDN());
}

std::vector<Night> NightsFrom(const Show& show, const wxDateTime& first, int count, bool includeInactive)
{
    std::vector<Night> res;
    wxDateTime d = first.GetDateOnly();
    for (int i = 0; i < count; ++i, d += wxDateSpan::Day()) {
        res.push_back(NightOf(show, d, includeInactive));
    }
    return res;
}

namespace {

// a window being played out, with where its playlist is up to
struct Run {
    int entry = -1;
    const Schedule* schedule = nullptr;
    const Show* show = nullptr;
    const PlayListInfo* playlist = nullptr;
    long long start = 0;
    long long end = 0;
    bool tonight = false; // starts on the night asked about
    bool fireOnce = false;

    enum class State { Waiting, Active, Ending, Done };
    State state = State::Waiting;
    bool running = false;
    bool finishLoop = false; // after the end time: finish the loop (otherwise just the step)
    int pass = 0;
    std::vector<int> sequence; // the steps of this pass
    size_t index = 0;
    long long offset = 0; // how far into the step
    bool lastStep = false;
    const PlayListInfo* called = nullptr; // a playlist a branch plays before this one carries on
    std::vector<int> calledSteps;
    size_t calledIndex = 0;
    bool finishAfterCalled = false; // the branch was the last thing in this playlist
    long long lastFired = 0;   // Schedule::DidFire: when the schedule last fired (started its playlist)
    std::string pendingNote; // for the next row this run opens
    long long waitFrom = -1;   // when it was first held back by a step finishing before a graceful interruption

    // passes through the playlist: -1 for as many as fit
    int Passes() const { return !schedule->GetLoop() ? 1 : schedule->GetLoops() > 0 ? schedule->GetLoops() : -1; }
    long long StepLength() const {
        // a step always takes some time (PlayListStep::GetLengthMS is at least a frame), which also keeps an empty
        // looping playlist from spinning here
        return std::max(50LL, Current().lengthMS);
    }
    const Step& Current() const {
        return called != nullptr ? called->steps[calledSteps[calledIndex]] : playlist->steps[sequence[index]];
    }
    const std::string& StepName() const { return Current().name; }

    void BuildPass() {
        sequence.clear();
        index = 0;
        const int n = (int)playlist->steps.size();
        for (int i = 0; i < n; ++i) {
            if (n > 1 && playlist->firstOnce && i == 0 && pass > 0) continue;
            if (n > 1 && playlist->lastOnce && i == n - 1) continue;
            sequence.push_back(i);
        }
    }

    // the schedule fires at when: its playlist starts (suspended until it gets the lights)
    void Start(long long when) {
        running = true;
        lastFired = when;
        pass = 0;
        offset = 0;
        lastStep = false;
        called = nullptr;
        finishAfterCalled = false;
        BuildPass();
        if (schedule->GetRandom()) pendingNote = "Random order: shown in playlist order";
        if (sequence.empty()) ToEnd();
        FollowBranches(when);
    }

    void Finish() {
        if (called != nullptr) {
            finishAfterCalled = true;
            sequence.clear();
            return;
        }
        running = false;
        sequence.clear();
        if (state == State::Ending || fireOnce) state = State::Done;
    }

    // the playlist's last step if it only plays at the end, then stop
    void ToEnd() {
        const int n = (int)playlist->steps.size();
        if (!lastStep && n > 1 && playlist->lastOnce) {
            lastStep = true;
            sequence = { n - 1 };
            index = 0;
            offset = 0;
        } else {
            Finish();
        }
    }

    // the step that played finished at when
    void StepDone(long long when) {
        offset = 0;
        if (called != nullptr) {
            if (++calledIndex < calledSteps.size()) return;
            called = nullptr;
            if (finishAfterCalled) Finish();
            return;
        }
        const int played = sequence[index];
        Advance();
        FollowBranches(when, played);
    }

    // As PlayList::FollowBranches: replaces a branch step by the step it picks. After the end time, one that goes back to
    // the step that played or an earlier one ends the playlist.
    void FollowBranches(long long when, int played = -1) {
        static constexpr int MAX_BRANCH_HOPS = 16;
        const wxDateTime now = At(when);
        const int minuteOfDay = now.GetHour() * 60 + now.GetMinute();
        bool ended = false;
        for (int hops = 0; running && !sequence.empty(); ++hops) {
            if (!playlist->steps[sequence[index]].branch.has_value()) {
                if (hops == 0 || state != State::Ending || sequence[index] > played) return;
                if (ended) {
                    Finish();
                    return;
                }
                ended = true;
                ToEnd();
                continue;
            }
            if (hops >= MAX_BRANCH_HOPS) {
                Finish();
                return;
            }
            const Branch& branch = *playlist->steps[sequence[index]].branch;
            int target = -1;
            // shuffling passes over branches
            if (!schedule->GetRandom()) {
                const bool result = IsTrue(branch, minuteOfDay, pass + 1);
                target = result ? branch.trueStep : branch.falseStep;
                if (result && branch.truePlayList >= 0 && called == nullptr) Call(branch.truePlayList);
            }
            if (target >= 0) {
                GoTo(target);
            } else {
                Advance();
            }
        }
    }

    static bool IsTrue(const Branch& branch, int minuteOfDay, int loop) {
        switch (branch.condition) {
        case Branch::Condition::TimeOfDay:
            return BranchCondition::IsInTimeWindow(minuteOfDay, branch.startTime, branch.endTime);
        case Branch::Condition::Loop:
            return BranchCondition::IsNthLoop(loop, branch.loopEvery, branch.loopFrom);
        case Branch::Condition::Always:
            return true;
        }
        return false;
    }

    // play another playlist through once before carrying on
    void Call(int index) {
        const PlayListInfo& p = show->playlists[index];
        calledSteps.clear();
        calledIndex = 0;
        for (int i = 0; i < (int)p.steps.size(); ++i) {
            if (!p.steps[i].branch.has_value()) calledSteps.push_back(i);
        }
        if (!calledSteps.empty()) called = &p;
    }

    void GoTo(int step) {
        const int n = (int)playlist->steps.size();
        if (lastStep) BuildPass();
        lastStep = n > 1 && playlist->lastOnce && step == n - 1;
        if (lastStep) {
            sequence = { step };
            index = 0;
            return;
        }
        auto it = std::find(sequence.begin(), sequence.end(), step);
        if (it == sequence.end()) {
            // the first step, when it only plays once: a branch can still go back to it
            it = sequence.insert(sequence.begin(), step);
        }
        index = it - sequence.begin();
    }

    // on to the step after the current one
    void Advance() {
        if (lastStep) {
            Finish();
            return;
        }
        ++index;
        if (state == State::Ending && !finishLoop) {
            ToEnd();
            return;
        }
        if (index >= sequence.size()) {
            ++pass;
            const int passes = Passes();
            if (state == State::Ending || (passes >= 0 && pass >= passes)) {
                ToEnd();
                return;
            }
            BuildPass();
            if (sequence.empty()) ToEnd();
        }
    }
};

void AddNote(std::string& note, const std::string& more)
{
    if (more.empty()) return;
    if (!note.empty()) note += "; ";
    note += more;
}

// PlayByPlay, given the windows of the night before, the night itself and the one after
std::vector<Play> PlayWindows(const Show& show, const wxDateTime& day, const std::array<const std::vector<Window>*, 3>& windows, size_t maxPlays, std::vector<Finding>* findings)
{
    std::vector<Play> res;
    std::vector<Finding> found;

    // the nights either side can overlap this one (an all day window, or one that runs past midnight)
    std::vector<Run> runs;
    for (int offset : { -1, 0, 1 }) {
        for (const auto& w : *windows[offset + 1]) {
            if (!w.Competes()) continue;
            const auto& e = show.schedules[w.entry];
            if (e.playlist < 0 || e.playlist >= (int)show.playlists.size()) continue;
            Run r;
            r.entry = w.entry;
            r.schedule = e.schedule;
            r.fireOnce = e.schedule->GetFireFrequency() == "Fire once";
            r.show = &show;
            r.playlist = &show.playlists[e.playlist];
            r.start = Ms(w.start);
            r.end = Ms(w.end);
            r.tonight = offset == 0;
            runs.push_back(std::move(r));
        }
    }
    if (std::none_of(runs.begin(), runs.end(), [](const Run& r) { return r.tonight; })) return res;

    // the order they become active: by start, then in the order the scheduler checks them
    std::stable_sort(runs.begin(), runs.end(), [](const Run& a, const Run& b) { return a.start < b.start || (a.start == b.start && a.entry < b.entry); });

    long long nightStart = LLONG_MAX;
    long long t = LLONG_MAX;
    for (const auto& r : runs) {
        t = std::min(t, r.start);
        if (r.tonight) nightStart = std::min(nightStart, r.start);
    }
    const long long limit = Ms(day + wxDateSpan::Days(3));

    int current = -1; // the run with the lights
    int row = -1;     // the row being played, in res
    auto close = [&res, &row](long long when, const std::string& note) {
        if (row < 0) return;
        res[row].end = At(when);
        AddNote(res[row].note, note);
        if (res[row].end <= res[row].start) res.erase(res.begin() + row); // nothing played
        row = -1;
    };

    while (t < limit && res.size() < maxPlays) {
        // windows opening
        for (auto& r : runs) {
            if (r.state != Run::State::Waiting || r.start > t) continue;
            if (t >= r.end) {
                r.state = Run::State::Done;
                continue;
            }
            r.state = Run::State::Active;
            if (r.schedule->ShouldFireAt(At(t), At(r.lastFired))) r.Start(t);
        }
        // and closing: as CheckSchedule treats a schedule that is no longer active but whose playlist is running
        for (int i = 0; i < (int)runs.size(); ++i) {
            auto& r = runs[i];
            if (r.state != Run::State::Active || t < r.end) continue;
            if (!r.running) {
                r.state = Run::State::Done;
            } else if (r.schedule->IsHardStop() || i != current) {
                if (i == current) {
                    const long long left = r.StepLength() - r.offset;
                    if (left > 0) {
                        Finding f;
                        f.kind = Finding::Kind::CutOff;
                        f.entry = r.entry;
                        f.at = At(t);
                        f.amountMS = left;
                        found.push_back(f);
                    }
                    close(t, "Stopped at the end time");
                    current = -1;
                }
                r.running = false;
                r.state = Run::State::Done;
            } else {
                r.state = Run::State::Ending;
                r.finishLoop = r.schedule->IsStopAtEndOfLoop();
                if (row >= 0) AddNote(res[row].note, r.finishLoop ? "End time: finishing the loop" : "End time: finishing this step");
            }
        }

        bool tonightLeft = false;
        for (const auto& r : runs) {
            if (r.tonight && r.state != Run::State::Done) tonightLeft = true;
        }
        if (!tonightLeft) break;

        // who has the lights: the first, by Schedule::PlaysBefore then the order they became active, whose
        // playlist is running or that should fire again
        std::vector<int> candidates;
        for (int i = 0; i < (int)runs.size(); ++i) {
            const auto& r = runs[i];
            if (r.state == Run::State::Ending && r.running) {
                candidates.push_back(i);
            } else if (r.state == Run::State::Active &&
                       (r.running || (!r.fireOnce && r.schedule->ShouldFireAt(At(t), At(r.lastFired))))) {
                candidates.push_back(i);
            }
        }
        std::stable_sort(candidates.begin(), candidates.end(), [&runs](int a, int b) { return Schedule::PlaysBefore(*runs[a].schedule, *runs[b].schedule); });
        int chosen = candidates.empty() ? -1 : candidates.front();
        // one firing again starts its playlist suspended, even if it then waits for a graceful interruption
        if (chosen >= 0 && !runs[chosen].running) {
            runs[chosen].Start(t);
            runs[chosen].pendingNote = "Fires again";
            if (!runs[chosen].running) chosen = -1; // an empty playlist
        }
        // a graceful interruption lets the playing step finish first
        if (chosen >= 0 && current >= 0 && chosen != current && runs[chosen].schedule->GetGracefullyInterrupt() && runs[current].running &&
            runs[current].offset > 0 && std::find(candidates.begin(), candidates.end(), current) != candidates.end()) {
            if (runs[chosen].waitFrom < 0) runs[chosen].waitFrom = t;
            chosen = current;
        }
        // one that waited for a step to finish gets the lights
        if (chosen >= 0 && chosen != current && runs[chosen].waitFrom >= 0) {
            auto& r = runs[chosen];
            const long long delay = t - r.waitFrom;
            if (delay >= 1000) {
                AddNote(r.pendingNote, "Waited " + Duration(delay) + " for the playing step to finish");
            }
            if (delay >= Finding::LATE_MS) {
                Finding f;
                f.kind = Finding::Kind::StartsLate;
                f.entry = r.entry;
                f.at = At(r.waitFrom);
                f.amountMS = delay;
                found.push_back(f);
            }
            r.waitFrom = -1;
        }

        if (chosen != current) {
            if (current >= 0 && runs[current].running && row >= 0) {
                close(t, chosen >= 0 ? "Interrupted by " + runs[chosen].schedule->GetName() : "");
                runs[current].pendingNote = "Resumes";
            } else {
                close(t, "");
            }
            current = chosen;
        }
        if (row < 0 && (current >= 0 || t >= nightStart)) {
            Play p;
            p.start = At(t);
            p.end = p.start;
            if (current >= 0) {
                auto& r = runs[current];
                p.entry = r.entry;
                p.step = r.StepName();
                if (r.lastStep && r.called == nullptr) AddNote(p.note, "Last step");
                if (r.state == Run::State::Ending) AddNote(p.note, "After the end time");
                if (r.called != nullptr) AddNote(p.note, "Branch: from playlist " + r.called->name);
                AddNote(p.note, r.pendingNote);
                r.pendingNote.clear();
            } else {
                p.kind = Play::Kind::Dark;
            }
            res.push_back(p);
            row = (int)res.size() - 1;
        }

        // the next thing to happen
        long long next = limit;
        if (current >= 0) next = t + runs[current].StepLength() - runs[current].offset;
        bool idleRepeat = false;
        for (const auto& r : runs) {
            if (r.state == Run::State::Waiting) next = std::min(next, r.start);
            if (r.state == Run::State::Active) {
                if (r.end > t) next = std::min(next, r.end);
                if (!r.running && !r.fireOnce) idleRepeat = true;
            }
        }
        // a repeating schedule waiting to fire again is checked each minute, as the scheduler does
        if (idleRepeat) next = std::min(next, (t / 60000 + 1) * 60000);
        next = std::max(next, t + 1);

        if (current >= 0) {
            auto& r = runs[current];
            r.offset += next - t;
            if (r.offset >= r.StepLength()) {
                close(next, "");
                r.StepDone(next);
                if (!r.running) current = -1;
            }
        }
        t = next;
    }
    close(t, "");

    // what played the night before, before this night's first window, isn't this night's; nor is a dark gap at either end
    res.erase(std::remove_if(res.begin(), res.end(), [nightStart](const Play& p) { return Ms(p.end) <= nightStart; }), res.end());
    while (!res.empty() && res.back().kind == Play::Kind::Dark) res.pop_back();
    while (!res.empty() && res.front().kind == Play::Kind::Dark) res.erase(res.begin());
    for (auto& p : res) {
        if (p.kind != Play::Kind::Step) continue;
        for (const auto& r : runs) {
            if (r.entry == p.entry && Ms(p.start) >= r.start && Ms(p.start) < r.end && Ms(p.end) > r.end) {
                AddNote(p.note, "Runs past the end time");
                break;
            }
        }
    }

    if (findings != nullptr) {
        // tonight's windows that ran past their end: by how much the last step started in the window overran it
        for (const auto& r : runs) {
            if (!r.tonight) continue;
            long long over = 0;
            for (const auto& p : res) {
                if (p.kind == Play::Kind::Step && p.entry == r.entry && Ms(p.start) < r.end && Ms(p.start) >= r.start) {
                    over = std::max(over, Ms(p.end) - r.end);
                }
            }
            if (over >= Finding::LATE_MS) {
                Finding f;
                f.kind = Finding::Kind::RunsLate;
                f.entry = r.entry;
                f.at = At(r.end);
                f.amountMS = over;
                found.push_back(f);
            }
        }
        // dark while one of tonight's schedules is on: its window, less what played (a gap between windows is not)
        std::vector<std::pair<long long, long long>> on;
        for (const auto& r : runs) {
            if (r.tonight && r.end > r.start) on.push_back({ r.start, r.end });
        }
        std::sort(on.begin(), on.end());
        std::vector<std::pair<long long, long long>> merged;
        for (const auto& w : on) {
            if (!merged.empty() && w.first <= merged.back().second) {
                merged.back().second = std::max(merged.back().second, w.second);
            } else {
                merged.push_back(w);
            }
        }
        std::vector<std::pair<long long, long long>> lit;
        for (const auto& p : res) {
            if (p.kind == Play::Kind::Step && p.end > p.start) lit.push_back({ Ms(p.start), Ms(p.end) });
        }
        std::sort(lit.begin(), lit.end());
        auto addDark = [&](long long from, long long to) {
            if (to - from < Finding::DARK_MS) return;
            Finding f;
            f.kind = Finding::Kind::GoesDark;
            f.at = At(from);
            f.amountMS = to - from;
            const Run* best = nullptr;
            for (const auto& r : runs) {
                if (!r.tonight || r.start > from || from >= r.end) continue;
                if (best == nullptr || Schedule::PlaysBefore(*r.schedule, *best->schedule)) best = &r;
            }
            if (best != nullptr) f.entry = best->entry;
            found.push_back(f);
        };
        for (const auto& w : merged) {
            long long t2 = w.first;
            for (const auto& l : lit) {
                if (l.second <= t2) continue;
                if (l.first >= w.second) break;
                if (l.first > t2) addDark(t2, l.first);
                t2 = std::max(t2, l.second);
                if (t2 >= w.second) break;
            }
            if (t2 < w.second) addDark(t2, w.second);
        }
        // only this night's: what the night before left behind isn't
        const long long nightFrom = res.empty() ? nightStart : std::min(nightStart, Ms(res.front().start));
        found.erase(std::remove_if(found.begin(), found.end(), [nightFrom](const Finding& f) { return Ms(f.at) < nightFrom; }), found.end());
        std::stable_sort(found.begin(), found.end(), [](const Finding& a, const Finding& b) { return a.at < b.at; });
        *findings = std::move(found);
    }
    return res;
}

} // namespace

std::vector<Play> PlayByPlay(const Show& show, const wxDateTime& night, size_t maxPlays, std::vector<Finding>* findings)
{
    const wxDateTime day = night.GetDateOnly();
    const auto before = WindowsOn(show, day - wxDateSpan::Day(), false);
    const auto tonight = WindowsOn(show, day, false);
    const auto after = WindowsOn(show, day + wxDateSpan::Day(), false);
    return PlayWindows(show, day, { &before, &tonight, &after }, maxPlays, findings);
}

std::string Duration(long long ms)
{
    const long long s = (std::max(0LL, ms) + 500) / 1000;
    char buf[32];
    if (s >= 3600) {
        snprintf(buf, sizeof(buf), "%lld:%02lld:%02lld", s / 3600, (s / 60) % 60, s % 60);
    } else {
        snprintf(buf, sizeof(buf), "%lld:%02lld", s / 60, s % 60);
    }
    return buf;
}

std::string Describe(const Show& show, const Finding& f)
{
    const std::string name = f.entry >= 0 && f.entry < (int)show.schedules.size() && show.schedules[f.entry].schedule != nullptr
                                 ? show.schedules[f.entry].schedule->GetName()
                                 : std::string();
    switch (f.kind) {
    case Finding::Kind::RunsLate:
        return name + " runs " + Duration(f.amountMS) + " past its end time";
    case Finding::Kind::StartsLate:
        return name + " starts " + Duration(f.amountMS) + " late, waiting for the playing step to finish";
    case Finding::Kind::CutOff:
        return name + " stops at its end time with " + Duration(f.amountMS) + " of the step left";
    case Finding::Kind::GoesDark:
        return "Nothing plays for " + Duration(f.amountMS) + (name.empty() ? std::string() : " while " + name + " is on");
    }
    return "";
}

SeasonChecker::SeasonChecker(const Show& show, const wxDateTime& first, int count) :
    _show(show), _count(std::clamp(count, 0, 366)), _next(first.GetDateOnly())
{
    for (auto& e : _show.schedules) {
        if (e.schedule == nullptr) continue;
        auto copy = std::make_shared<Schedule>(*e.schedule);
        copy->KeepLocation(); // a show loaded meanwhile can be somewhere else
        e.schedule = copy.get();
        _schedules.push_back(std::move(copy));
    }
}

bool SeasonChecker::CheckFor(std::chrono::microseconds budget)
{
    const auto until = std::chrono::steady_clock::now() + budget;
    while (!IsDone()) {
        CheckNight();
        if (std::chrono::steady_clock::now() >= until) break;
    }
    return IsDone();
}

const std::vector<Window>& SeasonChecker::WindowsOf(const wxDateTime& night)
{
    auto it = _windows.find(night);
    if (it == _windows.end()) it = _windows.emplace(night, WindowsOn(_show, night, false)).first;
    return it->second;
}

void SeasonChecker::CheckNight()
{
    const wxDateTime d = _next;
    _next += wxDateSpan::Day();
    ++_checked;

    const wxDateTime day = d.GetDateOnly();
    const wxDateTime dayBefore = day - wxDateSpan::Day();
    _windows.erase(_windows.begin(), _windows.lower_bound(dayBefore));
    const auto& windows = WindowsOf(day);
    bool any = false;
    for (const auto& w : windows) {
        if (w.skipped) _result.skipped.push_back({ d, w.entry });
        if (w.Competes()) any = true;
    }
    for (const auto& [a, b] : SamePriority(_show, windows)) {
        _result.clashes.push_back({ d, windows[a].entry, windows[b].entry });
    }
    if (any) {
        _shown = true;
        _result.noShow.insert(_result.noShow.end(), _empty.begin(), _empty.end());
        _empty.clear();

        std::vector<Finding> findings;
        PlayWindows(_show, day, { &WindowsOf(dayBefore), &windows, &WindowsOf(day + wxDateSpan::Day()) }, 2000, &findings);
        for (const auto& f : findings) {
            auto it = std::find_if(_result.timing.begin(), _result.timing.end(), [&f](const SeasonCheck::Timing& t) { return t.entry == f.entry && t.kind == f.kind; });
            if (it == _result.timing.end()) {
                SeasonCheck::Timing t;
                t.entry = f.entry;
                t.kind = f.kind;
                _result.timing.push_back(t);
                it = _result.timing.end() - 1;
            }
            // counted once a night
            if (!it->lastNight.IsValid() || !it->lastNight.IsSameDate(d)) {
                ++it->nights;
                it->lastNight = d;
            }
            if (f.amountMS > it->worstMS) {
                it->worstMS = f.amountMS;
                it->worstNight = d;
            }
        }
    } else if (_shown) {
        // only counted as a night without a show once one has been seen, and if another comes after it
        _empty.push_back(d);
    }

    if (IsDone()) {
        std::stable_sort(_result.timing.begin(), _result.timing.end(), [](const SeasonCheck::Timing& a, const SeasonCheck::Timing& b) {
            return a.entry < b.entry || (a.entry == b.entry && a.kind < b.kind);
        });
    }
}

SeasonCheck CheckSeason(const Show& show, const wxDateTime& first, int count)
{
    SeasonChecker checker(show, first, count);
    while (!checker.CheckFor(std::chrono::hours(1))) {
    }
    return checker.GetResult();
}

} // namespace ScheduleCalendar
