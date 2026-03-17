# Phase 2: Session Shell - Research

**Researched:** 2026-03-17
**Domain:** Windows-native launcher UX, adapter/device-profile selection, and session orchestration
**Confidence:** MEDIUM

## Summary

Phase 2 should turn the existing measurable runtime into a user-controlled shell without dragging the project into a heavyweight UI or installer story too early. The safest path is a dedicated `defgame_launcher` executable built with standard Win32 controls, a simple game catalog loaded from `config/games.ini`, DXGI-based GPU enumeration for adapter/device-profile selection, and a session orchestrator that launches both the selected game and the existing `defgame_app`.

The key product decision for this phase is to treat the selected GPU as a DefGame device-profile choice, not as a promise that Windows will force the game onto a different adapter. DXGI adapter enumeration is reliable for showing the user what hardware exists and for deriving quality tiers, but OS-level GPU routing is a separate compatibility concern and should not block the shell. The shell should persist a concrete launch manifest for later phases, use `CreateProcessW` for launch flow, and bind child processes to a Job Object so teardown is predictable.

**Primary recommendation:** Build a separate Win32 launcher with `games.ini` catalog loading, DXGI adapter enumeration, free-form style prompt capture, and a session orchestrator that writes `build/session/active-session.json` before launching the game plus baseline runtime.

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|-----------------|
| SESS-01 | User can choose a configured target game and launch it through DefGame | A launcher executable, INI-backed game catalog, and `CreateProcessW` session orchestration provide the shell and launch path |
| SESS-02 | User can choose the active GPU/device profile before the session starts | DXGI adapter enumeration plus a derived quality tier model provides a concrete device-profile selection step |
| SESS-03 | User can enter a short free-form visual style prompt before launching the session | A standard Win32 edit control is enough for phase 2 and keeps prompt capture lightweight and testable |
</phase_requirements>

## Standard Stack

### Core

| Library | Version | Purpose | Why Standard |
|---------|---------|---------|--------------|
| Win32 common controls | Windows desktop API | Launcher window, combo boxes, edit field, buttons, status text | Smallest dependency footprint for a Windows-first native shell that matches the current codebase |
| DXGI 1.6 adapter enumeration | Current Windows SDK | GPU listing and high-performance adapter ordering | `IDXGIFactory6::EnumAdapterByGpuPreference` provides an official way to rank adapters by GPU preference |
| `CreateProcessW` + Job Objects | Current Windows SDK | Launch target game and runtime, manage child lifetime | Keeps session start/stop explicit and avoids orphaned helper processes |
| INI catalog + JSON launch manifest | Win32 INI APIs + internal serializer | Human-editable game list and machine-readable active session handoff | Avoids a new parser dependency while still producing a structured artifact for later phases |

### Supporting

| Library | Version | Purpose | When to Use |
|---------|---------|---------|-------------|
| `IDXGIAdapter1::GetDesc1` | Current Windows SDK | Adapter description, vendor/device IDs, dedicated memory | Use for populating user-visible GPU entries and deriving profile tiers |
| `GetPrivateProfileStringW` / `WritePrivateProfileStringW` | Win32 profile APIs | Load per-game shell config from `games.ini` | Use for the fixed, small v1 catalog and user-editable paths |
| CMake + CTest | Current stable 3.x line | Launcher/session smoke automation | Extend the existing smoke path instead of inventing a second harness |
| Existing `defgame_app` CLI | In-repo runtime | Runtime side of the session | Keep the shell separate from the baseline runtime and pass launch metadata explicitly |

### Alternatives Considered

| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| Win32 controls | Dear ImGui or WPF | Richer UI faster, but adds heavy dependencies or a second runtime stack before the shell is proven |
| INI catalog | JSON + third-party parser | More flexible schema, but phase 2 does not need an extra dependency just to store a small target-game list |
| Device-profile selection | Attempt to force OS GPU routing immediately | Much riskier and less deterministic than simply surfacing adapter choice and using it for quality/profile logic |

## Architecture Patterns

### Recommended Project Structure

```text
config/
`-- games.ini                 # configured target games for the launcher

src/
|-- launcher/                 # DefGame shell window and CLI entry
|-- config/                   # INI-backed game catalog loading
|-- gpu/                      # DXGI adapter enumeration and tier derivation
|-- session/                  # launch request + orchestration
|-- runtime/                  # existing runtime, extended with session metadata
`-- tests/smoke/              # launcher boot + session launch smoke
```

### Pattern 1: Separate Launcher Executable

**What:** Add `defgame_launcher` rather than bolting launcher UI onto `defgame_app`.
**When to use:** Immediately in phase 2.
**Why:** The baseline runtime should stay focused on capture/present; the shell needs different startup behavior and different smoke contracts.

### Pattern 2: Device Profile Derived from Real Adapter Data

**What:** Enumerate adapters through DXGI, display real descriptions, and derive a DefGame quality tier from dedicated VRAM.
**When to use:** During launcher bootstrap.
**Why:** It satisfies the user-facing GPU selection requirement while also establishing the exact metadata later adaptive phases will need.

### Pattern 3: Persist Session Intent Before Launch

**What:** Write a single `active-session.json` manifest containing game, adapter/profile, prompt, capture mode, and runtime arguments before any child process starts.
**When to use:** On `Start`.
**Why:** It creates an auditable handoff between the shell and later runtime/AI phases and makes smoke automation much easier.

### Anti-Patterns to Avoid

- **Trying to solve vendor routing in phase 2:** surface adapter choice and quality implications now; leave OS-level forcing to a later compatibility phase if needed.
- **Embedding complex UI frameworks just for a form:** phase 2 needs a reliable shell, not a polished cross-stack GUI.
- **Launching children without lifecycle ownership:** if the shell starts a game and runtime, it must also be able to clean them up deterministically.

## Don't Hand-Roll

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| GPU discovery | Custom PCI scraping or registry parsing | DXGI factory + adapter descriptors | Official API already exposes adapter ordering and memory details |
| Process lifetime management | Ad-hoc polling with no ownership | Job Objects plus explicit process handles | Better cleanup behavior and simpler smoke assertions |
| Catalog persistence | Hard-coded game list in launcher code forever | `config/games.ini` + small loader | Keeps the target list editable without adding a parser dependency |
| Session handoff | Implicit globals or hidden CLI magic | `active-session.json` + explicit runtime flags | Easier to test, log, and evolve in later phases |

**Key insight:** Phase 2 is successful when the shell makes the runtime intentional and reproducible, not when it becomes a full-featured game manager.

## Common Pitfalls

### Pitfall 1: Confusing GPU Selection with Guaranteed Game Routing

**What goes wrong:** The launcher promises that selecting a GPU means Windows will definitely run the game there.
**Why it happens:** Adapter selection and OS routing get conflated.
**How to avoid:** Label the choice as the active DefGame device profile, use it for quality decisions and reporting, and treat hard routing as future compatibility work.
**Warning signs:** Launcher copy or logs imply guaranteed adapter binding without any platform enforcement.

### Pitfall 2: Overloading the Runtime with Launcher Responsibilities

**What goes wrong:** `defgame_app` grows UI concerns, catalog loading, and launch orchestration until it becomes difficult to test.
**Why it happens:** Reusing the only executable feels cheaper.
**How to avoid:** Keep `defgame_launcher` responsible for shell/state capture and `defgame_app` responsible for runtime execution.
**Warning signs:** Runtime CLI parsing starts accumulating launcher-only switches that are never used during direct runtime tests.

### Pitfall 3: Shell UI That Cannot Be Automated

**What goes wrong:** The launcher works manually but there is no stable smoke path for CI or quick feedback.
**Why it happens:** UI is treated as purely interactive.
**How to avoid:** Add hidden/headless test hooks such as `--smoke-dump-state` and `--auto-start`.
**Warning signs:** The only way to verify launcher behavior is "click around and see."

### Pitfall 4: Child Processes Outlive the Shell

**What goes wrong:** The fake game or runtime keeps running after the launcher exits or crashes.
**Why it happens:** Child process handles are dropped without a session ownership model.
**How to avoid:** Create a Job Object for each session and assign both game and runtime child processes to it.
**Warning signs:** Repeated smoke runs leave stray helper processes behind.

## Code Examples

### Catalog Contract

```cpp
struct ConfiguredGame {
  std::wstring id;
  std::wstring display_name;
  std::wstring exe_path;
  std::wstring working_dir;
  std::wstring launch_args;
  std::wstring capture_source;
  std::wstring preferred_backend;
  std::wstring default_profile;
};
```

### Session Request Contract

```cpp
struct SessionLaunchRequest {
  std::wstring game_id;
  std::wstring game_title;
  std::wstring exe_path;
  std::wstring working_dir;
  std::wstring launch_args;
  std::wstring gpu_display_name;
  std::wstring gpu_quality_tier;
  std::wstring style_prompt;
  std::wstring capture_source;
  std::wstring backend;
};
```

## State of the Art

| Old Approach | Current Approach | Impact |
|--------------|------------------|--------|
| One runtime entrypoint for everything | Dedicated launcher executable plus baseline runtime executable | Cleaner boundaries, easier smoke coverage, and less startup coupling |
| Manually guessed GPU tiering | DXGI adapter enumeration with explicit metadata | More honest user feedback and better setup for later adaptive rules |
| Launch intent hidden in UI state | Persisted active-session manifest | Better observability and easier session replay/debugging |

## Open Questions

1. **Should Phase 2 remember the user's last game/profile/prompt?**
   - What we know: it would improve usability for a personal-use shell.
   - What's unclear: whether that belongs in Phase 2 or later polishing.
   - Recommendation: keep the first pass stateless except for the active session manifest; add persisted recents only if implementation stays small.

2. **Do target games need per-title shell overrides now or later?**
   - What we know: some titles may need launch arguments or capture/backend overrides.
   - What's unclear: how many such quirks appear before Phase 5 compatibility work.
   - Recommendation: reserve keys for `launch_args`, `capture_source`, and `preferred_backend` in `games.ini` now, even if most entries use defaults.

3. **Should the launcher write only JSON or also a human-readable log?**
   - What we know: JSON is ideal for smoke and later automation.
   - What's unclear: whether phase 2 needs richer user-facing diagnostics.
   - Recommendation: use JSON for the launch manifest/report and rely on stdout/status text for the rest.

## Validation Architecture

### Test Framework

| Property | Value |
|----------|-------|
| Framework | CTest (from CMake) |
| Config file | `CMakeLists.txt` |
| Quick run command | `ctest --test-dir build --output-on-failure -L smoke -C Debug` |
| Full suite command | `ctest --test-dir build --output-on-failure -C Debug` |

### Phase Requirements -> Test Map

| Req ID | Behavior | Test Type | Automated Command | File Exists? |
|--------|----------|-----------|-------------------|--------------|
| SESS-01 | Launcher loads a configured game catalog and can start a test session | smoke | `ctest --test-dir build --output-on-failure -R smoke_session_launch -C Debug` | no - created in phase |
| SESS-02 | Launcher shows at least one DXGI adapter-derived device profile entry | smoke | `ctest --test-dir build --output-on-failure -R smoke_session_shell_boot -C Debug` | no - created in phase |
| SESS-03 | Launcher captures and forwards a free-form style prompt | smoke | `ctest --test-dir build --output-on-failure -R smoke_session_launch -C Debug` | no - created in phase |

### Sampling Rate

- **Per task commit:** `ctest --test-dir build --output-on-failure -L smoke -C Debug`
- **Per wave merge:** `ctest --test-dir build --output-on-failure -C Debug`
- **Phase gate:** both session-shell smoke tests green plus one headless launcher run that writes a launch report

### Wave 0 Gaps

- `tests/smoke/session_shell_boot_smoke.cpp` - proves launcher catalog/profile/prompt contract
- `tests/smoke/session_launch_smoke.cpp` - proves orchestrated launch and session manifest/report contract
- `tests/fixtures/fake_game.cpp` - deterministic target-process fixture for session launch smoke

## Sources

### Primary (HIGH confidence)

- Microsoft Learn: `IDXGIFactory6::EnumAdapterByGpuPreference` - https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_6/nf-dxgi1_6-idxgifactory6-enumadapterbygpupreference
- Microsoft Learn: `IDXGIAdapter1::GetDesc1` - https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgiadapter1-getdesc1
- Microsoft Learn: `CreateProcessA/W` - https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessa
- Microsoft Learn: Job Objects overview - https://learn.microsoft.com/en-us/windows/win32/procthread/job-objects
- Microsoft Learn: Combo Boxes - https://learn.microsoft.com/en-us/windows/win32/controls/combo-boxes
- Microsoft Learn: Edit Controls - https://learn.microsoft.com/en-us/windows/win32/controls/edit-controls

### Secondary (MEDIUM confidence)

- Phase 1 summaries in `.planning/phases/01-baseline-capture/01-01-SUMMARY.md` and `.planning/phases/01-baseline-capture/01-02-SUMMARY.md`
- Current runtime/build shape in `CMakeLists.txt`, `src/app/main.cpp`, and `src/runtime/runtime_app.cpp`

## Metadata

**Confidence breakdown:**
- Standard stack: HIGH - based on official Windows desktop APIs for adapter enumeration, Win32 controls, and process management
- Architecture: MEDIUM - the launcher/runtime split is strongly justified, but exact per-game orchestration details still need implementation validation
- Pitfalls: HIGH - the main shell risks are structural and directly tied to platform behavior

**Research date:** 2026-03-17
**Valid until:** 2026-04-16
