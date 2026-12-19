# iPad input regression matrix

Run touch_controls, touch_world, auto_aim*, launcher_mobile_options, launcher_options,
pad_feedback and the installer tests. Build the iphoneos target. Repeat the device
column in a save where that action is available. Automated checks do not validate
guest camera response or mission scripts.

| Area | Automated contract | On device |
| --- | --- | --- |
| Pause / map | Resume glyph, radar hit area, waypoint and pinch events | Open via radar, resume, repeat with radar hidden |
| All vehicle seats | No redundant gear or rear button, left fire, accessible radio, distinct tap/hold | Switch view and station, hold rear view, release, brake, exit |
| Weapons | HUD hit and action for foot and vehicle, held item classification | Cycle, reload, change slot during fire, pick up brick and enter car |
| Cover | No shield from aim or stale prompt alone | Empty road, wall, enter and leave |
| Phone | Separate presses, cancellation, no stale confirm or repeated hangup | Answer, scroll, dial, dismiss, reopen while driving |
| Camera | Small drag, immediate release, threshold, manual priority | Test at 30 and 60 fps on foot, aiming, driving and on water |
| Target | Visible hostile, manual character/car, generation, range, loss and LAN | Reproduce cee0343 crash by tapping a moving car and firing, then pause and resume |
| Fist fight | Tap selects and switches. Punch starts a lock, hold chains, double adds a kick. Guard suppresses strikes. | Check turning, dodge on tap, block on hold, empty tap to leave, kick in More |
| End of fight | Dead, distant or recycled target can transfer only to someone targeting the player. Otherwise release LT and cancel held actions. | Defeat opponent beside a bystander, then with another attacker. Check no jump, car entry or stray punch |
| Arrest | Busted hides the entire overlay and resets input. Wanted and pursuit leave input available. | Escape before arrest, check grey screen with a finger down, verify clean controls after station respawn |
| Cover bearing | Same near-wall test for visibility and direction. Camera-relative, no arrow on exit. | Stand between a car and a wall, turn at a corner, enter and leave cover |
| Place names | Area and street share a baseline in HD and CRT. Source mod, colour and alpha survive. | Cross a district boundary while driving, check long names and subtitles |
| Station strip | One left/right step in all riding layouts. No gesture over radar, weapon, menus or phone. Radio button only in More. | Swipe while accelerating and locked, check no camera pan and no shot, hold Radio in More |
| Drive-by reticle | Native dot or crosshair controls error and alignment. Reject stale, hidden and non-finite coordinates. | Check moving targets left and right from road, bike, boat and passenger. Fire immediately, drag for manual control |
| Stick start | Lower-left third by lower 40% in world layouts. Drag continues past the edge. Keep activity split and phone input. | Tap above the zone or with another finger on stick. Check pilot, boat, swim and driving. |
| Selected person | Reject own vehicle, dead or recycled occupants and empty seats. Explicit passenger beats car, attacker beats driver. | Select an occupant on foot and from a different car. Check crossing traffic and entry/exit. |
| Body selection | Tap head, torso and legs. Vertical aim step preserves lock. No stale region after switching, cancellation or role change. | Test a moving and seated person, manual pan, horizontal cycle and shot timing. |
| Melee taps | Tolerate finger drift. Fists and bat acquire but skip seated peds. No kick with a bat. | Lock and switch without firing, touch empty space to leave, check defence and handoff. |
| Recovery | Reset queued inputs and held actions | Switch roles, attach pad, background and resume |

## Field note

The cee0343 device log ends with SIGBUS at guest 0x310 in 004151B0,
called through 00B3D2E0 and 00B45F30. The generated native table binds
00B45F30 to 59471B11. Avoid that on-screen query during the render callback.
Retain the original log outside Git. Check saves and settings before and after installation.
