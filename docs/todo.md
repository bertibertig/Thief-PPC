# Todo

## Critical path: the training mission playable start to finish

Owner's focus (2026-11-11): only what is needed to play `miss1.mis`
through to its end on the PowerBook comes first; everything else in the
phases below waits. Derived from the mission's own data:
- `miss1.mis` uses the script classes from `miss01.osm`. The stations are
  `TrainingTest` subclasses: Intro, VisualStealth, WorldFrob,
  HearingStealth, BasicInventory, TargetPractice, DummySword,
  PartnerSword, InventoryUse, ToolFrob, Rope, Jumping, Mantelling.
  Also used: `SparringPartner`, `PracticeDummy`, `ResetableAI`,
  `DoorLocker`, the `*Reporter`s, `VOManager`, `MapPopUp`.
  `RoomToEndMission` ends the mission (`OnSchemaDone`).
- Archetypes in `dark.gam` add the `gen.osm` classes (`StdDoor`, `Lock`,
  `StdKey`, `StdScroll`, `arrow`, `sword`, `BlackJack`, `LockSounds`, …).
- The mission has one goal (`QUEST_DB`: `goal_state_0`).
- It also contains `ROOM_DB`, `AIPATH` (287 KB), `PHYS_SYSTEM`,
  `SCRIPTSTATE`, stim/receptron links, `P$Locked`/`P$KeySrc`/`P$KeyDst`,
  and joint/lock tweqs.

In order; each step ends in a PowerBook test against thiefref. The items
in the phase sections stay the detailed record.

1. [x] Object system and database load (2026-11-11, m3.10).
       Reconstruct `objsys` and the property/link managers, and `dbfile`/`filevar` with the load
       clients for `dark.gam` + `miss1.mis` (metaprop inheritance,
       `DarkPrepLevelForDifficulty`). This replaces
       `UnportedObjects.cpp`/`UnportedMission.cpp`, and every later step
       needs it.
       The load path (findings "Database load"): `dbLoad` 0x0040B010
       sends database messages (`0x80000 | kind | partition`) through
       `DispatchMsg` 0x0040C2A0, which goes to the loop dispatcher.
       `cObjectSystem::DatabaseNotify` 0x0042D050 hands each message on
       to the trait, link and property managers. That is about 930
       functions plus comtools and darkloop. Sub-steps:
       1. [x] comtools aggregate (2026-11-11): `genagg`, `interset`,
              `pguidset`, `appagg`, `AppAggregateCreate`/`AppOnExit`,
              `cDynArray`, the CRT's `qsort` (`Platform/msvc_qsort.c`,
              for MSVC's order of equal priorities), `HashGUID`/`HashPtr`/
              `HashThing`. Host test `tests/host/comtools_test.cpp`; the
              Mac build links. `comconn` (connection sets) follows with
              its first user.
       2. [x] darkloop and `dispatch.cpp` (2026-11-11): `loopman`,
              `loopdisp`, `loopmode`, `loopfact`, `loopque`, `gloopcli`
              (96 of 101 functions; the timing diagnostics are left out), the
              `IGameShell` interface and `tm_get_millisec` (platform
              clock until the game shell exists). Host test
              `tests/host/loop_test.cpp` (priorities, constraints,
              push/resume/unwind, queue, minor modes, `DispatchMsg`
              before and during `Go`), ASan-clean; both Mac builds link.
              Nothing in the game creates the loop manager yet (1.9).
       3. [x] Object system core (2026-11-11): `objsys`, `objquery`,
              `objremap` (82 functions, 9 partial: the network proxy/host
              slots and the remap hash table's probe order), the
              interfaces of the property, link and trait managers in
              1.37's vtable order, `cHashTable`. Host test
              `tests/host/objsys_test.cpp` with fake managers, ASan-clean,
              plus the `ObjVec` of `dark.gam`/`miss1.mis`; the Mac debug
              build links. `ObjNetworkCategory` and `gPlayerObj` are
              stand-ins in `UnportedObjects.cpp` until 1.9. (`object.obj`
              is r3d, `donorq` belongs to traits.)
       4. [x] Property system (2026-11-11): `dataops`, `propstor`,
              `property`, `propman`, `propface`, `propmix`, `propnull`,
              `propsave`, `strprop`, `nameprop` (235 functions; editor,
              statistics and blame left out). Values on disk are swapped
              field by field through the ops' layouts (`DataOpsSwapLE`);
              struct-described layouts (`sdesc`) come with the
              properties that need them (1.8). Host test
              `tests/host/property_test.cpp` (ASan-clean) loads
              `SymName`/`HitPoints`/`ModelName`/`Scale` from
              `dark.gam`/`miss1.mis`; the Mac debug build links.
              `propobsv` follows with its first user.
       5. [x] Link system (2026-11-11): `relation`, `relinver`,
              `relnull`, `linkman`, `linkstor`, `linkdata`, `linkdb`,
              `linkset`, `lnkbyobj`, `linkboth`, `linkarry`, `lnkquery`,
              `linkqdb`, `querynul`, `link` (228 functions, the rest
              folded or debug-only). `re/formats/links.md`. One port
              fix: the query database counts of the link manager (findings
              "Link system"). Host test `tests/host/link_test.cpp`,
              ASan-clean: all 58 relations of `dark.gam`/`miss1.mis` load
              6561 links and 6431 data records, as many as the blocks can
              give. The Mac debug build links. `linkprop`, `proplink` and
              `osetlnkq` follow with their first users (traits, 1.8).
       6. [x] Traits and inheritance (2026-11-11): `trait`,
              `traitman`, `traitq`, `traisrch`, `traitnul`, `traitprp`,
              `traitlnk`, `donorq` and the donor cache `trcache`
              (`IID_IDonorCache`, its own aggregate member; 156
              functions). One port guard in the cached donor search
              (findings "Trait system"). Host test
              `tests/host/trait_test.cpp`, ASan-clean: hierarchy,
              special priorities, every query type, cached, uncached and
              uninherited traits; with the game data 5934 MetaProp links
              load and the `ModelName`/`HitPoints` donors of every object
              of `dark.gam`/`miss1.mis` match a plain depth-first search.
              The Mac debug build links. `bintrait` (inherited link
              queries) follows with its first user; `lnktrait` is editor
              only.
       7. [x] `dbfile`, `filevar`, `quest`/`questprp`,
              `DarkPrepLevelForDifficulty` (2026-11-11): also
              `quesloop` and `drkdiff`. That is 97 functions
              reconstructed and 1 partial (file variable client without
              the campaign); 6 editor commands are left out. Locks,
              doors, script messages and contents are stand-ins
              (`UnportedSim.cpp`). Host test
              `tests/host/dbfile_test.cpp`, ASan-clean: file variables
              (swap, version, game filter), the quest database
              (subscriptions, save/load, `QUEST_DB`), the difficulty
              preparation, and `dbSaveTagFile`. With the game data,
              `dbLoad("miss1.mis")` loads `dark.gam` through `GAM_FILE`
              (5934 MetaProp links, the four `QUEST_DB` entries), and
              expert difficulty destroys object 215. The Mac debug build
              links. Still open: the object system's loop client
              (0x00425720) with the game loop (1.9/2). Nothing in the
              game calls `dbLoad` yet (1.9).
       8. [x] The properties and relations in `dark.gam`/`miss*.mis`
              registered with their layouts (2026-11-11): the stand-in
              table `UnportedProps.cpp` has 245 properties and 57
              relations, made as their 1.37 modules make them
              (descriptor, store, block version). Host test
              `tests/host/props_test.cpp`, ASan clean: over all 17
              missions, every `P$`/`L$`/`LD$` block has its owner,
              424,042 values, 156,822 links and 150,502 link data
              records equal the files, and the stand-in's objects match.
              Only exception: the stand-in inherited `ExtraLight` (85
              fire crystals), which the original does not inherit
              (findings "Property and relation registration"). The Mac
              debug build links. Still open: the 77 partial layouts
              (with their modules, see below), and the 33 relation
              descriptors built on the stack (query cases assumed).
       9. [x] Consumers switched (2026-11-11, milestone m3.10): the
              game creates the database at startup (in 1.37's order),
              and loads the mission through `dbLoadTagFile`, with the
              difficulty and `DarkPrepLevelForDifficulty`. The
              object system's loop client is `objloop.cpp`.
              `rendobj`, `litprop`, the creatures and the player start
              read the properties (`UnportedObjProps.cpp`), and
              `UnportedObjects.cpp` is gone. On the PowerBook `m3_3.txt`
              passes with the same 89 objects, 9 lights, 6 creatures and
              start object 5. Database load time: 6.0 s, against
              0.3–0.6 s for the old reader (Polish). The host shots are
              unchanged apart from animation noise.
2. [ ] Game loop and input. Reconstruct the real startup chain as far as
       game mode needs: `appcore`, `gameshell`, the loop modes, the sim
       manager (`SIM_MAN`/`SIM_TIME`), the command system with
       `*.bnd` key bindings. `TrainingTest::DisplayKeymapping` reads the
       bindings.
   1. [x] Input binder (2026-11-12, m3.11): `Tech/inputbnd`
          (`cInputBinder`, `cIBInputMapper`, `cIBVariableManager`; the
          AA trees as sorted arrays), `kbasctab`/`kbcntry` (German), the
          command system `command.c`, `gen_bind`/`drk_bind` with their
          tables (weapon and inventory procs are stand-ins), `InitIBVars`/
          `InstallIBHandler`, headmove's mouse look and `headmoveRelax`
          (lookcenter). `Dark/UnportedInput.cpp` stands in for the ui
          library's region handlers, kbsys, mousesys and the physics'
          head rotation. On the PowerBook `m3_11.txt` passes: walk, turn
          with the keyboard's acceleration, look up and lookcenter, mouse
          turn and look, crouch (eye 3.59, thiefref 3.58), creep. The
          `.bnd` files must be in the Mac's game root (uploaded
          2026-11-12). Not done: a host test of the binder, rate checks
          against thiefref (its `hold` is too unsteady under Proton),
          `relax_on_move`.
   2. [ ] `appcore`, `gameshell`, the loop modes in place of the stand-in
          game mode, the sim manager (`SIM_MAN`/`SIM_TIME`).
      1. [x] Loop modes and sim manager (2026-11-12, m3.12): the game
             mode runs through `ILoop::Go` with 1.37's Base and Game mode
             lists. Reconstructed: `basemode`, `gamemode` (with
             `game_script`/`game_always_script`), `loopapp`, `simstate`,
             `simtime`, `simman`, `simloop`, the clients of `physloop`,
             `plyrloop`, `rendloop`, `scrnloop`, `uiloop`, `drksloop` and
             `drkrloop`, `drkinit` ("THE DARK PROJECT" before the loop
             app), `drkgame` (init, `headmoveCheck` per frame; the rest is
             empty), `CoreEngineAppInit`/`Exit`. The screen, the camera,
             `cam_render_scene` and the game shell are stand-ins in
             `Dark/UnportedGame.cpp`. On the PowerBook, `m3_11.txt`,
             `m3_3.txt` and `m4_3.txt` pass with the same positions,
             pictures and frame times as before. On the host, the same
             positions; all host tests pass (`wr_test` linked again).
      2. [x] Startup chain and mission loop (2026-11-12, m3.13):
             `WinMain` (entrywin) → `_AppMain` (appcore) →
             `AppCreateObjects`/`AppInit`/`AppExit` (initedit, without the
             editor) → `AppMain` (main.cpp: `ILoop::Go` on the primordial
             mode). The mission loop (`drkmislp`, all 18 functions, its
             `MISSLOOP` campaign file variable) walks intro, main menu,
             flags, briefing, loading, preparation (`PlayerCreate`),
             loadout, the game mode and back. "Game system init"
             (`gameapp`) starts the command system. The panels (main menu,
             New Game, loading, movie, book, loadout, debriefing,
             metagame) are one stand-in panel mode
             (`Dark/UnportedPanels.cpp`); `PlayerCreate` builds the
             stand-in objects (`StandInPlayerCreate`). The platform's
             shutdown is an atexit handler, after `AppOnExit`. On the
             PowerBook `m3_12.txt` goes from the main menu through the
             briefing into the game; `m3_11`, `m3_3`, `m4_3` pass with the
             same positions, pictures and frame times. The game-mode
             scripts wait for the first sim frame (`tick 1`, the sim time
             client counts `g_nThiefLogicTick`). `strings.crf` is on the
             Mac now (uploaded 2026-11-12). Not compared with thiefref
             (the order of the states is 1.37's by construction).
      3. [ ] The rest of the game's frame and state:
         1. [x] The player object (2026-11-28, m3.14): `objpos` (the
                `Position` property, listeners, refs), `PlayerCreate`/
                `PlayerDestroy` from the player factory, the player's
                loop client and camera (`camera.c`, `gPlayerCam`),
                Dark's player hooks, the physics moving the player
                object. On the PowerBook m3_11, m3_12, m3_3 and m4_3 pass
                unchanged. Open here: `PlayerCbllm` (the arm),
                `player_model`, moving the factory's contents to the
                player, `move_game_cam`, `PlayerModeUpdate`, the player
                parts of the save. A port fix also went in: an
                autotest goto during the free camera's move was lost.
         2. [x] The campaign (2026-11-28): `campaign.cpp` (`ICampaign`
                with New/Save/Load as messages to its listeners), the
                listeners of `filevar` (the campaign's variables, e.g.
                `MISSLOOP`) and `quesloop` (`QUEST_CMP`); New Game calls
                `ICampaign::New` as `cNewGame::OnButtonList` does (the
                stand-in `CampaignNew` is gone; the campaign's quest data
                is now cleared on a new game too). On the PowerBook
                m3_12 and m3_11 pass unchanged. Save/Load have no caller
                until the saves (`drksave`).
         3. [ ] The real game shell (`wgshell`, `IGameShell` with the
             platform's events and the window), `scrnman`/`scrnmode` in
             place of the screen stand-ins, the checkpoint (`DarkSaveCheckpoint`/
             `DarkRestoreCheckpoint`), the sim menu on Escape (now Escape
             quits).
3. [ ] Script system. Build the script manager:
       - messages, timers, `SCRIPTSTATE`, `P$Scripts` resolution;
       - the script services the OSMs call;
       - the `gen.osm` and `miss01.osm` classes above, reconstructed as
         C++ linked into the game (no DLL loading).
       Rooms come with it: `ROOM_DB`, and player room enter/exit for
       `RoomReporter`/`RoomToEndMission`.
       Sub-steps (planned 2026-11-28):
       1. [x] The script library (2026-11-28): `Tech/script`
              (libsrc\script): `multparm`, `persist`, `scrptman`,
              `scrobj`, `scrptmsg`, `smodinfo`, `nullsrv` and
              `scrptmod`'s LoadModule/FreeModule. `IScriptMan` in 1.37's
              slot order with classes, objects' scripts, messages (send,
              post, timed, pump, deferred actions), script data, trace
              points and `SaveLoad` in 1.37's SCRIPTSTATE format
              (little-endian, explicit swaps). Modules are linked in and
              registered by name (`ScriptModuleRegister`), not DLLs;
              AddModule/RemoveModule are partial (no data path lookup).
              Host test `tests/host/script_test.cpp` (a two-class test
              module, ASan/UBSan clean). Not wired into the game yet
              (3.2), so nothing to check on the PowerBook. Facts in
              findings.md "Script library".
       2. [x] The game's side (2026-11-28): the script manager in the
              aggregate with sim time (timers), engfeat's client
              (GameInit/GameEnd, PumpMessages per sim frame, SCRIPTSTATE
              load/save, PostLoad), `scrptprp` (`P$Scripts` with donors
              and DontInherit, the hierarchy listener, ScrModules →
              AddModule, Create/Destroy), `scrptst`, the "Sim" message
              (BeginScripts/EndScripts) and real sends for TurnOn/
              TurnOff, Difficulty and QuestChange. Left out: engfeat's
              other ~30 features and its render client, the script
              reactions and editor commands. SCRIPTSTATE stops at the
              first `sSchemaDoneMsg` (unregistered until step 7). The
              training names only the module `miss01` (linked in
              since 3.4). On the PowerBook m3_11, m3_12, m3_3 and m4_3
              pass unchanged (benches 34/40/35 and 34/32 ms; database
              load 6.5 s). Findings: "Script system: the
              game's side".
       3. [ ] The services the training's classes call (object, link,
              property, data, quest, sound, …), each as its first class
              needs it. Done 2026-11-28 (PowerBook: m3_11, m4_3 unchanged):
              Object, Link, LinkTools, Data, Quest, Debug, Property as
              static services in 1.37's slot order
              (`retro68/Dark/objscrpt`, `linkscpt`, `datascrs`,
              `quesscpt`, `engscrpt`, `propscpt`). Not ported (log once,
              neutral result): Object.Teleport/*ToMany/RenderedThisFrame,
              Link broadcast with data/CreateMany/DestroyMany/
              GetAllInherited*. Missing services: Sound, DarkUI, Locked,
              Light, AnimLight, PGroup, Damage, Door, Physics, AI,
              ActReact, Container.
              Added 2026-11-28 (PowerBook: m3_rooms, m3_12 and m4_3
              unchanged, benches 35/32 ms, m4_3 shots pixel-identical):
              the structure descriptions (`Tech/sdesc/`:
              sdesc.c field conversions, IStructDescTools with the type
              registry; `Dark/sdesparm` field <-> cMultiParm) and with
              them Property.Get/Set/SetSimple with fields and
              LinkTools.LinkGetData/SetData; the descriptors BOOL, int,
              float, Label, Vector (PropertyInterfacesInit) and sKeyInfo
              (KeyDst/KeySrc), ScriptParams typed Label. The game strings
              (`Dark/gamestr`, IGameStrings; `Tech/namedres/resstr` the
              .str parser; `StandInBindStringRes` in UnportedPanels in
              place of the resource manager): Data.GetString and
              GetObjString (GameName "objnames", GameDesc "objdescs").
              Not ported: IStructDescTools ParseSimple/UnparseSimple/
              ParseFull/UnparseFull/Dump, IGameStrings' editor tools
              (DumpProp/LoadProp/StripProp/ModernizeProp). Host test
              `tests/host/sdesc_test.cpp`. Findings: "Structure
              descriptions (sdesc)", "Game strings".
       4. [ ] `gen.osm` classes, then `miss01.osm`; rooms. Done
              2026-11-28 (PowerBook: JAccuse gets BeginScript and Sim;
              m3_11 and m4_3 unchanged, benches 34/32 ms): the OSM
              framework (`retro68/Osm/`: cScript with the message map,
              cScriptModule, EngineRootScript, RootScript) and the
              modules "miss01" and "gen" registered, so the training's
              AddModule("miss01") loads; JAccuse (x4) reconstructed.
              Findings: "OSM framework and modules". 2026-11-28
              (host and PowerBook m3_rooms): DoorLocker, Reporter and RoomReporter
              reconstructed (`Osm/miss01.cpp`); on the host RoomReporter
              and DoorLocker get PlayerRoomEnter/Exit in room 65, the
              coordinator link data reads "Coordinator" (objects 68, 73,
              53), DoorLocker sets door 110's Locked and posts TurnOff
              (StdDoor, the receiver, is missing; door 110 has no
              KeyDst). 2026-11-28 (host, step 4.2): Door, StdDoor,
              ToggleDoor, Lock (gen), TrainingTest, IntroTest and
              DoorReporter reconstructed; StdDoor now closes door 110
              on DoorLocker's TurnOff, IntroTest opens it 12 s after
              the start. The other coordinators' classes are still
              missing, so most reports go unheard. Still missing, with
              what blocks them:
              - TrainingTest family (VisualStealthTest, WorldFrobTest,
                HearingStealthTest, BasicInventoryTest,
                TargetPracticeTest, DummySwordTest, PartnerSwordTest,
                InventoryUseTest, ToolFrobTest, RopeTest, JumpingTest,
                MantellingTest; TrainingTest::DisplayKeymapping):
                DarkUI (text messages, key bindings; step 8); IsLocked
                is a stand-in (the object's own Locked).
              - VOManager, LockSounds, LootSounds: Sound (step 7).
              - RoomToEndMission (Sound.PlaySchemaAmbient, SchemaDone,
                DarkGame.EndMission; step 7 and VictoryChecker),
                VictoryChecker (DarkGame service, DarkUI, Sound),
                MapPopUp (DarkUI): the room messages they wait for
                come now (5. below).
              - AIReporter, ResetableAI, SparringPartner, Detector,
                CorpseFrobHack: AI (step 6).
              - PhysReporter, CollisionStick, Corpsed: physics (step 4).
              - AnimLight, Extinguishable: Light/AnimLight services,
                act/react.
              - StdParticleGroup: PGroup. DamageRebound, TrapDestroy:
                damage (step 5).
              - PracticeDummy (base Door): damage, Sound. StdDoor's
                and DoorReporter's schemas: Sound (step 7).
              - StdKey, Container, EatFood, CloneContactFrob, StdScroll:
                frob, inventory, containers, the DarkUI book (step 5/8).
              - arrow, sword: weapons and physics (step 5).
              - PartnerPortTrigger: in no 1.37 module (missing in the
                original too).
              - Reporter's frob messages (FrobWorldEnd, WorldSelect)
                wait for frob (step 5); its BeginScript/Sim come.
       5. [x] Rooms (2026-11-28; PowerBook: m3_rooms finds the same
              rooms as the host, m3_11/m4_3 unchanged, benches 34/32 ms): `ROOM_DB` 0.4
              loaded and saved (`retro68/Dark/room`, `rportal`, `rooms`,
              `roomcore`, `roomloop`, `roomutil`, `rooscrpt`), every
              moving object's room kept from the position listener, the
              room messages (Player/Creature/ObjectRoomEnter/Exit,
              ObjRoomTransit) sent to the room objects' scripts,
              InitObjRooms at the sim's start. OSM: the "Room" base class
              (`Osm/roomscr`), cScript::GetData/SetData and
              PartnerPortController (`Osm/miss01.cpp`). Host test
              `tests/host/room_test.cpp` (87 rooms, 270 portals, write
              round trip, all 270 portal moves with their messages);
              autotest `tests/autotest/m3_rooms.txt` and the `room`
              command (host run: start room 56, walking out 56 → 57 →
              58 → 0). Left out: sound propagation, ROOM_EAX, AI_ROOM_DB
              (step 6/7), the room callback tables (no user yet),
              contained objects (no containment), the RoomGrav gravity
              factor, ObjIsAI (stand-in FALSE until step 6), the spew
              commands. Open: on the PowerBook (m3_rooms, m3_11, m4_3
              unchanged, bench); whether 1.37 also creates the player
              after the room system's sim listener (the port does, so
              the player gets no first PlayerRoomEnter; compare with the
              reference). Findings: "Rooms".
       Left from 2.2.3 meanwhile: the game shell and the screen manager
       need `dispdev` (Phase 3's startup tech libraries), the sim menu
       needs the ui/menu library, and the checkpoint needs the saves.
       They come when those exist; Escape still quits.
4. [ ] Object physics. Read `PHYS_SYSTEM`; object collisions and
       contacts; doors (`doorphys`, `StdDoor`); projectiles (arrows);
       ropes and climbing; mantling; swimming, or at least getting out of
       the pool. These cover the Jumping, Mantelling and Rope stations.
       1. [x] Object models and the player against them: `PHYS_SYSTEM`
              read (`cPhysModels`, sphere/point/OBB models), the objects
              in the physics, sphere vs OBB and sphere vs sphere,
              `P$Collision`, contacts (`ConstrainFromObjects`). Test:
              the cross room's door (object 61) stops the player at
              x −34.80; crates stop him.
              Done 2026-11-28 (host; PowerBook m4_physobj: door −34.71,
              bookcase front y 150.63, side x −21.47, i.e. 0.06–0.09
              short of the host at ~30 fps frame steps (polish);
              m4_3 benches 35/32 ms, shots pixel-identical; m3_rooms
              unchanged):
              `PHYS_SYSTEM` through the PhysType property (phprop.cpp,
              63 models), `CollisionType` (collprop.cpp, collide.cpp),
              the ref system by cell (phref.cpp), sphere vs OBB, sphere
              vs sphere, contacts, constraints and bounce for the player
              (phcore.cpp); `tests/autotest/m4_physobj.txt`: door
              −34.80, bookcase 10 front y 150.57, side x −21.56.
              Left: stepping onto low OBBs
              (`CheckStep` with `RayOBBCollideCheck` 0x0050AAC0); the
              loose spheres (objects 162, 182, 349) are not pushed
              (`UpdateObjectContacts`, done in 4.3); contact links and
              `PhysWrite` (saves); PhysAttr/PhysState/PhysControl/
              PhysDims still stand-ins (real properties since 4.3).
       2. [x] Doors: `doorphys` (`P$RotDoor`/`P$TransDoor`, open and
              closed positions, moving), `StdDoor` and `Lock` from
              gen.osm, DoorLocker's door 110. Done 2026-11-28 (PowerBook
              m4_doors: door 110 open at y −3.88, door 61 swings open
              and shut, walk-through to −60.3 in 2.5 s, closed stop
              −37.56 from the west; m4_3 34/32 ms pixel-identical,
              m4_physobj unchanged) (`doorprop`, `doorphys`,
              `drscrpt`, `lockscpt`; phmod limits and velocity
              controls, phcore MoveObjModels, phref per-cell lists,
              rendobj_object_moved; Osm Door/StdDoor/ToggleDoor/Lock,
              TrainingTest/IntroTest/DoorReporter; PortDebug `door`,
              `frob`): door 110 opens 12 s after the start (from (15, 0)
              as in the reference) and DoorLocker closes it; door 61
              opens on a frob, the player walks through to x −71.8 and
              the closed door stops him at −37.46 (west) and −34.80
              (east). Door 61 lying "flat" is its low gate model
              (gatesm, 4 units high), the reference looks the same.
              `tests/autotest/m4_doors.txt`; m4_physobj, m3_rooms and
              m4_3 unchanged. Findings: "Doors". Left: door schemas (step 7); sound and
              vision blocking, GenerateDoorRooms; the lock system
              (LockCnt, Lock links, NowLocked/NowUnlocked); a door
              pushing the player or objects (the port halts it);
              DoorSlamOpen/Closed; frob from the frob system (step 5).
              Unexplained: the reference showed door 110 still closed
              from the player start 60 and 90 s after launch, but open
              from (15, 0).
       3. [x] Object motion: gravity and dynamics for objects
              (projectiles, dropped items), `PhysReporter`,
              `CollisionStick`. Done 2026-11-28 (PowerBook m4_physmove:
              the same settle/sleep values as the host within 0.1 s,
              player pushes 162 by 0.69 and walks past it, target 89
              gets PhysContactCreate; m4_3 34/32 ms pixel-identical;
              m4_doors unchanged) (phcore awake list, sleep, BounceSpheres/
              BounceSphereOBB, UpdateObjectContacts pushes; phmsg
              messages and subscriptions; phscrpt sPhysMsg and the
              Physics service; PhysAttr/PhysState/PhysControl/PhysDims
              properties; PhysLaunchObject for step 5; Osm Physics,
              CollisionStick, PhysReporter; PortDebug `push`, `launch`,
              `phys`, `phystrace`). `tests/autotest/m4_physmove.txt`
              (host with `ppc_frame_ms=34`): spheres 162/182/349 settle
              and sleep at load (0 awake after 4 s); 349 pushed up at
              20 sleeps after 1.21 s at z 1.02, along the floor at 10
              friction stops it in 0.33 s (1.40 units); 182 dropped
              from 5 sleeps after 0.69 s; 162 dropped from 6 bounces
              (70 %) and sleeps after 2.6–2.8 s; the player walking
              into 162 pushes it 1.15 units; touching target 89 sends
              PhysContactCreate (7 objects subscribed). m4_physobj,
              m4_doors, m3_rooms unchanged; m4_3 1/103 ms.
              Left: rotational dynamics (tumbling, rot_axes), the
              player overtakes a ball he pushes (his knee/shin contacts
              stay, the ball loses its speed to friction; check
              against the reference); saved contact links (only the
              end code is read); code listeners (PhysListen);
              Slay/NonPhys replies (logged only, step 5's damage);
              LaunchProjectile's object creation (step 5); collision
              events (sounds, damage); a door pushing objects;
              PhysWrite (saves); the host's 10 ms frames keep 162
              hopping by 0.01 (frame-rate artifact, as 1.37 at 100
              fps).
       4. [ ] Climbing and mantling (ropes, ladders, ledges): the
              Jumping, Mantelling and Rope stations (2026-11-28, done
              on the host; PowerBook m4_climb: the wall mantle (z 14 ->
              20.09), the pit jump and the rope grab and climb to
              segment 2 work; OPEN on the PowerBook (frames there
              ~90-110 ms): no step-up onto table 343 (feet stay at z
              3.01), and the jump from the rope to the course wall's
              mantle breaks in state 1 and the player falls. Next: run
              m4_climb on the host with ppc_frame_ms=100, compare with
              1.37's step clamping and mantle break rules, fix or make
              the test frame-independent. m4_3 34/32 ms pixel-identical
              and m4_doors unchanged with this build; `phclimb.cpp`,
              `phoprop.cpp` DeployRope, hooks in `phcore.cpp`/
              `phmod.cpp`/`physapi.cpp`; test `m4_climb`, findings
              "Climbing and mantling"). Host, ppc_frame_ms=34: the
              Mantelling wall climbed in 2.0 s (model z 14 -> 20, y
              195.8 -> 198.1); the Jumping pit crossed (x -16 -> 6.5);
              table 343 stepped onto by 0.32 (CheckStep against the
              OBB); rope 62 deployed (16.99), grabbed at segment 6,
              climbed to segment 2 (the head at the beam), jumped off
              (+10 east, 14.5 up) and mantled onto the course top.
              Left: rope dynamics (swinging, the push on grabbing, the
              rope's mesh does not follow its points; the climber's
              facing turn to the segment); texture climbability;
              "garclimb" sounds (step 7); the rope's 1 s pass-through
              is a static timer, not the model field; no ladder in the
              training (no OBB with climbable sides): the OBB climbing
              path is untested; PhysSetModLocation also sets the end
              and target (port deviation); check the timing and the
              heights against thiefref and on the PowerBook.
       5. [ ] Swimming (the pool's 5 water cells): medium transitions,
              swim mode, getting out.
5. [ ] Frob, inventory, weapons, locks. Covers WorldFrob,
       BasicInventory, InventoryUse, ToolFrob, TargetPractice and
       DummySword.
       - Frob: `P$FrobInfo`, world/inventory/tool frob.
       - Inventory: pick-up, `L$Contains`, cycling.
       - Weapons: sword, blackjack, bow with the arrows, the player's
         arm models and weapon motions.
       - Locks: keys, lockpicks with their tweqs.
       - Damage: stims/receptrons, `P$HitPoints`, `DamageRebound`.
6. [ ] AI. Covers VisualStealth, HearingStealth, PartnerSword and the
       training's guards.
       - Motor and motions: walk, turn, search, combat with
         attack/block/parry.
       - Senses: vision through the light gem's visibility, hearing
         through sound propagation.
       - Pathfinding on `AIPATH`.
       - `ResetableAI`, the sparring partner's combat.
7. [ ] Sound in the game. Schemas (`SndScript`; the end of the mission
       waits for `OnSchemaDone`), the voice-overs (`VOManager`),
       footsteps by texture, ambient sound, propagation to the AI (shared
       with 6).
8. [ ] HUD. Light gem, health, the selected weapon and item, on-screen
       messages (the stations' key hints), `MapPopUp`/automap only as far
       as the station needs it.
9. [ ] Mission end and death. The goal state, success to the next
       mission (or back to the stand-in menu), death and restart. The
       SUCCESS/DEATH movies already play through the platform player.

Off the path for now: tag file write side and saves, renderer fidelity
(water properties, shadows, mips, star sky), renderer speed beyond the
present 34–53 ms, particles (unless a station needs them), the
reconstructed front end, the movie frame rate.

## Phase 0 — start here

- [ ] `tests/host/props_test.cpp` does not link (found 2026-11-28, also at
      the commit before step 3.2): `gPlayerObj`, `IID_ICampaign` and
      `ObjPosGet` are missing from its object list since objpos and
      the campaign came in. Add the objects or stubs.
- [ ] macdbg `project_autotest` reports `freeze (agent unreachable)` for
      runs longer than ~110 s (`m3_3.txt`: 170 s), because the agent does
      not answer while the game runs. The game itself finishes with
      `result=pass`. Workaround (2026-11-28): `wait_exit ThiefPPC`, then
      `project_logs` and `get` for the shots. Fix in macdbg: treat a
      silent agent as busy while the app's process is known to run, or
      make the miss count configurable.
- [ ] Retail Thief Gold 1.37 `THIEF.EXE`: CDs arrived and installed by
      copying (2026-11-10, English, `$THIEF_CD_INSTALL_DIR`, boots to the
      main menu under Proton; findings "Retail CDs"). Open: diff its
      function set against DromEd's game modules and make it the
      thiefref executable.
- [x] `tools/cv4_symbols.py`: CodeView NB11 of DromEd 1.37 →
      `re/symbols/{functions,modules,sources}.csv` (m0.1).
- [x] Ghidra project `re/ghidra/` for DromEd 1.37 with the CodeView names
      (16,210 functions, m0.1).
- [x] Ghidra import of the OSMs (`gen.osm`, `convict.osm`, `missNN.osm`;
      no CodeView, names from decorated exports).
- [ ] OSM analysis: script classes per module (`cScr_*`, `Std*`), the
      script service interfaces they call; REA session.
- [x] Classify modules: game / `editor?` (name heuristic) / Shock / tech
      / CRT / asm (29 modules without line table → `todo-asm`).
- [ ] Confirm the editor-only set against the retail `THIEF.EXE`.
- [x] `thiefref`: OldDark DromEd 1.37 under Proton on Xvfb `:80`, German
      main menu, training mission in software and D3D6 (m0.2).
- [ ] thiefref: why the locked door is missing in D3D mode (wined3d?).
- [ ] thiefref: front end → mission crash (gadget assert, `region_destroy`);
      needed for scripted runs through the menus.
- [ ] thiefref `run` scripts for the training (walk to the first door,
      pick up items) as the reference for m3/m5.
- [x] `re/formats/`: TagFile, `WR` world rep (all 17 missions byte-exact),
      TXLIST + texture families, CRF (m0.4).
- [ ] `re/formats/`: `.bin` object models, `.mc/.mi` motions, `.str`
      strings, `.fon` fonts, `BRLIST`/`ObjVec`/`ROOM_DB` chunks, the WR
      cell field +0x1C and the 0x28-byte light records.
- [x] m0.3: RAVE probe on the PowerBook (FTP user `macthief`, machine
      `powerbook-g3-thief`): CL8, two-pass lightmap, fog, alpha ok.
- [x] `tools/machw.py` for Thief (`run` for test apps verified with the
      RAVE probe; `autotest` waits for the game's script runner).
- [x] Skills from Siedler4-PPC adapted (`thief-re`, `thief-build`,
      `thiefref`, `mac-hw-test`, `os9-emu`, `thief-profile`).
- [x] darkengine (leaked Dark Engine source) evaluated as a reading
      reference, rules in plan.md (2026-11-08).
- [x] `thief-re` skill: darkengine lookup step and no-copy rule.
- [x] `LICENSE` (MIT) for the port's own code, with the exclusions
      (game data, milestone screenshots, nothing from the leaked tree).
- [x] Copy `Platform/` from Siedler4-PPC, rename `s4_*` (2026-11-07,
      Phase 1 start).
- [x] Copy `tools/os9-emu.sh`, `tools/compare_screens.py`,
      `tools/host_run.sh` (+ `hfs_name.py`) from Siedler4-PPC (2026-11-08).

## Phase 1 — platform layer + host build (closed 2026-11-08, m1.2)

- [x] `Platform/` from Siedler4-PPC (win32_*, ddraw, dsound, sdl.c,
      autotest, profiler, trace, rave_mac, gdi_text, cursor), Siedler bits
      removed; `retro68/CMakeLists.txt` builds `ThiefPPC.bin`.
- [x] sdl2macos9 as a git submodule (`retro68/third_party/sdl2macos9`,
      laulandn/sdl2macos9 commit ecad0d6, 2026-11-08); the patches apply
      in the build directory, the checkout stays clean.
- [x] namedres read path reconstructed: `filestrm`, `zipstrm` (zlib
      inflate), `storezip` (central directory, substorages), `pathutil`,
      `pcx`; sndsrc `imaadpcm`; lg `lgassert`/`lglog`; dev2d
      `gr_init_bitmap` (part). Host test: MAIN.PCX and
      `Garrett/German/garstrn1.wav` bit-exact against ffmpeg.
- [x] m1.1 on the PowerBook (stand-in WinMain in `Dark/Unported.cpp`:
      MAIN.PCX + speech sample, `tests/autotest/m1_1.txt`, 2026-11-07).
      Not checked by ear (play position logged); released as m1.1. The
      owner listened on the PowerBook (2026-11-08): `garstrn1.wav` is a
      strain noise; the stand-in now plays the spoken `GAR003.WAV`.
- [x] Opening `snd.crf`: 4.2 s → 255 ms on the PowerBook (2026-11-08):
      `cFileStream` read cache, lgalloc instead of Retro68's
      one-`NewPtr`-per-`malloc` (findings "Allocator").
- [x] lgalloc reconstructed (`membase`, `stdalloc`, `heap`, `poolimp`,
      `multpool`, `primallc`, `memcore`; CRT override in `Dark/main.cpp`);
      host stress test `tests/host/lgalloc_test.cpp`.
- Moved to Phase 2 (owner's decision 2026-11-08: Phase 1 closed with its
  exit criterion m1.x; the tech libraries are reconstructed where the
  front end needs them).

## Phase 2 — front end (closed 2026-11-08)

Owner's decisions 2026-11-08: Phase 2 closes after the config startup so
that Phase 3 (world loading, training mission) can start, with the way
into the training (intro, menu, briefing) working; the startup's tech
libraries moved to Phase 3, the reconstructed front end to Phase 6.

- [x] config/cfg (33), dstruct `hash.c`, lg `hashfns` (strings),
      `datapath` (not `DatapathFDOpen`), cfgtool includes, pickgame,
      the config part of `CoreEngineCreateObjects` and
      `AppShutdownConfig` (2026-11-08; host test
      `tests/host/config_test.cpp`; PowerBook: 15 ms, m1.2 script passes).
- [x] 8-bit display: palettized DirectDraw surfaces; an 8-bit primary is
      turned into the 16-bit window buffer through its palette at present
      (changed areas only). m1.2 on the PowerBook: pixel-identical to the
      16-bit path of m1.1; palette dim/restore through `SetEntries`.
- [x] DirectInput: the original loads `dinput.dll` only for joysticks
      (`cJoystick`); keyboard (`kbsys`) and mouse (`mousesys`) use window
      messages, which the platform layer delivers. No DirectInput shim.
- [x] `tools/host_run.sh`: the port as a 32-bit Linux program (host.c);
      m1.2 picture identical to the PowerBook's at 5 bits per channel.
- [x] OldDark config files for the port's game root
      (`tools/port_cfg.sh`; NewDark's `patches/` left out).
- [x] Movies: `Platform/thief_movie.cpp` (avi.c, FFmpeg 4.3 Indeo 5 in
      `third_party/indeo`, YUV 4:1:0 → 16-bit doubled to 640x480, Sound
      Manager PCM, skip on key/click), `Dark/movie.cpp`
      `MoviePlaySynchronous`. PowerBook: intro 423 of 466 frames in 31 s,
      B01 290 of 310 (about 90 %).
- [x] Stand-in startup walks the mission loop's first states: intro
      unless `skip_intro` (then set; cam.cfg keeps it, also on the Mac),
      main menu, New Game, `miss_<n>` flags from MISSFLAG.STR, briefing
      `B<nn>` unless `no_briefing`, then "loading miss<n>.mis" (Phase 3).
- [x] m2.1: stand-in main menu and New Game screen (`Dark/UnportedMenu.cpp`)
      from MAIN/NEWGAME.PCX, `*R.BIN` rects, `german\*.STR`, the MAINM.STR
      animations and the German logo, FONTAA36/20 on a 16-bit canvas;
      the game's pointer (CURSOR.PCX with its own palette, as
      `cDarkPanel::CursorPalette` 0x0059C500 loads it; the platform's
      Windows-cursor pointer has no images for Thief);
      "Training Anfangen" (mission 1) and "Training überspringen"
      (mission 2) with the difficulty. PowerBook autotests
      `m2_menu.txt`, `m2_movies.txt` pass.

Open (what the m2.1 stand-ins leave out; the reconstruction is Phase 6):

- [x] Movie sound checked by ear on the PowerBook by the owner
      (2026-11-08): plays correctly.
- [ ] Movie frame rate: about 10 % of the frames dropped on the
      PowerBook (debug build); profile the decoder (Mana PPC's Indeo 4
      tuning) and the YUV conversion.
- [ ] Menu text colours from thiefref screenshots, not from the panel
      style (`uiGameLoadStyle`, default style 0x00780A40, `panel_`
      colours); coverage levels blended linearly, not through the font
      library's tluc16 tables (`flat16_flat8_tluc16_ubitmap`).
- [ ] Main menu: Spiel laden, Optionen, Das Team do nothing; New Game:
      Optionen does nothing.
- [ ] The difficulty is only logged: it must reach the quest data
      (`DarkPrepLevelForDifficulty`) in Phase 3.
- [ ] Menu sound (`metaSndEnterPanel`, button sounds) and the SFX
      close/reopen around movies (`cMovieClient::ReceiveMessage`).
- [ ] Book mode instead of a missing movie (`PushMovieOrBookMode`,
      `<name>_text_bg`), loadout (state 9, not used by the training),
      death/success movies, debrief, cut scenes.
- [ ] Main menu stand-in recomposes and blits the whole 640x480 frame
      for each animation step (about 11 frames per second on the
      PowerBook): fine for a stand-in, not for the reconstruction.
- [ ] `tests/autotest/m1_1.txt`/`m1_2.txt` describe the m1 stand-in
      (speech, palette dimming), which the startup no longer runs; they
      only apply to m1 builds.

## Phase 3 — world loading + software renderer

First goal: the training mission's world rep (`miss1.mis`) loaded by the
reconstructed code on the PowerBook, then drawn by the software renderer.
The stand-in startup loads the mission directly (as thiefref does with
`load_file miss1.mis`), not through the menus.

- [x] Tag files, read side: `tagfile.cpp` (TagFileRead, TagFileBase,
      cTagIter, TagFileTable), `vernum.c`, cpptools `hashset.cpp`
      (2026-11-08). Host test `tests/host/wr_test.cpp`: every block of
      all 17 missions and `dark.gam` read like `tools/tagfile.py`.
- [ ] Tag files, write side (`TagFileWrite`, saves) and `tagdbin`/
      `tagdbout`; `cHashSetBase` chain links from lgalloc's pools once
      `pool.cpp` is reconstructed.
- [ ] Database load: `dbfile.obj` (19: the mission/gamesys load, the
      dispatch to the load clients), `filevar` (11); `default_gamesys`
      (`dark.gam`) from the config. The stand-in
      (`Dark/UnportedMission.cpp`) calls the world rep loader directly and
      reads the player start from `L$PlayerFac`/`P$Position`.
- [x] World rep: `wrloop` read side (`ReadWR`, `ReadWriteNonPtrPortalCell`,
      `ReadWriteLight`, `FreeWR`, the `WR` chunk loader), `wrbsp` read side
      (`wrBspTreeRead`, extra planes, `wrBspTreeRefCells`,
      `wrBspFindLeaf`), `wrfunc` cell lookup (`ComputeCellForLocation`,
      `PortalTestInCell`) (2026-11-08). Host test: all 17 missions match
      `tools/wrread.py`, start cells match a brute-force plane test.
- [ ] `wrfunc` rest (`PortalMovePointInsideCell`, bounding spheres,
      `PortalCellsInArea`, vision blocking); the calls the loader leaves
      out (surface cache, object refs, dynamic/animated lights, water,
      families, `texture_Load`, the BRLIST/room loader 0x004066F0).
- [x] m3.1: `miss1.mis` world rep loaded on the PowerBook in 294 ms,
      player start in cell 750 (2026-11-08, `tests/autotest/m3_1.txt`).
- [x] Test positions and teleports for single places (2026-11-08):
      `tests/locations/miss1.txt`, `tools/thiefcam.py`; thiefref `goto`,
      `where`, `cmd`, `hold`, `THIEFREF_AT`; port `ppc_mission`,
      `ppc_location`, script commands `goto`/`where`
      (`Dark/PortDebug.cpp`), `machw.py autotest --mission --at`.
- [x] The port's `goto` moves the renderer's camera; free camera keys
      in the game mode, script command `bench N` (2026-11-08).
- [ ] Test hooks once the systems exist: the port's `goto` must move, in
      Phase 5, the player
      object (as `THIEFREF_AT`); a port console for the original's
      commands (`add_hp`, `ai_aware_of_player`, ...) with the command
      system. More named positions per mission as the renderer and the
      training's segments need them (`thiefref.sh where NAME`).
- [ ] Release m3.1, m3.2 and m3.3 (private releases with the build).
- [x] m3.2: textures, software portal renderer, sky on the PowerBook
      (2026-11-08, `tests/autotest/m3_2.txt`): `Dark/texmem.cpp`
      (TXLIST, FAMILY, `fam.crf` through the zip storage, family palette
      slots, mip levels), `portal.cpp` (traversal, octagon regions,
      topological sort), `portdraw.cpp` (`compute_mip`,
      `compute_tmapping`, mapper, background cube), `portsurf.cpp`
      (16-bit light tables, surface cache). 40–44 ms per frame on the
      PowerBook; same picture as the host build.
- [x] m3.7: renderer colours as 1.37's 8-bit game mode (2026-11-10,
      `docs/milestones/m3.7/`, `tests/autotest/m3_2.txt` on the
      PowerBook against the game's own `screen_dump`s). The software
      game mode is 8-bit through `DARKPAL`, and Wine shifted the
      reference's screenshots (findings "Software game mode").
      - `Tech/dev2d/ipal.c`: the inverse palette.
      - `Dark/render.cpp`: `compute_color_mix`, `build_tluc_table`,
        `init_color_tables`.
      - `Dark/h2ocolor.cpp`: the water banks' default colour.
      - `portsurf.cpp`: light rows as `DARKPAL`'s 16-bit colours.
      - Mip levels are averaged in `DARKPAL`.
      Both tables equal the reference's, read from memory. The tables
      take 39 ms on the PowerBook.
- [x] m3.8: water in the software renderer (2026-11-10,
      `docs/milestones/m3.8/`, `tests/autotest/m3_8.txt` on the
      PowerBook against the game's dumps; findings "Water in the
      software renderer"): the `water` family for `waterhw`,
      transparent textures, the medium clut chain (`Dark/pt_clut.cpp`,
      `add_region`, `draw_region`), 16-bit clut tables in
      `portsurf.cpp`. 47 ms per frame in the pool. The flowing
      texture followed in m3.9.
- [x] m3.9: flowing water, cell motion (2026-11-11,
      `docs/milestones/m3.9/`, `tests/autotest/m3_9.txt` on the
      PowerBook; findings "Flowing water: cell motion"): the
      `CELL_MOTION` chunk (`wrloop.cpp`), `Dark/medmotn.cpp`
      (`MedMoUpdateCellMotion` per sim frame), `Dark/portwatr.cpp`
      (`portal_position_portal_texture`) in `draw_region`. The pool and
      the turning patch match 1.37's frames at a known sim time. 34 ms
      per frame over the pool.
- [x] Animated lights (2026-11-10, findings "Animated lights"):
      `Dark/animlgt.cpp` (timer of all ten modes, intensity, changed
      cells), `Dark/litprop.cpp` (P$AnimLight, frame update),
      `compute_lightmap` scaled by intensity, `draw_region` rebuilds the
      surfaces of changed lights; `Dark/rand.cpp` (R250). PowerBook:
      `m3_2.txt` passes, frames unchanged. The training's 9 lights are
      all stuck at maximum; the other modes were checked on the host
      only. Open: `set_object_light` (objects lit by animated lights),
      the "LightChange" script message.
- [x] m3.3: objects on the PowerBook (2026-11-08,
      `tests/autotest/m3_3.txt`): `Dark/UnportedObjects.cpp` (stand-in
      property/link reader: `P$Position`, `P$ModelName`, `P$Scale`,
      `P$RenderTyp`, `P$SelfIllum`, `P$ExtraLigh`, `L$MetaProp`
      inheritance, `L$Contains`), `objmodel.cpp` (LGMD v3/v4),
      `Tech/namedres/gif.cpp`, `rendobj.cpp` (object lighting,
      `render_node_b2f`, placement by the cells of the bounding box), `wrcast.cpp`
      (`PortalRaycast`), `portal_draw_model_poly`. 42–48 ms per frame.
- [x] Free camera with keyboard and mouse (W/A/S/D, arrows, mouse look,
      Space/C, Shift; `tests/autotest/m3_input.txt`), 2026-11-08.
- [x] zlib 1.1.3 raw inflate returns Z_BUF_ERROR at the end of some
      `obj.crf` entries (targetb.bin, compass2.bin) with the output
      complete: a dummy byte after the last chunk (`zipstrm.cpp`), as
      minizip does (2026-11-08).
- [x] m3.4: creature meshes and idle motions (2026-11-10,
      `docs/milestones/m3.4/`, `tests/autotest/m3_4.txt` `result=pass` on
      the PowerBook, 53 ms per frame at the keeper). Matches thiefref in
      Direct3D mode; the reference's software renderer draws mesh
      textures through `DARKPAL` (findings). Left open:
      - The AI's motor and its other motions (walk, turn, alert, combat):
        Phase 5.
      - Version 2 materials' self-illumination and alpha are not read
        (no version 2 mesh in the training mission).
      - Creature attachments (`L$CreatureA`, weapons the AI equips at
        run time) are not drawn; the training's guard carries its sword
        in its mesh.
- [ ] Objects not done (m3.3):
      - Particles (`FX_particle`, the torch flames).
      - Script states: Phase 5. Doors' positions: step 4.2 (moving
        doors are posed again through rendobj_object_moved).
      - Shadows of objects on objects (`ObjShadow`).
      - Texture palette index 0 transparency and texture replacement
        properties.
      - Animated lights on objects.
      - Object lighting through `grd_light_table` is not checked
        against 1.37's 8-bit mappers. The port uses light rows 0..15;
        the bright rows 144..151 are never used.
      - Flat-coloured polygons take their index from the port's
        weighted inverse palette (`TexmemSlotInverse`), not from
        `gr_calc_ipal`.
      - Splitting objects between cells (the port draws each after one
        cell, clipped to the union of the cells it reaches).
      - The real object system (`objsys`, property and link managers)
        instead of the stand-in reader: critical path 1. Done so far
        (2026-11-11, host-tested, not yet used by the game): the
        object system core (1.3), the property system (1.4), the
        link system (1.5), traits (1.6) and `dbfile`, file variables,
        quest data and the difficulty (1.7). The layouts of the
        properties and the switch of the consumers follow (1.8–1.9).
- [x] Black areas in the archery yard at `goto -117,201,6,141,-10,0`
      (2026-11-10, checked on the PowerBook, view `m3_3_dummy` in
      `tests/autotest/m3_3.txt`):
      - Sky shards: DrawSky clipped the cube faces with every edge of
        the sky polygon, including near-zero edges the region clip
        leaves behind; those cut wedges out of the faces. Such edges are
        skipped now.
      - Patch next to the dummy: the dummy's hatch (object 84, a
        `P$TransDoor` under the grass) reached the air cell through its
        bounding sphere. Objects now take their cells from the world
        bounding box as the original does (`PortalCellsInArea`,
        `portal_crosses_bbox`).
- [ ] Renderer parts not done:
      - water properties not read: `FlowColor` (`pt_motion_haze_clut`),
        `WATERBANKS`, `WaterColor` (all equal to the default in the
        training mission);
      - `BMF_TRANS` on lit polygons and on object textures (none in the
        training mission), and the sky behind a clut (drawn unhazed);
      - polygon flags beyond `RENDER_DOESNT_LIGHT`, the star sky;
      - a surface 240+ pixels falls back to the raw texture as in 1.37
        (no coarser mip), the 2-pixel surface border (the port clamps).
- [ ] Renderer speed: the mapper is plain C (divide every 16 pixels);
      textures' inverse palettes take most of the 1.3 s texture load
      (build once per palette, or a faster nearest-colour search); world
      rep load measured at 1.6 s in the m3.2 run (294 ms in m3.1): check.
- [ ] Textures: resource manager (res 95, rest of namedres 432: the
      store manager, `storeman`/`storedir`/`defstfct`/`zipstfct`, the
      Enumerate*/content iterator (cpptools `cHashSet` exists),
      `cFileSpec`/`cFilePath`), `family` (25, `fam.crf`), `texmem` (26),
      `txtrpal` (6). Then `StandInOpenArchive` (`UnportedPanels.cpp`)
      goes: it builds `cZipStorage` with a NULL parent, which logs
      "Creating zip storage without parent" per archive (harmless,
      findings "Startup and resource files"); the original goes through
      `cZipStorageFactory::CreateStore` with the directory storage.
- [ ] Startup tech libraries for the screen: appcore (35, aggregate and
      `_AppMain`), dispdev (150), dev2d (234, 18 asm), g2 (322, 198 asm);
      then the real startup chain (`entrywin` WinMain → `_AppMain` →
      CoreEngineCreateObjects/AppInit, comtools aggregates, gameshell,
      sound/sndsrc, input) replacing the stand-in WinMain. Done
      (critical path 1.1/1.2, 2026-11-11, host-tested): the comtools
      aggregate (`genagg`, `interset`, `pguidset`, `appagg`) and
      darkloop with `dispatch.cpp`; the game does not create them yet
      (1.9, 2).
- [ ] Measure the 8→16-bit present on the PowerBook with the profiler
      (full 640x480 frame); if it matters, a CLUT screen mode instead.
- [ ] `LoadDirectInput` failing (no joystick) must leave the game
      running: check when `input` is reconstructed.
- [ ] lgalloc rest: `cMemAllocTimer`, `cHeapDebug` (off by default),
      `pool.cpp` (`PoolCreate`…), `memall.c` (`CallocNorm`),
      `AllocPickAllocCap` (needs the Mac's memory size); `tmpalloc`.

## Phase 4 — RAVE renderer

Started 2026-11-11 at the owner's request, next to the critical path.
Both renderers stay: `game_hardware 1` takes RAVE, software is the
default and the fallback; `game_screen_size` 640,480 / 800,600 /
1024,768 in either (owner, 2026-11-11).

- [x] m4.1 (2026-11-12, PowerBook): `Tech/lgd3d` on a RAVE draw context
      (z-buffer, blend modes, CL8 and ARGB 1:5:5:5 textures, texture
      cache), `porthw` (lightmap atlases), `ptdrawhw` (texture pass,
      lightmap pass, sky box, model polygons), the host's software RAVE
      engine, `machw.py --hardware`/`--game-size`,
      `tests/autotest/m4_1.txt` and `m4_sizes.txt`. Next to thiefref in
      Direct3D mode at three positions; 32–34 ms per frame.
- [x] m4.2 (2026-11-12, PowerBook): water in RAVE mode. The `waterhw`
      textures (`TexmemGetHw`), `portal_setup_water_hack`'s alpha
      palettes, `lgd3d_set_alpha_pal`, the cell's water surfaces after
      its objects, `cam_render_scene`'s tint with the camera in water
      (1.37's hardware "haze"). `tests/autotest/m4_2.txt` against
      thiefref at `pool_above`, `pool_under`, `pool_turn`.
- [x] m4.3 (2026-11-12, PowerBook): switching the renderer while the game
      mode runs (owner's request): `ppc_renderer [toggle|software|hardware]`,
      bound to Ctrl+Alt+R (Ctrl+Option+R on the Mac), the autotest's
      `renderer` command; `tests/autotest/m4_3.txt`. Software 43 ms, RAVE
      33 ms per frame at the start room. Port only: 1.37 takes
      `game_hardware` when the game mode starts.
- [x] RAVE fills the screen (2026-11-12, PowerBook, owner's report): the
      display takes the game's mode while lgd3d draws
      (`ThiefShellHardwareDisplay`, as 1.37's Direct3D full screen mode),
      so a 640x480 or 800x600 picture covers the 1024x768 LCD, which
      stretches it; before, RAVE drew it 1:1 in the middle. The desktop's
      mode comes back when RAVE ends; the pointer is put back after each
      change (no mouse-look jump), and the window back to the screen's
      corner after RAVE (the Display Manager had left it at −384,−288). `m4_3.txt` and `m4_sizes.txt` (800x600)
      pass; 32 ms per frame at 640x480 as before. Not checked by eye: the
      shots read the engine's buffer, there is no capture of the LCD.
- [ ] Water, rest: the animation frames of the `waterhw` textures
      (`BLIN_1`…`_13`, texture animation; also for software), the
      `WaterColor` property and `GetWaterBankForFlow` (0x00419120)
      instead of bank 0's defaults, the flash bomb
      (`compute_flashbomb_effects`) and `PlayerModeGetFadeAmount` in the
      same overlay; `portal_queue_water_poly` with the object sorter
      when a z-buffered order is reconstructed.
- [ ] Sky: thiefref's Direct3D sky differs from its software sky
      (m4.1 picture). Read `ptsky_type`, `portal_setup_star_hack`,
      `portbg_clip_sky` in hardware mode and match it.
- [ ] 1.37's largest lightmap for the atlas (allocator 0x00555230); the
      port takes up to 64. `g_zbuffer_toggle`'s default and
      `portal_true_two_pass` (which of 1.37's three orders thiefref
      runs).
- [ ] Object light in hardware: the original's vertex colours
      (`LitTrifan` 0x00627160, light above 1, `lgd3d_hack_light_extra`)
      against the port's clamp to 1; object pictures against thiefref.
- [ ] Pixel comparison with Direct3D: the half pixel/texel the ATI
      engine samples differently (Siedler finding), `compare_screens.py`
      on all ten positions.
- [ ] The HUD and other 2D through lgd3d in hardware mode (with the HUD,
      Phase 5); screenshots without reading the draw buffer back.
- [ ] Mission change: unload lgd3d's textures and `porthw`'s atlases
      when the world rep and `texmem` are freed (now the game mode starts
      once per run).
- [ ] `game_hardware` default: hardware as in the original once RAVE
      mode is accepted (opt-in now). Screen not in the game's mode:
      the RAVE picture is centred unscaled, the software picture scaled.
- [ ] Performance: `QADrawTriMeshTexture` batches instead of single
      triangles, texture changes sorted, `thief-profile` zones for RAVE,
      release build numbers; texture memory at 1024x768 (4.7 of 8 MB are
      buffers).
- [ ] Animated lights and dynamic lights in RAVE mode against thiefref
      (atlas reload per change is written, not compared).
- [ ] Points, lines, indexed primitives, fog, `lgd3d_set_zbias`,
      `lgd3d_clear_z_rect`: when a caller is reconstructed.

## Phase 5 — simulation (physics, player, AI, scripts)

Physics and player movement were started during Phase 3 so that the
player could walk through the training mission (m3.5, m3.6); the rest
belongs here.

- [x] Walk through the training mission against thiefref software mode
      (m3.5, 2026-11-10: player physics against the world rep, walking
      speeds, step-up, keyboard turning; PowerBook).
- [x] Head bob, landing, crouch, lean and jump against thiefref
      (m3.6, 2026-11-10, PowerBook).
- [ ] Stand-in properties (`UnportedProps.cpp`, step 1.8): each module
      reconstructed here (AI, physics, doors, tweqs, particles, frob,
      sound, scripts) creates its own properties and relations, and the
      row leaves the table. For the 77 rows marked `// layout:` the
      module's ops then swap the fields. The 33 relation descriptors
      built on the stack get their real query cases from their modules.
- [ ] Player physics, rest of m3.5/m3.6 (moved from Phase 3):
      - objects in the physics: critical path step 4.1 (host done,
        PowerBook open);
      - climbing (ladders and rope arrows, needs objects in the
        physics), mantling and swimming (5 water cells in the training
        mission: medium transitions, swim mode and motions);
      - footstep and landing sounds (`plyrmov.cpp`);
      - texture friction and the speed scale list (power-ups, carried
        bodies);
      - edges and vertices shared between cells merged as in
        `sphrcst.cpp` (the port tests them once per cell);
      - keyboard look up/down as in 1.37 (`+lookup`/`+lookdown`; the
        port uses 60° per second);
      - DingusPPC runs once it has enough RAM for Thief (QEMU passed
        `m3_5.txt` on 2026-11-10).
- [ ] AI (from m3.4): the AI's motor and its motions beyond the idle
      (walk, turn, alert, combat), senses, pathfinding.
- [ ] Scripts (from m3.3): script states. Doors: critical path step
      4.2 (the start room's door opens by IntroTest on the host).

## Phase 6 — front end (moved from Phase 2 on 2026-11-08)

- [ ] Reconstruct the front end and replace the m2.1 stand-in
      (`Dark/UnportedMenu.cpp`): loop modes and panel modes, `drkmenu`
      (cMainMenu, cNewGame, cSimMenu), `drkpanl` (cDarkPanel::InitUI
      0x0059BEE0, `FetchUIRects`/`FetchUIString`), `uigame` styles,
      gadget/ui, the font library (`font_setup` 0x005EADF0,
      `gr_font_string` 0x005EAA00), `panltool` `MoviePanel` with the
      movie loop client; then options, load/save screens,
      books/strings, credits, cut scenes and everything under Phase 2
      "Open".
- [ ] cfgtool commands (`set_config`, `get_config`, `eval`, `ifdef`,
      `ifndef`, `undef`) and `process_config_scripts`: need the command
      system.
- [ ] Remove the boot stand-in once the real startup reaches the main
      menu.


## Polish (final phase)

- The free camera (`fly 1`, Unported.cpp's `MoveCamera`) reads R/F and
  the other keys without modifiers, so Ctrl+Alt+R (renderer switch)
  also lifts it a little. The player is not affected (the binder tells
  `r+alt+ctrl` from `r`).
- Each RAVE start of `ppc_renderer` leaves 256 bytes of the Rage's
  texture memory behind (6,731,776 → 6,731,520 free after one round
  trip, m4.3 log).
- `relax_on_move` (headmove relax mode 2, the body's velocity) does not
  start relaxing; the default mode (never) and `relax_instant` do.

- Database load time on the PowerBook: 6.0 s for `dark.gam` and
  `miss1.mis`, against 0.3–0.6 s with the old tag file reader
  (critical path step 1.9). The time goes to the property manager's
  notification of all 254 properties per object message and to the link
  query databases (findings "The game on the real database"). Measure
  with `THIEF_PROFILE` on the PowerBook, then make the hot paths faster
  without changing behaviour. Candidates: notify only the properties
  that listen, and batch the query database adds during a load.

- 16-bit screen instead of 1.37's 8-bit one. `DARKPAL`'s darkest
  entries have no RGB555 value, so dark scenes come out up to 3 levels
  darker than the game's dumps (m3.7). An 8-bit Mac screen with
  `DARKPAL` as its colour table would be exact, and would also halve
  the frame's bytes. Measure that on the PowerBook.

- `HashString` uses the port's own permutation table (findings "Config
  startup"): hash table iteration order differs from Windows.
- `config_set_value`/`config_set_single_value` floats: `%.10g` instead
  of MSVC `_gcvt` (which writes "1." for 1.0).
