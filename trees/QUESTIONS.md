# Questions about the trees

For the describing side, which answers by making [BEHAVIOUR.md](BEHAVIOUR.md) clearer. Numbers are tags in the tree file,
see [FORMAT.md](FORMAT.md).

1. **Values that a record replaces.** BEHAVIOUR.md says that a dimming value or a leaf angle outside its range means:
   use the one from the file. Which values in the file are those: the smallest and largest leaf angle, the branch dimming
   and the leaf dimming?
2. **Collision shapes.** The game's files hold only a cylinder (12003) and a ball (12002), always together. How does a
   box, or more than one ball, look in a file? The reader takes any number of cylinders and then any number of balls, and
   refuses a box, because its tag and size are not known. And are the last two numbers of a cylinder its radius and its
   height, in that order?
3. **Levels of detail.** Which values say how many levels there are for branches, leaves and fronds?
4. **Wind.** Which values hold the strength of rocking and rustling, which "comes from the file"?
5. **The last branch level.** It has no children, and only its length (6004) really differs between the files. What is
   it used for?
6. **Files from mods.** Does the present program read files that lack tags, or have others than the game's own files? The
   reader now accepts only the order of tags that all 139 files have.
