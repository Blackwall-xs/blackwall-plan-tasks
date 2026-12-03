---
id: E05
title: XMem e memória física do console
track: study
stage: 1
status: open
issue: 0
blocked_by: [E01]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/xmem-memoria-fisica.md]
profile: [RE]
adrs: []
---

# E05 - XMem e memória física do console

## What to build

Um relatório de engenharia reversa que documenta como o XMem do console aloca páginas físicas, como o jogo trata memória do jogo como memória da GPU, e como mapear endereços de memória do jogo para recursos de PC. O relatório fica em `docs/re/xmem-memoria-fisica.md` com nível de evidência.

## Scope

**In scope:**
- Documentar alocação de páginas físicas pelo XMem
- Documentar o problema "memória do jogo = memória da GPU"
- Propostas de mapeamento de endereços

**Out of scope:**
- Implementar XMem (task de core)

## Acceptance criteria

- [ ] Relatório em `docs/re/xmem-memoria-fisica.md`
- [ ] Alocação de páginas físicas documentada
- [ ] Nível de evidência atribuído

## Outcome

(preenchido pelo PR que fecha a task)
