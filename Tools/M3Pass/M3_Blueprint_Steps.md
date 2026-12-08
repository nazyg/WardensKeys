# Warden's Keys – M3 audio, VFX and patrol: Blueprint steps

The editor script (Tools/M3Pass/m3_pass.py) already does these things:
- It imports `SFX_Footstep_01-04` and `SFX_Ambient_Dungeon` (looping) into `/Game/GAME3020/Audio`.
- It adds these to MAP_Main: one ambient sound, point lights at every key (warm), trap (red) and exit (green), a post-process volume (`PPV_M3_Mood`), and 4 patrol TargetPoints around each Warden. They sit in the Outliner folders `M3_Audio`, `M3_Lighting` and `M3_Patrol`.
- It halves the brightness of the sun and the sky light. The old values are in `Tools/M3Pass/m3_pass.log`.

These are the parts you still do by hand. Start only after the menu/HUD work is finished and saved.

---

## 1. Footsteps – BP_ThirdPersonCharacter

**Variables**
- `FootstepSounds`: a Sound Base **array**. Add 4 elements: SFX_Footstep_01, 02, 03 and 04.
- `FootstepTimer`: a Float, set to 0.

**Event Tick** (if Tick is already used, add a Sequence node):
1. Get **Character Movement → Is Moving On Ground**, AND it with **Get Velocity → Vector Length > 50**.
2. Branch. On **False**, set `FootstepTimer` to 0.
3. On **True**, set `FootstepTimer` to `FootstepTimer + Delta Seconds`.
4. Work out the step interval with **Select Float**:
   - Crouching (`Is Crouched`, or your own crouch bool): **0.6**
   - Sprinting (your sprint bool): **0.3**
   - Otherwise: **0.45**
5. Branch on `FootstepTimer >= interval`. On **True**:
   - Set `FootstepTimer` to 0.
   - **Play Sound at Location** with these inputs:
     - Sound: `FootstepSounds` → **Random** (array node)
     - Location: `GetActorLocation - (0, 0, 90)`
     - Volume Multiplier: **Select Float** (crouched 0.3, otherwise 1.0)
     - Pitch Multiplier: **Random Float in Range** 0.9–1.1

## 2. VFX – Niagara

**Create the systems.** Do this twice in `Content/GAME3020/VFX`: right-click → **FX → Niagara System** → *New system from a template* → **Omnidirectional Burst**.
- `NS_KeyPickup`: In **Initialize Particle**, set Color to gold (1, 0.8, 0.2) and Lifetime to 0.6. Set Spawn Burst Count to about 40.
- `NS_AlarmBurst`: Set Color to red (1, 0.1, 0.05), Lifetime to 0.8 and Spawn Burst Count to about 60.

**Hook them up**
- **BP_Key**: on pickup, just *before* Destroy Actor, call **Spawn System at Location** with `NS_KeyPickup` and **Get Actor Location**.
- **BP_AlarmTrap**: where the trap triggers (next to the existing SFX_Alarm sound), call **Spawn System at Location** with `NS_AlarmBurst` and **Get Actor Location**.

## 3. Patrol – BP_Warden

**Variables**
- `PatrolPoints`: a **Target Point** object reference **array**. Tick **Instance Editable**.
- `PatrolIndex`: an Integer, set to 0.

**Custom Event `Patrol`**
1. Branch: is the Warden NOT chasing or investigating (your existing state bool) AND is `PatrolPoints` **Length > 0**?
2. If yes, call **AI MoveTo** with Pawn = Self, Target Actor = `PatrolPoints[PatrolIndex]` and Acceptance Radius = 50.
3. **On Success**: set `PatrolIndex` to `(PatrolIndex + 1) % Length`, then **Delay 1.0**, then call **Patrol**.
4. **On Fail**: **Delay 0.5**, then call **Patrol**.

**Call `Patrol`** at these points:
- At the end of **BeginPlay**.
- Where the Warden gives up the chase or finishes checking an alarm location.

**Assign the points in MAP_Main**
1. Select each Warden. In Details → `Patrol Points`, add 4 entries and pick `WardenN_Patrol_1–4`.
2. Press **P** in the viewport to show the nav mesh. Drag any patrol point that sits in a wall or outside the green area until it is on the green area.

## 4. Quick tuning checklist
- If the level is too dark or too bright, change **PPV_M3_Mood → Exposure → Exposure Compensation** (-1 now; try -0.5 to -1.5).
- If the ambient sound is too loud, change **Ambient_Dungeon → Volume Multiplier** (0.35 now).
- To make a key light stronger or weaker, change Intensity (6 cd now) or Attenuation Radius.
- Play from start to finish. Check that the footsteps are quieter when crouched, every key sparkles, every trap bursts, and both Wardens loop their patrol and go back to it after a chase.
