// Host harness: loads the pack from argv[1] (default ../extract/pack) and runs the engine self tests with ASan/UBSan.
#include "miniunity.hpp"
#include "engine/engine_internal.hpp"
#include "utils/logger.h"
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
extern "C" void _log_print(int t, const char* fmt, ...) {
  static const char* nm[] = { "DBG", "INF", "WRN", "ERR", "FTL", "OK ", "..." };
  va_list ap; va_start(ap, fmt); fprintf(stderr, "[%s] ", nm[t]); vfprintf(stderr, fmt, ap); fputc('\n', stderr); va_end(ap);
}
extern "C" void log_file_reset(void) {}
int main(int argc, char** argv) {
  const char* pack = argc > 1 ? argv[1] : "/Users/frangar/Fun/dqv/extract/pack";
  if (!miniunity::Resources::Init(pack)) return 2;
  int fails = miniunity::engine::RunSelfTests(argc > 2 ? argv[2] : "fbx/c0010", argc > 3 ? argv[3] : "map/btl/btl_dk/stage/btl_dk2.fld", argc > 4 ? argv[4] : "map/d/dn/out/dnout2.fld");
  return fails ? 1 : 0;
}
