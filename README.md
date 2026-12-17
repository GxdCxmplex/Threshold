# Threshold

A third-person melee action demo built in **Unreal Engine 5.8** with a **C++-first** architecture. An angel and a demon guide the player through arena trials. The player fights bare-handed, switches between transforming forms aligned with the two sides, and uses *Threshold Vision* to see what the dark hides. The project is a portfolio piece focused on gameplay systems and game feel: combat is code-driven and data-driven, with Blueprints and assets used for content only.

> **Status:** Phases 0-4 complete (combat, forms, enemy framework, Threshold Vision, finishers, dash). Next: the first complete encounter and enemy variants.

---

## What works today

**Player combat**
- Montage-driven combo with a hit window per attack (`ANS_HitWindow`) and a combo window (`ANS_ComboWindow`).
- Input buffer, per-hit cooldown, combo end cooldown and a grace period to continue a combo.
- Hits are swept spheres along the hand sockets, one hit per target per swing.
- Hitstop (local time dilation), camera shake, Niagara impact effect at the target's torso, per-form impact scale.
- Directional dodge with i-frames from an anim notify state and a failsafe so invulnerability can never get stuck.
- Hit reaction (knockback, stagger, shake). Death with ragdoll or montage, then level restart.
- **Dash attack:** a gap-closer toward the enemy near the crosshair, driven from code (speed, stop distance, timing in a data asset), with a per-form sword, ribbon trail and hit effect. The strike deals form damage and stagger and hands control back early so a normal combo can follow.

**Transforming forms with alignment**
- `Edge` is **Angelic** (fast, precise), `Weight` is **Demonic** (slow, heavy). `Reach` is planned. A form is a data asset: montages, damage, stagger power, attack speed, lunge, theme colour, trail, arm VFX, alignment.
- `OnFormChanged` drives VFX and (planned) UI. Form VFX never touch combat logic.

**Enemies**
- One base class; a new enemy type is mostly a new data asset: health, speeds, attack, senses, reactions.
- **Alignment:** every enemy is demonic or angelic. A hit interrupts its wind-up only if the hit's alignment matches the enemy's. The two variants look identical to the eye; **Threshold Vision** tells them apart.
- **Compatibility** table per form, **stagger meter**, **awareness AI** (Unaware / Investigating / Alerted, front view cone, memory time, investigates the source of damage).
- Attacks use montage plus an anim notify state for the hit window; the wind-up is the tell.
- **Perfect dodge:** dodging a live swing at close range makes the enemy overreach and fall, then take bonus damage. Exposed as `OnWhiffed`.
- **Death fade:** after a normal death the body lies where it fell, then its materials swap to a fade material that sweeps a `BandWidth` parameter until it is invisible.

**Threshold Vision**
- A world subsystem keeps a registry of targets. While Vision is on, targets write their kind (demonic, angelic, passage, marker) into the custom stencil and a post-process material draws a coloured outline through walls over a greyed-out world.
- Targets also show **Vision-only** effects: an overlay material that sweeps in from the feet up (`RevealHeight`, smooth on, instant off) and an optional Niagara aura.
- Vision holds a **slow-motion** for as long as it is active (`UTimeSlowSubsystem`, real-time so the slow-down itself is not slowed).

**Finishers**
Both need a target at or below a health threshold, picked with the camera crosshair. While one plays, the player is invulnerable and every enemy in the level is locked (no attacks, AI paused).
- **Ruin (demonic form):** the player teleports behind the enemy, leaving a fading afterimage, a sword appears in hand with a ribbon trail, and the cut lands on an animation notify. The enemy is replaced by two halves with a cut material that ragdoll apart (world-only collision), then fade out.
- **Grace (angelic form):** the enemy is lifted with telekinesis under a continuous camera shake, the two face each other, then the body dissolves from the feet up with an ember effect and a ribbon.
- Both are data assets (`UExecutionAbilityData`); timings, VFX, montages and rules live in the asset, the sequence lives in `UExecutionComponent`.

---

## Architecture

```
Source/Threshold/
├── Animation/    Anim notify states (hit windows, combo window, i-frames, trails)
├── Abilities/    Finishers (UExecutionComponent), dash (UDashAttackComponent),
│                 UBodyCloneActor (afterimage and cut halves), UAbilityEventNotify
├── Player/       APlayerCharacter, controller, game mode
├── Components/   UPlayerCombatComponent, UHealthComponent, UFormVfxComponent, UDissolveComponent
├── Combat/       ECombatState, EThresholdForm, EThresholdAlignment, FThresholdDamageEvent
├── Data/         UThresholdFormData, UEnemyCombatData, UDodgeData, ability data assets
├── Enemies/      ABaseEnemyCharacter
├── AI/           Enemy AI controller, Behavior Tree tasks and services
├── Vision/       UVisionSubsystem, UVisionTargetComponent, UThresholdVisionComponent
└── Core/         UTimeSlowSubsystem and its Blueprint library
```

**Key design decisions**

| Decision | Why |
|---|---|
| **State machine (`ECombatState`) instead of bools** | Idle, Attacking, Recovering, Dodging, Staggered, Transforming, Executing, Dead. One place decides what is allowed, so "can I dodge now?" is a one-line check. |
| **Data assets for forms, enemies, abilities** | Tune feel and balance without recompiling. Soft references keep memory low and loads explicit. |
| **Anim notifies drive timing** | Hit windows, the Ruin cut, ribbon stops and the dash strike are authored on the animation through one generic `Ability Event` notify, so animators control timing. |
| **Damage through the engine pipeline** | `FThresholdDamageEvent` carries form, alignment, stagger and direction through `AActor::TakeDamage`. The enemy scales by compatibility; health only listens to `OnTakeAnyDamage`. |
| **Alignment instead of weak points** | The hit rule (match the enemy's alignment to interrupt) gives Vision a purpose without firearms, and makes form choice a decision. |
| **Vision as a subsystem plus components** | Targets register themselves; the subsystem owns on/off; the camera component owns the post-process. Gameplay code never touches materials. |
| **One lock for special moves** | Finishers and the dash share the `Executing` state, so nothing else can start during them. |
| **Disposable clone actor** | The afterimage and the cut halves are the same small actor with different settings (frozen pose or ragdoll, fade parameter, delay). |
| **Components decoupled by events** | `OnFormChanged`, `OnDeath`, `OnTargetChanged`, `OnExecutionActiveChanged`: UI and VFX subscribe, nothing reaches into anything else. |
| **Behavior Tree with C++ nodes** | Latent attack task, a service that maintains `CanAttack`, wander and investigate helpers. |

---

## Building

Requirements: Unreal Engine 5.8, Visual Studio with the "Game development with C++" workload.

1. Clone the repository (assets use **Git LFS**, run `git lfs install` first).
2. Right-click `Threshold.uproject` → *Generate Visual Studio project files*.
3. Build the `Threshold` project, configuration **Development Editor**, platform **Win64**.
4. Open the project and the test map.

Project settings: **Custom Depth-Stencil Pass = Enabled with Stencil** (needed by Vision). Adding C++ classes or changing headers requires closing the editor and rebuilding; Live Coding only handles function-body edits.

## Controls


| Action | Input |
|---|---|
| Move / Look | WASD / Mouse |
| Attack | Left Mouse Button |
| Dodge | Q |
| Switch form | E |
| Threshold Vision | F |
| Finisher (Ruin / Grace by form) | G |
| Dash attack | Ctrl |

---

## Roadmap

- [x] **Phase 0** Foundation: C++ character, input, camera, health
- [x] **Phase 1** Player combat: combo, dodge, hit reactions, death and restart
- [x] **Phase 2** Transforming weapon forms
- [x] **Phase 3** Enemy framework: data-driven enemies, awareness AI, stagger, perfect dodge
- [x] **Phase 4** Threshold Vision: stencil outline, alignment reveal, held slow-motion, Vision-only aura and overlay. Finishers (Ruin, Grace), dash attack and death fade were pulled forward from later phases.
- [ ] **Phase 5** First complete encounter
- [ ] **Phase 6** Supernatural abilities (Grace and Ruin as unlockable powers, further abilities)
- [ ] **Phase 7** Enemy variety (Possessed, Bound, Unbound)
- [ ] **Phase 8** Encounter manager and boss
- [ ] **Phase 9** Presentation, UI (form wheel, Vision indicator), polish, profiling with Unreal Insights, write-up

## Credits

Animations: Mixamo, Fab (see individual licences). Code and systems: original work.