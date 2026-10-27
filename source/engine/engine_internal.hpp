// engine/engine_internal.hpp -- private glue between the engine/*.cpp files (WP1 + WP2). Not part of the game-facing API.
#pragma once
#include <vector>
#include "miniunity.hpp"

namespace miniunity { namespace engine {

extern std::vector<GameObject*> g_gameObjects;      // all live GameObjects, creation order
extern std::vector<Component*> g_startQueue;        // components awaiting Start()
bool IsLive(Object* o);
void FlushDestroy();                                 // end of frame
void DestroyAllExceptDontDestroy();                  // LoadLevel

void StartCoroutineOwned(Coroutine c, Component* owner);   // owner may be null
void StepCoroutines(float dt);                       // after Update()
void ClearCoroutinesOfDestroyed();

void ProcessStartQueue();

// ---- render side (WP2), see engine/renderer.cpp ----
void RenderAllCameras();

}}  // namespace miniunity::engine
