---
id: E03
title: Filas de comando e PresentX
track: study
stage: 1
status: open
issue: 0
blocked_by: [E01, E02]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/queues-presentx.md]
profile: [RE, GPU]
adrs: []
---

# E03 - Filas de comando e PresentX

## What to build

Um relatório de engenharia reversa que documenta as filas de comando do console: slots 16/17 (Signal/Wait), 20 (GetDesc), 35 (ExecuteCommandListsX), 32 (PresentX), e como a vtable da fila do PC acaba em 0x98 enquanto o PresentX é o slot 0x100 da fila do console. O relatório fica em `docs/re/queues-presentx.md` com nível de evidência.

## Scope

**In scope:**
- Mapear slots da vtable da fila de comando do console
- Documentar o comportamento de PresentX (cópia do render target do plano 0 para swap chain DXGI)
- Documentar ExecuteCommandListsX e Signal/Wait

**Out of scope:**
- Implementar filas (task de core)

## Acceptance criteria

- [ ] Relatório em `docs/re/queues-presentx.md` com slots mapeados
- [ ] Comportamento de PresentX documentado
- [ ] Nível de evidência atribuído

## Outcome

(preenchido pelo PR que fecha a task)
