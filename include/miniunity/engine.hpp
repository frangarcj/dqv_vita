// miniunity/engine.hpp -- engine lifecycle entry points.         OWNER: WP1 (RunUpdate/LateUpdate/LoadLevel), WP2 (Init/Render/Present)
#pragma once
#include "miniunity/coroutine.hpp"

namespace miniunity {

void StartCoroutine(Coroutine c);          // free-standing runner (no owner): resumes once per frame after Update(); honours WaitForSeconds using Time.deltaTime

namespace Engine {
  // vitaGL set-up, logical screen = viewW x viewH placed at (viewX0,viewY0) on the 960x544 display (06 §1).
  bool Init(int viewW, int viewH, int viewX0, int viewY0, bool rotated90);
  void BeginFrame();                       // Time update; (input is polled by platform/vita_input before this)
  void RunUpdate();                        // Start() queue, Update of all enabled components, then coroutine resume
  void RunLateUpdate();
  void Render();                           // cameras by depth into the logical-surface FBO (03 §4)
  void Present();                          // blit the logical surface centred to the 960x544 backbuffer + swap (interval 2 => 30 Hz)
  void EndFrame();                         // deferred Destroy flush, Time.frameCount++
  void LoadLevel(const char* name);        // destroys non-DontDestroyOnLoad objects, then runs the registered level builder ("dq5sp" = level0, "mainData")
  using LevelBuilder = void (*)(const char* name);
  void SetLevelBuilder(LevelBuilder b);    // game/Levels.cpp registers Level0::Build / MainData::Build here
  void Shutdown();
}

}  // namespace miniunity
