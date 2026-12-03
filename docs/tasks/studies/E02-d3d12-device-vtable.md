---
id: E02
title: Device D3D12.X e vtable do console
track: study
stage: 1
status: open
issue: 0
blocked_by: [E01]
requires_gates: []
feeds_gates: []
repo: blackwall-private
files: [docs/re/d3d12-device-vtable.md]
profile: [RE, GPU]
adrs: []
---

# E02 - Device D3D12.X e vtable do console

## What to build

Um relatório de engenharia reversa que documenta a vtable do device D3D12.X do console: slots conhecidos (78-82 para frame pacing, 19 para CreateUnorderedAccessView, 26 para GetCustomHeapProperties, 48 para CreateCommandQueueX, 133 para texturas, etc.), layout de memória do device (device+0x10 tipo da fila, device+0x18 campos de lista de comando), e como os objetos D3D12.X diferem dos COM opacos do PC. O relatório fica em `docs/re/d3d12-device-vtable.md` com nível de evidência.

## Scope

**In scope:**
- Mapear slots da vtable do device D3D12.X do console
- Documentar campos de memória lidos diretamente pelo jogo (device+0x18, device+0x10, etc.)
- Documentar como descritores são endereços crus (32 bytes para views, 16 para samplers)
- Comparar com a implementação PC (ID3D12Device1+) nas mesmas posições

**Out of scope:**
- Implementar o device D3D12.X (task de core)
- Traduzir shaders (E06)

## Acceptance criteria

- [ ] Relatório em `docs/re/d3d12-device-vtable.md` com slots mapeados
- [ ] Cada slot documentado com offset, função e assinatura
- [ ] Diferenças console vs PC registradas
- [ ] Nível de evidência atribuído

## Outcome

(preenchido pelo PR que fecha a task)
