---
id: E06
title: Tradutor de shaders RDNA2 para DXIL
track: study
stage: 1
status: open
issue: 0
blocked_by: [E02, E04]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/shaders-rdna2-dxil.md]
profile: [RE, GPU]
adrs: []
---

# E06 - Tradutor de shaders RDNA2 para DXIL

## What to build

Um relatório de engenharia reversa que documenta o formato dos containers de shaders RDNA2 do Xbox Series, como eles são compilados, e o que é necessário para traduzi-los para DXIL (o formato usado pelo PC via DXC). O relatório fica em `docs/re/shaders-rdna2-dxil.md` com nível de evidência.

## Scope

**In scope:**
- Documentar o formato dos containers de shader RDNA2
- Documentar como o jogo carrega e usa shaders
- Propostas de tradução RDNA2 -> DXIL

**Out of scope:**
- Implementar o tradutor de shaders (task de core, estágio 2 PoC)
- Baixar ou distribuir shaders do jogo

## Acceptance criteria

- [ ] Relatório em `docs/re/shaders-rdna2-dxil.md`
- [ ] Formato de shader documentado
- [ ] Nível de evidência atribuído

## Outcome

(preenchido pelo PR que fecha a task)
