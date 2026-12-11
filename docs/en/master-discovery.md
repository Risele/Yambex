# Device discovery with profiles

[Русский](../ru/master-discovery.md)

Enable `MB_FEATURE_MASTER_DISCOVERY`, `MB_FEATURE_MASTER_POLL` and the required read functions. Pass the
profiles, a separate array for candidate states, addresses, time budget and the `offer` and `found`
callbacks to `mbMasterDiscoveryInit`. Keep the descriptors and arrays available throughout discovery.
Each profile uses `matches` to check one reply against its model.

Discovery uses an external candidate array, immutable profiles of safe read requests, a list of known
addresses and the range 1–247. It leaves the UART, device addresses and Slave map unchanged. If several
candidates need the same probe at this step, discovery sends it once. A model is confirmed only after
all its checks pass. An exception establishes that a node replied. Its model remains unknown. More than
one profile can match.

Set `probe_cost_ms` to cover the queue delay, exchange and recovery times allowed by the application.
Use `gap_ms` to limit how often probes are offered. Discovery checks the remaining time budget before
transmission. This budget does not measure actual UART utilization. `mbMasterDiscoveryPause` pauses new
probes. After `mbMasterDiscoveryStop`, deliver the result of any previously accepted probe. Stopping
discovery must preserve an accepted request. An address conflict or the absence of a reply is
insufficient to identify a device.


Call `mbMasterDiscoveryStep` with a monotonic time in milliseconds. When the operation finishes, pass
its result to `mbMasterDiscoveryResult` before releasing the reply data. The next service call can
report the final result immediately. For example, a 1000 ms interval delays the next probe. It does not
delay reporting a completed check of a single address.

| Status | Result for the application |
| --- | --- |
| `MB_DISCOVERY_NO_REPLY` | No reply. |
| `MB_DISCOVERY_UNKNOWN` | A node replied. No profile matched. |
| `MB_DISCOVERY_UNIQUE` | One model matched. Its identifier is in `model_id`. |
| `MB_DISCOVERY_AMBIGUOUS` | Several profiles matched. |
| `MB_DISCOVERY_LINE_ERROR` | The check ended with a line error. |

[Profile and result definitions](../../src/yambex_master_discovery.h)
