# Reverse engineering findings

One file per finding, named `<slug>.md`. Every finding carries an evidence
level:

| Level | Meaning |
|---|---|
| **A** | Proven: reproduced, with the exact inputs and outputs recorded |
| **B** | Consistent evidence: several independent observations agree |
| **C** | Single observation: noted, not trusted yet |

A finding without a level is a rumour. Nothing in here goes into a commit
of any other repo: no game data, no offsets from a private build, no
captures.

## Index

| Finding | Level | File |
|---|---|---|
| D3D12.X device object: vtable mapping method and role map | C | [d3d12-device-vtable.md](d3d12-device-vtable.md) |
