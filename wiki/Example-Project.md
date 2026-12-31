# Example Project

A complete, buildable Plugin-SDK mod ships alongside this documentation:
**`ProperShadersApiExample`**. Press **F7** in game and it toggles a spot light in the
middle of Grove Street, pointing straight down and glowing in the volumetric fog.

Press **F8** and it reads the [shore waves](Shore-Waves.md) under the player: how far
out he is, how high the wave is, when the next crest arrives and how hard the water
pushes. Stand in the surf of a beach that has waves to see numbers.

Press **F9** and it reads the [lights around the player](Deferred-Lights.md): how many
there are, how many are spot lights, and what the nearest one is.

It is written to be read rather than just run — `Main.cpp` walks through loading the
API, creating a light, keeping its handle, and removing it again, including the path
where Proper Shaders is not installed at all. If you are starting an integration, copy
that file and delete what you do not need.
