// game/ParticleSystem.cpp -- OWNER: WP5a. Port of ParticleSystem.cs. SystemInit/ResetNativePacket are real (they hand the static arrays to libdq5core,
// which retains the pointers); the five op-40 functions are stubs.
#include "game/ParticleSystem.hpp"
#include "game/stub.hpp"
#include "native/native_bridge.hpp"

int ParticleSystem::s_triangles[1176];
Vector3 ParticleSystem::s_posScale[2];
Vector3 ParticleSystem::s_vertices[784];
Vector2 ParticleSystem::s_uvs[784];
Color32 ParticleSystem::s_colors[784];

static void c00_init_town(int param) { (void)param; DQV_STUB(); }
static void c01_init_field(int param) { (void)param; DQV_STUB(); }
static void c02_updateWithTriangles(int param) { (void)param; DQV_STUB(); }
static void c03_update(int param) { (void)param; DQV_STUB(); }
static void c04_release(int param) { (void)param; DQV_STUB(); }
ParticleSystem::FUNCS ParticleSystem::s_funcs[5] = { c00_init_town, c01_init_field, c02_updateWithTriangles, c03_update, c04_release };

void ParticleSystem::SystemInit() {
  s_triangles[0] = 196;
  NativeCall::ParticleSystemInit((float*)s_posScale, s_triangles, (float*)s_vertices, (float*)s_uvs, (uint8_t*)s_colors);
}
void ParticleSystem::ResetNativePacket() {
  NativeCall::ParticleSystemResetNativePacket((float*)s_posScale, s_triangles, (float*)s_vertices, (float*)s_uvs, (uint8_t*)s_colors);
}
