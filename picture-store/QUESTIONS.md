# Questions about the picture store

For the describing side, which answers by making its description clearer. The part does what stands behind "now".

1. **Waiting for the card, or throwing old pictures away: which first?** The page puts "waits for the card" before "not
   drawn with for 600 frames", and the part follows it. But bytes that wait for the card come back only when the program
   stops for a moment and lets the card finish, which can be seen. An old picture from a file can go at once and costs a
   file to read later. Would the other order be better?
2. **Must a target get room from what came in the same frame?** Now yes: the part then says "hand in what there is, and
   wait". That is slow, but the other answer is a target of 1 x 1. In the replay of the load with 200 MB it does not
   happen.
3. **A picture that gets another size is read from its file again.** The page does not say where the points come from.
   Copying them on the card is quicker, but then the old picture must stay until the frame is done, while its room is
   wanted now. Is reading the file again possible for all pictures from files?
4. **"Last drawn with" is later than the frame itself** in `loads` (220 rows), `resize` (31) and `short` (399), such as
   frame 7868 at a drop in frame 1. The part's replay takes those as drawn in the recording before. Is that right?
5. **Where pictures come from that were there at the start.** `story.json` says "there already". The replay takes DXT
   with more than one size as from a file, and all others as made by the game. Is that right?
6. **The three pictures of 1 x 1 that keep their content.** Now a target keeps its content as long as it is not given
   back, and `stays` only says that it is not thrown away. Does the game give those three back between frames, and does
   it then expect the same one of the three again?
7. **How small may a picture from a file become?** The page says that a few sizes always stay. Now the longest side is
   never made smaller than 32 points. Only when a target needs the room does such a picture go whole.
