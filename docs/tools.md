# Development tools

List of tools, MCP servers, and skills useful for contributing to Blackwall. Each contributor installs and configures what they need locally; nothing from this list is committed to the repository.

## MCP servers

Configured in the agent's `mcp.json`. Each points to a local executable or script:

| MCP | What it does | Local command |
|---|---|---|
| `ghidra` | Read-only reverse engineering on imported programs. Bridge at `http://127.0.0.1:8089`; requires Ghidra CodeBrowser open. | `bridge-mcp-ghidra.exe` |
| `debugger-mcp` | Process and memory debugging. | `debugger.py` in the Security-Labs venv |
| `scanner-mcp` | System/network scanning. | `scanner.py` in the Security-Labs venv |
| `engagement-mcp` | Security engagement management. | `engagement_mcp.py` in the Security-Labs venv |
| `recon-mcp` | Reconnaissance. | `recon.py` in the Security-Labs venv |
| `browser-security-mcp` | Browser security. | `browser_security.py` in the Security-Labs venv |

Security-Labs venvs are located in a local `mcp/.venv/` directory (and `-vmware` variants when applicable). Adjust paths in your `mcp.json` as needed.

## Ghidra

- Executable: `bridge-mcp-ghidra.exe` (local path, configure in `mcp.json`)
- Bridge URL: `http://127.0.0.1:8089`
- Prerequisite: Ghidra CodeBrowser open with the imported program loaded.
- Use for: static binary analysis, import RE, identifying target functions for hooks.

## Available skills

Skills that can be loaded by agents for specific tasks:

| Skill | What it's for |
|---|---|
| `cpp-engineering` | C++ code engineering, review, and implementation. |
| `kernel-development` | Kernel and driver development. |
| `kernel-debugging` | Kernel debugging. |
| `native-debugging` | Native debugging (Win32, x64). |
| `security-review` | Code security review. |
| `threat-modeling` | Threat modeling. |
| `release-checklist` | Release checklist. |

More skills may exist in your local skills directory.

| Skill | What it's for | Where to get |
|---|---|---|
| `cpp-engineering` | C++ code engineering, review, and implementation. | Local skills directory |
| `kernel-development` | Kernel and driver development. | Local skills directory |
| `kernel-debugging` | Kernel debugging. | Local skills directory |
| `native-debugging` | Native debugging (Win32, x64). | Local skills directory |
| `security-review` | Code security review. | Local skills directory |
| `threat-modeling` | Threat modeling. | Local skills directory |
| `release-checklist` | Release checklist. | Local skills directory |

## Contributor setup

1. Install the tools listed above (or adjust paths in your `mcp.json`).
2. For the Ghidra MCP: open Ghidra CodeBrowser, enable the bridge on port 8089, and load the program to analyze.
3. Load the skills your agent needs before starting a task that requires them.
4. Tasks in the Blackwall repository require `pwsh tools/task.ps1 claim` before any work — see `AGENTS.md` and `CONTRIBUTING.md`.

## Repository rules

- No game data (assets, executables, offsets, captures, logs) in commits.
- No personal paths in commits, PRs, or issues.
- No mention of external projects or claims that the Blackwall method mirrors any other project. The method is described in our own words.
