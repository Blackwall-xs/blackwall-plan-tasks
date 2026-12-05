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
| Command queues and PresentX (E3) | B | [queues-presentx.md](queues-presentx.md) |
| Descriptors and resource heaps: console address model vs PC handle model, and the CBV failure | B | [descriptors-heaps.md](descriptors-heaps.md) |
| XMem and console physical memory | C | [xmem-memoria-fisica.md](xmem-memoria-fisica.md) |
| RDNA2 shader containers and a path to DXIL | C | [shaders-rdna2-dxil.md](shaders-rdna2-dxil.md) |
| Reference reading of Leila: shader cache contract, driver-compile admission, XMem placeholder mapping, verified static descriptor patching | C | [reference-leila.md](reference-leila.md) |
| E7: reading a working compatibility build, `jaxe-amd v2026.12.03.1` | B | [reference-build-jaxe-amd.md](reference-build-jaxe-amd.md) |
