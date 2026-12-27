# Test matrix and release evidence

All real boot combinations are **untested** in this repository. A simulated pass never counts as a hardware pass.

| Scenario | Acceptance condition |
|---|---|
| Windows alone or Linux alone | Existing path remains accessible, no invented entries. |
| Windows + Ubuntu | Either boots by keyboard. No auto-start in wait mode. |
| Windows + Fedora + Ubuntu | All three launch, and a one-time override leaves the saved default intact. |
| Two similar Linux installs, removable disk | Entries stay distinct. Removal produces an unavailable state, not an incorrect target. |
| Updates before login | All healthy restarts follow the updating OS. The previous menu returns after verified completion. |
| Failed update or damaged state | Escape to recovery, no endless retries, no unapproved loader replacement. |
| BitLocker, LUKS, Secure Boot | Detect uncertainty, decline unsafe changes, preserve vendor recovery. No private material in logs. |
| Desktop time | Alternate systems twice. With working NTP, agree within 5 seconds after sync. Show offline or stale status honestly. |
| Wireless | Retry allowed devices only. Test off, blocked, paired, unpaired and airplane mode. Login never waits indefinitely. |
| Visuals | 800×600, 1080p, 1440p, 4K, scaled text, keyboard only, high contrast, reduced motion, long names and non-Latin text. |
| Rollback | Restore settings and verify checksums. Recovery remains reachable without the companion. |

Record release identifier, firmware family, OS builds, disk layout, security mode, expected and observed outcome, recovery result and reviewer. Remove serial numbers, keys and personal paths. Publish results with each release.

## Automated checks (run locally & in CI)

```bash
python3 -B tests/check.py
python3 -B tests/core_check.py
python3 -B tests/direct_check.py
python3 -B tests/health_check.py
python3 -B tests/lifecycle.py
python3 -B tests/live_check.py
python3 -B tests/grub_check.py
python3 -B tests/service_check.py
node --check live.js
bash tests/maintenance.sh
```

Headless VM smoke test (requires `qemu-system-x86_64`, `ovmf`, `mtools`, `dosfstools`):

```bash
bash tests/vm/run-ovmf-test.sh
```
