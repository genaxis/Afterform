# Afterform: history of changes
What was changed in each round of work and why. How the game is built now: `Afterform_DevNotes_Eng.md` (the topics named under a round are described there). The same in Russian: `Documents/Rus/Markdown/Afterform_DevHistory_Rus.md` (a change goes into both).

## Corrections of 2026-11-07 (the owner's playtest of Build 162: solo, co-op on two computers, a gamepad)
Topics (described in the notes): Dodge; Artifacts; Nothing unfinished is shown; Test pedestals; Guest HUD; Co-op from the menu; Gamepad; Cloth; Animation pass; The Forge as a dimension; Second round of 2026-11-07; Archive of the Nameless (third round of 2026-11-07, Mnemora).
- Ready check: `AImmersionEdge_AF` starts the attempt only when every player's hero is in the rift box or at `ReadySpot` (end of the bridge); an early jumper is put back at `WaitSpot`; messages `EdgeWaiting`, `EdgeNotReady`, `EdgeAllReady`.

## Work of 2026-11-08 (the owner's order: the Guardian of the Terraces, then the Entropy Engine)
Topics (described in the notes): Guardian of the Silicon Terraces; Entropy Engine.

## Work of 2026-11-08, second part (Build 167; the owner's list: a heavier Ordis, no dead or broken portals, the next dimension, the Heart of the Rift, portals with meaning, a sturdier co-op, better-looking maps)
Topics (described in the notes): Abyss; Portals with meaning; River of Captured Faces; Heart of the Rift; Co-op; Look; Test `Afterform.Map.PortalMeaning`.

## Static-mesh voxel pipeline and names (owner, 2026-11-08, after Build 167)
Topics (described in the notes): Every voxel model is one Static Mesh `SM_<Name>` whose body parts are its material slots; Characters move again (owner, 2026-11-08; No "EL" prefix any more.

## Work of 2026-11-09 (Build 168; the owner's list): every dimension leads back to the Abyss and the choice is made there (see the loop of an attempt), the mist between maps, the pale void of blocks and smaller portals (see the Abyss), the Qubicle round trip (see the static-mesh pipeline), rigid parts, no names of other works in any text, Gark's, Nemo's and Lancer's own motions (`SkillStep`, `SkillMask`, `AwakenSentence`, `SkillSwitch`, new Spear and Hybrid Awaken poses). GDD: `Utilities/GddUpdates/AbyssRoute_2026_11_09.py`, Excel: `Utilities/GddUpdates/Excel_AbyssRoute_2026_11_09.py`.
Topics (described in the notes): Work of 2026-11-09, last round (Build 169).

## Work of 2026-11-09, fifth round (Build 170; the owner's twenty points, GDD `Utilities/GddUpdates/OwnerRound5_2026_11_09.py`, Excel `Excel_OwnerRound5_2026_11_09.py`)
Topics (described in the notes): Abyss; Portal marks; Camera; Menu; Profiles; Steam.
- Weapon trail: `Characters/WeaponTrail_AF` (an instanced component in world space, material `M_Trail`, per-instance fade); `UVoxelAnimator_AF::PlaySwing` starts it for a melee swing (arc or heavy), `UpdateTrail` feeds the real blade every frame (the first visible weapon on a `hand*` bone, 30% to the far end along `LongAxis`; unarmed: forearm and fist). The old static bits in `AHeroCharacter_AF::PlayWeaponSwing` are gone.

## Work of 2026-11-09, sixth round (the owner's thirteen points after Build 170; GDD `Utilities/GddUpdates/OwnerRound6_2026_11_09.py`, Excel `Excel_OwnerRound6_2026_11_09.py`)
Topics (described in the notes): "Where are all the textures"; Abyss; Weapon trail; Menu (`AHUD_AF::DrawMenu`); Profiles; `Utilities/FillTranslations.py`.
- The language bug of the editor ("the line says Russian, the texts stay English"): the engine loads a language's texts in the background and keeps its preview flag up while it does, even while going back to English, and the menu rebuilt its lines right after the press, so `Language_AF::GetLanguage` read the flag as Russian. In the editor English asked for is now English at once. `Afterform.Map.Menu` switches through the menu's own line in Play In Editor and checks the line right after the press, the page title and the flag (a built game was never affected: `SetCurrentCulture`).

## Work of 2026-11-11
Topics (described in the notes): Second chance (GDD 14.16; Qubicle; `Deep.Map.GarkLancer` stands at.
- Lancer's Thrust Through Ash (`UAbilityLancerLunge_AF`) goes through enemies as its description says: the capsule ignores `ECC_Pawn` for the rush and blocks again in `EndAbility` (the same way as Nemo's Servo Step). Before, an enemy met head-on stopped the body after about 3 m of the 12; the damage along the path was dealt anyway, so nothing showed it. `Deep.Map.GarkLancer` showed it only on its new, clean spot (329 cm instead of more than 500); at the old spot the rush got past the enemy.
- Checked on 2026-11-11, nothing to change: every number in the ability descriptions (`Utilities/MakeAbilityTexts.py`) against the code of the twelve heroes (one soft spot: Gwil's Ebb says "about 9 m", that is its flight; with the slide after landing the audit measures 11 m); every hero has its own motions on Q, X and C (only the Awakening pose is shared by weapon style, Gark has his own); the low numbers of the hero audit have their reasons (Callisto's Jata opens the 30% window, Zart's Slam is a ring with a cleanse, Rice's Amber Burst grows with Heat).

## Work of 2026-11-12, seventh round (Build 173; the owner's seventeen points after Build 171; GDD and Excel `Utilities/GddUpdates/OwnerRound7_2026_11_12.py`)
Topics (described in the notes): Menu; "Soapy" picture; Abyss (`AAbyssDirector_AF`, `AbyssGenerator_AF`); Mist; Look; Characters; Gear axes (`Utilities/VoxToFbx.py`, `GEAR_TURNS`); Interworld; Build 174 (the owner's four remarks on the built Build 173); Build 175 (the owner on gear; `Utilities/MakeUIMockup.py` draws the interface sketch `Assets/Source/Aseprite/Concepts/UI.

## Work of 2026-11-14 (the owner's five points after Build 175)
Topics (described in the notes): Architecture rules; First step of the move (done); Still written in code, to move in this order; Residents stood upright with their arms out; Co-op over Steam, two accounts; Weak computers; `Utilities/CreateTestContent.py` runs its `main()` only as the script itself now; The Python of this computer is `C:\Python314`; `openpyxl` was installed into it on 2026-11.

## Work of 2026-11-15 (the owner's eight points after Build 176)
Topics (described in the notes): Second step of the move (artifacts, dimensions and portals as config assets); The seal of the Well; Residents are alive in their poses; A guest follows its host through any refusal; Menu of 2026-11-15; Arrival without stutter.
- The developer notes were split on this day: `Afterform_DevNotes` keeps how the game is built, by topic, and this file keeps the rounds of work. Before, both were one chronicle by dates.
- The ready check of 2026-11-07 and 2026-11-14 (everyone stands by the Well, then one jumps; an early jumper is put back) is replaced by the seal: the owner found that a circle beside the Well would lose the mood, and asked that the players stand on the opening itself and that the count be shown by the place.
- The log of Build 176 held 48 lines `Encountered a new graphics PSO ... (PSOPrecacheState: Missed)` over one whole attempt: the engine already prepares pipeline states ahead (precaching), but the game showed a new map before that work was done. Hence the wait in the mist of an arrival.
## Work of 2026-11-15, second round (the owner's sketch of a new HUD and a new font)
Topics (described in the notes): Font; HUD of the owner's sketch; Team chat.
- The owner sent a sketch of the HUD (the heart at the bottom left with health and posture as arcs and the states around it, the resource and the abilities under the hero, allies on the left, the goal at the top right, a chat on the right) and the font GLYPH:STATE Micro, and asked for a good look; the sketch is a working one, not the final interface.
- The font came without Russian letters, and the game speaks Russian: 46 letters were drawn in its manner and 20 copy Latin shapes. The old font had two-pixel strokes on a grid twice as fine; the new atlas is written twice as large so that no size in the HUD code had to change.
- The chat did not exist before the sketch; it was built in its simplest form (text lines for the whole team) because the sketch gives it a place.
## Work of 2026-11-16 (the owner's remarks on the HUD of the sketch)
Topics (described in the notes): HUD of the owner's sketch; Team chat; UI sketches.
- The owner asked for a larger heart, one number on the arc of health that turns along the arc, never leaves its ends and moves with the scale (the owner's drawing: 100, 75, 50), the team's events in the chat so the panel is useful beyond talk, and a new look drawn from five reference pictures, shown first.
- The parts of the arc and their numbers went: one number on the edge says the same with less to read, and the owner's drawing has no parts. The edge keeps the cut of the hero's look (slanted or straight).
- The heart grew by one and a half, not two: 32 texels over 48 UI pixels keep every texel three screen pixels wide at text scale 1, and two times would have made the block take a fifth of the screen's height.
- Events are sent as a kind and names, not as a finished text, so every machine writes them in its own language.
- The look of the reference pictures is a sketch only (`UI_AshBone_Concept.png`); nothing of it is in the game until the owner chooses.
## Work of 2026-11-16, second round (the owner's remarks on the sketch and the menu)
Topics (described in the notes): Font; Menu; UI sketches.
- On the sketch: the ability icons were too alike, state icons and the chat should have no frames, the name "ash and bone" does not fit a game of the Abyss, worlds and dimensions, and every hero should have an interface of its own theme while everything else shares one. The second sketch, "Seam of Worlds", answers these; the first was removed.
- On the game: the letter C looked wrong (the font's C had no ends on the right), the scroll of long lists was not seen and its two arrows were letters of different sizes, the main menu's first line should read Play, and a slider should be a bar beside the setting's name rather than the whole line. All four are built.
- The import of the UI art took the old `T_EL` files of the export folder as well and made 128 stray textures: they were removed, and the import skips those names now.
- Third remark of the day: the arc carries "now/most" instead of one number, and the row under the arcs (the hero's name and the exact health) went, so the health is read in one place; the name also left the Soul Form block.
- Fourth remark: the end of a full arc looked empty (the last pixels never counted as filled) and the turned numbers read poorly; the arc is lit to its end now and its letters are bold with a thick outline.
## Work of 2026-11-16, third round (the look of the sketch goes into the game; 15 tests)
Topics (described in the notes): HUD of the owner's sketch; Commands, tests, documents.
- The owner approved the sketch "Seam of Worlds" for the game. Following the architecture rules, the hero's look is content and lives in the hero data (`HudTheme`), not in a table of the code; the common look needed no data: it is the one frame every panel already used, redrawn.
- Ability pictures needed the hero's colors without a material: every icon got a two-tone gray twin, tinted per hero at draw time.
- The first themed shots were pale: the HUD's canvas takes linear colors, and the table was written in screen tones; `set_hud_theme` converts them.
- The owner cut the default test run to 15: the other 15 of the old run moved to `Deep.*` (camera, defense, resource tags, weak points, debug tools, gamepad, dodges, hit feel, ledges, movement, both Return Tree tests, artifact rules, portal meaning, voxel models).
