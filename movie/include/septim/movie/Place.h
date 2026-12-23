// Where a movie goes on the screen. Pixels are square, so the proportions of the file are kept.
#ifndef SEPTIM_MOVIE_PLACE_H
#define SEPTIM_MOVIE_PLACE_H

namespace septim::movie
{
// In pixels of the window. A rectangle that fills the window may start left of it or above it and stick out.
struct Rect
{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

enum class Fit
{
    Inside, // a movie that plays by itself: all of it is visible, with black around it
    Fill,   // a background: no black, and what sticks out is cut off
};

// Centred in the window. A size of zero or less gives an empty rectangle.
Rect Place(int movieWidth, int movieHeight, int windowWidth, int windowHeight, Fit fit);
} // namespace septim::movie

#endif
