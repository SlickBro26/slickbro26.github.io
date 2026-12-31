# Engineering documentation

Start with [project rules](../AGENTS.md) and [project overview](../README.md). These documents describe the V6 architecture as of the V6.3 development branch, not a claim of physical validation.

| Document | Purpose |
| --- | --- |
| [Architecture](ARCHITECTURE.md) | Module boundaries, tasks, data flow and startup/OTA |
| [Hardware](HARDWARE.md) | Board, wiring, interfaces and constraints |
| [CAN protocol](CAN_PROTOCOL.md) | Frame IDs, freshness, channels, V7 boundaries |
| [BLE protocol](BLE_PROTOCOL.md) | GATT records, frontend, persistence and compatibility |
| [Known issues](KNOWN_ISSUES.md) | Open risks, resolved issues and regression links |
| [Testing](TESTING.md) | Automated tests, hardware acceptance and release checklist |
| [Code review](CODE_REVIEW_V6.3.md) | V6 closeout audit, pruning rationale and deferred changes |
| [RC2 review](RC2_REVIEW.md) | Stabilization changes, executed tests and pending verification |

Historical release and setup details live in [firmware/CHANGELOG.md](../firmware/CHANGELOG.md) and [CAN setup](../firmware/README_V15.md). Keep the docs current when changing contracts. A README is not a substitute for a test.

- [Remote diagnostic recovery experiment](REMOTE_DIAGNOSTICS.md) — V6.3-based OTA readout, panic capture ABI and test procedure; no stable release.
