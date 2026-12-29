# How it works, and why like that

## One kind of voxel, kept once

All voxels are in a tree: a cube is one material, or eight smaller cubes. Two places with the same contents are the same piece of
the tree, so a street of equal houses costs hardly more than one, and air costs nothing. (`VoxDag`)

## Order from simple rules

Places are grown and not stored. A few rules that every voxel follows make things nobody drew, as in Wolfram's *A New Kind of
Science*: noise that settles into patches of wear, seeds that spread until they meet and become rooms, tips that grow towards the
light and become a tree. Only whole numbers are used, so that the same text gives the same place on every device. (`VoxGrowth`,
`VoxRecipe`, `VoxGrove`)

## Things carry themselves

Whatever is built is looked at as blocks that lean on each other. Weight goes down through them to the ground, and where more has to
go through than the material can hold, it cracks. (`VoxRuin`)

## Bodies

A body is rigid parts of voxels, each with its weight, joined by muscles that pull towards an aim and are only so strong. Two parts
touch where their voxels do. The ground holds a foot by friction. (`VoxRig`, `VoxShell`)

**Joints have zones**, as ours do: where one rests, where it moves easily, what it can do with effort, what only something else can do to
it, which hurts, and where bone meets bone. Flesh and sinews push back more and more on the way, slowly, like a door closer and not
like a spring. The back is three joints that together go as far as a back does: the low of it bends, and the high of it turns. (`VoxJoints`)

**Muscles with nothing to do are soft**, so that a body lies on what is under it. The nerves say how tense each limb is.

## Motions are not tied to a body

A motion says which way each bone points in the world, and not how far each joint is from some first pose. So someone tall can record
what someone small, or something with four legs, then follows. (`VoxMotion`)

## Nerves

A motion says nothing about balance. Whoever follows one with weight has to feel how they tip and answer it. Nobody writes
down how: small networks learn it by trying.

*In the app now*, a very small network for a leg, the same for all legs, corrects the motion, and more can be put on top of it for
other goals. It learns by keeping what turned out better among many small changes. (`VoxFollow`)

*Being built*, one network has the whole body. Thirty times a second it feels how every joint is bent and turns, which way is up, how it
moves, how far each part is from the ground and what presses on it, how strong each limb is, and what the motion wants next. It
answers with where each joint should go and how tense each limb is. It is taught by working out, for every link in it, which way to
change it for things to go better (PPO). (`VoxWhole`, `training/train_whole.cpp`)

### The school

Lessons go in the order a child has them, from the floor up: lie, roll, fall well, crawl, get up, stand, walk, stumble. The ideas behind it:

- **Falling is a lesson**, and an early one. Who falls well can try more.
- **Nobody is put back at the start.** The next motion waits until they are where it begins. If they can't get there, somebody
  picks them up, and that is counted.
- **Curiosity decides what is next.** What goes well is boring and what is hopeless is discouraging; most is learned from what
  goes partly. Psychologists describe curiosity in much the same way (Loewenstein, Kidd, Oudeyer).
- **All bodies differ.** They practise with stronger and weaker limbs, and feel which they have.

## Minds

One small network looks at each thing around someone in turn and says how much it appeals to them. What differs between people is what they
remember of each thing. So nothing says that a trough has water: they find out, and it can be different in every life. (`VoxMind`)

## Two rules for people who make things here

- **Never something incomplete.** A house has a back, floors and an inside.
- **Nothing on the device that only we could have made.** If a tool isn't good enough for us to use, it isn't good enough.
