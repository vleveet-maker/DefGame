# Requirements: DefGame

**Defined:** 2026-03-16
**Core Value:** Старые PC-игры должны выглядеть заметно лучше без такой задержки, которая делает игру неприятной.

## v1 Requirements

Requirements for initial release. Each maps to roadmap phases.

### Session

- [x] **SESS-01**: User can choose a configured target game and launch it through DefGame
- [x] **SESS-02**: User can choose the active GPU/device profile before the session starts
- [x] **SESS-03**: User can enter a short free-form visual style prompt before launching the session

### Pipeline

- [x] **PIPE-01**: DefGame can capture frames from a supported running game and keep a real-time session loop alive
- [x] **PIPE-02**: DefGame can run a low-step AI enhancement path and present the enhanced image on the main display
- [x] **PIPE-03**: DefGame can switch to a lighter fallback or bypass mode instead of hard-failing when the selected enhancement profile is too heavy

### Adaptive Quality

- [x] **ADAPT-01**: DefGame can choose quality presets based on detected GPU capability
- [x] **ADAPT-02**: DefGame can choose different quality presets based on the selected game or game class
- [x] **ADAPT-03**: User can see the FPS and latency metrics needed to judge whether the session is playable

### Compatibility

- [ ] **COMP-01**: DefGame can run stable launch/capture/present sessions for at least 2-3 target games from the initial list
- [ ] **COMP-02**: Shooter-oriented target sessions stay at or above 20 FPS on the RTX 4080M profile

## v2 Requirements

Deferred to future release. Tracked but not in current roadmap.

### Comparison

- **COMPA-01**: User can view the original image and the AI-enhanced image on separate monitors
- **COMPA-02**: User can enable a side-by-side comparison mode for visual evaluation

### Recording

- **RECD-01**: User can record comparison sessions for later review
- **RECD-02**: User can export short benchmark clips for before/after analysis

### Portability

- **PORT-01**: DefGame can run on non-NVIDIA GPUs through a vendor-neutral inference path
- **PORT-02**: DefGame can support a broader compatibility matrix beyond the initial personal target list

## Out of Scope

Explicitly excluded. Documented to prevent scope creep.

| Feature | Reason |
|---------|--------|
| Second-monitor comparison in v1 | Useful for demos, but it does not prove the main gameplay value |
| Built-in recording/export in v1 | Adds media tooling complexity before the core runtime is validated |
| AMD / vendor-neutral support in v1 | First release is intentionally optimized for the user's RTX 4080M hardware |
| Universal "all old games" compatibility | MVP must focus on a small, explicit target list |

## Traceability

Which phases cover which requirements. Updated during roadmap creation.

| Requirement | Phase | Status |
|-------------|-------|--------|
| PIPE-01 | Phase 1 | Complete |
| ADAPT-03 | Phase 1 | Complete |
| SESS-01 | Phase 2 | Complete |
| SESS-02 | Phase 2 | Complete |
| SESS-03 | Phase 2 | Complete |
| PIPE-02 | Phase 3 | Complete |
| PIPE-03 | Phase 3 | Complete |
| ADAPT-01 | Phase 4 | Complete |
| ADAPT-02 | Phase 4 | Complete |
| COMP-01 | Phase 5 | Pending |
| COMP-02 | Phase 6 | Pending |

**Coverage:**
- v1 requirements: 11 total
- Mapped to phases: 11
- Unmapped: 0

---
*Requirements defined: 2026-03-16*
*Last updated: 2026-03-17 after Phase 4 execution*
