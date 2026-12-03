---
id: E04
title: Descritores e heaps de recurso
track: study
stage: 1
status: open
issue: 0
blocked_by: [E02]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/descriptors-heaps.md]
profile: [RE, GPU]
adrs: []
---

# E04 - Descritores e heaps de recurso

## What to build

Um relatório de engenharia reversa que documenta como descritores são endereços crus no console (32 bytes para views, 16 para samplers, endereço de GPU igual ao de CPU), como descriptor heaps são colocados e traduzidos, e como CBVs com endereço fora de buffers de PC derrubam o device (INVALID_CALL). O relatório fica em `docs/re/descriptors-heaps.md` com nível de evidência.

## Scope

**In scope:**
- Documentar layout de descritores do console
- Documentar criação e tradução de descriptor heaps
- Documentar o problema de CBVs com endereços de memória do jogo vs PC

**Out of scope:**
- Implementar descritores (task de core)

## Acceptance criteria

- [ ] Relatório em `docs/re/descriptors-heaps.md`
- [ ] Layout de descritores documentado
- [ ] Problemas console vs PC registrados
- [ ] Nível de evidência atribuído

## Outcome

(preenchido pelo PR que fecha a task)
