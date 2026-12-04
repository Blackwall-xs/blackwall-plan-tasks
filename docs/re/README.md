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
| XMem and console physical memory | C | [xmem-memoria-fisica.md](xmem-memoria-fisica.md) |
