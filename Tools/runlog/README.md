# Run log v2: the receiver and the pull tool

Owner: 玩家数据与遥测调研 (line `telemetry`). Rule 3 gives this line `Scripts/RunLog/*`, `Plugins/iOS/FrontRoomsRunLogNative.mm` and `Tools/runlog/*` (Red's words, 2026-12-09).
- The design is `Documentation/research/player_data/10_design.md`.
- The API for the other lines is `Documentation/research/player_data/CONTRACT.md`.

**How the pieces fit:**
- The game writes one folder per run: `runs/<yyyyMMdd-HHmmss>-<run>/` in the app's data folder.
- A TestFlight build sends each finished run to `worker/worker.js` once the player has agreed. That build is either an iOS TestFlight install or a Mac build with `playtest=1`.
- `pull.py` brings the runs down to `~/FrontRoomsPlaytest/testflight/`, outside this public repo.

## The receiver: a Cloudflare Worker with Workers KV

**Why KV and not R2:**
- R2 asks for a payment method even on its free tier.
- Workers KV's free plan does not.
- KV's free plan allows 1,000 writes a day, 100,000 reads a day, 1 GB stored, and 25 MiB per value (developers.cloudflare.com/kv/platform/limits). One run is one write of about 100 KB, so 18 testers fit with room to spare.

**One-time setup in the Cloudflare dashboard (Red, logged in; nothing to install):**
1. **Make the store.** Storage & Databases › Workers KV › Create a namespace named `frontrooms-runs`.
2. **Make the Worker.** Workers & Pages › Create › Worker, named `frontrooms-runlog`. Deploy the starter, then Edit code: replace everything with `worker/worker.js` and Deploy.
3. **Bind the store.** In the Worker, Settings › Bindings › Add › KV namespace, with variable name `RUNS` and namespace `frontrooms-runs`.
4. **Add the variables.** In Settings › Variables and Secrets, add:
   - `READ_KEY`, type Secret: a long random value of 16 characters or more, kept in Red's password manager. Anyone who has it can read the runs.
   - `DEVELOPER`: the developer name, as on the build.
   - `CONTACT`: the TestFlight feedback address.
   - `KEEP_UNTIL`: for example "the end of the Fall 2026 term".
5. **Pass on the URL.** The Worker's URL looks like `https://frontrooms-runlog.<your-subdomain>.workers.dev`. Give it to the line; it is not a secret. The line then sets in `Assets/Scripts/RunLog/Resources/FrontRoomsRunLogConfig.txt`:
   - `endpoint=<url>`
   - `privacy=<url>/privacy`
6. **Save the read key on the Mac.** Write `READ_KEY` into `~/.frontrooms_runlog_key` (one line), then run `chmod 600 ~/.frontrooms_runlog_key`.

**Check that the Worker is up:** open `<url>/privacy` in a browser and read the notice.

**Routes:**

| Route | Who | What |
|---|---|---|
| `POST /v1/runs` | the game | one gzipped container (headers `X-FR-App: frontrooms`, `X-FR-Run`, `X-FR-Install`, `X-FR-Build`, `X-FR-Platform`, `X-FR-Enc`, `X-FR-Schema`); 4 MB at most; 204 on success |
| `GET /privacy` | anyone | the notice the consent card links to, in English and 简体中文 |
| `GET /v1/list` | Red, with `Authorization: Bearer <READ_KEY>` | stored keys `run/<yyyymmdd>/<install8>/<run>` with metadata |
| `GET /v1/get?key=` | Red, same | one stored container |
| `POST /v1/delete?install=<8 hex>` | Red, same | deletes every run of one install (a player's deletion request) |

The sender's IP address is never stored, and nothing is logged.

## The container (FRRUN1)

- `FRRUN1` and LF.
- Then, per file: `name`, TAB, the byte length, LF, the bytes, LF.
- The files are `run.json`, `survey.json`, `events.csv`, `trace.csv` and `v1_events.csv`.
- The whole container is gzipped when `X-FR-Enc` is `gzip`.

## Pulling and listing

```
python3 Tools/runlog/pull.py                    # download new runs, then print the table
python3 Tools/runlog/pull.py --table            # list what is already downloaded
python3 Tools/runlog/pull.py --table --out <a runs/ folder copied from a device through Files or Finder>
```

- The table shows one row per run: start, install, device, build, outcome, deepest floor, minutes, legs, the lost watch's highest stage, and the answers.
- Players are numbered P01, P02 and so on in any write-up. Names never go next to install numbers in the repo.
