# ActionDemo Codex Instructions

## Project Context

All project constraints, conventions, and design decisions are governed by `ProjectContext.md`. Current facts (modules, logic chains, tags, assets, plans) live in `ProjectWiki.md`. Read in this order before making project changes: `ProjectContext.md` -> `ProjectWiki.md` -> relevant source files. The ongoing refactor is tracked in `RefactoringPlan.md`.

## Unreal Engine MCP

When working on this Unreal Engine project, especially requests involving UE, UE5, Unreal Editor, levels, actors, Blueprints, assets, materials, Niagara, GAS, Sequencer, UMG, logs, or automation tests, use the configured UE MCP server `ue58` whenever available.

Default workflow:
- First call `mcp__ue58.list_toolsets` if UE tool availability is uncertain.
- Load only the relevant UE toolsets with `mcp__ue58.load_toolset`.
- Prefer MCP tools over filesystem-only guesses for editor state, loaded levels, actors, asset registry, Blueprints, and Unreal logs.
- For common editor work, use SceneTools, ActorTools, AssetTools, BlueprintTools, ObjectTools, and LogsToolset as needed.
- If UE MCP is unavailable, report that clearly and fall back to local project files only when useful.
