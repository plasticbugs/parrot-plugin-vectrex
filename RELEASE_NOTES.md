Fixes the full-screen flashes and most of the stray lines on consoles without the Super Game Module.

Changes since 0.1.8:

- The console now reads each frame's picture from the same part of the cart as the code that draws it. Before, it switched between two parts of the cart on almost every read, and without the Super Game Module that sometimes put garbage over the whole screen for a frame.
- Works with more USB pads: Xbox 360, Xbox One and Series pads, and the Logitech F310 in either mode. Fixes pads that were found but never sent their buttons.
