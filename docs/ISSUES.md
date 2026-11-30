# Local backlog
No write authority to the upstream repository; issue_repository is null. Keep verified deferred findings here with evidence, severity, type, done criteria and disposition. Deduplicate, classify critical/high/medium/low, resolve blockers before close. Only publish to an explicitly approved user-owned fork and verify remote identity.
 
| Issue | Status | Evidence and closure condition |
| --- | --- | --- |
| PC-01 · High · Premature market initialization | Open, PC2 blocked | The default grid matched 2026 before Progressive applied 2017. The inspected 0.8.12 consumer surfaces lack a documented read-only grid verdict. Closure requires a fresh and reloadable owner result for the active slot, year, index and round, including the [round-three Sauber case](PROGRESS.md#pc2-lineup-readiness). |
| PC-02 · High · Persisted wrong market year and mode | Open, deferred to PC3 | Both synthetic save copies retained 2026 and ordinary market mode. The branding fix works on the existing EA save without migrating it. An idempotent repair must preserve rounds, points, history and player identity. |
| PC-03 · Medium · 2017 overlay branding | Resolved for the reported save | Fork PR #2 supplies historical names, badge codes and colors. Synthetic tests, bilingual previews and the user's EA check cover the reported case. Remaining cross-era and slot-switch coverage is tracked in PC4/PC5. |
| PC-04 · High · Season transitions and final handoff | Open, PC5 | Verify historical-to-historical rollover and a single handoff to the ordinary market at the final year, including reload. |

[Baseline reproduction](PC1.md) · [Delivery and EA verification](PROGRESS.md)
