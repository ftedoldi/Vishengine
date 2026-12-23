# Come riprendere il lavoro sull'altro PC

1. `git fetch` e `git checkout reflection`: il `CLAUDE.md` nella radice viene letto da Claude Code all'avvio.
2. Alla prima sessione Claude copia `ClaudeNotes/memory/` nella sua memoria e il hook in `.claude/settings.local.json`.
3. Installa GCC 16.2 (stessa build niXman) e punta CLion a quel toolchain: le istruzioni sono in `CLAUDE.md`, "Toolchain".
4. `GameDesign-OpereImpossibili.md` non è nel repo (è pubblico): portalo a mano se serve, o tienilo nel repo del gioco.
5. Prima di mergiare in `master`, togliere `CLAUDE.md` e `ClaudeNotes/` dal repo.
