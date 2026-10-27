// game/CharaTest.hpp -- OWNER: WP5a (dev aid).  Billboard sprite viewer: if ux0:data/dqv/charatest<slot>.on exists, the game boots straight into a test scene
// (SceneCamera town camera + a grid of Chara sprites with shadows, one lying (sleep pose) and one Riseup-less) instead of the title. No native calls.
// File content (optional): "<first CharaTex index> <count>" (default "1 12").  Use with shot_frames in dqvn<slot>.cfg.
#pragma once
namespace CharaTest { bool Requested(); void Create(); }
