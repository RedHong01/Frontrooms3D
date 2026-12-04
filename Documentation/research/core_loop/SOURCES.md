# Core loop audit · sources ledger

One row per source used in `10_audit.md`. Every source is the project's own; no web source was used.

**How each source was read:**
- On 2026-12-03, by the read-only audit workflow `wf_2c623c48-136` (7 readers, 5 lenses, 5 adversarial verifiers, 1 completeness critic).
- The load-bearing code lines were then re-read by hand.
- The workflow's raw results stay outside the repo.

## 1. Project sources

| ID | Source | Where | Read | Used for |
|---|---|---|---|---|
| S1 | Figma Slides "FrontRooms": the dev-log deck. Project 1 Razor & Outline (Week 1, 2026-09-24), sound research (Week 2, 2026-10-02), Project 2 Razor & Outline (Week 9, 2026-11-12). 30 slides, 2 of them hidden | Figma (owner's file) | 2026-12-03 | razor, room loop, goals, schedule, player-says criteria |
| S2 | Figma design file "Undergoing Game Projects", page "Indivicual Game Project": Developer Diary #1 (2026-09-24), #2 (2026-10-02), #3 (2026-10-15 playtest, 9 players), #5 (2026-10-22) | Figma (owner's file) | 2026-12-03 | playtest numbers and quotes, the changes after the playtest |
| S3 | Game code at db9d89d0 (2026-11-15). HEAD b73c7816 (2026-12-03) changes only `.gitignore` | `Assets/Scripts`, `Assets/Levels/FrontRoomsLevel0.asset`, `ProjectSettings/ProjectSettings.asset` | 2026-12-03 | every `path:line` in the audit |
| S4 | `Documentation/system_design/systems.json` (2026-11-04b) | repo | 2026-12-03 | system statuses, decisions A and C |
| S5 | `Documentation/RELAY_PURSUIT_REDESIGN.md` | repo | 2026-12-03 | pacing goal G8, Arrive rules, tier table |
| S6 | `Documentation/research/tutorial/10_proposal.md`, `20_requests.md`, `30_playtest_plan.md` | repo | 2026-12-03 | onboarding lessons, test protocol |
| S7 | `Documentation/research/narrative/40_floors_exit_tutorial_strings.md` | repo | 2026-12-03 | fiction limits: no call box, depth as a score, the far door |
| S8 | `Verification/relay-baseline/onboard-20261030`, `v4b-20261030` and `v2smoke-20261030` (SUMMARY.md and run JSON) | repo | 2026-12-03 | bot timings and the Relay's time on the map |
| S9 | The owner's brief in chat, 2026-12-03: the game is too linear, onboarding is half built, players call it a "walking simulator" | chat | 2026-12-03 | the questions the audit answers |

## 2. Not available

- `Documentation/Takeover_2026-10-18/START_HERE.md` in the course folder is not on this machine. The progress ledger and the per-line handoff files were not read.
- No human playtest after 2026-10-15 is recorded in the repo.
