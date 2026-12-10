# Threshold

A third-person melee action demo built in **Unreal Engine 5.8** with a **C++-first** architecture. The player fights bare-handed, switches between transforming weapon forms, and (planned) uses *Threshold Vision* to see what the dark hides. The project is a portfolio piece focused on gameplay systems and game feel: everything combat-related is code-driven and data-driven, with Blueprints and assets used for content only.

> **Status:** Phase 1 complete (core combat loop). Threshold Vision and encounter content are in progress.

## What works today

**Player combat**
- Montage-driven combo with a hit window per attack (`ANS_HitWindow`) and a combo window (`ANS_ComboWindow`).
- Input buffer, per-hit cooldown, combo end cooldown and a grace period to continue a combo, so spamming feels forgiving and deliberate play feels precise.
- Hits are swept spheres along the hand sockets (not static boxes), one hit per target per swing.
- Hitstop (local time dilation), camera shake, Niagara impact effect at the target's torso, per-form impact scale.
- Directional dodge (4 ways, picked from movement input relative to facing) with i-frames from an anim notify state and a failsafe so invulnerability can never get stuck.
- Hit reaction: knockback, short stagger that cancels the combo, camera shake. Death with ragdoll or montage, then level restart.

**Transforming forms**
- Switch forms at runtime (`Edge`: fast and precise, `Weight`: slow and heavy; `Reach` planned). A form is a data asset: montages, damage, stagger power, attack speed, lunge, theme colour, attack trail, arm VFX.
- `OnFormChanged` event drives VFX and (planned) UI. Form VFX live in their own component and never touch combat logic.
- Per-form attack trails (Niagara ribbon on any socket list) tinted by the form's colour.

**Enemies**
- One base class, new enemy types are mostly a new data asset: health, speeds, attack, senses, reactions.
- **Compatibility:** every enemy has a per-form effectiveness table, so the form you pick changes how a fight plays out.
- **Stagger meter** that fills from hits, drains over time, and on overflow cancels the enemy's attack and pauses its AI.
- **Awareness AI** in three states: *Unaware* (wanders, notices only inside a front view cone), *Investigating* (walks to the last known position or to where damage came from), *Alerted* (has a target, sees all around, remembers for a few seconds after losing sight).
- Attacks use the same pattern as the player: montage plus an anim notify state for the hit window. The wind-up is whatever comes before the window, which gives the player a readable tell.
- **Perfect dodge:** if the player is in i-frames while a swing is live and nearby, the enemy overreaches and falls, then takes bonus damage while down. Exposed as an `OnWhiffed` event for slow-mo, sound or UI.

---

## Architecture

```
Source/Threshold/
├── Animation/    Anim notify states (hit windows, combo window, dodge i-frames, trails)
├── Player/       APlayerCharacter, controller, game mode
├── Components/   UPlayerCombatComponent, UHealthComponent, UFormVfxComponent
├── Combat/       Shared types (ECombatState, EThresholdForm) and FThresholdDamageEvent
├── Data/         Data assets (UThresholdFormData, UEnemyCombatData, UDodgeData)
├── Enemies/      ABaseEnemyCharacter
└── AI/           Enemy AI controller, Behavior Tree tasks and services
```

**Key design decisions**

| Decision | Why |
|---|---|
| **State machine (`ECombatState`) instead of bools** | Idle, Attacking, Recovering, Dodging, Staggered, Transforming, Dead. One place decides what is allowed, so "can I dodge now?" and "can I switch form?" are one-line checks and bugs like attacking while staggered cannot happen. |
| **Data assets for forms, enemies, dodge** | Designers tune feel and balance without recompiling. Soft references keep memory low and loads explicit. |
| **Anim notify states drive hit timing** | Hit windows are authored on the animation, so animators and designers control timing. Stale notifies from interrupted montages are filtered by comparing against the current montage. |
| **Damage through the engine pipeline** | `FThresholdDamageEvent` (a custom `FDamageEvent`) carries form, stagger power and hit direction through `AActor::TakeDamage`. The enemy scales by its compatibility table; `UHealthComponent` only listens to `OnTakeAnyDamage`. |
| **Components are decoupled by events** | Combat fires `OnFormChanged`; VFX and UI subscribe. Health fires `OnHealthChanged`/`OnDeath`; combat, character and HUD subscribe. Nothing reaches into anything else. |
| **Hand-bone swept traces** | Per-frame sweeps between last and current socket position avoid tunnelling on fast swings. Ticking is only enabled while a hit window is open or a click is buffered. |
| **Behavior Tree with C++ nodes** | Latent attack task (finishes on a native delegate when the montage ends), a service that maintains `CanAttack`, wander and investigate helpers. The tree stays readable; the logic stays testable. |

---

## Building

Requirements: Unreal Engine 5.8, Visual Studio with the "Game development with C++" workload.

1. Clone the repository (assets use **Git LFS**, run `git lfs install` first).
2. Right-click `Threshold.uproject` → *Generate Visual Studio project files*.
3. Build the `Threshold` project, configuration **Development Editor**, platform **Win64**.
4. Open the project and the test map.

Notes: adding new C++ classes or changing headers requires closing the editor and rebuilding. Live Coding only handles function-body edits.

## Controls

> Adjust to your Input Mapping Context.

| Action | Input |
|---|---|
| Move / Look | WASD / Mouse |
| Attack | Left Mouse Button |
| Dodge | Q |
| Switch form | E |

---

## Roadmap

- [x] **Phase 0** Project setup, C++ character, input, camera, health
- [x] **Phase 1** Combat core: combo, dodge, forms, enemies, awareness AI, hit reactions, death and restart
- [ ] **Phase 2** Threshold Vision spike (stencil post-process highlighting through walls)
- [ ] **Phase 3** Vision system: possessed enemies, weak points, hidden passages
- [ ] **Phase 4** Enemy types and compatibility tuning
- [ ] **Phase 5** Encounter manager and arena trials
- [ ] **Phase 6** Boss
- [ ] **Phase 7** UI: form wheel, health, Vision indicator
- [ ] **Phase 8** Polish, profiling with Unreal Insights, write-up

## Credits

Animations: Mixamo, Fab (see individual licences). Code and systems: original work.
