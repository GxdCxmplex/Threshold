# Threshold (working title)

Third-person melee action prototype built in **Unreal Engine 5.8 / C++**. Two signature mechanics:

- **Transforming weapon**: weapon forms (Edge, Weight, Reach) that solve different combat problems.
- **Threshold Vision**: a perception mode that reveals possessed enemies, weak points and hidden structure.

Setting: dark fantasy. An angel and a demon both want to use the player; neither is telling the whole truth.

> **Status:** Phase 0 complete, Phase 1 (player combat) in progress.

## Build and run

Requirements: Unreal Engine 5.8, Visual Studio 2022 with the "Game development with C++" workload and Windows SDK.

1. Clone the repo (Git LFS required: `git lfs install`, then clone).
2. Right-click `Threshold.uproject` → **Generate Visual Studio project files**.
3. Open the generated solution, set configuration to **Development Editor / Win64**, set `Threshold` as the startup project, and build it.
4. Open the project in the editor and press Play.

Controls (placeholders): WASD move, mouse look, R restart level.

## Architecture

```
APlayerCharacter
  UHealthComponent
  UPlayerCombatComponent       (Phase 1)  attack state, hit windows, input buffer
  UThresholdWeaponComponent    (Phase 2)  current form, switching rules
  UThresholdVisionComponent    (Phase 4)

AThresholdPlayerController     input mapping context, restart key; HUD later
AThresholdGameMode             match flow (restart on death, encounters later)

ABaseEnemyCharacter            (Phase 3)
  UHealthComponent
  UEnemyCombatComponent
  AIController -> BehaviorTree

Data assets
  UThresholdFormData           one per weapon form (damage, speed, hitstop, camera shake, montages)
  UEnemyCombatData             one per enemy type (stats, per-form effectiveness)
```

### Design decisions

- **One combat state machine** (`ECombatState`) instead of scattered bools, so "can I attack or dodge now?" has a single answer.
- **Data-driven tuning:** form numbers, game-feel parameters and enemy compatibility live in data assets, so balancing needs no recompile.
- **Damage is separate from attacks:** attacks decide if a hit lands; `UHealthComponent` reacts to the standard Unreal damage event.
- **Input split:** the character binds pawn actions (move, attack, dodge); the controller binds player-level actions (restart, pause).

## Technical notes

_One short entry per phase: what was hard, what I chose, what I would change._

### Phase 0
- _(Add: anything non-obvious you ran into, e.g. project setup, input, build issues.)_

## Phase log

| Phase | Status | Clip |
|---|---|---|
| 0 Foundation | Done | _(add link)_ |
| 1 Player combat | In progress | |
| 2 Transforming weapon | | |
| 3 Enemy framework | | |
| 4 Threshold Vision | | |
| 5 First complete encounter | | |
| 7 Enemy variety | | |
| 8 Progression and boss | | |
| 9 Polish and release | | |