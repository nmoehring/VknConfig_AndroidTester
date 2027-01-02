# What it can do

As of December 2026. *Being built* means that parts of it are in the code, and that it isn't in the app yet.

## Programs on the calculator (menu: graph, library)

- Graphs of formulas, with brackets, powers, fractions, derivatives and integrals, drawn in voxels.
- Programs written as text: pictures that grow, sliders, keys that do something, things that happen when touched or as time goes by.
- Ones that come with it: Cake, Crystal, 1D rule, Life, Sand. Each can be opened, changed and restored.
- Voxels as cubes, truncated octahedra, rhombic dodecahedra, spheres or without a shape, solid or like jelly, as each program says.

## Worlds (menu: worlds, develop)

- Up to 1024 voxels wide and 384 high, with voxels of half the size where wanted. Air costs nothing.
- Growing: noise that settles, one-dimensional automata, automata in space, ground plans for rooms, plants that compete for light.
- Sun and moon, day and night, fog, clouds, shadows, wind, swaying, slippery ground, gravity from 5 to 300 percent.
- How a place looks is part of its text: fog, light, pixels, how people move.
- There are seven ways to draw: voxels, pixels, 8-bit, 16-bit, mosaic (flat Voronoi cells), 3D cells and cartoon. Tiles and cells belong to the surfaces, so they are right from every side; 8-bit and 16-bit people are drawn from 8 or 16 sides, like sprites; cartoon lines shake more the more somebody moves. Settings choose one for everything, a world can say its own, and everybody in it can have a different one. They are in `web/styles.js`, and all work from the same voxels.
- Bodies that move, in *Animate* as well, are made into triangles piece by piece once, and then only moved (`web/bodies.js`). Still models on the calculator keep the picture they had.
- Lamps with a flame, and bulbs that need power: it comes through wires, and a wire that is cut takes the light with it.
- Shade where things meet, shadows of clouds, and smooth outlines around whoever moves, over square pixels.
- People have eyes that look about, rest on things, and blink.
- Buildings carry their own weight. What is hit breaks, falls, and becomes part of the place again.
- Up to 8 people who walk around things, remember what they found where, bump into each other, fall and get up.
- *Develop* makes and changes worlds by looking and tapping, and writes the text for you.

## Models (menu: create)

- Adding, shaving and painting, with voxels down to a quarter of the size, up to 128 voxels a side.
- Import of triangle models, recipes with sliders, cutting one shape with another, joining, automata over a whole model.
- Pieces with joints, which bend, hold or break when the model is let go.

## Motions (menu: animate)

- A motion is a text that says where bones point. It fits any skeleton with bones of those names: two legs, four, or a snake.
- Making one: as waves, by dragging limbs at moments, or from a file (`.bvh`, `.glb`, `.gltf`, also in a `.zip`).
- A library of 2,548 recordings of people from Carnegie Mellon, at the 120 pictures a second they were taken with. It can only be read:
  whoever changes one gets a motion of their own. *The full rate is being built; the credit is at the end.*
- *Being built:* how far each joint goes, in five zones, set with coloured arcs or as text (`bend`).

## Nerves (menu: animate, practise)

- A body with weight learns to follow a motion, on the phone, by trying. What it learned is a word in the motion's text.
- Goals such as standing, turning, sidestepping, walking and running, as nerves on top of nerves.
- It can practise on hills, steps, rubble, ice, a ship, with wind, shoves, loads, weak legs, and any world you made.
- Characters are models with their nerves, and can be saved.
- *Being built:* one set of nerves for all 21 joints of a body, taught in a school that starts on the floor: lying, rolling, falling,
  crawling, getting up, standing, walking, stumbling. See HOW_IT_WORKS.md.

## Teach a whole body (menu: animate, teach a body)

- A body with weight learns a motion from nothing, on the phone. Work out balance, get to know how it feels, copy into nerves, practise and test are steps, and they go in any order.
- As many brains as you like, each with its own steps and its last six versions. Copy one to try another way with it.
- Each step has its own motion, ground, turns, senses, effort, how far each limb may leave the motion, and how large its nerves are.
- It needs a fairly new browser part (WebView). What it learns doesn't walk in the worlds yet, and a brain is best at the motion it practised last.
- How it should look stands beside it, as a pale body that one can see through, or right over it.
- Any of the 2,548 recordings can be learned, or up to 6 seconds of one. They are sorted by kind: walking, jumping, on the floor and so on.

## Nerves (menu: animate, nerves)

- The nerves without a body around them. Tap a joint to set where it rests and how far it goes: by itself, with effort, and at the very end. NASA's resting angles are marked.
- Bones can be chosen: three, two or one in the back, shoulder blades, a big toe of its own, fingers. Simpler ones learn faster.
- Tap the brain and go inside: spinal cord, brain stem, cerebellum and midbrain, each with its own senses, and a few wires between them. How many is up to you.
- They are taught in stages, one place after another. Character training, with a cerebrum and intent, isn't built yet.

## Not there yet

Hands that take hold of things, hunger and tiredness, sleep, Kindred (characters that go on learning for as long as you keep them),
importing old games, sharing between people, and AR and VR. For those only the light is ready: darkness is a
colour and never black, because glasses that you see through can't show black.

## Limits worth knowing

- A text: 24,000 letters, 20,000 steps, 400 plants, 8 people. LANGUAGE.md has all of them.
- Models are up to 128 voxels a side. A larger place is a world with models put in it.
- Learning on a phone takes minutes for one motion. The nerves that come with the app are taught elsewhere, for hours.

## Thanks to

- Recordings: *The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF
  EIA-0196217.* They may be copied, changed and passed on, but not sold as motions.
- The bodies of the townspeople come from MakeHuman's, which is in the public domain (CC0).
