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
#include "Schedule.h"

#include <algorithm>
#include <climits>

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

Night NightOf(const Show& show, const wxDateTime& date, bool includeInactive)
{
    Night n;
    n.date = date.GetDateOnly();
    n.holidays = HolidaysOn(n.date);
    n.windows = WindowsOn(show, n.date, includeInactive);
    for (int a = 0; a < (int)n.windows.size(); ++a) {
        for (int b = a + 1; b < (int)n.windows.size(); ++b) {
            const auto& wa = n.windows[a];
            const auto& wb = n.windows[b];
            if (!wa.Competes() || !wb.Competes() || !Overlap(wa, wb)) continue;
            const Schedule& sa = *show.schedules[wa.entry].schedule;
            const Schedule& sb = *show.schedules[wb.entry].schedule;
            if (!Schedule::PlaysBefore(sa, sb) && !Schedule::PlaysBefore(sb, sa)) n.samePriority.emplace_back(a, b);
        }
    }
    return n;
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
    const PlayListInfo* playlist = nullptr;
    long long start = 0;
    long long end = 0;
    bool tonight = false; // starts on the night asked about

    enum class State { Waiting, Active, Ending, Done };
    State state = State::Waiting;
    bool running = false;
    bool finishLoop = false; // after the end time: finish the loop (otherwise just the step)
    int pass = 0;
    std::vector<int> sequence; // the steps of this pass
    size_t index = 0;
    long long offset = 0; // how far into the step
    bool lastStep = false;
    long long lastFired = 0;   // Schedule::DidFire: when the playlist last got the lights after starting
    bool firePending = false;  // started (suspended) but not had the lights yet
    std::string pendingNote; // for the next row this run opens

    bool FireOnce() const { return schedule->GetFireFrequency() == "Fire once"; }
    // passes through the playlist: -1 for as many as fit
    int Passes() const { return !schedule->GetLoop() ? 1 : schedule->GetLoops() > 0 ? schedule->GetLoops() : -1; }
    long long StepLength() const {
        // a step always takes some time (PlayListStep::GetLengthMS is at least a frame), which also keeps an empty
        // looping playlist from spinning here
        return std::max(50LL, playlist->steps[sequence[index]].lengthMS);
    }
    const std::string& StepName() const { return playlist->steps[sequence[index]].name; }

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

    void Start() {
        running = true;
        firePending = true;
        pass = 0;
        offset = 0;
        lastStep = false;
        BuildPass();
        if (schedule->GetRandom()) pendingNote = "Random order: shown in playlist order";
        if (sequence.empty()) ToEnd();
    }

    void Finish() {
        running = false;
        sequence.clear();
        if (state == State::Ending || FireOnce()) state = State::Done;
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

    void StepDone() {
        offset = 0;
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

} // namespace

std::vector<Play> PlayByPlay(const Show& show, const wxDateTime& night, size_t maxPlays)
{
    std::vector<Play> res;
    const wxDateTime day = night.GetDateOnly();

    // the nights either side can overlap this one (an all day window, or one that runs past midnight)
    std::vector<Run> runs;
    for (int offset : { -1, 0, 1 }) {
        for (const auto& w : WindowsOn(show, day + wxDateSpan::Days(offset), false)) {
            if (!w.Competes()) continue;
            const auto& e = show.schedules[w.entry];
            if (e.playlist < 0 || e.playlist >= (int)show.playlists.size()) continue;
            Run r;
            r.entry = w.entry;
            r.schedule = e.schedule;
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
            if (r.schedule->ShouldFireAt(At(t), At(r.lastFired))) r.Start();
        }
        // and closing: as CheckSchedule treats a schedule that is no longer active but whose playlist is running
        for (int i = 0; i < (int)runs.size(); ++i) {
            auto& r = runs[i];
            if (r.state != Run::State::Active || t < r.end) continue;
            if (!r.running) {
                r.state = Run::State::Done;
            } else if (r.schedule->IsHardStop() || i != current) {
                if (i == current) {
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
                       (r.running || (!r.FireOnce() && r.schedule->ShouldFireAt(At(t), At(r.lastFired))))) {
                candidates.push_back(i);
            }
        }
        std::stable_sort(candidates.begin(), candidates.end(), [&runs](int a, int b) { return Schedule::PlaysBefore(*runs[a].schedule, *runs[b].schedule); });
        int chosen = candidates.empty() ? -1 : candidates.front();
        // one firing again starts its playlist suspended, even if it then waits for a graceful interruption
        if (chosen >= 0 && !runs[chosen].running) {
            runs[chosen].Start();
            runs[chosen].pendingNote = "Fires again";
            if (!runs[chosen].running) chosen = -1; // an empty playlist
        }
        // a graceful interruption lets the playing step finish first
        if (chosen >= 0 && current >= 0 && chosen != current && runs[chosen].schedule->GetGracefullyInterrupt() && runs[current].running &&
            runs[current].offset > 0 && std::find(candidates.begin(), candidates.end(), current) != candidates.end()) {
            chosen = current;
        }
        // DidFire happens when the playlist is unsuspended, which is what the next firing is timed from
        if (chosen >= 0 && runs[chosen].firePending) {
            runs[chosen].firePending = false;
            runs[chosen].lastFired = t;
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
                if (r.lastStep) AddNote(p.note, "Last step");
                if (r.state == Run::State::Ending) AddNote(p.note, "After the end time");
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
                if (!r.running && !r.FireOnce()) idleRepeat = true;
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
                r.StepDone();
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
    return res;
}

} // namespace ScheduleCalendar
