# iPad input regression matrix

Run touch_controls, touch_world, auto_aim*, launcher_mobile_options, launcher_options,
pad_feedback and the installer tests. Build the iphoneos target. Repeat the device
column in a save where that action is available. Automated checks do not validate
guest camera response or mission scripts.

| Area | Automated contract | On device |
| --- | --- | --- |
| Episodes / jump | TBoGT only. Require a jump cue or a pack and altitude. Reject ordinary jumps. Keep controls after pack removal until landing. Clear on swim, vehicle, death or story change. Deploy, steer, independent and paired brakes. | High Dive, BASE jump, helicopter exit, pause, landing on water and road, retry |
| Episodes / vehicles | TLAD bike sides send X/B. TBoGT road nitro sends B. APC gets LB irrespective of personal weapon. Suppress unrelated commands in IV and other seats. | Lost race, triathlon, APC, Buzzard, exit while holding fire |
| Episodes / explosives | Detonate uses D-pad down, independent of radio, weapon cycle and phone. Preserve access after weapon switch. | Sticky bombs on foot and on a boat, switch weapon, answer call, detonate |
| Episodes / activities | Left/right sticks, golf swing, dancing, card predictions, drink rotation and LB exit. No world attacks. Check all screen sizes. | Golf, club, champagne, Hi-Lo, arm wrestling and hockey. Check fallback during a mission |
| Pause / map | Resume glyph, radar hit area, waypoint and pinch events | Open via radar, resume, repeat with radar hidden |
| All vehicle seats | No redundant gear or rear button, left fire, accessible radio, distinct tap/hold | Switch view and station, hold rear view, release, brake, exit |
| Weapons | HUD hit and action for foot and vehicle, held item classification | Cycle, reload, change slot during fire, pick up brick and enter car |
| Cover | No shield from aim or stale prompt alone | Empty road, wall, enter and leave |
| Phone lifecycle | Opening sends Up once. No A or B until a fresh visible phone. Cancel on timeout, menu, loading, arrest, background or stale feed. | Locked story phone, envelope, in-game clock, incoming call during pause, re-open on foot |
| Phone navigation | One axis per swipe. Drag never selects. Only handset and dedicated controls confirm. Consecutive presses require a release witnessed by a new snapshot. | Phonebook, SMS, dates, options, long lists, previously dialled numbers, camera and episodic menus |
| Phone number entry | Dial requests one Up. Directional taps and centre drags never press Select on release. Confirm repeated digits at 15, 30 and 60 game frames per second. Never infer a digit or send a call from a timer. | Enter 911 and a repeated digit, correct with Back, choose the green handset, test a cancelled call |
| Calls | Fresh state cancels held input on ringing, conversation and return to list. One reply per intentional tap. No unattended Back loop. | Accept, decline, scripted Yes / No, skip, caller hangs up, incoming during scrolling |
| Phone movement | Steering and accelerator survive opening and close. Ignore a steering drag onto a phone key. Default controls leave the handset clear. Phone touches cannot trigger actions in the world. Save and raw controls stay independent. | On foot, car, bike, boat, aircraft, passenger, save and real pad handoff |
| Camera | Small drag, immediate release, threshold, manual priority | Test at 30 and 60 fps on foot, aiming, driving and on water |
| Target | Visible hostile, manual character/car, generation, range, loss and LAN | Reproduce cee0343 crash by tapping a moving car and firing, then pause and resume |
| Fist fight | Tap selects and switches. Punch starts a lock, hold chains, double adds a kick. Guard suppresses strikes. | Check turning, dodge on tap, block on hold, empty tap to leave, kick in More |
| End of fight | Dead, distant or recycled target can transfer only to someone targeting the player. Otherwise release LT and cancel held actions. | Defeat opponent beside a bystander, then with another attacker. Check no jump, car entry or stray punch |
| Arrest | Busted hides the entire overlay and resets input. Wanted and pursuit leave input available. | Escape before arrest, check grey screen with a finger down, verify clean controls after station respawn |
| Cover bearing | Same near-wall test for visibility and direction. Camera-relative, no arrow on exit. | Stand between a car and a wall, turn at a corner, enter and leave cover |
| Place names | Area and street use separate baselines under the radar in HD and CRT. Source mod, colour and alpha survive. | Cross a district boundary while driving, check long names and subtitles |
| Station strip | One left/right step in all riding layouts. No gesture over radar, weapon, menus or phone. Radio button only in More. | Swipe while accelerating and locked, check no camera pan and no shot, hold Radio in More |
| Drive-by reticle | Native dot or crosshair controls error and alignment. Reject stale, hidden and non-finite coordinates. | Check moving targets left and right from road, bike, boat and passenger. Fire immediately, drag for manual control |
| Stick start | Lower-left third by lower 40% in world layouts. Drag continues past the edge. Keep activity split and phone input. | Tap above the zone or with another finger on stick. Check pilot, boat, swim and driving. |
| Selected person | Reject own vehicle, dead or recycled occupants and empty seats. Explicit passenger beats car, attacker beats driver. | Select an occupant on foot and from a different car. Check crossing traffic and entry/exit. |
| Body selection | Tap head, torso and legs. Vertical aim step preserves lock. No stale region after switching, cancellation or role change. | Test a moving and seated person, manual pan, horizontal cycle and shot timing. |
| Melee taps | Tolerate finger drift. Fists and bat acquire but skip seated peds. No kick with a bat. | Lock and switch without firing, touch empty space to leave, check defence and handoff. |
| Threat order | Attacker, enemy or pursuing officer beats neutral centre or driver. Manual tap wins. Stable until blocked/lost. | Place a bystander in front of distant enemies, repeat in a car |
| Fire intent | Hold on a threat, pause for cover, resume on exposure, stop after final kill. Explicit neutral and new press reset intent. | Release/repress, change weapons, move passenger to driver, check blind fire and manual trigger |
| Sight | Compare view and weapon traces. Use exposed region then restore preferred part. Reject stale handles. | Wall, shoulder, car roof, windscreen, occupied boat. Observe response at 30 and 60 fps |
| Soft aim and feedback | Bounded cover ramp, slow scope, break on flick, reset on loss. Damage indication requires attribution. | Check peek and corrections, pilot weapons, aim marker, grenades, LAN and real pad bypass |
| Location stack | Two right-aligned rows below radar. Clear messages, help and mission captions. Restore known help position after contextual action. | Long names, different aspect ratios, hide radar, revisit bed and taxi. |
| Compact actions | Icons only on collapsed controls. Expanded actions and VoiceOver retain names. No controller badges or duplicate save instructions. | Save, throw, taxi, phone accept, exit, skip and pickup with both border options. |
| Weapon gestures | Two free touches spread to aim, close to release once. Neither can pick a ped. Down on weapon reloads without cycling. Preserve map pinch, aiming swipe and single tap. | Move while aiming. Lift either finger first. Cancel via phone, reload during aim, switch weapons in a car. |
| Camera and accuracy | Accelerate long quick sweeps, preserve fine motion and immediate stop. Fire-only aim tracks selected part. Adjustments persist and reset on switch. | Compare head and chest impacts, cover, scope and burst follow at 30/60 fps. |
| Right fire | Default on only for eligible vehicle layouts, saved off wins. | Gas and both triggers, mission prompt, exit car. Drag either fire button on a locked person, then release via a camera drag. Verify offsets reset for the next occupant. |
| Recovery | Reset queued inputs and held actions | Switch roles, attach pad, background and resume |

## Field note

Full controller lock can pull the view back to the torso despite the HUD
marking the head. The Camera and accuracy tests exercise the transition to
free aim, invalidated ped handles and offset reset. Use the actual impact
on a stationary target to check alignment on-device. Aim correction uses
the screen centre when no HUD reticle is available. Check both directions
of motion after changing from cover to free movement and after a reload.
The weapon gesture uses the foot reload input. Vehicle controls retain
their existing weapon and light bindings.

The cee0343 device log ends with SIGBUS at guest 0x310 in 004151B0,
called through 00B3D2E0 and 00B45F30. The generated native table binds
00B45F30 to 59471B11. Avoid that on-screen query during the render callback.
Retain the original log outside Git.

The old centre override could promote a passing neutral over an attacker.
See Threat order and Fire intent. Sight uses 0092A400 with the call shape
at 00A5BCAE, a single aligned result and a validated vehicle exclusion.
The camera centre comes from the clip matrix. The held model position
falls back to shoulder height. The game decides actual bullet penetration.
The mocked physics test verifies selection and trace routing, not materials.
Check glass, low cover, camera response and frame cost on hardware.
Check saves and settings before and after installation.
