---
id: E01
title: Imports do game_scarlett_master.exe
track: study
stage: 1
status: open
issue: 0
blocked_by: []
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/imports-game-exe.md]
profile: [RE]
adrs: []
---

# E01 - Imports do game_scarlett_master.exe

## What to build

Um relatório de engenharia reversa que lista todos os imports do `game_scarlett_master.exe` (build Xbox Series v1.0.2.1), separando funções do Windows (478 existentes) das que vêm das DLLs do console (109: AcpHal, XCRDAPI, XboxBvhBuilder, amd_fidelityfx_loader_xbox, chad, d3d12_xs, xapu, xg_xs, xmem, Bink2Scarlett, libHttpClient.GDK). O relatório fica em `docs/re/imports-game-exe.md` com nível de evidência A/B/C.

## Scope

**In scope:**
- Listar os 587 imports totais do exe
- Classificar cada import: Windows nativo vs DLL do console
- Para cada DLL do console, listar as funções e seus parâmetros conhecidos
- Nível de evidência para cada descoberta

**Out of scope:**
- Implementar qualquer uma das DLLs (isso é task de core, estágio 3)
- Baixar ou distribuir arquivos do jogo

## Acceptance criteria

- [ ] Relatório em `docs/re/imports-game-exe.md` com a lista completa de imports
- [ ] Cada import classificado como Windows ou console
- [ ] Nível de evidência (A/B/C) atribuído a cada grupo de DLLs do console
- [ ] O relatório cita o comando usado para extrair a tabela de imports (ex: `dumpbin /imports`)

## Outcome

(preenchido pelo PR que fecha a task: o que foi provado, com números, e o próximo passo)
