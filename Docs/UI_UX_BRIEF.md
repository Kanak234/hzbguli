# UI / UX Brief — Hazaribagh Galiz

## 1. Visual Identity
- **Palette**:
  - Deep Slate Charcoal (`#0F141D`) for panels
  - Warm Amber / Jharkhand Terracotta (`#FF7A18`) for primary highlights & mission markers
  - Crimson / Cobalt Police Flash (`#E33D6F` / `#3B82F6`) for Wanted Stars
  - Crisp Off-White (`#F1F5F9`) for typography
- **KP Orbit Watermark**: `logo-mark.svg` rasterized to crisp RGBA texture (`T_KP_LogoMark`), displayed:
  1. On the Splash Screen (with title & `© OpenStreetMap contributors`).
  2. Small (40x40 px, 75% opacity) in the **bottom-right corner** of the in-game HUD at all times.

## 2. Screen Flow
1. **Splash Screen**: 2.5s animated intro showing KP Orbit Mark, *Hazaribagh Galiz* emblem, *Team Wanted Level AI*, and *© OpenStreetMap contributors*, transitioning cleanly to Main Menu.
2. **Main Menu**:
   - Continue (if save exists)
   - New Story (starts Chapter 1, Mission 01)
   - Chapter & Mission Select (all 5 chapters / 28 missions accessible for testing & replay)
   - Load Game (3 save slots)
   - Settings (Graphics, Audio, Controls)
   - Credits (Team Wanted Level AI, ODbL © OpenStreetMap contributors, license summary)
   - Quit
3. **In-Game HUD**:
   - **Bottom-Left**: Real-time **OSM Vector Minimap** showing road geometry, Jheel water, player directional arrow, mission objective blip, police unit dots, and pulsing LKP search circle.
   - **Top-Right**:
     - **Wanted Stars (1–5)** with active pursuit pulse / search cooldown indicator.
     - **Health & Armor Bars**, **Cash (`₹`)**, **Active Weapon / Ammo**.
   - **Top-Left**: Current **Chapter & Mission Objective**, timer/checkpoint banner, and optional **AI Director Telemetry Pill** (`F8` toggle for judges showing Witness/LKP/Roadblocks/Ollama status).
   - **Bottom-Center**: Vehicle Speedometer (`km/h`), Vehicle Name, Radio Station toast, and **Subtitle / Ollama Hinglish Dialogue Box** (with `[E] Talk` / `[1-3]` quick Hinglish response or `[Tab]` close).
   - **Bottom-Right**: **KP Orbit Watermark** (`T_KP_LogoMark`).
4. **Pause Menu (`Esc`)**: Resume, Restart Checkpoint, Save Game, Load Game, Settings, AI Director Inspector, Exit to Main Menu.

## 3. Controls
- **On Foot**: `WASD` Move, `Shift` Sprint, `Space` Jump, `LMB` Attack / Fire Stun Blaster, `RMB` Aim, `F` Enter/Exit Vehicle, `E` Interact / Talk to NPC (Ollama), `Q` Switch Weapon (Melee / Bijli Stun Carbine).
- **In Vehicle**: `W/S` Throttle/Brake/Reverse, `A/D` Steer, `Space` Handbrake, `H` Horn, `R` Cycle Radio Station, `F` Exit Vehicle.
- **System**: `Esc` Pause, `F5` Quick Save, `F8` AI Director Telemetry Overlay, `M` Full Map / Mission Log.
