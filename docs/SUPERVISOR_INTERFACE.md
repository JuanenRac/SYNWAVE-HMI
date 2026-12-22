# Interface between the display service and the supervisor

**Proposal.** `synwave-hmi-link` implements the client side. The supervisor of the equipment does not serve it yet: only the simulated one (`core/link/supervisor_sim.hpp`) has answered it, on a PC. Nothing has run on real hardware.

## Transport

A local (Unix domain) stream socket owned by the supervisor. Its path is `supervisor.socket` in the configuration of the service; without that line the service answers a mute as `failed`. The file permissions of the socket decide who may connect. One connection for each order.

## Messages

One line of JSON in each direction, ended by a line feed, 512 bytes at most.

```text
{"v":1,"action":"mute"}
{"v":1,"status":"completed","reason":"..."}
```

| Field | Values |
|---|---|
| `v` | `1` |
| `action` | `mute`: take the RF off. There is no order that puts it back |
| `status` | `accepted`, `in_progress`, `completed`, `rejected` or `failed` |
| `reason` | free text, optional |

The mute needs no user or role. Asking twice must be harmless.

## What the service does with the answer

| Case | Sent to the display |
|---|---|
| Answer with a known status | that status and reason |
| The request could not be delivered | `failed`: use the physical button |
| Delivered, and no readable answer within `supervisor.timeout_ms` (default 500, 50 to 2000) | nothing: the display shows the order as unconfirmed |

The state shown keeps coming from the server: the answer of the supervisor alone never draws a healthy state.
