#include "version_compare.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace {
// How the beta suffix ranks, derived from the actual release history:
//
//   v0.5.7-beta      public release
//   v0.5.7-beta.1    internal build after it
//   v0.5.7-beta.2    internal build after that
//   v0.5.8-beta      next public release
//
// So a counter means "later than the public release of the same X.Y.Z", and a
// tag with no "beta" at all is a final release that outranks every beta.
//
// The previous implementation stopped parsing at the patch number, which made
// all four tags above compare equal. Nothing inside one X.Y.Z ever counted as
// an update, which is why the pre-release path looked like it worked and never
// actually offered anything.
constexpr uint64_t BETA_PUBLIC = 0;    // "-beta", no counter
constexpr uint64_t BETA_FINAL  = 999;  // no "beta" in the tag at all
constexpr int BETA_COUNTER_MAX = 998;

// A fork build counts on top of the release it is built on:
//
//   v0.9.3        the original release
//   v0.9.3-w1     first build of the Waveshare fork on top of it
//   v0.9.3-w2     the next one
//   v0.9.4        the next original release, above every v0.9.3-wN
//
// Without its own place "-w1" was ignored and compared equal to "v0.9.3", so
// a fork build was never offered as an update.
constexpr int FORK_COUNTER_MAX = 999;

constexpr uint64_t WEIGHT_MAJOR = 1000000000000ULL;
constexpr uint64_t WEIGHT_MINOR = 1000000000ULL;
constexpr uint64_t WEIGHT_PATCH = 1000000ULL;
constexpr uint64_t WEIGHT_BETA  = 1000ULL;

// The N of a "-wN" suffix, 0 without one.
uint64_t forkCounter(const char* v) {
  for (const char* w = strstr(v, "-w"); w; w = strstr(w + 2, "-w")) {
    int n = 0;
    if (isdigit((unsigned char)w[2]) && sscanf(w + 2, "%d", &n) == 1 &&
        n > 0 && n <= FORK_COUNTER_MAX) return (uint64_t)n;
  }
  return 0;
}
}  // namespace

uint64_t parseVersion(const char* v) {
  if (!v) return 0;

  // Skip a leading "v" or any other prefix and start at the first digit.
  const char* p = v;
  while (*p && !isdigit((unsigned char)*p)) p++;

  int major = 0, minor = 0, patch = 0;
  sscanf(p, "%d.%d.%d", &major, &minor, &patch);

  uint64_t beta = BETA_FINAL;
  const char* b = strstr(v, "beta");
  if (b) {
    beta = BETA_PUBLIC;
    b += 4;  // strlen("beta")
    if (*b == '.') {
      int n = 0;
      if (sscanf(b + 1, "%d", &n) == 1 && n > 0 && n <= BETA_COUNTER_MAX) {
        beta = (uint64_t)n;
      }
    }
  }

  if (major < 0) major = 0;
  if (minor < 0) minor = 0;
  if (patch < 0) patch = 0;

  return (uint64_t)major * WEIGHT_MAJOR
       + (uint64_t)minor * WEIGHT_MINOR
       + (uint64_t)patch * WEIGHT_PATCH
       + beta * WEIGHT_BETA
       + forkCounter(v);
}
