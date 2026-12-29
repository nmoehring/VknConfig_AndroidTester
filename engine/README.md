# Voxigen

The engine of [Graphilator](../README.md): worlds of voxels that are grown from short texts, with bodies that have weight and learn to move.
Plain C++20, and nothing else is needed.

| Folder | What is in it |
| --- | --- |
| `Voxigen/` | the engine. `recipes/` has the places, programs and motions that come with it, and [the language](Voxigen/recipes/LANGUAGE.md) |
| `Voxigen/tools/` | `look.sh` checks a text and draws it, without the app |
| `Voxigen/training/` | how nerves are taught |
| `VknConfig/` | [the Vulkan library](VknConfig/README.md) that all of this started from in 2024. The app doesn't use it now |
| `tests/` | the tests of both |
