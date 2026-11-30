# PC1: Progressive's year and lineup readiness

The observations and baseline fixture below describe PC1 at `0c766f0`. The subsequent display fix reads the reported year and applies historical branding in the overlay. The market-readiness decision still applies. [Current ledger](PROGRESS.md)

## Decision

**The career owner is authoritative for the year. The inspected contracts do not establish when its lineup has finished applying.** PC2 must keep an unresolved career pending until it can verify that second condition. Neither a convincing match to a historical grid nor a fixed delay supplies the missing guarantee. A legitimate final-year handoff and an early stock grid can look identical.

### Inputs and their scope

| Input | What the consumer can establish | Limitation |
| --- | --- | --- |
| Swofty career context and current round | Use the loaded slot's career ID, the exact data group `f1_career_sw_progressive`, and the championship's zero-based season index. Round numbers are one-based. Rebind on career or season change. | A tracker key based on the driver can cover more than one slot. Index zero alone says nothing about the chosen starting year. |
| Owner's `report_season(year, season_index)` and `career.season.start` | The core accepts an addon-owned career's year from its owner. The typed start payload contains year and index; the enclosing career context supplies identity. | A start notification can precede seat application. On a resumed, already-started year the core accepts the report without replaying the notification. A bare event or stale cached year is insufficient. |
| Target addon `swofty.swofty-seasons-progressive` 0.8.12 | Its packaged README describes applying the lineup at the first HQ with the race calendar. An archived session shows it registering `swofty-progressive.history` v1 and defining the cancellable `swofty.swofty-seasons-progressive.season.apply` hook. | The inspected package contains no consumer header or documented success/replay contract for these surfaces. Registration alone does not establish a post-success notification, a current-slot query, or the payload layout. Do not call guessed ABIs or read the owner's private save format. |
| Progressive's static `data/years.json` | `slots[]` maps slot numbers to stable market team IDs. `seasons[year].teams[]` supplies slot, display name, code, pace and driver seats/looks; `changes[]` can supply replacement looks. `pool[]` maps driver labels, stat IDs and appearances. Silly Season builds separate driver and appearance indices. | This is the catalogue of possible seasons. It carries no loaded-slot identity, current index, selected year or apply-completion flag. The team name/code fields Silly Season consumes do not set badge colors. |

The checked package covers 2010–2026 and requires launcher 1.10.15 or later. Its catalogue SHA-256 was `c8c7ee8b7ee75b60aa1567e31bf6ddd1534e93fdc6629b8e511178df0f6f7f82`. The examined EA session ran Swofty 1.10.82. The public manifest example describes a **different** provider, `swofty.progressive`, with data group `f1_career_progressive` and service `progressive.history`. The target package declares that provider incompatible. Its example headers cannot attest to the target's behavior. [Career lifecycle](https://launcher.swofty.net/std/systems/career.html#when-a-season-starts) · [C ABI](https://launcher.swofty.net/std/abi.html) · [Manifest example](https://launcher.swofty.net/std/manifest.html) · [Bundled event and operations](../native/include/swofty/systems/career.hpp) · [Career context](../native/include/swofty/events.hpp)

## Observed order on the EA build

One archived November 30 session of a newly created 2017 career yielded the following sequence on the same slot, season index zero. Elapsed times are relative to the first observation. No player identifiers or raw session files are included.

| Elapsed | Observation |
| --- | --- |
| 0 ms | Silly Season matched 21 of 22 seats to 2026 and selected the final-season handoff. |
| 28 ms | Progressive recorded a 2017 starting year while the seats still represented 2026. |
| 752 ms | The core accepted Progressive's explicit year 2017 for index zero and reported a season start. |
| 1,143 ms | Progressive's lineup operation reported 34 seat writes and zero refusals. |

On a later load Silly Season restored year 2026, index zero and round two with historical mode disabled. The 2017 race grid could still arrive via normal HQ synchronization. These observations establish this race for the reported save; they are not a timing requirement for other careers. No game was launched or save modified for PC1.

## Why the wrong value survives

1. On a new market, `begin_market` starts with a negative season index. At an idle HQ, `detect_real_year` accepts at least six matching cars, at least 60% of the observed field and a lead of four over the runner-up. It counts appearances and falls back to the driver stat on a row without a look. Those thresholds measure resemblance, regardless of the owner's progress. [Detector](../native/src/history.inl) · [HQ and save lifecycle](../native/src/plugin.cpp)
2. `start_real_season` supplies a next season only below the catalogue's final year. `real_season` stores the selected year, sets `real` according to whether there is a next season, and prepares historical moves/changes. A premature 2026 selection hands control to the ordinary market. Subsequent real-grid reads update seats, but the initial detection branch no longer runs once the season index is set. `realign_year` expressly skips Progressive. [Market initialization and round/finalization branches](../native/src/market.cpp)
3. The save persists career, group, year, index, round, `real`, teams, planned historical changes and results. Reload restores those fields. The ordinary market can subsequently simulate F2, plan deals and retirements; PC1 does not attribute any specific transfer to this defect. A later repair has to preserve existing standings, per-round attribution, counts, player and history. Replaying the season to change its label could duplicate decisions.
4. Team slots stay stable across years. Grid cards, tables and banners take display name, code and color from the stored team. Historical setup applies names, codes and pace; it leaves color untouched. A chip draws the code in the stored color. Correcting the year and providing era colors are separate tasks. [Badge renderer](../native/src/hub.inl) · [Banners](../native/src/overlays.inl)

## PC2 handoff

Before treating an input as **ready**, verify a public, versioned contract for the actual provider that pairs successful lineup application with the current slot, season index and reported year, including resume, repeated HQ and a switch between slots. An alternative is a documented read-only snapshot with equivalent guarantees. The consumer must discard stale evidence on unload or mismatch. The known year report can anchor that investigation; it cannot authorize market advancement by itself. PC1 leaves the runtime detection, persistence and rendering unchanged.

## Reproduce the timing defect

On the historical PC1 checkout at `0c766f0`, run `native\build.bat plugin pc1` for the passing characterization. Running `native\build.bat plugin pc1-oracle` there exits 1 with five failed checks. It detects premature initialization on the default grid, the stale market and save after the historical rows arrive, and the same stale state after reload. The current branch uses `native\build.bat plugin pc2-grid` for independent lineup verification.

The fixture seeds a synthetic parsed catalogue and publishes seats through the fake game. It exercises HQ callbacks, F7 state and both save copies. A second career covers missing rows, five matching appearances, a tied 2017/2018 match and a complete field delivered in reverse order. Its Force India and Sauber labels update while their colors retain the baseline values. No owner completion event is simulated. A PC2 acceptance test will need a verified provider input before it can require the market to initialize.
