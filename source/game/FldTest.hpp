// game/FldTest.hpp -- OWNER: WP5b (dev aid).  Field-map viewer: if ux0:data/dqv/fldtest<slot>.on exists, the game boots straight into FldObject instead of the title:
// each line of the file is "<map path without extension> [dispScale] [frames] [mapCamera 0=free orbit] [elevation]" (e.g. "map/c/ca/in/ca2f1a 6 150"); maps are shown in order for `frames` frames each
// (default 120) and the list repeats. A free camera frames the model bounds (or plays the map's own EMV camera 1 when it has one). Used with shot_frames in dqvn<slot>.cfg.
#pragma once
namespace FldTest { bool Requested(); void Create(); }
