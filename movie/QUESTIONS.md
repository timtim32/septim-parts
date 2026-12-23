# Movie: questions for the describing side

Each has the choice the code makes for now. Answer by making [BEHAVIOUR.md](BEHAVIOUR.md) clearer.

1. **Colours.** The nine files do not name their YUV matrix. Which one gives the colours of the present game? *Now:*
   BT.601 with limited range (16 to 235) when a file does not say, and what the file says when it does.
2. **Transparency.** Bink files can hold an alpha plane; the nine do not. *Now:* pictures are always opaque.
3. **Opening takes time.** "The first picture is ready before the clock starts" can mean that opening waits for it, or
   that the game keeps asking until it is there. *Now:* opening decodes the first picture on the game thread, so it is
   ready when the movie is. The clock starts when the game takes that picture. A file without a single good picture
   cannot be opened.
4. **A sound device that never goes on.** The picture follows the sound, so with a device that stops for good the movie
   stands still. Should it go on by a timer after some time? *Now:* it waits, however long it takes.
5. **A loop whose sound and pictures differ in length.** *Now:* up to 50 ms the sound goes on without a gap and the last
   picture stays a little shorter or longer. With a larger difference the pictures decide: the sound is cut, or filled
   up with silence. The two looping movies of the test game have no sound.
6. **Decoding that is too slow all the time.** Dropping every late picture would leave the screen still. *Now:* after half
   a second in which every picture came too late, one is shown all the same. Without sound the timer then moves back to
   that picture.
7. **A decoding error in the middle of a file.** *Now:* the same as a file that breaks off there, because a Bink picture
   builds on the one before. An error in the sound only gives silence for that moment.
8. **Four pictures.** *Now:* four BGRA pictures: the current one and three ahead. The pictures that the decoder inside
   FFmpeg keeps for itself come on top of that.
9. **More than two channels.** *Now:* the first two, normally front left and right; the others are left out, not mixed in.
