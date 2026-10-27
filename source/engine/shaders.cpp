// engine/shaders.cpp -- ShaderDesc table + Shader::Find (WP2). Source of truth: re/arch/04_SHADERS.md §2.
// Filled so far: the fixed-function ("FFP") shaders. The CG ones (fld_*, ButtonGray/Reverse, Sepia, Spotlight, ImdShade...) fall back
// to the default MUL desc and log once; add their ops to backend::Op and shaders/*.cg when WP2 gets there.
#include "engine/backend.hpp"
#include "utils/logger.h"

#include <cstring>
#include <strings.h>

namespace miniunity { namespace backend {

//                         name                         queue cull zw zt bl at  op       vc tint st noMVP
static const ShaderDesc k_table[] = {
  { "Custom/BackColor",         1000, 0, 0, 0, 0, 0, OP_FLAT, 1, 0, 0, 1 },
  { "Custom/BackFade",          1000, 0, 0, 0, 1, 0, OP_FLAT, 0, 1, 0, 1 },
  { "Custom/FrontFade",         4000, 0, 0, 0, 1, 0, OP_FLAT, 0, 1, 0, 1 },
  { "Custom/Picture",           3000, 0, 0, 1, 1, 0, OP_MUL,  0, 1, 1, 0 },
  { "Custom/MenuParts",         3000, 0, 0, 1, 1, 0, OP_MUL,  0, 1, 0, 0 },
  { "Custom/FontAlpha8",        3000, 0, 0, 1, 1, 0, OP_A8,   1, 1, 1, 0 },
  { "Custom/CanvasAlpha8",      3050, 0, 0, 1, 1, 0, OP_A8,   0, 1, 1, 0 },
  { "Custom/Chara",             3000, 0, 1, 1, 1, 1, OP_MUL,  0, 1, 1, 0 },
  { "Custom/CharaShadow",       2999, 1, 0, 1, 1, 0, OP_MUL,  0, 1, 0, 0 },
  { "Custom/Riseup",            3850, 0, 0, 0, 1, 0, OP_MUL,  1, 1, 1, 0 },
  { "Custom/Field",             2000, 0, 1, 1, 0, 0, OP_MUL,  0, 1, 0, 0 },
  { "Custom/FieldSymbol",       3000, 0, 0, 1, 1, 0, OP_MUL,  0, 1, 0, 0 },
  { "Custom/Particle",          3400, 0, 0, 1, 1, 0, OP_MUL,  1, 0, 0, 0 },
  { "Custom/Effect0",           3300, 0, 0, 1, 1, 1, OP_MUL,  0, 1, 1, 0 },
  { "Custom/Simple",            2000, 1, 1, 1, 0, 0, OP_MUL,  0, 0, 0, 0 },
  { "Custom/SimpleTransparent", 3000, 1, 0, 1, 1, 0, OP_MUL,  0, 0, 0, 0 },
  { "Transparent/Diffuse",      3000, 1, 0, 1, 1, 1, OP_MUL,  0, 1, 0, 0 },
};
static const ShaderDesc k_default = { "(default)", 2000, 1, 1, 1, 0, 0, OP_MUL, 1, 1, 1, 0 };

const ShaderDesc* FindShader(const char* name) {
  for (const ShaderDesc& d : k_table)
    if (!strcasecmp(d.name, name)) return &d;
  static const char* seen[64]; static int n;
  for (int i = 0; i < n; i++) if (seen[i] && !strcmp(seen[i], name)) return &k_default;
  if (n < 64) { seen[n++] = strdup(name); l_warn("Shader::Find(%s): no ShaderDesc yet (WP2), using the default MUL state", name); }
  return &k_default;
}
int ShaderId(const ShaderDesc* d) { return d == &k_default ? -1 : (int)(d - k_table); }

}}  // namespace miniunity::backend

namespace miniunity {
Shader* Shader::Find(const std::string& name) {
  static std::vector<Shader*> cache;
  for (Shader* s : cache) if (s->name == name) return s;
  Shader* s = new Shader();
  s->name = name;
  s->id = backend::ShaderId(backend::FindShader(name.c_str()));
  cache.push_back(s);
  return s;
}
}  // namespace miniunity
