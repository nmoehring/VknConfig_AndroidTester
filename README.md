# Graphilator

**An opinionated graphing calculator with worlds inside.** By Chaos Cake カオスケーキ, powered by Voxigen.

<p>
<img src="docs/pictures/cake.jpg" width="24%" alt="A pink calculator that shows a cake with a slice cut out, all made of small cubes">
<img src="docs/pictures/graph.jpg" width="24%" alt="The calculator with a folded surface in the colours of a sunset: the graph of a formula">
<img src="docs/pictures/town.jpg" width="24%" alt="A street in a western town, with a cowboy in a pink hat and other people walking">
<img src="docs/pictures/joints.jpg" width="24%" alt="The cowboy with a bent knee, and coloured arcs that show how far the knee goes">
</p>

It draws formulas. It also grows cakes, crystals and whole towns from a page of text, and in the towns live people who weigh something, trip
over each other, and get up again. They aren't animated by hand: they have nerves, and they learn.

Everything that comes with it is made with the same tools that you get. You can open any of it, change it, and make your own.

## What it is about

- **Grown, not placed.** A world is a short text with rules and a seed. Change a number and another town grows.
- **Physics first.** Things have weight, walls hold up roofs, and nothing passes through anything else.
- **Bodies that learn.** From the floor up, like children: lying, rolling, falling well, crawling, standing, walking. Reflexes underneath,
  curiosity to choose what is next.
- **For any mind.** Whatever can be made on the screen should also be possible to write down, for people and for AIs.

## Where it stands

It is young, and changes every day. The Android app is in a closed test on Google Play. The calculator, worlds, models and motions work. The new nerves for whole
bodies are still at school: they stay on their feet when shoved, and they can't go on walking afterwards yet.
[What it can do today, and what it can't](docs/CAPABILITIES.md) is kept honest.

## Read on

| | |
| --- | --- |
| [Guides](docs/GUIDES.md) | make a program, a world, a model, a motion, a character |
| [The language](engine/Voxigen/recipes/LANGUAGE.md) | every word of it |
| [How it works](docs/HOW_IT_WORKS.md) | the ideas behind it |
| [How they learn](docs/HOW_THEY_LEARN.md) | from the floor up, with reflexes, surprise and curiosity |
| [For AIs](docs/FOR_AIS.md) | the direct way, without the app |
| [History](docs/HISTORY.md) | how a Vulkan library became a pink calculator |

## What is where

| Folder | |
| --- | --- |
| `web/` | the calculator and all of its screens. One page, the same everywhere |
| `engine/` | [Voxigen](engine/README.md), in C++20. The page brings it along as WebAssembly |
| `app/` | the thin Android app around the page |
| `docs/` | all of the reading |

To try the page: `cd web && python3 -m http.server`, and open `http://localhost:8000`. To look at a text without any of it:
`engine/Voxigen/tools/look.sh place.txt picture.ppm`. To compile the engine for the page: `web/build.sh`, which needs Emscripten.

## Thanks to

- Carnegie Mellon's motion capture library: *The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with
  funding from NSF EIA-0196217.*
- MakeHuman, for bodies in the public domain (CC0).
- The fonts DotGothic16 and M PLUS Rounded 1c, under the licences in `web/fonts/`.

Ideas, direction and taste are Nathan Moehring's. Most of the code since December 2026 was written by Claude, an AI by Anthropic, in
conversation with him.

The whole project is under the [Apache License 2.0](LICENSE): use it, change it, sell what you make with it, and keep the notices. What
comes from others keeps its own terms, which are in [NOTICE](NOTICE).
