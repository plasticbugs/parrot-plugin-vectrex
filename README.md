# Vectrex

Vectrex games on the ColecoVision. It opens `.vec` and `.gam` files from anywhere on the card. `/Vectrex` is its home folder.

## Setting it up

1. `VECTREX.CVP` into the card's `/PLUGINS` folder.
2. The Vectrex's system ROM into `/BIOS` or `/Vectrex`. It is one 8K file, often named `exec_rom.bin` or `Mine Storm (1982).vec`. The name doesn't matter. Without it nothing runs, and the screen says so.
3. Games anywhere on the card, named `.vec` or `.gam`. Rename a game that ends in `.bin` to `.vec`.

Started from the Plugins page with no game, it plays Mine Storm, the game inside the system ROM.

## Big games

Vectorblade, Telengard and other new games come on a cartridge of 128K, 192K or 256K that can also save. They work here, as one file of that size. Rename it to `.vec` like any other game.

What such a game saves (its settings, high scores or characters) goes on the card, in `/Vectrex`. Each game has a file of its own there, named with eight letters and numbers and `.SAV`. The game's own file is never changed. A save starts about a second after the game has written it, and takes a moment. It's also made when you go back to the menu. Delete the file to start fresh.

## Controls

On the ColecoVision controller:

- Joystick: the stick
- Keypad 1, 2, 3, 4: buttons 1 to 4
- Left fire: button 3
- Right fire: button 4
- Keypad #: the list of colors
- Keypad 0: the next color
- RESET on the console, or both fire buttons and \* held for 2 seconds (Select and Start on a USB pad): back to the menu

On a USB pad:

- Left stick or D-pad: the stick
- Left face button (Nintendo Y): button 1
- Top face button (Nintendo X): button 2
- Bottom face button (Nintendo B): button 3
- Right face button (Nintendo A): button 4
- R: the list of colors
- L: the next color

## Colors

Press # on the keypad, or R on a USB pad, for the list of colors and gradients. The game waits while it's up. Up and down pick one, and the game's picture shows it at once. A fire button, or a face button on a pad, goes back to the game.

- White, ice, cyan, blue, green, yellow, red and magenta are single colors.
- Rainbow, sunset, fire and ocean go from top to bottom.
- Prism and neon go from left to right.
- Glow goes from the middle out.
- Custom is your own. Go down to its two colors and its direction, and change them with left and right.

Keypad 0 or L picks the next one without the list.

Each game keeps its own color. It's saved on the card when you close the list, or when you go back to the menu. If you turn the console off in the middle of a game, a color picked with keypad 0 or L isn't saved. The colors are in `VECTREX.SAV` in `/Vectrex`. Delete that file and every game is white again.

## Notes

- USB pads need a powered hub on the cart's USB port. A Switch Pro Controller or a plain HID pad works. The first pad is player 1, with the console's controller. The second is player 2. Player 2 needs a USB pad.
- The picture stands upright in the middle of the screen, as the Vectrex's does. It is much coarser than the real one. Small text is redrawn a little larger so it can be read.
- The colors stand in for a game's plastic overlay. A gradient stays in its place on the screen, so things change color as they move.
- Three voices and noise, as the Vectrex has. Its buzzing sounds become plain tones. Speech and samples play, a little rough.
- No 3-D Imager and no light pen. Games that need them don't work.
- Older games save nothing. Only their colors are kept.

## Credits

- The Vectrex's VIA, beam and cartridge follow MAME's Vectrex driver by Mathis Rosenhauer and others. BSD-3-Clause. Source:
  https://github.com/mamedev/mame
- The 6809 was written for the cart's Star Wars plugin and checked against MAME's.
- How the big cartridges work comes from what their designer, Malban, has written about them:
  http://vide.malban.de
- MAME's license text is in the plugin's source.
- TinyUSB by Ha Thach. MIT. Source:
  https://github.com/hathach/tinyusb
- OGX-Mini's Xbox pad drivers by wiredOpposite, OpenStickCommunity, Jason Skuby and Ryan Wendland. MIT. Source:
  https://github.com/wiredopposite/OGX-Mini
- The plugin itself is by Parrot Cart, and it's free. Its source is linked next to its download.
- It contains no Vectrex ROM. The system ROM and the games are yours to supply.

Vectrex is a trademark of its owner. This plugin isn't made or approved by them.

## Build it yourself

You need the Raspberry Pi Pico SDK 2.1.1, an Arm GNU toolchain, CMake,
Ninja, Python 3, sjasmplus and picotool. Releases are built with the Arm
GNU Toolchain 9-2019-q4 (GCC 9.2.1) and picotool 2.3.1. With those you get
the same file, byte for byte.

```sh
cmake -B build -G Ninja -DPICO_SDK_PATH=$HOME/pico-sdk
ninja -C build
```

This makes `build/VECTREX.CVP`. Copy it into the `/PLUGINS` folder on the card.

On Ubuntu, `tools/ci/setup.sh` installs the same tools that GitHub uses to
build each release.

`CART-README.md` is the text the cart shows on the plugin's page. It is
the start of this README.

## License

The plugin is under the BSD 3-Clause license (`LICENSE`). `THIRD-PARTY.md`
lists the parts that came from elsewhere, and their licenses.
