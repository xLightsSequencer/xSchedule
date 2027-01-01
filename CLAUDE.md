# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

xSchedule is a show scheduler and player for lighting control. It plays FSEQ sequences, manages playlists, responds to events, and outputs to controllers via multiple protocols (E1.31, Art-Net, DDP, DMX, etc.). Includes a web UI, plugin system, and REST API.

Built on wxWidgets 3.4 (custom fork).

**Supported platforms:** Linux (Ubuntu 24.04 or newer; FFmpeg 6+ is required, so Debian 12 is not supported), Windows 10+.

## Build Commands

Initialize the submodules first (`git submodule update --init --recursive`): the build takes the xLights code and the pinned dependency versions from them.

### Linux
```bash
make                          # Full build (wxWidgets + xSchedule + plugins)
make debug                    # Debug build
make clean                    # Clean all
# Output binaries go to bin/
# `make install` puts the web UI, controllers/ and the SMS plugin's word/number lists under $(PREFIX)/share/xSchedule
```

Build uses Code::Blocks .cbp project files converted to makefiles via cbp2make. Object files go to `.objs_debug/` or `.objs_release/`.

### Windows
Open `xSchedule/xSchedule.sln` in Visual Studio 2026 (v145 toolset, which the dependency bundle is built with) and build Release x64. Prebuilt dependencies (wxWidgets, FFmpeg, curl, SDL2, zstd, zlib) come from the xLights-dependencies bundle: each project runs `xlights/ci_scripts/fetch_dependencies.ps1 -Only Dependencies` before compiling, staging headers/libs into `xlights/dependencies-bundle/` and DLLs into `xlights/bin64/`. Set `WXWIDGETS_ROOT` to build against a local wxWidgets instead.

Or use the build script:
```cmd
cd build_scripts\msw
call build_xSchedule_x64.cmd
```

### Warnings
xSchedule's own code gives no warnings in the Release builds on Windows and Linux; keep it that way and fix the code rather than silence it. (The Linux Release build leaves out a few kinds, see `IGNORE_WARNINGS` in the `Makefile`.) The warnings that are left come from the `xlights` submodule and the bundled libraries: `libltc/`, `portmidi/`, `wxMIDI/` and `wxHTTPServer/`. wxWidgets' headers turn off C4244 and C4267 in every file that includes them, so check conversions to a smaller type yourself.

### Unit Tests
Catch2 tests live in `tests/unit/` (modelled on `xlights/tests/unit`). Standalone CMake project:
```bash
cmake -S tests/unit -B build-tests -G Ninja
cmake --build build-tests && ctest --test-dir build-tests --output-on-failure
```
On Windows, run `xlights\ci_scripts\fetch_dependencies.ps1 -Only Dependencies` first (the tests build against the same bundle), then use the `Visual Studio 18 2026` generator, or Ninja from a Visual Studio x64 command prompt as CI does. CI: `.github/workflows/Unit_Tests.yml` (also started by the weekly xLights update PR, see Maintenance Notes) (Linux in the xlights-build-docker container + Windows) on relevant pushes/PRs and nightly. Every run gets a summary from `xlights/ci_scripts/nightly_report.py`; nightly and manual runs of `main` also publish the dashboard (https://xlightssequencer.github.io/xSchedule/) built by `ci_scripts/build_dashboard.py`, an xSchedule copy of xLights' script (same history.json format). The history lives only in the published site; `--drop-run <run id>` removes a bad entry.

- Functions of the web pages (`bin/xScheduleWeb/js`) are tested in `tests/web/` with Node's own test runner, without packages: `node --test "tests/web/*.test.mjs"`.
- xSchedule has no wx-free core, so the tests link wxWidgets but never create windows (headless). `support/main.cpp` initialises wx and silences spdlog (`XS_TEST_LOG=debug` to see logs).
- Production sources compiled into the tests are listed in `tests/unit/sources.cmake`: add a file when a test needs it. Each `tests/unit/test_*.cpp` is picked up automatically.
- To reach private logic, add a `friend struct XxxTestAccess;` to the class (see `Schedule.h`) rather than making members public.
- Known, not-yet-fixed bugs are pinned by tests tagged `[bug][!shouldfail]` (or `[!mayfail]` when platform dependent). When fixing one, remove the tag: a `[!shouldfail]` test that starts passing fails the run. List them with `xschedule_unit_tests "[bug]"`.
- A test must also pass on a busy computer: wait for a condition with a generous limit instead of sleeping, and measure a time limit as the quickest of a few tries. Tests that need a fixed port get the `[port]` tag, so that `ctest -j` runs them one at a time.
- Don't mix fixed dates with the real clock. A new `Schedule`'s last firing is two hours before now, and every-year holiday seasons are worked out from `Today()`. Pass the time in instead (`ShouldFireAt`, `CheckActiveAt`, `GetNextStartAfter`, `DidFire(when)`): a fixed-date test that reads the clock starts failing once its date has passed (PR #34).

### Tests of the whole program
`tests/app/` (Linux only, a CMake project of its own) links every source of `xSchedule.cbp` and runs the real `xScheduleFrame`, never shown, on a temporary show folder: commands, playback, what a controller on 127.0.0.1 receives, sync, events, the web API, and saving and editing. The same CI job runs it.
```bash
cmake -S tests/app -B build-app-tests -G Ninja && cmake --build build-app-tests
xvfb-run -a ctest --test-dir build-app-tests --output-on-failure -j 4
```
- Put a test in `tests/unit/` when it can do without the window. This one is for what only shows when the parts work together.
- `Show` (`support/Show.h`) makes the show from a few lines of XML and turns the event loop: `s.Until(condition)` runs the program until something has happened. Only packets to 127.0.0.1, and ports from `FreePort()`; the tests of protocols with a fixed port get the `[port]` tag. No FPP listener, so no FPP events or FPP remote mode: it answers every FPP device on the network that asks who is there. In the other FPP modes the main window announces itself to the network once a minute: call `KeepFppPingsIn()` first. The FPP broadcast and multicast masters and the Art-Net master always send to the whole network, so they have no test here.

### Caches on GitHub Actions
Pushes and pull requests reuse earlier work; the nightly unit tests, the nightly installer, releases, the weekly Ubuntu CI and every run started by hand compile everything. When you change one of these, keep the key complete, so nothing outdated is used:
- Compiler output (`ccache-*`): ccache itself compares the source, the headers it included, the options and the compiler. A new header that hides another one of the same name is not noticed; the builds from scratch find that. On Windows `ci_scripts/install_ccache.ps1` installs it and gives it a name for the whole compiler, because it only looks at `cl.exe`; `build_scripts/msw/ccache.props` puts it in front of the compiler for `win_CI.yml`.
- The wxWidgets that Ubuntu CI builds (`wx-*`): the commit of its tag, the Makefile, the compiler and the installed libraries.
- The Windows dependency bundle (`xl-deps-*`): its version and SHA-256, and the script that unpacks it (`ci_scripts/deps_cache_key.ps1`).

GitHub keeps 10 GB for the repository and drops what wasn't used for longest. A cache saved on a pull request can't be read by any other, so only `main` saves the large ones.

### wxSmith Generated Code
Some dialogs use wxSmith (wxWidgets RAD tool). Generated code is delimited by `//(* ... //*)` guards in `.cpp`/`.h` files. **Any changes within these guards MUST also be reflected in the corresponding `.wxs` file** in `xSchedule/wxsmith/`. Otherwise the changes will be overwritten the next time the `.wxs` file is opened in wxSmith.

### Adding New Source Files
When adding new `.cpp`/`.h` files, the following project files must be updated manually:
- **`xSchedule/xSchedule.cbp`** — add `<Unit filename="...">` entries (used by Linux build via cbp2make)
- **`xSchedule/xSchedule.vcxproj`** — add `<ClCompile>` for `.cpp` and `<ClInclude>` for `.h`
- **`xSchedule/xSchedule.vcxproj.filters`** — add corresponding filter entries

## Repository Structure

- **`xSchedule/`** — application source files with subdirectories:
  - `PlayList/` — playlist management (141 files)
  - `events/` — event handling system (52 files)
  - `RemoteFalcon/` — Remote Falcon plugin (builds as DLL/SO)
  - `xSMSDaemon/` — SMS notification plugin (builds as DLL/SO)
  - `wxHTTPServer/` — embedded HTTP server for web UI
  - `wxMIDI/` — wxWidgets MIDI wrapper
  - `libltc/` — libltc 1.3.2 (SMPTE timecode). Linux links the system `libltc`; Windows compiles these sources into xSchedule (the xLights dependency bundle does not provide it). Same code as the `xLightsSequencer/libltc` fork used previously, which only added Windows build files.
  - `portmidi/` — PortMidi 217 (used by `wxMIDI/`). Linux links the system `libportmidi`; Windows compiles the `pm*`/`pt*` sources into xSchedule with `UNICODE` undefined (217 uses the ANSI MMSystem structs).
  - `Xyzzy/` — configuration/sample data
- **`xlights/`** — git submodule pointing to the xLights repository, providing:
  - `xlights/src-core/outputs/` — all output protocol implementations
  - `xlights/src-core/controllers/` — controller hardware handlers
  - `xlights/src-core/utils/` — shared utilities (UtilFunctions, CurlManager, FileUtils, etc.)
  - `xlights/src-core/media/` — AudioManager, VideoReader, FFmpeg/SDL audio and video backends
  - `xlights/src-core/render/` — FSEQFile, SequenceData
  - `xlights/src-ui-wx/shared/utils/` — shared wxWidgets UI utilities (wxUtilities, xLightsTimer)
  - `xlights/dependencies/vamp-hostsdk/` — Vamp audio analysis plugins
  - `xlights/common/` — base application framework
  - `xlights/include/` — shared headers, icons
  - `xlights/dependencies/` — pugixml, spdlog submodules
- **`controllers/`** — local copies of the `.xcontroller` hardware-definition XML files, bundled by the Windows installer into `{app}/controllers` so a standalone xSchedule install works without xLights also being installed (see note below). Runtime code that reads this folder (`ControllerCaps::LoadControllers()`) lives in `xlights/src-core/controllers/ControllerCaps.cpp`.
- **`bin/`** — xScheduleWeb directory, desktop files
- **`images/icons/`** — application icons for Linux

### Include Path Mapping
xSchedule source files reference shared code via `../xlights/` paths:
- `#include "../xlights/src-core/utils/UtilFunctions.h"`
- `#include "../xlights/common/xlBaseApp.h"`
- `#include "../xlights/src-core/outputs/OutputManager.h"`

### Shared xLights code hooks
xSchedule compiles selected xLights sources directly and must provide a few things the xLights app normally does:
- `xSchedule/xScheduleConfig.cpp` implements `GetXLightsConfig()`/`XLightsConfigAdapter` (declared in `xlights/src-ui-wx/settings/XLightsConfigAdapter.h`) on top of xSchedule's own config (`wxConfigBase::Get()`), so shared code never writes into xLights' `settings.json`.
- xSchedule's own settings live in a JSON file, not the registry (issue #38). `JsonConfig` (`xSchedule/JsonConfig.h`) is a `wxConfigBase` that `xScheduleApp::OnInit()` installs with `InstallJsonConfig("settings.json", "xSchedule")`, so `wxConfigBase::Get()` works unchanged. The file is `%APPDATA%\xSchedule\settings.json` on Windows and `~/.config/xSchedule/settings.json` on Linux. On first run it copies the old `wxConfig` settings in and leaves them where they were. On Windows each plugin installs its own file (`RemoteFalcon.json`, `xSMSDaemon.json`) and reads xSchedule's settings with `ReadXScheduleSetting()`. On Linux a plugin shares xSchedule's config. Don't create a `wxConfig("xSchedule")` directly. `ReadXLightsSetting()` reads xLights' own settings (e.g. `LastDir`) from its `settings.json`, falling back to legacy `wxConfig("xLights")`.
- `xScheduleApp::OnInit()` calls `SetMainThreadId()`, `GetResourcesDirectory()` (required by `ControllerCaps` to find `controllers/`), and installs the `AppCallbacks` handlers.
- `xSchedule/DiscoveryStub.cpp` stubs the `Discovery` symbols referenced by some output classes.

## Code Style

- C++20 with GNU extensions (`-std=gnu++20`)
- 4-space indentation, no tabs
- No column limit (ColumnLimit: 0)
- Opening braces on same line (K&R style)

- **Strings**: Use `std::string` instead of `wxString`. Convert at wx API boundaries with `.ToStdString()` / `wxString(str)`. A `std::string` holds UTF-8, as in xLights: on Windows `xSchedule/xSchedule.manifest` makes UTF-8 the process code page, so these conversions, `fopen` and FFmpeg all agree on file names such as "Bublé" (issue #47). Keep that manifest in the build.
- **Collections**: Use `std::vector`, `std::map`, etc. instead of `wxArrayString`, `wxList`, etc.
- **Exceptions**: Do NOT use `std::stoi`, `std::stol`, `std::stod` — they throw on invalid input. Use `std::strtol`, `std::strtod` instead.
- **File existence checks**: Use `FileExists()` from `ExternalHooks.h` instead of `std::filesystem::exists()`.

## UI Guidelines

xSchedule is a wxWidgets app and should look and behave like a native app on each platform. Ideas from other forks or designs are welcome, but implement them with standard wx means.

- **Native controls only.** Use the stock wx controls (`wxDatePickerCtrl`, `wxTimePickerCtrl`, `wxListCtrl`, `wxChoice`, `wxButton`, ...). Do not replace them with custom-drawn or owner-drawn widgets, generic versions (`wxDatePickerCtrlGeneric`, `wxGenericCalendarCtrl`), or home-made composites just to change their look. If a native control misbehaves (e.g. in dark mode), fix it in our wxWidgets fork rather than working around it in xSchedule.
- **No new palettes or hard-coded colours.** Don't add theme/palette tables or literal RGB/`*wxBLACK`/`*wxBLUE`/`*wxRED` colours. Use system colours (`wxSystemSettings::GetColour(wxSYS_COLOUR_...)`) or the existing helpers in `xlights/src-ui-wx/shared/utils/wxUtilities.h` (`RedOrLightRed()`, `BlueOrLightBlue()`, `CyanOrBlue()`, `LightOrMediumGrey()`, `IsDarkMode()`). Don't encode state in a colour (e.g. reading a list item's text colour back to know if it is enabled); keep state in item data.
- **Use wxWidgets' dark mode.** Windows: `MSWEnableDarkMode()` in `OnInit`, honouring `IsSuppressDarkMode()` (plugins have their own wx copy and must do the same). Linux: follow the GTK theme. Don't build a separate dark theme.
- **Layout belongs in wxSmith.** Add/move controls and sizers in the `.wxs` + generated code, not at runtime (no `Detach`/`Reparent`/`Replace`/`Insert` surgery on wxSmith sizers, no menu items inserted in code for wxSmith menus). Let sizers size windows: avoid fixed `SetSize`/`SetMinSize`, and use `FromDIP`/`ToDIP` when a size really must be set or saved. No global event hooks that resize or restyle every dialog.
- **Threads.** Only touch the GUI from the main thread. Worker threads hand results back with `CallAfter`/`wxQueueEvent`, and never block the frame timer or UI thread on network, disk or process waits.
- **The frame tick runs on the main thread** (`xLightsTimer` posts it with `CallAfter`), so a slow `PlayListItem::Frame()`, video decode or window paint holds up the output to the lights.
- **No modal dialogs in plugins** (`ShowModal`, `wxMessageBox`). A plugin runs its own copy of wx, so a modal loop there stops xSchedule's event loop and no frames go out. Ask with a modeless window (`PluginTurnOffPrompt.h`).
- **Open text files for the user with `OpenTextFile()`** (`OpenTextFile.h`), not the command registered for `.txt` files (issue #31).

## Release Notes (README.txt)

`README.txt` contains ongoing release notes, below the "XSCHEDULE RELEASE NOTES" heading. When implementing new features or fixing bugs, add a single very brief summary line (no code) to the current release section:

```
    -enh (author)              Description of the enhancement
    -bug (author)              Description of the bug fix
    -change (author)           Description of the change
```

Keep descriptions brief (1-2 lines). Indent continuation lines to align with the description start. If the release at the top has a concrete date with no `?` in it, start a new release above it.

Write the entry for the user, not for the diff: describe what changed for someone using xSchedule, not which files moved. A pure refactor, build or test change with no user-visible effect gets no entry.

**Don't log fixes to unreleased work.** Users only see released versions. A bug in a feature or code path that first appears in the current, unreleased section never reached them, so its fix gets **no** `-bug` entry. Fix it, and if needed reword that feature's existing entry so it describes the finished behaviour. Before adding a `-bug` entry, check that the bug exists in the last release (`git log <release commit>..HEAD` to see whether the code is new). The same goes for a `-change` that only adjusts something new this release: fold it into that feature's entry instead. A fix that is partly to old behaviour and partly to new work gets an entry covering only the old part.

## User Manual (wiki)

The user manual is the GitHub wiki, https://github.com/xLightsSequencer/xSchedule/wiki. It is a separate git repo (`https://github.com/xLightsSequencer/xSchedule.wiki.git`, branch `master`); a push there is public at once. The pages are written for show owners, not developers: exact UI labels, no source paths. `_Sidebar.md` is the navigation and `Home.md` the index; add a new page to both.

When a change alters something a user sees (a dialog field, menu item, command, query, playlist item, event, option or default), update the matching wiki page as part of the same work, alongside the README.txt entry. A pure refactor or a fix that only makes the app match what the wiki already says needs no wiki edit. The wiki has no pull requests and shows only `master`, so draft the edit with the change and say in the PR when it goes live: "Wiki: push after merge" or, for text that would confuse users of the last release, "Wiki: push with the release". Push the first kind once the PR merges. Keep the second kind on a local branch `draft-<version>` of the maintainer's wiki clone (`xSchedule.wiki`, next to this repository; for 2027.01 the branch is `draft-2027.01-updated`). If a known bug makes a page wrong, add a short "Known problem" note linking the issue and remove it once fixed. Several open issues name the page to update when they are fixed. Commands and queries are also documented in `xSchedule/API Documentation.txt` (see Maintenance Notes); keep that and the wiki's Commands and REST-API pages in step.

## Cutting a Release

Versions are `YYYY.NN` (e.g. `2026.07`). The same string must appear in all of these, or the update check misfires (2026.06 shipped still reporting 2026.05.1, so installed copies kept offering an update):

1. **Check first:** the Windows and Linux CI builds and the unit tests are green on the commit to release, and `diff -rq controllers xlights/resources/controllers` is empty (re-copy if not; see Maintenance Notes).
2. **Bump the version** in one commit:
   - `xSchedule/xScheduleVersion.h`: `xschedule_version_string = "2026.07"`. This is what the app reports, and what the update check compares against the GitHub release tag.
   - `build_scripts/msw/xSchedule_common.iss`: `#define Version "07"` (and `Year` at a new year). This sets the installer's `AppVersion` and its file name, `xSchedule_2026_07.exe`.
   - `README.txt`: replace the release's `??? ??, 2026` with the date, e.g. `Dec 15, 2026`.
3. **Tag and push:** `git tag 2026.07 && git push origin 2026.07`. Use the bare version (no `v` prefix), because the update check compares tag names with `xschedule_version_string`. Any pushed tag starts a release, so don't push stray tags.
4. **Push the wiki draft** once the release is published: in the wiki clone, `git fetch origin`, `git rebase origin/master draft-<version>` and `git push origin draft-<version>:master` (see User Manual above for the branch).

Pushing the tag runs `.github/workflows/Ubuntu_Window_Release.yml`, which builds the tagged commit and attaches the files to a GitHub release named after the tag (created if needed):
- **Windows:** `build_xSchedule_x64.cmd` plus Inno Setup (`xSchedule_64bit.iss`) produce `xSchedule_2026_07.exe`.
- **Linux:** `build_scripts/linux/build_appimage.sh` runs in `ghcr.io/xlightssequencer/xlights-build-docker:master` on `ubuntu-24.04` and `ubuntu-24.04-arm`, producing `xSchedule-2026.07-x86_64.AppImage` and `xSchedule-2026.07-aarch64.AppImage`. The image is multi-arch and maintained in `xLightsSequencer/xlights-build-docker`. Its `Recipe.xSchedule*` scripts clone the default branch, so the release doesn't use them.

To try the AppImages before tagging, run the "Linux Docker Manual" workflow (`docker_manual.yml`), which uploads both as artifacts. The `nightly` prerelease is rebuilt from `main` each night there were commits by `win_nightly.yml`: the Windows installer plus `xSchedule-nightly-<sha>-x86_64/aarch64.AppImage`. It is still published if only the Windows build succeeds.

**Update check** (`xScheduleFrame::CheckForUpdate`): reads the latest few releases from the GitHub API and skips drafts, prereleases and `nightly`. It offers the newest release whose assets include a file ending in `.exe` on Windows, or `-x86_64.AppImage` / `-aarch64.AppImage` on Linux, when that release's tag is newer than `xschedule_version_string`. So keep those asset name endings, and keep tags and the version string identical.

After the release, the next README section (`2026.08  ??? ??, 2026`) is started by whoever adds the first entry (see Release Notes above).

## Key Dependencies

wxWidgets 3.4 (custom fork `xLightsSequencer/wxWidgets`; tag pinned by `xlights/ci_scripts/deps_version.txt`, used by both the Linux Makefile and the Windows dependency bundle), spdlog, libcurl, pugixml, FFmpeg, SDL2, PortMIDI, libltc, zstd, nlohmann/json.

## Maintenance Notes

- **`controllers/` is a hand-maintained duplicate of `xlights/resources/controllers/`.** It was added (2026-08) to fix a standalone-install bug (xSchedule issue #13: installer never packaged a `controllers` folder, so `ControllerCaps::LoadControllers()` logged "Controllers folder not found" and every controller showed disconnected). Deliberately NOT sourced from the `xlights` submodule at install/build time, to avoid depending on upstream xLights changes/PRs for an xSchedule-only bug fix. Consequence: when upstream xLights adds a new controller vendor or edits an existing `.xcontroller` file, this copy does not pick it up at build time. The weekly "Follow xLights releases" workflow (`xlights_update.yml`) opens a PR for each new xLights release that moves the submodule and applies that release's `.xcontroller` changes to `controllers/` as a patch, so xSchedule-only edits survive. If the patch doesn't apply, the PR says so and the copy must be resynced by hand. Still check `diff -rq controllers xlights/resources/controllers` before cutting an xSchedule release (last resynced with xLights 2026.22). The workflow rewrites that version in parentheses, so keep its wording. The Windows installer and Linux `make install` both ship this folder.
- **The web/API documentation lives at `xSchedule/API Documentation.txt`** (next to `Plugin Documentation.txt`). It was moved from the `xlights` submodule's `documentation/xSchedule API Documentation.txt`, which is no longer maintained for xSchedule — don't edit or reference that copy. Update our copy whenever commands (`CommandManager.cpp`), queries (`ScheduleManager::Query`/`IsQuery`), stash/login/plugin endpoints or websocket handling (`WebServer.cpp`) or their JSON replies change. Neither the Windows installer nor `make install` ships it.
