# Local backlog
No write authority to the upstream repository; issue_repository is null. Keep verified deferred findings here with evidence, severity, type, done criteria and disposition. Deduplicate, classify critical/high/medium/low, resolve blockers before close. Only publish to an explicitly approved user-owned fork and verify remote identity.
 
| Issue | Status | Evidence and closure condition |
| --- | --- | --- |
| PC-01 · High · Premature market initialization | Fixed in the local PC2 implementation. Live acceptance belongs to PC6. | The temporary stock grid and the stale round-three Sauber seat both keep the market pending. Correcting the field at the same HQ advances the verified slot once. [PC2 evidence](PROGRESS.md#pc2-lineup-readiness) |
| PC-02 · High · Persisted wrong market year and mode | Open, deferred to PC3 | Both synthetic save copies retained 2026 and ordinary market mode. The branding fix works on the existing EA save without migrating it. An idempotent repair must preserve rounds, points, history and player identity. |
| PC-03 · Medium · 2017 overlay branding | Resolved for the reported save | Fork PR #2 supplies historical names, badge codes and colors. Synthetic tests, bilingual previews and the user's EA check cover the reported case. Remaining cross-era and slot-switch coverage is tracked in PC4/PC5. |
| PC-04 · High · Season transitions and final handoff | Open, PC5 | Verify historical-to-historical rollover and a single handoff to the ordinary market at the final year, including reload. |

[Baseline reproduction](PC1.md) · [Delivery and EA verification](PROGRESS.md)
