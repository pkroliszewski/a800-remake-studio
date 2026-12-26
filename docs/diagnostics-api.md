# Local diagnostics API v1 · proposal

This draft supports the [IDE design](ide.md). The CLI does not implement these endpoints yet. ASR1 stores enough observations to replay a captured image. It cannot resume the CPU or reconstruct a full instruction trace.

## Session boundary

Bind only to loopback. Assign a single controller per session. Validate Host, Origin and a random session secret on HTTP and WebSocket connections. Keep secrets out of URLs and logs. A local picker grants access to specific files through opaque, project-scoped IDs. Reject path traversal and symlinks escaping the project. Exclude memory writes, package script execution and arbitrary shell commands.

| Request under /v1 | Contract |
| --- | --- |
| GET /capabilities | Protocol, adapter and schema versions, supported observations and limits |
| POST /sessions | Accept `cartridgeId, cartType, tvMode`. Return `sessionId, epoch, frame, state, sha256` |
| POST /sessions/{id}/control | Accept `command` (pause, step, resume, stop), `requestId, epoch, expectedFrame` |
| GET /sessions/{id}/frames/{frame}?epoch=E | Immutable frame metadata, dimensions, scale, available evidence and image handles |
| GET /sessions/{id}/frames/{frame}/pixel?epoch=E&x=X&y=Y | Ordered layers, patterns, colors, rules and evidence IDs |
| POST /sessions/{id}/recordings | Select streams and byte limit. Return a recording ID |
| POST /recordings/{id}/finish | Close the recording and persist captured ranges and gaps |
| GET /recordings/{id}/objects | Stable ID order, paginated with cursor and limit |
| GET /recordings/{id}/objects/{key}/occurrences | Frames, positions, banks and trace references |
| POST /projects/{id}/preview | Check the revision, compile in isolation and replay selected samples |
| GET /blobs/{id} | Binary data restricted to the owning session |
| WS /events | Ordered events with seq, sessionId, epoch and frame |

## Frame semantics

A frame is complete after the CPU, ANTIC and GTIA have synchronized. Increment the epoch on reset. Acknowledge pause at a frame boundary. A paused step advances exactly one frame and remains paused. Repeating an identical requestId and payload returns the previous result. Check expectedFrame on step and resume. A pause requested during play may complete on a later frame.

Example pixel response with partial evidence

```json
{"epoch":1,"frame":240,"x":20,"y":20,"layers":[{"kind":"grid","address":1536,"code":7,"evidence":"observed"}],"romOffset":null,"provenance":"unknown","missing":["bankTrace"]}
```

Coordinates start at the upper left of the native raster. Specify bounds, stride, channel order and binary encoding. Keep native C structures off the wire. Include the bank and evidence for a confirmed ROM offset. Label byte-only matches `candidate`.

Preview may skip stale frames. Recordings must emit `trace.gap` for lost ranges and stop inference across gaps. Bound all queues. Stop recording with a reason when storage fills. The browser must never stall hardware emulation.

Errors contain `code, message, requestId`. Use 400 for invalid coordinates, 403 for denied access, 404 for unknown resources, 409 for conflicting state, 410 for expired frames and 422 for invalid packages. List missing optional traces in `missing`.

Contract tests cover duplicate steps, stale epochs, untrusted origins, unavailable banks, queue overflow and image parity with the CLI probe. Until implementation, use the [scene4 reference](scene4.md).
