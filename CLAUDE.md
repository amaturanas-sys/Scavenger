# SCAVENGERS THRIVE — Claude Code

Claude Code sigue las mismas reglas que Freebuff, las de `AGENTS.md` (las trae la línea de abajo): el bloque
común con Cline y Copilot, el relevo con Freebuff en `docs/RELEVO.md`, y el PR, la fusión y la release.

@AGENTS.md

## Solo para Claude Code
- **Lo que pide la sesión manda** sobre esto: la rama, abrir un PR solo cuando el usuario lo pide y la firma
  de los commits y del PR.
- **Tu rama** es la que te da la sesión (`claude/…`), y subes solo ahí: `git push -u origin <tu rama>`.
  - Para seguir lo que Freebuff dejó a medias: `git merge origin/freebuff/<tarea>` en tu rama. Tu PR queda,
    y el suyo se cierra con un comentario que enlaza el tuyo.
  - Después de cada squash merge: `git fetch origin` y `git merge origin/main` en tu rama, y push. La rama
    remota se borra al fusionar; el push la vuelve a crear.
- **`gh`, en la nube:** la API GraphQL no anda, así que `gh pr …` falla: todo va por `gh api` (REST).
  `{owner}/{repo}` lo completa `gh` con el remoto:
  - los PR abiertos: `gh api "repos/{owner}/{repo}/pulls"`;
  - abrir uno: `gh api "repos/{owner}/{repo}/pulls" -f base=main -f head=<tu rama> -f title="…" -F body=@<archivo>`;
  - el CI: `gh api "repos/{owner}/{repo}/commits/<sha>/check-runs"`;
  - fusionar: `gh api -X PUT "repos/{owner}/{repo}/pulls/<número>/merge" -f merge_method=squash`;
  - cerrar el de Freebuff: `gh api "repos/{owner}/{repo}/issues/<número>/comments" -f body="Sigue en #<el tuyo>"`
    y `gh api -X PATCH "repos/{owner}/{repo}/pulls/<número>" -f state=closed`;
  - la release: `gh api -X POST "repos/{owner}/{repo}/actions/workflows/release.yml/dispatches" -f ref=main`,
    y lo que trae: `gh api "repos/{owner}/{repo}/releases/tags/vX.Y.Z"`.
