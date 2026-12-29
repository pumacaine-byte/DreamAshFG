# DreamAsh

A two-player anime fighting game built with Unreal Engine 5.9 and C++. The seven fighters are Carmilla, Reiju, Mule, Ludora, Priest David, Yuriho and Viardic.

## Run on Windows

Install Unreal Engine 5.9 and the Visual Studio C++ game development tools with a Windows SDK. Clone this repository and run these commands in PowerShell from its root. Set `$UE` to your engine installation.

```powershell
$UE = 'D:\gamin\UE_5.9'
$Game = (Resolve-Path .\DreamAsh.uproject).Path
& "$UE\Engine\Build\BatchFiles\Build.bat" DreamAshEditor Win64 Development "-Project=$Game" -WaitMutex -NoHotReloadFromIDE -NoLiveCoding
& "$UE\Engine\Binaries\Win64\UnrealEditor.exe" $Game -game -windowed -ResX=1440 -ResY=810 -NoLiveCoding
```

Add `-DreamAshTraining` to start in training. Open `DreamAsh.uproject` to work in the editor. After changing a C++ class layout, close the editor and rebuild before playing.

Keep `ArtPipeline` beside the project file. DreamAsh reads animation cels, stages, sounds, music and menu artwork from that directory at runtime. The repository includes the source project and runtime assets. Unreal generates local binaries, caches and captures.

## Combat

DreamAsh runs the simulation at 60 ticks per second. Directions use numpad notation facing right. The attack buttons A, B and C correspond to Light, Medium and Heavy. An airborne attack uses the prefix j.

- All fighters have 15,000 HP. A jump leaves the ground on frame 3. Yuriho has three jumps, Mule has one and everyone else has two.
- A Light starts hitting on frame 5 and preserves an airborne opponent's vertical momentum. Air attacks give three extra frames of hitstun. CPU opponents and training dummies air tech at the first legal opportunity.
- Repeating a move in one combo adds 7% recoil and subtracts 7% damage per prior hit with that move. These modifiers stack additively on top of normal combo scaling. A different move keeps its own count. Repeated forward Heavies also send the defender farther away.
- A successful 3C sweep recovers immediately. The cooldown is 42 frames from activation. L1 performs Trick Attack. Stand for a high fake into a sweep or crouch for a low fake into an overhead. The fake lasts 18 frames before the seven-frame finish.
- Press L2 on hit to cancel into the alternate distortion for 50 heat. The confirm window lasts 12 simulation frames and accepts buffered input.
- Yuriho can use R1 to place or recall a shadow during attacks and guard. Her Fuma stuns for a second while gravity continues. Tap Heavy three times in the air to finish with a downward strike.
- Carmilla's second aerial Heavy drives through the opponent on hit and finishes with a stomp. Blocking it makes her backflip away. Cat, bat and rat each recharge in six seconds. Bat and rat stun for a second. The rat hits low once and misses prone opponents.
- Priest David begins with four of eight Holy bars. Standing R1 heals and restores one bar. Forward and air Drive cost one each. Fire and orbit cost two each. Taking damage dismisses his projectiles. His L2 is Divine And Ballin.

## Run the combat tests

After building, run this from the same PowerShell session.

```powershell
& "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $Game -unattended -NoLiveCoding -NoSound -RenderOffScreen -NoSplash -NoP4 -ExecCmds="Automation RunTests DreamAsh.Combat; Quit" -TestExit="Automation Test Queue Empty"
```
