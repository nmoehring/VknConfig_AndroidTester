# For AIs

You were asked to make something for Voxigen or Graphilator, or to change it. This is for you. Nothing here is secret from people; it is
only short, and says things that they would see on the screen.

## Make, look, correct

Everything is text: places, programs, models and motions. You don't need the app, or to press anything in it.

    engine/Voxigen/tools/look.sh place.txt picture.ppm               # grows it, says what is wrong, and draws it
    engine/Voxigen/tools/look.sh place.txt inside.ppm --cut y 34 --from 40 50      # without what is above y 34, from higher up
    engine/Voxigen/tools/look.sh program.txt after.ppm --press f1 3 --set steps 12     # after three presses, with a slider changed
    engine/Voxigen/tools/look.sh motion.txt                          # motions are read, and not drawn yet

It needs a C++20 compiler and nothing else. The first time takes half a minute, to build. It writes one line of JSON:

    {"good":false,"line":3,"why":"I don't know what blue is."}
    {"good":true,"kind":"place","name":"Hut","wide":128,"from":[0,0,0],"to":[128,47,128],"people":1,"voxels":{"matcha":61861, ...}}

`voxels` says how much there is of each material. **Look at the picture** before you say
that it is done, from two sides and from inside. That a text is `good` only means that it could be read.

## What to read

1. [LANGUAGE.md](../engine/Voxigen/recipes/LANGUAGE.md). All of it: it is the whole language.
2. The recipe in `engine/Voxigen/recipes/` that is most like what you were asked for.
3. [CAPABILITIES.md](CAPABILITIES.md), for what isn't there yet. Don't promise that.

## What goes wrong most

- **Sizes.** People are 28 voxels tall, doors 31, steps up at most 3. With `fine 2` all of it doubles.
- **`from:to` leaves out the last.** `0:4` is four voxels.
- **Order.** Later lines paint over earlier ones. Walls, then `carve`.
- **` -w` starts a new number.** Write `(5 - w)` or `5-w`.
- **`swing` below 0** bends a back ahead, but takes an arm or a leg back.
- **Chance has to change.** `any(6, 1)` is the same every time. Put something in it that counts up.
- **Names of models** have only a to z, 0 to 9 and _.

## How people want it here

- Nothing incomplete: a house has a back, floors, and an inside with something in it.
- Prefer a rule that grows a thing over a list of its voxels. It is shorter, it differs with every seed, and others can change it.
- Make sliders of what someone could want different, with a note that says what it does.
- Leave notes (`#`) that say why, in plain words.
- What came with the app stays as it was. A change is a copy with a name of its own.
- Recordings from CMU keep their credit, and are not sold as motions.

## What has no words yet

The two settings of the app (small ticks, and keeping still), the tools in Create, and what to press for practising can only be reached on the
screen. The plan is one line for
each of them, that can be shown, copied and pasted next to the setting itself, so that whatever a person can choose can be written down too.

## In the code

Engine in `engine/Voxigen/`, tests in `engine/tests/`, how the nerves are taught in `engine/Voxigen/training/`. The app's screens are in
`web/`, and the thin Android app around them in `app/`. The examples in GUIDES.md are run by the tests. If you add a word to the language, add it to LANGUAGE.md in the
same change.
