# ER Stamina Management System (SKSE Plugin Requirement)

## Overview
This document defines the architectural requirements for a standalone SKSE (C++) plugin designed to completely overhaul Skyrim's stamina economy to match *Elden Ring*. 

This plugin strictly handles baseline stamina regeneration adjustments, dynamic combat states (sprinting, blocking), dynamic action costs (weapon weight scaling), and exhaustion penalties.

---

## 1) Engine Level Overrides (Regeneration Rules)

To adapt the rapid, delay-based stamina recovery of *Elden Ring*, the plugin must override specific GameSettings directly in memory during the `kDataLoaded` or `kPostLoadGame` SKSE event phases.

### 1.1 Action-Delay Regeneration
Stamina must regenerate rapidly, but only after a strict delay following any stamina-consuming action. Combat and out-of-combat regeneration must be identical.
* **`fDamagedStaminaRegenDelay`**: Override to `0.75` (Forces a 0.75-second pause before regen starts after an action).
* **`fCombatStaminaRegenRateMult`**: Override to `1.0` (Matches the out-of-combat rate to prevent Skyrim's native in-combat stamina penalty).
* **ActorValue Override**: Ensure the baseline `StaminaRate` ActorValue is set high enough (e.g., `15.0` or `20.0`) so that once the delay window passes, the bar fills rapidly.

---

## 2) Dynamic State Management

The plugin must monitor player animation and combat states to dynamically modify stamina costs and regeneration on the fly.

### 2.1 Out-of-Combat Sprinting (Infinite Sprint)
To match open-world traversal, sprinting must only consume stamina while the player is in an active combat state.
* **State Detection:** Continuously poll or hook `RE::PlayerCharacter::IsInCombat()`.
* **Out of Combat:** When `false`, dynamically zero out the sprint stamina drain (e.g., set `fSprintStaminaWeightMult` and `fSprintStaminaWeightBase` to `0.0`).
* **In Combat:** When `true`, restore the GameSettings/drain variables to their vanilla defaults.

### 2.2 The Block Pause
Holding a shield or weapon up in a blocking stance must completely stop stamina recovery.
* **State Detection:** Hook into the player's animation graph or poll `RE::PlayerCharacter::IsBlocking()`.
* **Active Block State:** Set the player's `StaminaRateMult` ActorValue to `0.0`.
* **Release State:** Restore `StaminaRateMult` to `100.0`. The `fDamagedStaminaRegenDelay` will govern the brief pause before filling begins.

---

## 3) Action Costs (Weight-Based Scaling)

Vanilla Skyrim does not charge stamina for light attacks. The plugin must intercept weapon swings and apply costs based on the equipped weapon's weight.

### 3.1 Attack Cost Formulas
Hook `RE::Actor::OnWeaponSwing` or animation graph attack events. Calculate and deduct stamina manually using the following formulas:
* **Light Attack Cost:** `8.0 + (EquippedWeaponWeight * 1.0)`
* **Power Attack Cost:** `15.0 + (EquippedWeaponWeight * 1.5)`
* *Note:* For dual-wielding, combine the weight of both equipped weapons before applying the multiplier.
* *Vanilla Cleanup:* Set Skyrim GameSetting `fPowerAttackStaminaPenalty` to `0.0` to prevent the engine from double-charging.

### 3.2 Movement Costs
* **Jumping:** Hook the `OnJump` event and deduct a flat cost (e.g., `10 SP`).
* **Dodging:** If integrating with a dodge mod (TK Dodge/DMCO), intercept their events to ensure the stamina deduction flags the engine's `fDamagedStaminaRegenDelay`.

---

## 4) Exhaustion Mechanics (Zero Stamina States)

Running out of stamina must severely punish the player, mimicking the *Elden Ring* vulnerability states.

### 4.1 The "Stamina Debt" (Negative Stamina)
* **Logic:** Do not prevent an attack if the player has less stamina than the required cost, as long as `CurrentStamina > 0`.
* **Execution:** Allow the stamina ActorValue to drop into the negatives (or track a hidden negative debt variable). The player cannot initiate any new actions (sprint, dodge, attack) until the regeneration delay passes and stamina climbs back above `0`.

### 4.2 Guard Break (Stagger)
* **Logic:** If the player is actively blocking and an incoming hit deals stamina damage that reduces their current stamina to `<= 0`.
* **Execution:** 1. Force the block state to drop.
  2. Trigger a heavy stagger animation (e.g., `RE::PlayerCharacter::KnockState` or a custom stagger spell effect).
  3. (Optional integration with ERCF) Flag the player as vulnerable to a critical Riposte for 2 seconds.

---

## 5) Technical Implementation Guidelines
* **GameSettings:** Use `RE::GameSettingCollection::GetSingleton()->GetSetting(...)` to fetch and overwrite settings.
* **Event Sinks:** Hook `RE::Actor::IsBlocking()` via animation graph events (e.g., `tailCombatIdle`) to reliably toggle the `StaminaRateMult`. Use `RE::Actor::OnWeaponSwing` to capture attack inputs before the animation fully commits.