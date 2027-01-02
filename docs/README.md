# Engineering documentation

Start with [project rules](../AGENTS.md) and [project overview](../README.md). These documents describe the accepted V6.3 baseline, the owner-tested V6.4-rc.3 candidate and subsequent V6.4 development changes. Development implementation and host tests are not a claim of physical validation.

| Document | Purpose |
| --- | --- |
| [Architecture](ARCHITECTURE.md) | Module boundaries, tasks, data flow and startup/OTA |
| [Hardware](HARDWARE.md) | Board, wiring, interfaces and constraints |
| [CAN protocol](CAN_PROTOCOL.md) | Frame IDs, freshness, channels, V7 boundaries |
| [BLE protocol](BLE_PROTOCOL.md) | GATT records, frontend, persistence and compatibility |
| [V6.4 gauge layouts](V6.4_LAYOUTS.md) | Layout preview, page/slot identity, configuration and persistence |
| [V6.4 configuration](V6.4_CONFIGURATION.md) | Shared channel profiles, migration, startup, backup, and diagnostics closeout |
| [Known issues](KNOWN_ISSUES.md) | Open risks, resolved issues and regression links |
| [Remote diagnostics](REMOTE_DIAGNOSTICS.md) | Verified RC1 crash, RC2 remediation and ongoing recovery mailbox contract |
| [Testing](TESTING.md) | Automated tests, hardware acceptance and release checklist |
| [Code review](CODE_REVIEW_V6.3.md) | V6 closeout audit, pruning rationale and deferred changes |
| [RC2 review](RC2_REVIEW.md) | Stabilization changes, executed tests and pending verification |

Historical release and setup details live in [firmware/CHANGELOG.md](../firmware/CHANGELOG.md) and [CAN setup](../firmware/README_V15.md). Keep the docs current when changing contracts. A README is not a substitute for a test.


## Branch naming — 2026-12-30

- `main`: default branch and canonical published configuration page. Updating main to V6.3 requires separate owner approval.
- `v6.4`: active development; started from the accepted V6.3 closeout (former `develop/v6.4` tip `c9bb3de3076d6dc431d24f7f49e919432532c63a`).
- `v6.4-diagnostic.1`: exact instrumented RC1 build `a919ae3f239c58911efa2bba5ce38c96d513f62d` ([run 53062070119](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/53062070119)); reproduced startup failure and successful recovery to V6.3 diagnostic. See [remote diagnostics](REMOTE_DIAGNOSTICS.md).
- `v6.4-rc.3`: exact target-built source `218496cd8c8e091b7a4822f6f4eb2755b32053a7` ([run 53070787683](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/53070787683)); all 18 delivered hardware checks passed (2027-01-01); RC4 font changes develop on `v6.4` until a new build is approved.
- `v6.4-rc.2`: exact source `051d4b6b3966eec595acf2e0b2a83e65378c1006` (run 53065134690); owner reported swipe freeze.
- `v6.4-rc.1`: exact successful RC1 build commit `d14ebbf29b9d60470bc7fbb242d883c7bb8d5732` ([build 52910388882](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/52910388882)); OTA startup acceptance failed (see [failure record](TESTING.md#v64-rc1-ota-startup-failure--2026-12-31)).
- `v6.3-rc.2`: exact successful RC2 build commit `0c2dd1afff1fa16fdd916a12a10e240667534f82` ([build 52646623476](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/52646623476)).
- `v6.3-rc.3`: exact accepted RC3 build commit `0402bb55b07ffd3d055561638f926aedb4f2450c` ([build 52881046374](https://github.com/SlickBro26/slickbro26.github.io/actions/runs/52881046374)).
- Existing stable tags `v6.2` and `v6.3` and their release assets remain unchanged. No separate RC1 snapshot is assigned because exact hardware-tested source attribution is unverified.
- Former `develop/v6.3` closeout tip `02d10ff8802bbca18ba680bf21616c6f57964ab7` is an ancestor of `v6.4`. Former `firmware-ci-v6.2` tip `ef0fb1be3d9f46482337fffd5df725fd970f130b` is an ancestor of stable tag `v6.2`. The temporary RC3 dispatch and V6.3 release dispatcher branch tips `8fffc42096478c097b52bb2abbbaad6453419c35` and `2a5fee967b6c2213cf37f714d824200386b4227a` have the exact same file tree as accepted RC3; these were temporary workflow-only histories, not additional firmware versions.

A candidate branch identifies the exact built source, not subsequent documentation changes. Do not create RC release tags, force-push, or run a build when merely reorganizing branch names.
