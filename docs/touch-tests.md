# iPad input regression matrix

Run touch_controls, touch_world, auto_aim*, launcher_mobile_options, launcher_options,
pad_feedback and the installer tests. Build the iphoneos target. Repeat the device
column in a save where that action is available. Automated checks do not validate
guest camera response or mission scripts.

| Area | Automated contract | On device |
| --- | --- | --- |
| Sniper input | Route +/- straight to the game's scoped zoom function, no movement or D-pad events. No free aim disc in slot 6, including expanded controls. | Check walking option on and off, turn, move independently, zoom in and out, swap weapons mid-hold |
| Leave cover | Run becomes one cover press. No automatic sprint on release or exit, no second shield. | Enter holding Run, exit with fresh tap, hold through exit, press again to run |
| Cab prompts | Skip and hurry require explicit cues. Only allow back when cancelling an address change. Hurry is a single press per ride. | Hide help, change address, request speed twice, open more, pause, exit and hail another cab |
| Computer | Only Pause, keyboard and logout on top. Hold absolute hover across idle polls. Tap at initial point, swipe to scroll, long drag, two-finger keyboard. No click through controls or stale drag. | Cafe, mail and police car. Check corners and centre at full and reduced resolution. Pause mid-drag, resume, type, logout and re-enter. |
| Incoming call | Only Answer and Decline below the radar for a ringing handset. Cancel pending scroll. Restore saved phone positions after the call. | Ring from idle and contacts on foot, driving and flying. Test muted sound, pickup, decline, timeout, scripted choice, pause and steering. |
| Fire continuity | Closest exposed hostile on acquisition. Keep visible tap or automatic target. Recheck on occlusion or death during fire. Reject corpses. | Crossing NPCs, brief exposure, driver and passenger, no civilian fallback |
| Fine aim | Cover, manual aim and scope share assistance with drag override. | Scope zoom, slow correction, release, flick, return to ordinary aim |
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

## Situational controls review · F01–F20

Keep the saved action IDs. Use separate Jump and Run everywhere. Prefer direct
buttons for available commands. Keep a complete raw panel when a script changes
its inputs. Do not infer a guest controller preset from the filename.

| Area | Automated contract | On device |
| --- | --- | --- |
| F01–04 | Mapping applies only to touch gameplay. Full/half triggers, stick clicks, radar tap versus hold. | Compare current controller preset and manual bindings, scoped/normal lock, rear view and TLAD companion stats. |
| F05–08 | Repeated Run never injects Jump. Parse high-bit control codes without changing save fingerprints. Separate alternate strike. | Ladder, FIN2, BELL6, melee at taxi, vendor, minigame exit and RU save. |
| F09–13 | Passenger triggers, short pedal taps, cinematic, taxi stick + hurry and retained yaw with explicit reset. | ELIZA_3, boat RPG, ignition, triathlon, taxi skip, helicopter call and landing. |
| F14–17 | Explicit keyboard, equipment independent hose, separate phone photo controls, no Call in save. | Computer search, browser, fire truck, camera and incoming call at different speeds. |
| F18–20 | Distinguish descent from canopy cue, golf pan with zoom, explicit radio options. | Pack loss, BASE jump, golf swing after pan, alternate radio hold and track on Independence FM. |

## Context actions and optics

| Area | Automated checks | On iPad |
| --- | --- | --- |
| Rifle | Require a live scope for signed zoom. Cancel on loss of camera, slot, HUD, freshness or layout. Ordinary zoom remains RS. | ELIZA1, both rifles, extended scope toggle, release while zooming and swap guns. Check the player stays still after exit. |
| Obstacles | No collision, one post, far wall, diagonal low ledge, high wall, rear surface, invalid physics. | Walk towards and away from a wall and a car. Compare icon, bearing and RB result. Try vault then leave cover. |
| Phone | Distinguish phone Capture from editor Capture. Require Browse, consume a single confirm, discard input across a call or mode change. | Open Camera from the handset. Frame and zoom, take, review and send a mission photo. Test incoming call, back and reopening in IV and episodes. |
| Cab and icons | Check destination, radio, fare skip and rear view changes. Preserve action IDs, editor and fallback. | Test selecting and changing a destination, paid skip, hurry, train and rear-view hold. Check both languages and compact/expanded UI. |
| Sweeps | Check faster touch response in free look, aim and scope, including fine motion. Keep the stick cap, immediate stop, reversal and original physical lock-release threshold. | Compare camera on foot and driving at 30/60 fps. |

## Context resolution and ownership

| Area | Automated checks | iPad follow-up |
| --- | --- | --- |
| Phone | Lower all default handset cells on foot only. Preserve passenger, swimming, car, pilot, safe areas and explicit positions. | Compare contacts at 1158 × 756, capture, call, driver with gas held and passenger. |
| Ownership | Verify single LB at terminal, block aim, pedal and second shot until a new touch. Retain two fires when appropriate. | Drive a police vehicle past a stop with a finger on Gas. Open/exit terminal. Test fire engine and browser. |
| Transit | Address vs skip, repeated X and shared HUD. Preserve fallback for unknown hints and explicit train actions. | Try metro, cab hurry with HUD hidden, changing route then skipping. |
| Activities | Resolve physical actions, artwork and hold changes together. Keep unconfirmed controls on primary panel. | Darts, bowling, pool, arm wrestling, golf, dance, raw controller and saved layouts. |
| Episodes | Distinguish unknown, free fall and open canopy including More. Separate actual nitro hints from cinematic. | Check TBoGT deployment, detach, landing, on foot fallback, race and ordinary car, TLAD. |
| Recovery | Remove stale held buttons and delayed input across changes of action. | Pause, call, controller takeover, return to play. |

Taxi regression overlay. Retain a dedicated rear-view control and the camera hold.
Test unknown → destination → trip → missing hint at speed → stop → skip,
hurry once per ride, changing destination while moving, same car after exit.
Ensure the weapon HUD cannot submit X and no held confirm buys a skip.


## Fast camera and scripted seating

| Area | Automated checks | iPad follow-up |
| --- | --- | --- |
| Camera | Compare the same normalized motion at different frame rates. Check small movements, diagonal limit, zoom, rotation and manual lock correction. | Compare short swipes, wide turns, optical zoom, cover and driving. Check that dragging no longer triggers a target tap and that releasing stops the camera. |
| Stand up | Match translated get-up prompts only. Separate LT from LB. Require a fresh tap and release on scene change. Check normal and expanded panels, suppressed inputs and unrelated prompts. | French Tom, Goldberg and ordinary seats. Check icon without label, one tap, no attack or lingering aim. Open pause, return and wait for the prompt to disappear. |


## Touch help in the HUD

- Automated checks cover source markup, semantic commands and physical buttons, ambiguous and missing actions, multiple controls, raw fallback and reset.
- On iPad check a fresh prompt, held prompt and replacement. The icon must match the visible control and pulse once. Repeat after moving controls, switching profiles and connecting a controller.
- Check seated missions, taxi, cover, pickup and episode actions. Unknown instructions and unsupported formatting retain the whole native message. Check that save suppression, phone, pause, subtitles, radar and place labels still work.


## Internet café cursor regression

- Automated checks cover jumps between opposite corners, a tap immediately after a swipe, drag, held hover and cancel. Verify zero relative desktop motion, click edges, page coordinates and hit tests at both render scales, including a centred wide frame. Keep map drag deltas and waypoints.
- Device checks cover tapping the first and last links in the café, switching between mail and a website, scrolling then tapping a different column, using the police terminal, pausing, logging out and returning to the map. Repeat with a real controller connected and disconnected.


## Transport, terminal and trainer

- Compare road and boat pedals and steering, including a simultaneous steer and throttle, phone transitions and a saved layout. Check motorcycle, boat, helicopter, car, taxi and boarding from water. Verify the jump and reload discs do not collide with run. Compare the same pan on foot, in a sight and in a vehicle.
- Test terminal login, navigation chrome, address, mail, web content, link after a scroll, logout and a second session. Check both native and touch prompts after walking away. Verify pause menu and external controller recovery.
- Exercise F4, submenus, dismiss, invalid/stale taps, loss of focus, achievement recording, spawning a Maverick and a return to flight controls. Keep online play, loading, cutscenes and other overlays isolated. Check Mac keyboard controls separately.


## Helicopter directional buttons

- Check the 2×2 cluster in Pilot and FlightPhone. Left/right yaw above descent/ascent, unchanged tilt stick, independent camera drag. Test default and saved positions, phone keypad clearance, usable button diameter, original action IDs and localized help icons.
- Check tap, sustained lift, immediate reversal, opposite inputs, simultaneous yaw, cancellation and independent finger release. Verify reset on loss of focus or aircraft change. Keep vehicle bindings across incoming calls and phone dismissal.
- Device checks pending: take off in a Maverick, hover and land with short taps. Turn while climbing and answer a call. Verify weapons and camera tracking on an Annihilator and a Buzzard, held exit, controller takeover and pause.

## Armed helicopter and browser input regressions

- IV FIN2 9160D377 requests VEH_ATTACK2 for Annihilator guns. TBoGT YUSUF1
  1A2DA84B assigns that same command to Buzzard rockets and VEH_HANDBRAKE_ALT
  to guns. Standard virtual pad outputs are X and A respectively. Verify
  distinct held and released outputs, simultaneous yaw and lift, A/X remap,
  phone takeover, disarm and aircraft change. Maverick has neither weapon.
  Device check pending: confirm firing from the pilot seat in flight on
  both models, stop on release, test the passenger seat and resume after pause.
- The computermain script tests the mouse sprite centre at y <= 0.16.
  Its mouse displacement is the integer input times frame seconds / 20
  (GET_FRAME_TIME uses 010FCB74). Test the address and both arrows, mail and
  Home at 2316 x 1512 with varying frame times, both cursor sizes, stuck
  feedback, queued taps, scroll, document return, pause and a second login.
  On iPad, navigate first to enable Back, then test Forward after going back.
  Verify typing, a link under the bar, the three overlay actions and logout.

### Helicopter mirrors and transport exit

Check the pilot seat with both sides individually, together, and during
lift and yaw. Repeat after changing the vehicle pad mapping and disabling
TouchSecondFire. Release the last finger, lose focus, switch aircraft,
open the phone and change seats. No held or delayed shot may survive.

With virtual input, use Standard even if the saved preference is Classic.
Check registration (008A53BF), control diagram (007BEA33), gameplay and
script tests (00A63820, 00AA5DA4, 00AA9E9A, 00AAE165, 00B4D7D0,
00C8F42A). Connect a physical controller, then disconnect it. Rebuild
player zero's bindings only on ownership changes. Preserve the menu
preference and the explicit touch remap. Repeat with touch disabled.

| Game evidence | Action | Touch Standard (1.0.8.0 CPad) |
| --- | --- | --- |
| IV FIN2 9160D377, Annihilator guns | VEH_ATTACK2 | X (008A631A) |
| TBoGT YUSUF1 1A2DA84B, Buzzard guns | VEH_HANDBRAKE_ALT | A (008A62E7) |
| Same Buzzard hint, rockets | VEH_ATTACK2 | X |
| IV MAIN 2FC9CC29, TBoGT TONY4 87BE1117 | VEH_EXIT | Y (008A5F06) |

Check the same icons and hints on both sides. No rockets on Annihilator,
no weapons on Maverick or for passengers. At rest and through 3 m/s on
land or water, tap Exit. Above 3 m/s or airborne (including stationary
hover), require 450 ms. Cancel across takeoff, landing or speed change.
Automated checks passed on Mac with the iPad build. Seven viewport sizes
include 1024 × 669. SDL virtual pad to XInput checks covered 27 button/axis
cases plus dual fire, yaw, lift, release and loss of focus. A simulated
pad ownership change exercised the configuration reads and rebind request.
Device verification pending for actual shots, takeoff and landing, seat
changes, speed thresholds and connecting a physical controller mid-game.

## Standard touch follow-up · scenarios 15–75

Use Standard for virtual input. Preserve physical controllers, saved positions,
the manual pad and the original message on an unresolved prompt. Check the
SDL to XInput result as well as visibility. Exercise remaps, taps, holds,
focus loss, stale frames, seat changes and release in every affected panel.

| Evidence from GTA IV 1.0.8.0 and episodes | Expected result and regression checks |
| --- | --- |
| IV VLAD2 CC19F46D INPUT_PHONE_PUT_AWAY 008A5DB5 | Close holds Down across game polls, Back still sends B. Test SMS, photo, flight and driving. No tail after hide, ring or pause. |
| VEH_ACCELERATE 008A62A3, VEH_BRAKE 008A62BB | Standard RT/LT. Swap the two, enter and leave DrivingPhone while steering. No neutral gap or remap of Accept/Cancel. Check digital remaps too. |
| MTUT 2D0E66B5, 320C9F7F, CE9CF3F8, ATTACK 008A620F, AIM 008A61FB | Passenger RT/LT. Duplicate RT honors SecondFire. Hold and release a grenade. Driver VEH_ATTACK stays LB (008A62FF). Preserve explicit LB mission prompts. |
| IV FAUST8 7AA100A0, ROMAN4 3A430492, YUSUF4 292440A4 / DCB8733B | RS zoom, B/Y/X in melee (008A5DE7 / 5DFF / 5E1D), LS duck (008A5CF2). Never turn stick taps into target selection or a reload swipe into mission B (008A625F). |
| TBoGT MAIN B53E03EB, 49914354, DED0D20B, FA4D906B | SPRINT A (008A5CB0), DUCK LS for smoke, ENTER Y, camera B or Back. Primary brakes LT/RT. Keep alternate LB/RB accessible. Check after landing. |
| YUSUF3 457A67B2, JIMRACE B2449A1D / 0DEFD172 | APC LB, bat left X and right B (008A6335 / 6368). Explicit FRONTEND_RT uses RT only for that variant. Release on owner changes. |
| CIA2 072F52A6, TTKILL 8711B1E6 | Police exit LB or B by localized label. Ordinary browser stays LB. No stale exit after leaving. |
| IV MAIN 2F29ACF0, BBRO1 8137E6AC | Hold left/right for previous/next track (008A5F60 / 5F42). Leave Down shared by detonation, radio power and radar pending device test. |
| PUZZLE 6DB4A5E9, DANCING 0BEC145B, HILOCRD 973875AE, GOLF 0EF6E6F5 | Do not infer dancing from four keys alone. Higher X / lower B, golf zoom RT. Check bowling, pool, darts, hockey, arm wrestling, drinking, dance, golf and cards including cancellation and repeat. |

| TLAD MAIN 71A5C5F3 / 54582E68, TBoGT BRO3 2B4B0F5F | X chooses Clay. Only explicit stats/reset prompts use Down outside the phone. Do not infer either from generic Down or detonation. |

| VLAD2 CC19F46D vs TLAD MAIN 1E22D3EA, TONY1 AFC627E5 / 8E17B20C | Close uses held Down only for dismissal, paired menu actions point at arrows and in-call skip uses short Down. Check LK_NET3 6292B9A5 / 8529FED3 with both zoom axes and shutter A. |
| IV MAIN 4051CF18 / 113070D6, POOL 102AB08C, DARTS 58B60D0F / 5AFDD9F2 | Bowling ready A, cancel B, score Y, exit LB. Preserve the two stick directions and RB in darts. |
| TBoGT TONY4 B7F8BACB / 83ED23EF vs 87BE1117 | Only the three-action prompt shows B punch, X slap and Y throw on the script panel. Next Y exits the helicopter with the normal guard. Never carry a held Y across that change. |
| TBoGT FIGHTC 151E9404 / 40B13F69 / E2048BE6 / E7839A63, A6F6AB33, 802FFB8C / 84F4BE88, 56C9DC6E / ABBD1C10 | Entry X/B/LB, continue A/B/LB, wager LS vertical and A/LB, select side X/B. Never automatically pay. Ordinary melee resumes after the prompt. |
| BRO3 DD25E345 vs IV 639DD98D / 7A0F066F / FRANCI5 5EE926FA, TLAD ELIZA_3 04C5C9DF vs JIM4 1FBC2DFD | Platform vertical RS vs LS. Passenger RT drops pipe bomb, explicit vehicle attack LB remains available. Do not infer from model alone. |
| TBoGT DANCING 2931CF6D / DC31242C, MAIN 56BBE10F | Dance with either exit tag or exact special-move label. Right stick horizontal spray. Do not replace QUB3D with dance. |

| FIN2 7FD0949E / 0DFDCC56, BELL6 BCF7EA6F / 1933CE09 / 286041DE, 56631D43 / 6590BB9E / 79E2E442 | Script pull-up requires repeated A, ordinary jump stays X. For the truck use LS up, down and lateral. Confirm that no button survives the change to flight. |
| IV MAIN CCA59AF1 / 788DE419, TBoGT YUSUF4 0EA2E098 / F3E319BA | Destination-specific cable car prompts give Transit and A. Retain normal exit guards. On the train roof the duck command is LS, including when a scripted panel owns input. |

Device checks pending, especially mission timing, smoke, grenades and hot-plug.

## Context, help and input ownership

Use Standard on touch. Compare the first game poll, held state, release and
the first poll after switching ownership. Keep native help until a complete
replacement fits. Do not modify the game's string or infer a control from
the language, a timer alone or a shared physical button.

| Original command and game consumer | Touch checks |
| --- | --- |
| MAIN 9E3698A7, VEH_HOTWIRE_LEFT 008A6380 LT and RIGHT 008A6398 RT | Stationary driver on Road/Bike only. Two visible ignition controls, no pedal-to-fire. Drop old holds on prompt, speed, seat or vehicle change. Test swapped triggers. |
| IV DERRIC2 2CFE5FC6 Y, 3A317A2C / 8D8C4201 AIM 008A61FB LT, 26495260 ATTACK 008A620F RT, 99CC2E84 LB | Deck action requires the boat context. Separate launcher phase uses LT, right stick, RT and focus LB. No ordinary passenger, taxi, boat acceleration or exit leaks. |
| BRO2 12AB08C4 / E487B866, RACESE2 DD31B69C VEH_CIN_CAM 008A6368 B | Preserve nitro across short HUD gaps in the same TBoGT race vehicle. Focus, phone, scene, entering water or aircraft and mission changes clear ownership. Never transfer a held B. |
| BRO2 8D6AF2AF / E23F4E87, MAIN DED0D20B / FA4D906B | JumpState remains authoritative. Verify A and Y, LT/RT primary, alternative LB/RB through More, and camera B or Back. Test landing. |
| TLAD HILOCRD 973875AE, TBoGT FIGHTC 56C9DC6E, IV MAIN 245F1CB2 | Check resolved card names and amounts with the original locale. Compare requested and displayed HUD buffers (008ABA20, 008AC5E7, 008AD516). Preserve unknown or unfinished substitutions. |
| SET_MINIGAME_IN_PROGRESS 00B4F179, TONY4 B7F8BACB, FIGHTC 802FFB8C, BELL6 6590BB9E, IV 639DD98D and BRO3 DD25E345 | Use the actual script session, role and active phase. Cancel holds on changes, never retain wager or throw confirmation through a blank prompt. Reserve manual pad and keep loaded saves and preferences. |
| Standard NEXT/PREV_WEAPON, VEH_NEXT/PREV_RADIO, NEXT/PREV_TRACK, ZOOM_RADAR and TURN_OFF_RADIO | Match gesture descriptions to supported panels. Preserve the shared Down signal for sticky bombs, radar and radio. No action through invalid or hidden targets. |

Check independent controls simultaneously, including pedal plus phone,
controller takeover, interrupted holds and resume. Diagnostics are opt-in
with GTAIV_TOUCH_CHECK and must not log player text, names, amounts or URLs.

Fire button bearing. While firing on foot, in cover, through a scope,
as a passenger, driver or armed pilot, rotate the camera through 180°.
The triangle follows the nearest living threat, including behind the camera.
Ignore neutrals, one's own passengers and invalid handles. Verify zero
health and missing camera, a manual lock on a different person, release,
pause, controller takeover and mirrored fire buttons. No pad or lock writes.

For device debugging, enable GTAIV_TOUCH_CHECK. Correlate the game-side
session and cue with [touch-help] (touch or native renderer) and [touch-pad]
(SDL button mask and LT/RT values on changes between trigger bands). These
records diagnose input delivery. Confirm the action itself in the mission.

Context build verification on Mac. All 11 selected CTest cases and 14 iOS
Python tests passed. The independent Standard table matched 64/64 mappings.
The virtual pad sample matched 178/182 expectations including the new
ignition, nitro and deck cases. The two alternate LB/RB canopy expectations
differ from primary LT/RT. The two Down isolation probes still observe
the shared radar, radio and detonation input. Verify in the relevant
missions before changing those commands. Device installation succeeded.
The scene-specific effects and final UIKit appearance still need playtesting.

## Phone routes, walking taps and prompt changes

| Game evidence | Required touch result and regression cases |
| --- | --- |
| IV MAIN F2972F08 Menu, FC9771FB PHONE_ACCEPT A, F6F5EE64 PHONE_TAKE_OUT Up 008A5D9E, E18AC38E D-pad with A, 392F8C17 Back B | Home Down sends one A, never repeats into a menu. Lists, digits, call skip and drags retain Down. Grid opens with Up, exits empty dial with B and never deletes existing digits. Clear pending input on calls, viewfinder, sleep and handoff. Repeat on foot, driving and flying with pedals. |
| ROMAN6 2C7DFC65, D8E0552B, YUSUF4 0EA2E098 DUCK LS 008A5CF2 | Test two nearby stationary walking stick taps and release, including remapped LS. Single tap, returning drag, long hold, stale input, phone, passenger, pilot and scripted panels must not trigger crouch. Preserve manual pad LS. |
| BOWL EC1ACF4F / TLAD 9D19E403, MAIN 4051CF18, 113070D6, 22F81465, BOWL F0B9ADC5 | LB PICKUP 008A6237 means half game only on length selection, otherwise quit where prompted. A full game, ready, replay. B reposition, Y score. Left positioning, right down then up, sideways spin. Never carry a press between stages. |
| DARTS 58B60D0F / 5AFDD9F2 / 6026FAB3 / 0A2B0607 / DBFCAE47 / 982CC0C6, POOL 82F4961A / 50AC3076 / 102AB08C | A aim, throw or skip per stage. Show correct scoreboard side, RB fast aim, RT steady. Distinguish approach, fine aim, return and continuing. |
| TLAD HILOCRD 3447AFCE / 88725822 / 7AEDBD19 / 61F10B14, ARMWRES 28423B38 / C40072AE, AIRHOCK 2E001EF6, GOLF FFFCC825 | A continue or replay, X/B higher/lower, LB quit or forfeit. Do not discard displayed values. Check side, direction and sequence of stick gestures. |
| FRANCI2 A79BEF5F / F12F0280, MAIN 75587D02 / F1A9A8B7, BRO3 46462BD2 / CC900C15, CLUBSEC BA218E09, MAIN 5CDFFBEB | Keep Standard LB for sitting, taking files, binoculars, platform control and club shifts. Release when action changes. Do not replace computer or save controls. |
| Ownership | Keep unknown labels native, keep raw pad. Do not change shared Down for radar, radio or explosives before live mission evidence. No change to physical controller profiles. |

Browser-only gestures. ROMAN9 16B83154 / 60365C55 request PICKUP to
return to the desktop. On the desktop 04740CCC / MAIN 9AC78535 use
the same LB to log out. Only one short tap in a side margin during a
live HTML viewport (011F8280, 00EC211C) may send one LB. Recheck before
dispatch. Never synthesize a mouse click there, repeat LB on the desktop
or intercept a police terminal. Test side drags, two touches and pause.
For address entry the game keyboard has exclusive ownership. Test the
address before and after failed navigation, the toolbar, search in HTML,
and the optional keyboard shortcut with and without pillar bars.
TBoGT DANCING 0560A5BB and 2E79F579 use A to start and Y for help,
then the face diamond in 2931CF6D. MAIN 25BA7F09 uses A to pop the cork
after vertical travel and 56BBE10F uses horizontal spray. MAIN 0F785285
needs rotation. Keep contact through a direction change. Verify no menu
press carries into a rematch and no power or wager repeats.

### Automated results for this change

- The 11 selected CTest cases and 14 iOS Python tests passed. See
  CheckPhoneRoutesAndStick, CheckGamePhases and CheckWebInput in
  tests/touch_controls_test.cpp. The latter covers both margins, a drag
  returning to its origin, multi-touch, keyboard ownership, a single LB
  edge and cancellation when the viewport changes before dispatch.
- A local input replay exercised 190 panel states and 203 virtual pad
  cases with release. 199 matched. Two alternative canopy checks ask for
  LB/RB while the main Standard controls send LT/RT. Two isolation checks
  still see Down for radar and radio while explosives are armed. Retain
  these mappings until the respective mission checks. All 64 sampled
  Standard bindings and 28 targeted hint resolutions matched.
- The local formatter accepted 140 selected English/Russian prompt samples
  with test substitutions. Verify fitted text, gesture timing, keyboard
  handover and the actual browser-to-desktop transition in game. No
  iPad session or full mission playthrough was part of these checks.

## Landscape after applying graphics settings

The iPad mini report shows an approximately 873-pixel-wide scene in a
2048×1337 screenshot, consistent with a 1512×2316 buffer. The touch layer
remains landscape. The available device log confirms a 2316×1512 launch
and does not include the later failed settings change.

- Before SDL caches screen metrics, configure landscape and advertise the
  four launcher sizes on both iPad and iPhone. Check the list parsed by
  user32_window.cpp DisplayModeSizes and enumerated by d3d9.cpp
  EnumAdapterModes. The default fullscreen policy uses BuildModeSizes.
- Test 1512×2316 and 2316×1512, a 4:3 tablet and a phone. Every launcher
  size must be available once. Exclude portrait modes. Retain normal
  desktop choices, the saved quality index, iPhone behavior and TV defaults.
- Device check for each preset: change view distance, apply, return to
  gameplay, repeat and relaunch. Inspect d3d9 Reset after Apply. Verify
  the radar, touch targets and scene still share the full landscape frame.
  Also select a different valid resolution explicitly in the game.

Automated on Mac: launcher_mobile_options checks exact environment values
for all four cases. A local replay with the runtime's ParseModeSizes and
BuildModeSizes found one portrait mode for the uncorrected 1512×2316
desktop. With landscape enabled, each display had all four presets once
and zero portrait modes. All 11 selected CTest cases and 14 iOS Python
tests passed. The graphics menu Apply sequence remains unverified on iPad.

## Driver layout and Brucie's race

The 2316×1512 report puts the position at x=2080–2175, y=1290–1385
and the time at x=1975–2175, y=1390–1435. Preserve the pedal centres
and drag path. Translate both numeric rows and their outlines together
to the left of the actual pedal bounds. MAIN 03623D7F, FE11FB15,
0E87A0D4, 9EA238BF, 6A4BCDCF contain separate total and ordinal fields.
Check the joined forms and localized fragments too. Verify the draw cursor
at 0088A1ED before the glyph read at 0088A246. No change to line layout,
message text, per-glyph advance, physical controllers or pause screens.

- Road, Bike and Boat. Place view above cinematic above left fire, right
  fire over brake and targeting above it. The horn, exit and handbrake
  form the outer column where present. Keep the legacy two directional
  shots distinct. Check all editor discs including the bat, cannon,
  nitro and detonator. Keep manual positions and phone handover.
- Replay native Standard bindings. NEXT_CAMERA Back 008A5C9C, held view
  RS 008A5F24, cinematic B 008A6368, horn LS 008A5F7B, exit Y 008A5F06,
  handbrake RB 008A62D3 and both drive-by triggers LB 008A62FF. RT and
  LT at 008A62A3 and 008A62BB must still switch when sliding across pedals.
  Slide diagonally to shoot with a lock. Verify neutral release, lost
  focus, an unarmed driver, disabled second fire and a controller takeover.

## Walking controls beside the radar

- Preserve the radar hit circle, street and district rows. Keep the phone
  underneath. Place More and F4 in sequence to the right of the radar.
  Leave free space for the pause button with the radar hidden. Test both
  help renderers, the editor and an F4 candidate occupied by a saved disc.
- Camera above Use. NEXT_CAMERA at 008A5C9C uses Back on release before
  0.28 seconds. LOOK_BEHIND at 008A5D09 uses RS while held. No tap on
  release after a hold. Verify remapping, release and cancellation.
  Preserve the taxi's separate rear view and the manual pad RS.
- Free aim immediately left of aim. Check half LT, full LT, scope zoom
  RS, attack RT, interaction Y and jump X without changing their roles.

Automated on Mac for the walking and driving changes. All 11 selected
CTest cases and 14 Python tests passed. The virtual controller replay
matched 225 of 229 expectations, including all new camera and driving
cases. Two alternate parachute prompts expect LB/RB with Standard set to
LT/RT. Two isolation checks still see the shared D-pad down command on
radio power and radar while a sticky bomb is armed. No binding changed
for these cases. All 64 Standard mappings matched the native table.

A synthetic replay of 0088A1ED passed 11 checks, including one shift
per text run, guard conditions and unmodified source text. Matching is
based on location and text shape. Check other short numeric readouts
in the same corner. Brucie's race, on-foot camera gestures and saved
layouts still need in-game verification on iPad.
