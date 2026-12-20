# Installing on the iPad, iPhone and Apple TV

## iPad

After the Mac install (the iPad build uses the game's code it translated),
with the iPad connected:

```bash
./install-ios.sh YOUR_TEAM_ID
```

`install-ios.sh` builds the iPad's libraries (SDL3, FFmpeg, glslang,
SPIRV-Cross), makes a signing profile with those capabilities, builds the app
with its icon and installs it, then copies the game's files (15 GB) into it
over the cable, and your mods if you have any on the Mac.
The first run takes about 40 minutes.

Then open **Liberty Pro Max** on the iPad, check the settings, press
**Play**. The defaults are two thirds of the iPad's own screen (1820×1364
of 2732×2048, say) with SMAA at 60 fps; the game's own graphics menu
decides the rest: lower its view and detail distance if busy streets drop
below 60. **Frame limit** is 60, 40, 30 or Off; Off leaves the
pace to the screen, up to 120 fps on a 120 Hz one. The game's log is
`log.txt` in the app's Documents (Files › On My iPad, or `devicectl`).

### Free Personal Team on iPad (local branch)

This variant uses automatic development signing in Xcode, Increased
Memory Limit and local saves. It keeps the standard 4 GiB guest address
space without requesting Extended Virtual Addressing. Test reservations
on your device first. The iPad mini with A20 Pro on iPadOS 27.3 passed
the memory probe. Other devices and OS releases can have different limits.

After the Mac build, sign into your free team in Xcode. Connect the
unlocked iPad by cable, enable Developer Mode and run from the repository
root. Allow space for the game, your mods and the app.

```sh
./install-ios.sh --ipad --free
```

If multiple accounts qualify, append your Team ID. If multiple iPads
are connected, set `LPM_IPAD_UDID` to choose one. This mode uses a
separate app identifier, profile and upload state. The installer checks
the profile, installs the app, resumes complete chunks based on the file
names and sizes on the device, copies the Mac mods and verifies sizes.
For changes that keep file sizes identical, manually refresh the affected
game files. Mods are recopied on a full install.

Free development profiles normally expire after seven days. Keep the
app on the device and the build directory on the Mac. To request a fresh
profile and reinstall the existing build in place, run

```sh
./install-ios.sh --ipad --free --renew
```

Check the expiry printed by Xcode's profile check. Xcode may reuse
a still-valid profile. This command verifies the existing data without
uploading it. If files are missing, rerun the full command above.
Deleting the app can remove local saves. Back them up in Files before
deleting the app or changing teams.

### iPad touch controls

Open **Game → Edit touch layout** in the launcher. Choose a layout from
the menu, drag the buttons and tap Done. Reset restores the selected
layout. Cancel discards the edits. Connecting a controller hides the overlay.

- During touch play the mini-map and its rings sit at the upper left.
  Tap the mini-map to pause and Play in the menu to resume. Touch controls hide
  during loading. Menu rows, help and legend text have 16% taller letters
  and 8% more width, with the original row spacing.
  The game reads a separate HUD file generated from the current install
  or mod, leaving the source unchanged. The Pause button appears in play
  when the radar is hidden. Help stays left-aligned and moves up into
  the vacated space. The district appears below the mini-map with the
  street immediately underneath. Long labels narrow to fit. Help moves
  below these rows while they are visible.
  On the city map, drag to pan. Pinch or swipe vertically with two
  fingers to zoom. Tap inside the map to toggle a waypoint.
- Start the movement stick in the bottom left (first 33% of the width,
  bottom 39% of the height). The centre stays at the first touch. You
  can move your thumb outside this area. Activities retain split sticks. Hold
  **Run** to sprint. Double-tap **Run** to jump outside combat. The
  separate Jump button remains under **…**. Drag on the right or
  drag Fire while shooting to turn the camera. Long, quick sweeps turn
  faster. Slow movements and scope sensitivity retain fine control.
- In a vehicle, slide between the left and right arrows to steer or use
  the left stick for fine turns. Slide between gas and brake on the right.
  Hold brake to reverse after stopping. The handbrake sits above the pedals.
  Drag vertically on a steering arrow to lean on a bike. In a boat use
  the left stick with the pedals. Tap the upper-right weapon area to cycle
  or hold it for lights. The same area works while the weapon graphic fades.
  At speed or in a helicopter hold Exit for 0.45 seconds. A ring shows progress.
- Tap the camera to change view. Hold it for rear view, then release it.
  In transport, swipe horizontally across the free upper strip between
  the phone and the weapon. Left goes back one station and right advances
  one. Under **…**, tap Radio for next, swipe left for previous or hold it
  to switch the radio on or off. The game decides whether radio is available.
- **Vehicle targeting** is experimental. Tap a person or occupied car,
  tap Target to search in the camera direction, or drag it towards a
  sector relative to the vehicle. Drag down without a lock for the rear.
  When selecting an occupied car, a direct tap on a person comes first,
  followed by an attacker and then the driver. Your own car is excluded.
  Swipe up or down on Target with a person locked to shift the aim point.
  With a person locked, drag either Fire button to fine-tune the point.
  Tap empty space or drag the camera to release. Selecting never fires.
  When the in-game dot or crosshair is visible, camera assistance uses its
  position. Before it appears the centre is an estimate. The fire button
  shoots immediately even while turning. The game determines firing arcs,
  so a marker cannot guarantee a clear shot.
- Cars, bikes, boats and passenger seats offer Fire on both sides with an
  eligible gun. Fire stays on the right on foot. With vehicle
  assistance, pressing Fire can pick up a visible threat or a person at
  the crosshair. A drag takes manual control. For combined fire, acquire a target,
  hold Gas and slide onto the temporary zone above it when the marker is centred. Move back to Gas
  to stop firing. Release to end both inputs. Braking, losing alignment
  or losing the target interrupts combined fire. No combined gesture with
  thrown items, in multiplayer, or as a passenger.
- In a helicopter use the left stick for tilt. Move the right control
  vertically for lift and horizontally for yaw. Armed models have separate
  weapon buttons. Target helps turn the pilot camera. You still control
  aircraft heading, tilt, lift and fixed weapons.
- Hold the taxi action near a cab for passenger entry. Expand **…** for
  normal Y. The transit layout exposes direction and confirmation keys.
  When swimming, use the left stick, Swim, Climb and the nearby boarding
  action. Tap during a cutscene to reveal controls, then hold Skip.
- In activities, drag on either half to operate the corresponding stick.
  The controller panel under **…** provides direct buttons for scripted
  events. Use the return arrow to leave it.
- Tap **…** to show the secondary buttons and their labels. Use **Action (Y)**
  for scripted actions. Compact controls show just the icon. A bed icon
  replaces the recognized save prompt. Other scripted help stays visible.
  A car button
  appears above Fire near a usable vehicle. Its white rim arrow points
  towards the vehicle relative to the camera, including behind you. The game
  handles entry and chooses the door. **Pick up (LB)** also appears for
  nearby bricks and pickup hints. Aim at the window and hold **Throw**,
  drag to adjust, then release. A short tap gives a short throw input.
  Grenades use the same gesture. The shield appears near potential cover,
  and in cover. Its rim arrow estimates the direction to a nearby surface,
  favouring the one ahead if two are equally near. It disappears in cover.
  The game decides which surface to use on pressing the button.
  Tap a pause menu row directly. The menu cursor stays hidden during touch
  control. The D-pad icon toggles the
  gamepad controls for screens that require them.
- **Episodes.** These controls require single-player, the episode's game
  files and both **The episodes** and **Context controls and separate
  vehicle layouts** in Extras. See [choosing a story](using.md). They
  send standard pad commands. The current mission decides which are active.
  - In TLAD motorcycle races use the left and right arrows in circles
    above steering for bat swings (X/B). Hold for a heavy attack. The
    buttons appear with the equipped bat or race hint and are also under
    **…** on a motorcycle. Outside the race these keys can operate the
    headlights and cinematic camera.
  - In TBoGT, select the parachute at the weapon HUD and use the backpack
    action to equip it if needed. Follow the jump prompt. During descent
    steer with the left stick, tap the umbrella to open (A) and hold the
    video icon for another angle (B). Use the individual air brakes
    (LT/RT) or the middle control for both. **Hold scissors for 0.6 s**
    to detach (Y). Slide off before the ring fills to cancel. Alternative
    shoulder controls and camera are under **…**. These commands stay
    available throughout descent because opening is decided by the game.
    Auto detection uses altitude, airborne state and the pack or a help
    cue. If missed, choose **… → Parachute** on foot and use the return
    arrow to close the manual panel.
  - Use **… → Nitro / focus** (B) in eligible TBoGT car races. In other
    vehicles B can focus the camera. The APC driver has a separate cannon
    button (LB). Sticky bombs have a detonation key (D-pad down) on foot,
    in road vehicles and on boats. After switching weapons use **…**.
  - Episode activities use the two halves of the screen as sticks.
    In golf, aim on the left, then pull down and push up on the right or
    follow the A prompt. In dance sequences use the matching A/B/X/Y
    diamond or sticks and triggers. Rotate the right stick when drinking,
    move it horizontally to arm wrestle and use both sticks for air hockey.
    In Hi-Lo choose X for higher and B for lower. LB leaves where supported.
    A script without a recognised activity name or prompt can show generic
    buttons. Use **…** for more buttons or the controller icon for manual
    controls in scripted scenes. The editor includes both new profiles.
- Tap the phone icon or message indicator once. The game chooses the initial
  screen. If it ignores the request, the controls return to gameplay after
  1.25 seconds. Save prompts have their own controls.
- **Browse.** Swipe up on the handset to advance down a list, or down to
  go back up. Swipe sideways for a neighbouring column. Tap the handset
  or the centre checkmark to confirm the item highlighted by the game.
  Tapping a row does not move the highlight to that row. Taps outside
  the handset and its controls do not select anything.
- **One thumb.** Tap an arrow for one step or hold to repeat. Drag from
  the checkmark towards an arrow to move, return to the centre to stop
  and change direction. Lifting after a drag never confirms. Tap Back
  for one level or hold to go back repeatedly. Release to stop repeating.
- **Dial.** From the phone home screen, tap the dot grid below the left
  arrow. It sends one Up. On the native keypad highlight each digit and
  tap the checkmark once per digit, even for repeated numbers. Highlight
  the green handset and confirm to call. In other menus the grid simply
  moves up. The game handles number editing, call availability and costs.
- **Calls.** The signal panel has green and red buttons for answer and
  decline. During a conversation these send Yes and No / hang up, with
  Skip below when supported by the script. Call detection uses the game
  call flag and a phone sound cue. If the cue is absent, the checkmark
  and Back still send the same two game buttons. Incoming and outgoing
  tones can use the same panel. A call transition cancels queued taps.
- **Movement and photos.** Keep steering and using the pedals in road
  vehicles, on bikes and in boats. Aircraft retain the stick and collective.
  On foot, keep the movement stick and use a free area away from the handset
  to look around. In the phone camera use the left stick for zoom, the right
  for framing and the checkmark to take a picture. Follow the game prompt
  to send it.
- With touch auto-aim on and fists or a bat selected, tap a standing or walking person within six
  metres to face them. Tap someone else to switch or empty space to exit.
  **Punch** also selects an opponent, preferring someone attacking you.
  Hold for a series of punches or double tap for a punch and kick.
  **Run** becomes **Guard** in stance. Tap it to dodge or hold to block.
  Manual Kick is in **…** with a live unarmed lock. The lock persists
  between hits. After a defeat only a person actively targeting you can
  take over. Otherwise the controls leave the stance.
- During the completed arrest screen the whole overlay releases input
  and disappears. A wanted level alone leaves the controls available.
- With a gun on foot, spread two fingers in open space to stay aimed.
  Pinch them together to release. Use separate gestures. The stick and
  buttons do not participate. Tapping **Aim** still toggles aim.
  Swipe horizontally on Aim to cycle targets. Tap the head, torso or legs
  to pick a region, or swipe up or down on Aim to move one region at a
  time. Drag Fire to adjust the point relative to a moving person. A change
  of target or region resets the adjustment. For fine control the camera
  follows the requested point using the HUD reticle when available. A
  blocked region can fall back to another exposed part. Automatic switches
  return to the torso. Pose, cover, camera motion and weapon spread can affect
  the actual shot. A direct tap overrides automatic selection. A bystander
  crossing the reticle does not override a threat. An attacker targeting
  you ranks first, then marked enemies and police during a wanted level.
  Range, obstructions and eligible firing directions still matter.
- Hold Fire on enemies to keep firing while there are exposed targets.
  If your target ducks, the assist checks exposed body regions and looks
  for another clear enemy. With only a hidden enemy left, keep holding
  to resume when they appear. When the last target is lost the burst
  stops. Release and press again to start a new burst. Starting on a
  neutral or explicitly tapping one allows neutral follow-ups.
- In cover, aim first for gentle attraction near the sight. Drag to
  correct and flick away to detach. Blind fire stays manual. A scope
  gets only slight drag slowdown. The target ring shrinks near alignment.
  White tracks, green means aligned with a clear estimated path, orange
  means obstructed. A brief red flash requires both a health or armour
  decrease and last damage attributed to the player.
  Tap a visible person to select them without firing. Tap empty space
  to leave aim, or drag to look around.
  Fire alone can also aim for you.
  **Trigger (RT)** always sends the raw trigger for scripted activities.
  Use the top-right weapon area when the inventory has another weapon.
  Tap to cycle forward or swipe left to cycle back. On foot, swipe down
  on the weapon icon to reload. Holding it for 0.38 seconds and releasing
  or choosing Reload under **…** also works.
- In **Extras**, disable **Context controls and separate vehicle layouts**
  for the original vehicle profile with two directional fire buttons. Its
  saved positions remain under Vehicle (V1). Disable **Aim in vehicles**
  for manual fire, or enable **Vehicle target indicator only** to keep
  the marker without camera correction or combined fire. Sliding to fire
  has a separate switch. **Extra fire button above gas** defaults to on.
  An existing off preference takes precedence. High contrast outlines
  default to off.
- **Extras** also contains Touch auto-aim, Auto-switch on kill and Manual
  target switching. All three default to on. Assistance applies on foot
  in single player with ordinary firearms. The game chooses eligible
  targets. Scoped, heavy and thrown weapons do not use hard lock-on.

## iPhone (experimental)

The same, with the iPhone connected instead (with both connected,
`--iphone` picks the phone):

```bash
./install-ios.sh --iphone YOUR_TEAM_ID
```

The launcher's resolutions are the phone's own screen at half, two
thirds (the default), five sixths and full size: 1912×880 of 2868×1320,
say. Play it with a controller or a keyboard: the touch controls are laid out
for the iPad's screen and come out small on a phone.

## Apple TV (experimental)

After the Mac install, with the Apple TV paired:

```bash
./install-ios.sh --tv YOUR_TEAM_ID
```

The same steps as for the iPad, built for tvOS. Before gameplay, a native
launcher offers Game, Graphics, Fixes and Extras tabs, with a shared Play
button. The default is 1920×1080 with SMAA and no software frame limit.
Graphics also offers 1280×720 and 1600×900. The fourth-generation Apple TV
4K (A19) adds 3840×2160 under **Graphics → Resolution**. The episodes are on
by default and can be changed in Extras. Their folders are copied with the
game's.

On the A15, DXT textures are decoded on upload, which increases texture
memory use. The default texture quality helps fit the A15 model's 2.1 GB
app memory limit. On the A19, Metal samples DXT1, DXT3 and DXT5 as BC1,
BC2 and BC3. Keeping these textures compressed avoids CPU decompression
and reduces texture memory use. 4K still uses larger render targets.
The log is `log.txt` in the app's Library/Caches (`devicectl`).

If a copy is interrupted, run the uploader again with the same state file
to resume it. Play warns when the transfer marker is not ready. After the
transfer has stopped, **Try Existing Files** can start an existing install
without removing the marker; incomplete game files may still fail to load.
The recovery action is unavailable when `GTAIV.exe` is missing or empty.
A `GTAIV.exe` that is not version 1.0.8.0 does not disable it: the app
then closes at Play, and `log.txt` names the file.

The app's icon is made on your Mac from the logo in your own game files,
as on the iPad.
