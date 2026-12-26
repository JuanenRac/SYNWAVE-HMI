# Emergency warning from the screen

This is what the screen uses of SYNWAVE-SERVER, which has these routes (simulation only). Tried in the host tests and the screen simulator, never against a running server.

## Switches

* On the screen: Settings, "Emergency warning (EWS) from this screen". Off as shipped. Turning it on asks for the technician code where one is set.
* On the server: the route answers `enabled: false` until the warning is switched on there.

With the screen switch off nothing is read and nothing is shown.

## Who may launch it

A person signed in on the screen with their PIN, or, on a server without PIN sign in, whoever types the technician code. Every launch and every end is confirmed with a question. The server checks the permission again and audits the order; the screen never decides.

## Routes

`GET /api/v1/ews` (permission `read`):

```json
{"status": "ok", "data": {"enabled": true, "active": false, "since": null, "until": null, "actor": null, "simulated": true}}
```

`POST /api/v1/ews` (a person with the permission to change the programme):

```json
{"command_id": "...", "actor": "...", "target": "ews", "action": "ews.start", "timestamp_utc": "...", "parameters": {"confirm": true}}
```

`action` is `ews.start` or `ews.stop`. The answer is the usual envelope of the server: `status` `ok`, or the error code, which the screen shows.

The text and the longest time of a warning are settings of the server. What the warning does on FM and DAB is decided and done there.
