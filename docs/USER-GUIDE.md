# Flyback user guide

Flyback is **high-voltage discharges for [Resolume](https://resolume.com) Arena and Avenue**: a
Jacob's ladder, a Tesla coil, a Van de Graaff generator, a plasma globe and a Lichtenberg figure,
as two FFGL plugins, a source (**SW Flyback**) and an effect that strikes into the clip
(**SW Flyback Over**).

None of the bolts are drawn with a noise function. Every discharge grows one step at a time
through a field that's solved as it grows, and each machine's own circuit decides when the air
breaks and how much energy the spark carries.

![A Tesla coil firing: violet streamers branching off the toroid into the air, and one white-hot strike down to the grounded base](hero.png)

*The Tesla coil as it starts up: an NST coil at 120 bangs a second, streamers into the air and
one striking the grounded base. Rendered by the plugin's offline harness rather than captured
from Resolume.*

> **Before you rely on this:** this is **v0.2.1**, and it's still early days. The
> physics is measured rather than asserted, by a harness that drives the real plugin class in a
> headless GL context, and the engine on its own where a claim doesn't need a GPU. The potential
> solver holds to the coaxial closed form at every site, worst 0.039 against a bound derived from
> the lattice step. Clusters grown at the Lichtenberg setting measure a fractal dimension of
> 1.744, where the same estimator reads true diffusion-limited aggregation as 1.742. Every
> Jacob's-ladder arc goes out at Ayrton's extinction length, L\* = 0.1338 m, to one lattice step.
> The Tesla coil fires 7200 bangs in a minute at 120 BPS. Every Van de Graaff spark comes
> C·V_b/I = 0.3519 s after the last, to 1.3e-11 s. Each frame's light equals the event's energy
> times the efficiency to 1.9e-5, inside a derived bound of 4.1e-5. Over a clip of a bright disc
> on black, 600 of 600 strikes go into the disc. Thirty-five models that are wrong on purpose are
> all detected, eighteen one-character mutants of the shipped code are all caught, and all 51
> parameters swept are live where they apply.
> On macOS, v0.2.0 has had one short session in Resolume Arena 7.29.0: both plugins register with
> every control, and with the coil at rest the picture is v0.1.0's pixel for pixel. Resolume's audio
> reaches it there, too: with one of Resolume's demo beats playing, **Audio Fires** fired the coil
> on the beat. The singing coil wasn't switched on there, because every choice above Off opens a
> real input. v0.2.1 has only had its presets checked in Resolume: in Arena 7.29 on macOS all
> thirteen are listed and each recalls exactly through Arena's REST API, and each was drawn there
> as a still, never watched moving.
> On Windows, v0.2.0 loads, registers and renders in Resolume Arena 7.27.1, with every control
> matching what the plugins declare, and 38 of the source's and 39 of the effect's controls shown
> moving the picture. That was on software rendering, so it says nothing about a GPU. A few
> controls act through discharges that come and go between the test's single frames and couldn't
> be shown there. With no sound device on that machine, switching the singing coil on only lit the
> lamp, and nothing broke. v0.2.1 on Windows: Arena 7.27.1 on win-lab (Mesa llvmpipe) loaded both DLLs and listed and recalled all 13 presets exactly, and 14 of the gate's 15 checks passed. The one failure is real but not new: on the Tesla coil, Reach does nothing above its default, because the voltage caps each streamer's length first (the same on the Mac and in v0.2.0; lowering Reach works, and it works throughout on the globe and the Lichtenberg figure).
> Try it on a spare layer before you put it in a show.
>
> This codebase was created with AI assistance, directed and reviewed by a human author.

> **Photosensitivity.** The singing coil, new in v0.2.0, strikes at the pitch of whatever it
> hears, so busy music makes busy strikes, and in SW Flyback Over every strike lights the clip.
> At the defaults, over the audio of Resolume's eighteen demo clips, it stayed well under the
> **three flashes a second** that broadcast and web guidance allow. Pushed, the busiest drum
> loops reached 2.5 to 3 flashes a second over a third of the picture: at that line, not past
> it, and other music can go further. Flashing like that can trigger seizures in people with
> photosensitive epilepsy. The numbers, and how to keep it down, are under [Flashing](#flashing).

---

## Installing

Every download has **both plugins** in it, the source and the effect. On macOS they're
`Flyback.bundle` and `Flyback Over.bundle`; on Windows, `Flyback.dll` and `Flyback Over.dll`. Put
both into Resolume's effects folder and restart Resolume:

```
macOS    ~/Documents/Resolume Arena/Extra Effects/
Windows  %USERPROFILE%\Documents\Resolume Arena\Extra Effects\
```

Avenue uses the same layout under its own folder name. **SW Flyback** then turns up among the
sources and **SW Flyback Over** among the effects.

The macOS download is a universal build (Apple silicon and Intel), as a `.dmg` or a `.zip`. It's
**Developer ID-signed and notarised**, so the bundles just load. The Windows download is an x64
installer or a `.zip`. It isn't code-signed, so the installer trips SmartScreen once: **More
info** → **Run anyway**.

---

## Two plugins

- **SW Flyback** (a source) is the machine in a dark room: the apparatus, lit by its own
  discharge, over a background colour you choose.
- **SW Flyback Over** (an effect) puts the machine over the clip beneath it, and makes the clip's
  bright parts **ground**. Strikes go into the picture, and the flash lights it.

**Both declare the same controls**, so a setting moves between them unchanged. The **Over** group
does nothing in the source, and **Background** does nothing in the effect, where the clip is the
background.

---

## Air tears where the field is strongest

Air is an insulator until the field tears it, and where it tears is a Laplace problem. Every
discharge in Flyback grows by the **dielectric breakdown model**. The electrodes, and the channel
grown so far, are held at their potentials. The potential in the air is solved on a lattice sized
in metres of scene, and the channel then grows to a neighbouring site with a probability that goes
as the field there to a power, η:

    p ∝ |∇φ|^η

**One exponent decides the look.** η = 1 is a Lichtenberg figure, η around 2 to 3 is lightning,
and a large η is a nearly straight arc. The branching, the forks heading for the nearest ground
and a strike taking the short way round all happen where the field puts them. The **Branching**
control is η.

Around that model sit the circuits of the five machines, and each decides *when* the air breaks
and *how much energy* the channel carries. Then **one light model serves all five**. Current
divides through each grown tree by Kirchhoff's law, so the trunk carries the most, and the
channel's emission follows its current. A frame's light is exactly the event's energy times a
luminous efficiency, so **a bang split into ten branches isn't ten times brighter**. Colour comes
from the gas's own spectral lines, and a channel heads towards white-hot as its current nears an
ampere, which is why a strike is white and a streamer violet. The glow spreads light around and
never adds any.

---

## Start here

Put SW Flyback on a layer and leave every control alone. The defaults are **the Tesla coil: a 15 kV
neon-sign transformer driving a coil with a 0.15 m toroid at 120 bangs a second, over a grounded
floor**. Violet streamers branch off the toroid into the air, and every so often one reaches the
base or the floor and strikes, white-hot.

Then, in this order:

1. **Preset.** Step through the five machines. Each preset is a machine as a photographer would
   shoot it. A preset *overrides* most of the panel while it's selected, so read **Presets**
   below before you start tuning.
2. **BPS**, on the Tesla coil. Bring it down to about 5 and each bang makes short, fresh sparks.
   Raise it past 50 and the streamers get longer, because each bang finds the last one's channel
   still hot and re-uses it. The harness measures the mean streamer at 0.254 m at 4 BPS, 0.255 m
   at 8, then 0.365, 0.820 and 1.072 m at 60, 120 and 240.
3. **Branching.** Pull it down and the discharge goes bushy, towards a Lichtenberg
   figure. Push it up and it straightens into an arc.

**Fire** is the machine's own gesture: a bang, a spark, a restrike, a surge or a new figure. With
BPS at off, Fire is the only way the Tesla coil bangs at all.

---

## Presets

**Preset** is the first control. Element 0 is **Custom**, where the plugin starts, and it means
*the controls are the truth*. The others are one per machine:

- **Tesla Coil:** the defaults, an NST coil at 120 BPS, streamers to the floor.
- **Jacob's Ladder:** a neon-sign transformer on 40 cm rods. The arc climbs, bows and snaps.
- **Van de Graaff:** a desktop generator, a 0.15 m sphere 10 cm from its discharge ball.
- **Plasma Globe:** a neon-xenon globe of 0.20 m radius on a small flyback driver.
- **Lichtenberg:** a figure grown from a point, on a ZVS supply.

**A preset lays its values over the controls.** Resolume doesn't take values back from a plugin,
so the plugin can't move your sliders to a preset's positions (Resolume's own preset menu can:
see below). While Preset is on anything but
Custom, the preset's values are laid over these controls as the plugin reads them, and **those
sliders do nothing and don't show the truth**: Machine, Supply, Voltage, Source Impedance,
Branching, Channel Memory, Reach, every control in the five machine groups except Target X/Y and
Finger X/Y, Efficiency, Glow, Gas, Shutter and Persistence.

A preset leaves some things to you: Fire and Seed, Detail (a cost, not a look), Target X/Y and
Finger X/Y, the Audio group, Show Apparatus, Background, the Over group and the Layout group.

**To tune a machine, go to Custom and choose it by hand.** The shared controls are relative to each
machine's own nominal, and sit at that nominal in the middle of their travel, so **Machine** on its
own gives you each machine looking like itself. Two things Machine doesn't change are **Supply**
and **Gas**: the presets put the plasma globe on the Flyback supply with Neon-Xenon gas and the
Lichtenberg figure on ZVS, so set those too if you want the preset's look. The presets also differ
slightly in Glow and Persistence.

### In Resolume's preset menu

From v0.2.1, Resolume's own preset menu (the dropdown at the top of the panel) has seven presets
for SW Flyback and six for SW Flyback Over:

- **Tesla Coil, Jacob's Ladder, Van de Graaff, Plasma Globe, Lichtenberg**, in both plugins. Each
  sets **Preset** to that machine, exactly as picking it on the Preset control does, and **also
  moves the sliders** to the row's values, so the panel shows what's in effect. While Preset still
  names the machine, moving one of those sliders does nothing, as above. Switch Preset to Custom
  and the look stays, with the sliders where the preset put them, ready to tune.
- **Coil on Black** (SW Flyback): the Tesla coil with no apparatus, on pure black. Only the
  lightning, for a layer blended with Add or Screen.
- **Strike Point** (SW Flyback): the Tesla coil at 30 bangs a second with **Target** on Point, so
  every strike goes for one spot. Target X/Y stay where you put them: drag them to the spot.
- **Flash Lit Highlights** (SW Flyback Over): the coil with twice the reach, at 30 bangs a second,
  and the apparatus hidden. The clip's brightest parts (Luma, Ground Threshold 0.45) are ground,
  and **Illumination** is ×24, so the strikes find the clip's highlights and flash them.

The three Arena-only presets set Preset to Custom, so every slider they set is in effect.

There's nothing to install: the first time Arena or Avenue loads the plugins, they write these
into `Documents/Resolume Arena/Presets/Sources/SW Flyback/` and
`Documents/Resolume Arena/Presets/Video Effects/SW Flyback Over/` (Avenue's own folders in Avenue)
before Resolume reads them. Loaded anywhere but Resolume, they write nothing.

No preset in that menu touches Fire, Seed, Detail, Target X/Y, Finger X/Y, the Layout group, the
Audio group, Pitch Source, Rescan Inputs, Octave, Gate, Mix or, on the Over, Resolume's own
Opacity: those are your framing, your routing and how you're mixing it. The five machine presets
also leave **Show Apparatus** and **Background** alone, and on the Over **Detect On**, **Ground
Threshold** and **Illumination**, exactly as the Preset control does.

Flyback only replaces a preset it wrote and you haven't changed: edit one and yours stays, delete
one and it stays gone. Delete the `SW Flyback` or `SW Flyback Over` folder to get them back, or
set the environment variable `STOATWORKS_ARENA_PRESETS=off` to stop it writing anything.

---

## The Machine group

**Preset:** see above.

**Machine:** **Jacob's Ladder**, **Tesla Coil** (the default), **Van de Graaff**, **Plasma
Globe** or **Lichtenberg**. Each has its own group of controls below, which do nothing on the
others.

**Fire:** a button. What it does depends on the machine:

- **Jacob's Ladder:** the arc snaps and restrikes at the bottom of the rods.
- **Tesla Coil:** an extra bang, on top of the interrupter's clock, or the only bang with BPS off.
- **Van de Graaff:** a spark now, if the sphere has charged past a fifth of its breakdown voltage.
- **Plasma Globe:** a surge, where every filament re-forms at once.
- **Lichtenberg:** a new figure, grown from nothing.

**Seed:** which discharge, shown as 1 to 1000, default 1. The same seed and controls grow the same
bolt, frame for frame.

---

## The Supply group

**Supply:** the high-voltage source, as an open-circuit voltage behind a source resistance:

- **ZVS:** 20 kV behind 0.8 MΩ (25 mA short-circuit).
- **NST** (the default): a neon-sign transformer, 15 kV behind 0.5 MΩ (30 mA).
- **Flyback:** a single-transistor driver, 25 kV behind 4 MΩ (6 mA).

**Voltage:** a trim on the supply's open-circuit voltage, from half to double, geometric, nominal
in the middle. The panel shows kilovolts: 15.0 kV at the default on NST.

**Source Impedance:** a trim on the supply's source resistance, from a quarter to four times,
geometric, nominal in the middle. The panel shows megohms: 0.50 MΩ at the default on NST. A lower
impedance is a stiffer supply. On the ladder it lets the arc stretch further before it goes out:
doubling the resistance takes L\* from 0.1338 m to 0.064 m.

The panel's values are one of the few places Flyback shows its physics directly: every control
that stands for a real quantity reads in its unit.

---

## The Discharge group

**Branching:** η, the exponent in the growth law, as a trim from half to double each machine's
own, geometric. The panel shows η. The nominal values are 4 for the ladder's arc, 3.5 for the Van de
Graaff's spark, 2 for the globe's filaments, 1.6 for the Tesla coil's streamers and 1 for a
Lichtenberg figure. Lower is bushier, higher is straighter.

**Detail:** lattice sites across the scene's height, from half to double each machine's own
(between 96 and 176 at nominal), always kept between 32 and 512. The panel shows the count. More
sites give finer branching and cost more CPU.

**Channel Memory:** τ, how long a channel stays hot, from a quarter to four times the nominal
20 ms (80 ms on the globe), geometric. The panel shows milliseconds. A segment carrying a fraction
of the trunk's current cools in that fraction of τ, so the tips cool first and the trunk last. On
the Tesla coil this is what makes the streamers get longer once the gap between bangs is shorter
than τ.

**Reach:** how much each event may grow, from a quarter to four times nominal, geometric. On the
Tesla coil it's the metres of new channel per bang (2.5 m at nominal, all branches together). On
the Lichtenberg figure it's the size of the figure, and on the globe the most a filament may grow.

---

## The Jacob's Ladder group

The arc obeys Ayrton's equation on the supply's load line, so it has an **extinction length L\***:
the longest arc the supply can hold. The hot column rises at a buoyant speed, its roots lag on the
rods, and it bows. It stretches as the rods spread, snaps at L\*, and restrikes at the bottom.

**Rod Spread:** the angle between the rods, 8° to 40°, linear, default 20°. Wider rods reach L\*
lower down, so the arc snaps sooner.

**Rod Length:** 0.25 to 0.60 m, linear, default 0.40 m. At the default spread the gap at the top is
beyond L\*, so the arc snaps before it runs off the top.

**Rise Speed:** how fast the hot column climbs, 0.2 to 3 m/s, geometric, default 1 m/s. The
straight climb to L\* takes 0.371 s at the defaults.

**Wind:** a sideways breeze, −0.5 to +0.5 m/s, linear, default 0. A breeze is a fraction of the
column's own rise; much more and the arc would stretch to L\* before it had climbed at all.

---

## The Tesla Coil group

The coil bangs at exactly the interrupter rate, like a clock. Each bang grows streamers off the
toroid towards the nearest ground. The coil's secondary shapes the field but isn't a ground, so
streamers don't race down it.

**BPS:** bangs per second. At the very bottom of the travel it's **off**; above that it runs
from 5 to 1000, geometric, and the default is 120. The panel shows BPS. The harness counts exactly
7200 bangs in a minute at 120, and 2250 at 37.5. Low rates give short, fresh sparks every time;
above about 50 BPS (at the default memory) each bang re-uses the last one's hot channel and the
streamers grow long.

**Topload Size:** the toroid's radius, 0.06 to 0.35 m, linear, default 0.15 m. Each bang carries
the same energy whatever the toroid, but a bigger one holds it at a lower voltage, and no streamer
can be longer than the toroid's voltage divided by the field a streamer needs to keep going
(5 kV/cm). So a big toroid throws shorter streamers, and a small one longer.

**Target:** what the streamers can strike:

- **None:** only the grounded base and its strike rail.
- **Floor** (the default): a grounded floor below the coil as well, within reach of the longest
  streamers but not most.
- **Point:** a grounded ball on a rod, at **Target X** and **Target Y**.

**Target X** and **Target Y:** where the Point target is, in the frame, defaults 0.78 and 0.24.
Only Point uses them.

---

## The Van de Graaff group

The belt charges the sphere at a steady current. The gap breaks when the sphere's surface field
reaches Peek's value, worked out from the two spheres' image charges, and the spark dumps the stored
energy. So sparks come every **C·V_b/I**: 0.3519 s at the defaults, and twice as often at twice the
belt current.

**Belt Current:** 1 to 50 µA, geometric, default 10 µA. The panel shows microamps. Half the
current doubles the interval, to 0.7038 s.

**Sphere Size:** the sphere's radius, 0.05 to 0.30 m, linear, default 0.15 m.

**Gap:** the distance to the discharge ball, 1 to 20 cm, geometric, default 10 cm.

**Sphere Finish:** the sphere's surface, as Peek's surface factor m: **polished** (m = 1, the
default) at the top of the travel, down to m = 0.82 at the bottom, linear. A polished sphere has no
corona before it sparks. A rough one goes into corona below its sparking voltage and leaks its
charge to the room so fast that the voltage stops climbing: **it holds and glows, and never
sparks**. Only the last hair of the travel, m above about 0.998, both glows and sparks. So in
practice Sphere Finish is a choice between sparks (polished) and a glowing sphere (anything
below). With a rough sphere, **Fire** still throws a spark on demand.

Sphere Finish is one of the preset's controls, and every preset is polished, so it only acts on
Custom.

---

## The Plasma Globe group

Filaments grow from the electrode to the glass one at a time. Every frame the outer part of each
filament re-forms, so they wander about. The number of filaments goes up with the supply's
voltage.

**Globe Size:** the glass's radius, 0.08 to 0.24 m, linear, default 0.20 m.

**Finger:** off by default. When it's on, a finger touches the glass at the point nearest
**Finger X** and **Finger Y**. It's a stronger ground than the glass, and pulls the filaments
together.

**Finger X** and **Finger Y:** where the finger is, in the frame, defaults 0.72 and 0.66. In the
Over effect the finger goes to the glass nearest the clip's brightest region instead, and the clip
already grounds the field there, so **over a clip with bright parts the finger changes nothing**:
over a still of Resolume's Trinity clip, Finger, Finger X and Finger Y leave every frame identical.
Over a black clip it touches at Finger X/Y, as in the source.

---

## The Lichtenberg group

The pure model, η = 1, grown over three seconds until its budget runs out, then held and lit. A
real Lichtenberg figure forms in nanoseconds and is a dark fossil afterwards, so the growth and
the glow are there for the show.

**Origin:** **Point** (the default) grows from a point in the middle, outwards in every
direction. **Edge** grows from the bottom edge upwards, in a uniform field.

---

## The Audio group

**Audio:** Resolume's FFT buffer, which Resolume shows as an audio-source picker.

**Audio Fires:** 0 to 1, default 0 (off). Above zero, each onset detected in the audio presses
Fire: a singing Tesla coil, a spark on the beat. Higher values lower the bar, so quieter onsets
count. FFGL has no audio output, so the bangs are what you see of the music.

**Audio Drive:** 0 to 1, default 0. The audio level raises the supply's voltage: at 1, full level
doubles it. The level is normalised against its own recent peak, so a long loud passage reads as
full throughout.

**What's known and what's assumed.** FFGL has no audio path. What Resolume offers is a buffer
parameter that the host fills with a spectrum once per frame, so audio is a modulation source at
video rate. The plugin assumes **64 bins**, which is what the analyser it shares with the fleet's
other plugins was written against. **No audio has reached Flyback in a host.** The harness feeds it
synthetic beats, and checks that the first hit after a fresh instance, and after the clock jumps
back, still fires.

For a coil that plays the *note* rather than the beat, see the Singing group.

---

## The Singing group

*New in v0.2.0.* A musical Tesla coil's interrupter fires once per period of the note it's
playing, so the crack of every bang *is* the note: 220 bangs a second sounds an A. The Singing
group makes Flyback's coil do that. It listens to an audio input of its own, works out the pitch,
and fires the interrupter at it instead of at **BPS**, which then reads **sung**. It only changes
the Tesla coil; the other machines carry on as before (the status lamp below shows whichever
machine is up).

The group sits at the very bottom of the panel, after About, so compositions saved with v0.1.0
load exactly as they were.

**Pitch Source:** where the coil listens. **Off (BPS)**, the default, is the coil as it always
was. **System default** is your computer's default input; below it are your capture devices, by
name. The list is filled the first time you switch Pitch Source on: until then it shows only Off,
System default and spare **(none)** rows, because Flyback doesn't ask the system about audio
devices at all while the mode is off. **So picking a device takes two steps:** switch Pitch Source
to System default, and the devices appear for you to pick from. It listens through its own capture, not Resolume's Audio picker: the
spectrum Resolume hands a plugin has no pitch in it.

**Rescan Inputs:** lists the devices again, for one you've plugged in since. It only acts while
Pitch Source is on.

**Octave:** −4 to +2, default 0. The coil fires at the note times two to this power. Whatever
you set, the rate is then folded by whole octaves into the coil's own 5 to 1000 bangs a second,
so a high note keeps its pitch class rather than running away: a top E at 1318.5 Hz fires at
659.3. A folded note is just as bright per bang; a real musical coil would shorten its pulses
for a high note instead.

**Gate:** −100 to −20 dBFS, default −60 in the middle. Sound below the Gate is a rest.

**How it decides.** A pitched moment sets the note. Unpitched sound above the Gate keeps the last
note going, so a sung line doesn't stutter between its consonants. Anything below the Gate is a
rest: the coil goes quiet and forgets the note, and the next sound waits for its own pitch. This
was chosen by running Resolume's eighteen demo clips through it. A coil that fired only on the
pitched moments was dark most of the time on the drum loops, lit in bursts averaging one to four
frames.

**Drums.** The flip side is that on a drum loop the coil holds whatever pitch it last heard
right through the loop, because a loop's tail rarely drops below −60 dBFS between hits. **Raise
the Gate** until it rests between hits: around −30 dBFS, five of the six demo beats did. The coil
then starts and stops with the beat, so read [Flashing](#flashing) before you push Efficiency,
Scale or Illumination with it.

**What it looks like.** A sung bang is exactly the bang the coil makes at that BPS, so the
streamers follow the note: a low note gives short, fresh sparks, a high one long streamers that
re-use the last bang's hot channel (see **BPS** and **Channel Memory**).

**The lamp.** While Pitch Source is on, a small lamp in the top-left corner of the picture says
how the input is doing:

- **green:** sound is arriving.
- **red:** the input is open but delivering pure silence. Usually that's microphone permission
  for Resolume (macOS, or Windows's microphone privacy setting), or an input with nothing patched
  to it.
- **blinking red:** the device isn't connected. Flyback keeps trying, and never swaps in another.
- **blinking amber:** the input is still opening.

With Pitch Source off there's no lamp.

**In MIDI terms.** A note-on is the first pitched moment after a rest, a change of pitch while
the coil is sounding is a legato change of note (the interrupter carries straight on), and a
note-off is the level dropping below the Gate. Flyback doesn't take MIDI itself.

**What's known and what's assumed.** One voice only: a chord sounds as whichever pitch is found.
Every bang carries the same energy, so loud and soft notes look the same. There's no Clarity
control: a moment counts as pitched at a fixed clarity of 0.80, so a noisy source may sustain a
note more often than it sets one. The pitch tracking, the fold, the Gate and the bang timing are
all measured by the harness on synthetic tones and on Resolume's demo clips, but **no real input
has reached it in a host**. Since v0.2.0 the mode is built on **Windows** too, where it listens
through the system's own audio (WASAPI); it has never heard a real input there either.

---

## The Light group

**Efficiency:** the luminous efficiency, the fraction of the event's energy that becomes light:
from 0.1% to 10%, geometric, 1% in the middle. The panel shows the percentage. This is the
brightness control that doesn't cheat: it scales the light without changing the discharge.

**Glow:** how much of the light spreads into a halo, 0 to 90%, linear, default 40%. The glow moves
light around and never adds any.

**Gas:** **Air** (the default), **Neon**, **Argon** or **Neon-Xenon**, each coloured by its own
spectral lines. Neon-Xenon is the classic plasma-globe fill; the mix's line weighting is a look,
not a measurement.

**Shutter:** the camera's shutter angle, from about 7° to 360°, linear, default 360°. At 360° every
spark lands in exactly one frame. At 180° about half of them fall while the shutter is shut and are
never seen: the harness counts 48 of 95.

**Persistence:** the camera's afterimage, not the air's. At the very bottom it's off; above that
it runs from 5 to 500 ms, geometric, and the default is 19 ms.

**Show Apparatus:** on by default, showing the rods, coil, spheres or globe, lit by the
discharge. Turn it off and the discharge floats on its own. In the Over effect the Tesla coil's
floor isn't drawn, because the clip is the room.

**Background:** the room's colour, as a colour swatch (three controls: Background, Background
Green and Background Blue), default a very dark blue. The source only.

---

## SW Flyback Over

![SW Flyback Over: a Tesla coil over a test clip, its streamers reaching into the picture](over.png)

*The coil over a test clip through SW Flyback Over, rendered by the offline harness.*

In the effect, **the clip is ground**. Every part of the picture past the threshold becomes a
grounded conductor in the machine's field, whichever machine it is. The Tesla coil's streamers
strike into the picture's bright parts (this is the case the harness measures), the other machines'
discharges are drawn the same way, and with **Finger** on, the plasma globe's finger goes to the
brightest region of the clip rather than to Finger X/Y, where it adds nothing to the clip's own
ground (see Finger X/Y). Over a black clip, every strike goes to the
machine's own grounds instead. The discharge is laid over the clip as light, never pasted over it,
and light adds no alpha: over a keyed or transparent part of the clip it's the light over black,
and Resolume adds it to the layers beneath. The apparatus is solid. With **Show Apparatus** on,
the machine covers what's behind it, over transparency too (before v0.2.1 it vanished there).

The clip is read into a mask 160 cells wide, **a frame late**, so the effect never stalls the
pipeline waiting for it. Its own controls are the **Over** group:

**Detect On:** what counts as ground:

- **Luma** (the default): the clip's brightness.
- **Alpha:** the clip's opacity. Use it with a keyed subject or a title.
- **Edges:** the clip's edges, by a Sobel filter on the brightness.

**Ground Threshold:** 0 to 1, default 0.6. Cells past it are ground. Lower it and more of the
picture attracts strikes.

**Illumination:** how much the flash lights the clip, ×0 to ×40, linear, default ×14. The clip is
multiplied by one plus this times the glow's brightness at that point, so the scene flares with
each bang.

**Mix:** the result against the untouched clip, 0 to 1, default 1.

Use the **Layout** group to put the machine where you want it in the picture, and **Show
Apparatus** to decide whether the machine itself is seen or only its lightning.

---

## The Layout group

**Position X** and **Position Y:** where the machine sits in the frame, default the centre.

**Scale:** from a quarter to four times, geometric, ×1 in the middle.

**Rotation:** −180° to +180°, linear, 0 in the middle.

Layout places the whole scene, field and all, in the frame. It changes where the machine lands and
how big it looks, not its physics, because each machine's scene is sized in metres. In the effect
it also changes which part of the clip lies under which part of the field.

---

## Time comes from the host

Everything runs on the host's clock. The Tesla coil's interrupter, the ladder's climb and the Van
de Graaff's charging are all timed against it, so a bang's timing is exact whatever rate the
composition renders at. A step backwards, or a jump forwards of more than half a second, isn't
replayed: the machines re-anchor and carry on.

For the first few frames after it loads, the plugin runs on its own steady clock while it works out
whether the host counts time in seconds or milliseconds, then it switches to the host's. The log
records which it found. From v0.2.1 the switch replays nothing: the machines re-anchor on that
frame, where before the gap between the two clocks came out as a burst of bangs.

Resolume draws each frame more than once, for its preview, its output and its thumbnails, at the
same time. From v0.2.1 only the first draw of an instant moves anything: the others show the same
picture, so preview and output agree and the machines, trails and audio run at the clock's pace.

The discharge engine runs on its own worker thread, one frame behind the picture. The very first
frame shows the apparatus with no light on it.

---

## Performance

Measured by `hvtest --bench` on an M4 Max: GPU time per frame, and the engine's CPU time per frame,
on a machine shared with other work while it ran.

| machine | GPU 720p | GPU 1080p | GPU 4K | engine mean | engine worst |
| --- | --- | --- | --- | --- | --- |
| Jacob's Ladder | 0.77 ms | 1.27 ms | 3.21 ms | 1.0 ms | 2.2 ms |
| Tesla Coil | 0.70 | 1.18 | 3.11 | 4.4 | 5.5 |
| Van de Graaff | 0.62 | 1.00 | 3.07 | 1.5 | 6.3 |
| Plasma Globe | 0.76 | 1.04 | 2.88 | 5.0 | 11.0 |
| Lichtenberg | 0.73 | 1.25 | 3.09 | 1.3 | 2.5 |

These come from a run with the load average near 8, and they predate the worker thread (commit
64c21d2), so "engine" there means time on the render thread. I haven't re-measured them since. The
same bench with more running beside it
measured GPU 1.6–2.4 ms at 720p, 2.1–2.8 at 1080p and 5.1–5.8 at 4K, and a worst engine frame of
12.3 ms (the globe). Treat the table as a floor and those as a ceiling. Either way a frame costs
well under the 16.7 ms of 60 fps at 1080p.

The engine's time is CPU time, and the plasma globe is the heaviest. **Detail** is the control that
moves it most, because more sites means a bigger field to solve.

I haven't timed anything inside Resolume, or on Windows.

---

## If it looks wrong

**The sliders do nothing.** Preset is on something other than Custom, and a preset overrides most
controls. Set it back to Custom. If you picked a machine from Resolume's preset menu, the sliders
are already at its values, so the look doesn't change when you do.

**A machine's controls do nothing.** Each machine group only acts on its own machine. The Van de
Graaff's controls do nothing to the Tesla coil.

**The Tesla coil has stopped.** BPS is at the very bottom, which is off. Press Fire, or raise it.

**The Van de Graaff glows and never sparks.** Sphere Finish is below polished, and the sphere is
sitting in corona. That's the physics. Push it to the top of the travel, or press Fire.

**The ladder's arc never reaches the top.** It isn't meant to at the defaults: it snaps at L\*. A
lower Source Impedance or a narrower Rod Spread lets it climb further.

**Sparks are missing from some frames.** Shutter is below 360°. Sparks that fall while the shutter
is shut aren't seen, as with a real camera.

**The plasma globe looks orange, or blue.** It's on Air or on one gas alone. The preset uses
Neon-Xenon on the Flyback supply; in Custom, Machine doesn't change Supply or Gas.

**In the effect, strikes ignore the picture.** Nothing in the clip passes Ground Threshold under the
current Detect On. Lower the threshold, or try Edges.

**Background does nothing.** In the effect the clip is the background.

**Audio does nothing.** Audio Fires and Audio Drive both start at 0. Raise them, and check the Audio
picker is set to a source.

**The coil ignores BPS, and BPS reads "sung".** Pitch Source is on. Set it to Off (BPS).

**The singing coil holds one note through a drum loop.** That's the sustain. Raise the Gate.

**The lamp is red.** The input is delivering pure silence: check the system has given Resolume
the microphone (System Settings on macOS, the microphone privacy setting on Windows), and that the
input has something patched to it.

**Pitch Source lists no devices.** They're listed the first time the mode is switched on. Pick
System default first, then your device.

**The effect does nothing at all.** A shader that won't compile looks just like that. The actual
error is in the log:

```
macOS    ~/Library/Logs/flyback/flyback.YYYY-MM-DD.log
Windows  %LOCALAPPDATA%\flyback\logs\flyback.YYYY-MM-DD.log
```

It records the GL version and renderer at load, which of the seven shaders failed if one did, and
the host clock's unit once it's worked it out. From v0.2.1 the folder and the file are made with
the first line logged, when the plugin first sets up its graphics, not when Resolume creates it,
and on macOS an apostrophe in your home folder's name no longer stops the log being written.

---

## Flashing

A strike is a short, bright event, and in **SW Flyback Over** it lights the clip as well
(**Illumination**). Most of the time a strike is a thin line over a small part of the picture, so
it doesn't count as a flash the way broadcast and web guidance measure one: a change of brightness
over a large area, more than three times a second. The singing coil is the part to watch,
because it fires at the music rather than at a rate you set.

**What was measured.** Each setting was rendered by the offline harness for 7.5 seconds (the test
tune for its whole 12.25) at 640×360 and 60 frames a second, and every flash counted over the whole frame and over each third
of it (a 5×5 grid of overlapping windows), against the three-a-second line. The singing coil was
fed the audio of each of Resolume's eighteen demo clips, and the browser demo's 12-second test
tune; the Over effect ran on each clip with its own audio and was compared with the bare clip.

| | whole frame, worst second | any third of the frame, worst second |
| --- | --- | --- |
| SW Flyback, singing, defaults | 0 | 0.5 |
| SW Flyback, singing, Gate −30 dBFS | 0 | 0 |
| SW Flyback Over, singing, defaults | 1 (the clip's own) | 3 (Beat 002's own, with or without Flyback); Flyback adds at most 0.5 |
| SW Flyback, singing, the demo's test tune, defaults (and at Octave −4) | 0 | 0 |
| SW Flyback, singing, pushed | 0 | 2.5 (two drum loops, and the test tune) |
| SW Flyback Over, singing, pushed | 1 | 3 (on Beat 003, which has none of its own) |
| SW Flyback, BPS (v0.1.0's mode), 5 to 40 BPS and the default 120 | 0 | 0 |
| SW Flyback Over, BPS, default and 10 BPS | 0 | 1 |

"Pushed" is Efficiency at 10% (its top), the coil at Scale ×2 and, for the Over, Illumination at
×40 (its top), with the Gate at −30 dBFS on the drum loops so the coil rests between hits. The
pushed numbers come from music that starts and stops the coil: the six drum loops, and the test
tune's short, detached notes.

**Keeping it down.** These are the numbers for Resolume's demo clips, not for your music: a
louder, faster or denser track can go past the line, and a different clip under the Over can too.
To bring a busy track down:

- Bring **Efficiency** down, and in SW Flyback Over bring **Illumination** down: both dim each
  strike without changing what it does.
- Keep the coil small (**Scale**), so a strike covers less of the picture.
- Or switch **Pitch Source** off: the coil fires at **BPS** again, and BPS stayed at or under one flash
  a second at every rate tried.

Watch it on a monitor before it goes in front of an audience.

## What is verified, and what is assumed

**Measured**, on an M4 Max under macOS, by the offline harness: the Laplace solver against the
coaxial closed form; the fractal dimension against diffusion-limited aggregation; the ladder's
extinction length, climb and restrike; the Tesla coil's interrupter as a clock and the streamer
lengths against BPS; the Van de Graaff's spark interval, polished and in corona; current in equals
current out at every node of every tree; the light in every frame against the event's energy, at
two rasters; one frame per spark at a full shutter; bit-identical frames from the same seed; strikes
going into the picture in the Over effect; the first audio hit firing; and the GL state handed back
to the host. From v0.2.1 also: every instant drawn three times, as Resolume does, gives the same
pictures as drawn once; the switch to a millisecond clock replays no burst; the first plugin
created takes microseconds and touches no disk; and in the Over the apparatus is solid over a keyed
clip. Every check also runs against a model that's wrong on purpose and has to fail it, and a sweep
fails if any control does nothing.

**Assumed, or not verified:**

- **Only briefly in Resolume on macOS.** Arena's clock arrives in milliseconds and its audio
  reaches Audio Fires, but how the panel presents, whether the X/Y pairs show as position pads,
  what the FFT bins hold for a known tone, and Audio Drive, are untested in a host. For v0.2.1,
  Resolume has only checked the presets: all thirteen listed and recalled exactly in Arena 7.29,
  and drawn as stills. None was watched moving, and the v0.2.1 fixes are proven by the harness,
  not in Resolume. v0.2.1 on Windows: Arena 7.27.1 on win-lab (Mesa llvmpipe) loaded both DLLs and listed and recalled all 13 presets exactly, and 14 of the gate's 15 checks passed. The one failure is real but not new: on the Tesla coil, Reach does nothing above its default, because the voltage caps each streamer's length first (the same on the Mac and in v0.2.0; lowering Reach works, and it works throughout on the globe and the Lichtenberg figure).
- **Some constants are models, not measurements**: the low-current arc constants that set the
  ladder's height, the streamer propagation field, the glass's coupling in the globe, a toroid
  treated as a sphere, and the line weights behind each gas's colour.
- **The Lichtenberg figure grows over three seconds and stays lit.** That's for show.
- **No racing sparks down the Tesla coil's secondary**, and no corona on the coil.
- **Presets override**, so while one is selected most sliders are inert (see Presets). The
  machine presets in Resolume's own menu move the sliders too, but the sliders stay inert until
  Preset is back on Custom.
- **The singing coil has only heard synthetic tones and Resolume's demo clips**, fed to it by the
  harness, never a real input in a host, on macOS or Windows. Picking a device takes two steps,
  high notes are folded rather than dimmed, there's no Clarity control, the Singing group sits
  after About, and the lamp shows on every machine though only the Tesla coil sings.
- **Not timed in a host, or on Windows.** No OpenFX version. There's a [browser
  demo](https://flyback-demo.stoatworks-labs.com) with the singing coil: its pitch input is the
  plugin's own code compiled to WebAssembly, fed a tune the page makes or a file of yours, never a
  microphone. But the engine is a JavaScript port that only a reader checks, so treat it as a
  preview rather than the plugin.

---

## About

The **About** group has the plugin's name, version, licence and maker, and buttons that open the
project page, the source on GitHub and the support page in your browser. It's the last group but
one: Singing comes after it.

## Links

- Project page: [stoatworks-labs.com/software/flyback](https://stoatworks-labs.com/software/flyback/)
- Source: [github.com/stoatworks-labs/flyback](https://github.com/stoatworks-labs/flyback)

## Reporting something

[github.com/stoatworks-labs/flyback/issues](https://github.com/stoatworks-labs/flyback/issues).
Shout there if something's wrong. A screenshot, the Preset, the Machine and any controls you moved,
whether it was the source or the effect, and the composition's resolution and frame rate are
usually enough for me to go on.
