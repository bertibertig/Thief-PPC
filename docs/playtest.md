# Playtest checklist

What to check when playing the port on the PowerBook (Mac OS 9.2.2,
software renderer unless stated). Each item is short, checkable, and
names the commit it came with. Add an item with every feature, bug fix,
new area or changed control; tick it (`[x]` + date) once it has been
played and looks right, and reopen it when a later change may have
broken it. Automated runs (`tests/autotest/`) don't count as playtesting;
they are listed per milestone in `docs/milestones/`.

Backfilled on 2026-11-28 from the git history and the milestone READMEs;
none of the items below has been ticked by hand yet.

## Start and front end

- [ ] Start: the intro movie (Indeo 5) plays with sound and can be
      skipped (c42cc21).
- [ ] Main menu (German) with the game's mouse pointer; "Neues Spiel" →
      "Training Anfangen" works (53f57c8, 834872b).
- [ ] Briefing B01 plays (sound in sync) and Space skips it (c42cc21,
      082e059).
- [ ] A second "Neues Spiel" in the same session (after Escape → menu,
      once the sim menu exists) starts again at the training with the
      newly chosen difficulty (2b2f154).
- [ ] The loading screen, then the game mode at the player start; no
      hang between the states (0278bb8).
- [ ] Escape in the game quits cleanly back to the Finder (the sim menu
      isn't there yet) (0278bb8).

## Training mission: picture

- [ ] Start view: walls, lightmaps and sky look like the original;
      colours as in 1.37's 8-bit game mode (4a2b259, 969e336).
- [ ] Objects (torches, furniture, weapons) are drawn and lit, with
      shadows through the portals (f32dc3c, 46e528a).
- [ ] No black areas in the archery yard (33fb669).
- [ ] Creatures (keeper, guard, practice dummies) stand in their poses
      and play idle motions; no snapping back after turns (9d40dab,
      9d9cdb8).
- [ ] Animated lights flicker (0faf129).
- [ ] Pool: transparent water from above, the tint from inside, the
      texture flows (8c7fb1b, d85bac9).

## Training mission: player

- [ ] W/A/S/D and the arrows walk and turn; keyboard turning speeds up
      as in the original (132aab9, f371fd9).
- [ ] Walking into walls slides along them; small steps are climbed
      (132aab9).
- [ ] Mouse look: turning and looking up/down; `v` levels the view
      (f371fd9).
- [ ] Head bob while walking, a landing dip after a drop (6840521).
- [ ] `c` crouches and stands up; Shift creeps; lean and jump work
      (6840521, f371fd9).
- [ ] After loading the mission the player stands at the start marker,
      facing the right way, and doesn't fall through the floor (d9aa873).
- [ ] The view follows the player smoothly while walking, crouching and
      jumping; no jitter or lag of the camera (d9aa873).
- [ ] Walking through the training's rooms (library, sparring area,
      stream) causes no hitch or crash at the room borders (08bda65);
      the door the DoorLocker locks behind the player stays shut once
      doors exist (12eb0fa).
- [ ] Closed doors, crates, bookcases and furniture stop the player
      (the cross room's door from the hall at x −34.80, `where`); he
      slides along their sides, can stand on them, and walking in open
      rooms feels as before; no stutter near many objects (f57cb4a).
- [ ] Doors: about 12 s after the start the start room's door slides
      open by itself (IntroTest); after walking out into the hall it
      closes behind the player. The cross room's gate (from the hall)
      swings open and shut smoothly (script `frob 61` / `door 61 close`
      until frobbing exists), the player walks through it when open and
      is stopped by it when closed; the picture of the moving door has
      no gaps or jumps, no slowdown while it moves (502556d).
- [ ] Loose objects: the balls in the training (the basketball room's
      ball 162, the spheres 182 and 349) lie still after loading and do
      not jump or roll by themselves. Walking into the basketball pushes
      it along the floor; it rolls a little and stops. Script `push 349
      0 0 20` throws sphere 349 up, it falls back, bounces slightly and
      lies still; `launch 162 X,Y,Z 0` drops the basketball, it bounces
      several times. Walking into an archery target (89) does not crash
      and the target stays put. No slowdown with the balls asleep
      (abca773).
- [ ] Climbing: at the Mantelling station, walking up to the wall and
      holding jump pulls the player up onto the ledge (about 2 s, the
      view lifts smoothly, no jerk or sinking into the wall); letting
      go of jump early drops him back. At the Jumping station a running
      jump clears the pit. Jumping at a low table lands on its top. At
      the Rope station a jump at the rope grabs it; looking up and
      walking forward climbs it, looking down climbs down; jump lets go
      (holding jump at the course wall pulls him up). Walking in the
      rest of the training feels as before (noch nicht committet).

## Renderers

- [ ] Ctrl+Option+R switches between software and RAVE while playing,
      both ways, without a crash or a broken picture (f371fd9, f3f63cb).
- [ ] RAVE: world, lightmaps, sky, objects and water look like the
      original's Direct3D mode (f371fd9).
- [ ] RAVE fills the screen in the game's mode; back in software the
      window sits in the screen's corner again (3781b86, f3f63cb).
- [ ] Frame rate feels steady: about 30 fps at the start in both
      renderers (f371fd9).
