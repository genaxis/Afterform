Afterform heroes' health hearts with animation (placeholders to finish)

What this is
Each of the 12 heroes has a health heart of its own: always a heart, its image from the hero's look and lore
(sheet HERO LORE of Afterform_GameData), not from the resource. No weapons on the hearts.
5 states: 100%, 75%, 50%, 25%, 0%. Nothing drains: the heart itself changes, each breaks in its own way.

How each heart breaks
Hans - polished steel with his red and white knight's sash and the gold chain-link sigil of the Forge. Talos's
  hammer dents it, the dents crack red-hot, the sash tears; at 0% a blow has split it, the forge glowing in the break.
Gwil - living coral, twinkling polyps, rising bubbles. It bleaches like a dying reef; at 0% a white skeleton with one spark.
Gark - a glossy violet heart in a porcelain mask whose eyes blink. The mask peels away; beneath, a faceless mirror with
  ripples running across; at 0% a faint reflection of the mask.
Lancer - a crimson dragon heart in golden scales. It is pulled apart, golden sinews tremble and snap; at 0% the halves
  hang apart, embers falling.
Nemo - a riveted steel shell round a heart of cyan light, pulses running out along its lines. Overload: the core's glass
  cracks, the lines go dark, the core flickers white and magenta; at 0% the glass is broken and three arcs - his last
  trajectories - blink over the shell in turn.
Rice - a neon sign: an amber tube and a turquoise heartbeat running across the board. Segments die (the dying one
  flickers), the beat flattens; at 0% dark glass and a flat line.
Spite - a harlequin of bright diamonds, the bells swing. Diamonds pop out; at 0% a jack-in-the-box spring bobs out of the hole.
Umas - a faceted emerald, a rainbow glint running over the facets. It shatters, the shards drift apart and sway.
Zart - a teal heart in the turning brass rings of a gyroscope, an anomaly pulsing at its centre. The rings break, the
  heart glitches apart, the glitch jumping from frame to frame.
Callisto - royal velvet, a glint running along gold filigree, a crimson seal. He is erased from history, specks drift
  away; at 0% only the dashed cut line and the broken seal.
Okin - a heart half living (crimson veins pulsing with the beat), half machine like his arm Toria (pale steel plates,
  amber joints). The bolts of the seam pop, the joints spark and flicker, the machine half works loose; at 0% it has
  fallen away.
Frida - "a bell instead of a heart": pearl and gold, light trembling inside, sparks circling, the clapper swinging. It
  crumbles to ash that drifts up; at 0% a grey fragment in a cloud of ash.

Animation
8 frames at 10 frames a second, looping. Every heart beats - a short swell; at 25% quicker and weaker, at 0% no beat -
and has its own motion as described above.

Files
<Hero>/Heart<Hero>_100.png ... _000.png - the still frame, 32x32, transparent background.
<Hero>/Heart<Hero>_<Fill>_Anim.png - the animation: 8 frames of 32x32 in a row (256x32).
<Hero>/Preview/..._x8.png and ..._x6.gif - the same, larger, only to look at.
HeartSheet.png and HeartSheet.gif - all heroes and states (row = hero, columns = 100, 75, 50, 25, 0).

Handing back
Same names, 32x32, transparent background, no anti-aliasing; animation strips are 8 frames in a row (say if you
need more or fewer). Details and colours may change freely: it must stay a heart, no weapon, its own way of breaking.
