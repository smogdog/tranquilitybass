# Tranquility Bass

Tranquility Bass turns the M-VAVE FM-1 into a drum machine that plays inside a space score. Synthesized 808, DMX and
SP12-style kits run with swing and 12-bit crunch under a generative ambient of organ drone, slow pads, an FM pulse and
radio comms with NASA's Quindar tones. IGNITE fires a swell, LIFTOFF starts an endless riser, and the keys play
melody locked to the song's scale.

![Tranquility Bass on the FM-1's screen: the MISSION page with orbits, CAPCOM status lamps and the chord](img/screen-mission.png "Tranquility Bass on the FM-1")

This is version {{VERSION}}, an early beta. You install it at your own risk, and the installer can put M-VAVE's own
firmware back.

- [Try it in the browser](emu/). It runs the same code as the FM-1.
- [Install](install/) it from Chrome or Edge, with the FM-1 connected by USB.
- [The print sheet](tranquility-bass-print.pdf): a panel skin and stickers at 1:1, and the flight manual. The skin's [cut lines](tranquility-bass-skin-cut.svg) are there for a vinyl cutter or a laser.
- [The flight card](tranquility-bass-card.pdf), credit-card size and double-sided. There's also an [A4 sheet of ten](tranquility-bass-cards-a4.pdf) for double-sided printing, flipped on the long edge.
- [Download {{PKG}}](firmware/{{PKG}}) for the command-line installer: `python3 tools/fm1_install.py {{PKG}}`.
- The [Source](https://github.com/smogdog/tranquilitybass) is CC0 (public domain). It's built on fm1-base by Charles
  Vestal and felucca-bsp, which come from Felucca by Leo Kuroshita, Hügelton Instruments.

M-VAVE and FM-1 are trademarks of their owners. Tranquility Bass is not affiliated with M-VAVE.
